import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import { play } from './play.js'
import { createMotion, problems, characterProblems, STEP } from './config.js'
import { studyProblems } from './study.js'
import { lineup } from './squad.js'
import { loadMaterials, kitMaterials } from './materials.js'
import { hall } from './hall.js'
import { buildSoldier } from './soldier.js'
import { parseCharacter } from './glb.js'
import { retarget } from './retarget.js'
import { display } from './render.js'

const el=id=>document.getElementById(id)
const canvas=el('viewport')
const params=new URLSearchParams(location.search)
const fail=e=>{
  console.error(e)
  el('boot').hidden=false
  el('boot').textContent='Unable to load the range.\n'+e.message
}

async function loadConfig(kind,id,validate) {
  if(!/^[a-z0-9_-]+$/i.test(id))throw Error('Invalid '+kind+' name')
  const folder=kind==='study'?'studies':kind+'s'
  const response=await fetch('/'+folder+'/'+id+'.json')
  const data=response.ok?await response.json().catch(()=>null):null
  if(!data)throw Error('Could not load '+kind+' '+id)
  const errors=validate(data)
  if(errors.length)throw Error(errors.map(e=>e.field+' — '+e.message).join('\n'))
  return data
}

async function loadModel(soldier) {
  if(soldier.kit!=='imported')return null
  const response=await fetch('/models/'+soldier.model)
  if(!response.ok)throw Error('Could not load '+soldier.model)
  return retarget(await parseCharacter(await response.arrayBuffer()),soldier)
}

function characterPicker(base,selected) {
  const picker=el('character')
  const roster=JSON.parse(el('roster')?.textContent||'[]')
  picker.add(new Option(base.name,''))
  const current=params.get('character')||''
  let value=current
  for(const {id,name} of roster) {
    if(name===base.name && id===base.name.toLowerCase()) {
      if(id===current)value=''
      continue
    }
    picker.add(new Option(name===base.name?name+' ('+id+')':name,id))
  }
  if(current && !roster.some(r=>r.id===current))picker.add(new Option(selected.name,current))
  picker.value=value
  picker.onchange=()=>{
    const next=new URL(location.href)
    if(picker.value)next.searchParams.set('character',picker.value)
    else next.searchParams.delete('character')
    location.assign(next)
  }
}

async function main() {
  const cfg=await loadConfig('mod',params.get('mod')||'foundry',problems)
  const base=cfg.soldier
  if(params.has('character')) {
    const profile=await loadConfig('character',params.get('character'),characterProblems)
    cfg.soldier=profile.soldier
  }
  const chase=params.has('chase'),timed=chase || params.has('drill')
  if(timed && !cfg.drill)throw Error('This mod needs drill routes for timed play. Remove ?drill or ?chase to inspect a character.')
  const ridge=!timed && params.has('ridge'),fast=params.has('fast')
  const studyId=params.get('study')||'contact'
  const script=!timed && !params.has('walk') && params.has('study')?
    await loadConfig('study',studyId,studyProblems):null
  const night=el('night')
  cfg.lighting.night=!params.has('day') && (params.has('night') || (cfg.lighting.night??chase))
  night.setAttribute('aria-pressed',String(cfg.lighting.night))
  night.title=cfg.lighting.night?'Switch to day (N)':'Switch to night (N)'
  night.onclick=()=>{
    const next=new URL(location.href)
    next.searchParams.delete(cfg.lighting.night?'night':'day')
    next.searchParams.set(cfg.lighting.night?'day':'night','1')
    location.assign(next)
  }
  const staged=script?.stage==='barrier',panels=script?.stage==='panels'
  const configs=await lineup(cfg,staged || timed || (!panels && params.has('squad')),params.get('character'),
    id=>loadConfig('character',id,characterProblems))
  if(configs.length===1)characterPicker(base,cfg.soldier)
  el('squad').hidden=el('squad').disabled=staged || panels
  el('squad').setAttribute('aria-pressed',String(configs.length>1))
  el('squad').onclick=()=>{
    const next=new URL(location.href)
    if(params.has('squad'))next.searchParams.delete('squad')
    else next.searchParams.set('squad','1')
    location.assign(next)
  }
  el('chase').hidden=el('drill').hidden=!cfg.drill
  el('drill').setAttribute('aria-pressed',String(timed && !chase))
  el('chase').setAttribute('aria-pressed',String(chase))
  const changeView=view=>{
    const next=new URL(location.href)
    next.searchParams.delete('chase')
    next.searchParams.delete('drill')
    next.searchParams.delete('walk')
    next.searchParams.delete('study')
    next.searchParams.delete('tick')
    next.searchParams.delete('focus')
    next.searchParams.delete('open')
    next.searchParams.delete('material')
    if(view)next.searchParams.set(view,view==='study'?'contact':'1')
    location.assign(next)
  }
  if(!timed || chase)el('drill').onclick=()=>changeView('drill')
  if(!chase)el('chase').onclick=()=>changeView('chase')
  const scene=new T.Scene(),camera=new T.PerspectiveCamera(39,1,.035,ridge?500:70)
  const [m,motion,render,models,landscape,fixture]=await Promise.all([
    loadMaterials(scene,cfg,configs.some(c=>c.soldier.kit==='recon'),ridge),fetch('/move.wasm').then(r=>r.arrayBuffer()).then(createMotion),
    display(scene,camera,canvas,cfg.lighting.exposure,fast),
    Promise.all(configs.map(c=>loadModel(c.soldier))),ridge?import('./ridge.js'):null,
    staged?import('./barrier-stage.js'):panels?import('./panel-stage.js'):null,R.init()
  ])
  const world=new R.World({x:0,y:-cfg.damage.gravity,z:0})
  world.timestep=STEP
  const obstacles=[]
  const collide=(x,y,z,w,h,d)=>{
    motion.box(x,y,z,w,h,d)
    const center=new T.Vector3(x,y,z)
    obstacles.push(new T.Box3().setFromCenterAndSize(center,new T.Vector3(w,h,d)))
    world.createCollider(R.ColliderDesc.cuboid(w/2,h/2,d/2).setTranslation(x,y,z))
  }
  const bay=el('bay')
  bay.disabled=timed
  bay.textContent=ridge?'Alpine ridge':cfg.name+' / '+cfg.bay
  bay.onclick=()=>{
    const url=new URL(location.href)
    if(ridge)url.searchParams.delete('ridge')
    else url.searchParams.set('ridge','1')
    location.assign(url)
  }
  let updateScene
  if(ridge) {
    let indirect=!params.has('direct')
    const outdoor=landscape.ridgeScene(scene,m,cfg,collide,fast,indirect,render.gpu)
    updateScene=outdoor.update
    const gi=el('indirect')
    gi.hidden=false
    gi.setAttribute('aria-pressed',String(indirect))
    gi.onclick=()=>{
      indirect=!indirect
      outdoor.probe(indirect)
      gi.setAttribute('aria-pressed',String(indirect))
      const url=new URL(location.href)
      if(indirect)url.searchParams.delete('direct')
      else url.searchParams.set('direct','1')
      history.replaceState(history.state,'',url)
      canvas.focus()
    }
  } else updateScene=hall(scene,m,cfg,collide)
  const stage=panels?
    fixture.panelStage(scene,world,m,cfg.subject,obstacles,!params.has('open'),params.get('material')):
    fixture?.barrierStage(scene,world,m,cfg.subject,obstacles,!params.has('open'))
  const subjects=configs.map((config,i)=>{
    const materials=config.soldier===cfg.soldier?m:kitMaterials(m,config.soldier)
    const rig=buildSoldier(scene,materials,config,obstacles,models[i],i*1.27)
    return {rig,config,materials}
  })
  document.title='QuankFree — '+(ridge?'Alpine Ridge':cfg.name)
  el('backend').textContent=render.gpu?'WebGPU':'WebGL 2'
  const update=play({cfg,canvas,camera,scene,subjects,world,motion,obstacles,
    timed,chase,changeView,script,studyId,ridge,stage,walk:params.has('walk'),tactical:params.has('tactical')})
  let frames=0,prev=performance.now(),last=prev
  function frame(now) {
    const t=now*.001
    const focusDistance=update(Math.min(.1,Math.max(0,(now-last)*.001)),now-last)
    last=now
    updateScene(t)
    render.draw(focusDistance)
    frames++
    if(now-prev>=600) {
      el('fps').textContent=Math.round(1000*frames/(now-prev))+' FPS'
      frames=0;prev=now
    }
    requestAnimationFrame(frame)
  }
  frame(performance.now())
  el('boot').hidden=true
}
main().catch(fail)
