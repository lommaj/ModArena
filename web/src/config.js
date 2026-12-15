import { waveProblems } from './shockwave.js'
import { drillProblems } from './drill.js'
import { regions } from './rig-map.js'
import base from '../../mods/core/movement.json' with { type: 'json' }

export const chaseDefaults={speed:3.25,grace:1.2,stagger:.85,tags:3,cooldown:1.6}
export const animationDefaults={breathsPerMinute:17,stepWidth:.265,reaction:1,injury:1}
export const HZ = 128
export const STEP = 1 / HZ
export const modes = ['arena','tactical']
const movementKeys = ['ground_max_speed','crouch_max_speed','ground_accel','air_accel','ground_friction','stop_speed','gravity','jump_velocity','air_strafe_wish_cap','air_strafe_accel','air_control','max_speed_cap','step_height','jump_buffer_ticks']

export const proportionRanges={
  stature:[.9,1.1],shoulders:[.92,1.1],build:[.88,1.12],armLength:[.93,1.07],legLength:[.94,1.06]
}

function validate(config,character) {
  const errors = []
  const check = (ok, field, why) => { if(!ok) errors.push({field,message:why}) }
  const range = (x,a,b) => Number.isFinite(x) && x>=a && x<=b
  const numeric = (o,field,rules) => {
    for(const [k,[lo,hi,whole]] of Object.entries(rules)) {
      const n=o?.[k]
      check(range(n,lo,hi) && (!whole || Number.isInteger(n)),field+'.'+k,
        'Expected '+(whole?'integer':'number')+' in ['+lo+', '+hi+']')
    }
  }
  const v = config || {}
  check(v.version===1,'version','Expected 1')
  const name=(value,field)=>check(typeof value==='string' && value.trim().length>0 && value.length<=30,field,'Expected a short name')
  name(v.soldier?.name,'soldier.name')
  const soldier=v.soldier
  check(['recon','heavy','imported'].includes(soldier?.kit),'soldier.kit','Expected recon, heavy or imported')
  if(soldier?.hands!==undefined) {
    check(soldier.kit==='imported','soldier.hands','Hand fitting applies to imported models')
    numeric(soldier.hands,'soldier.hands',{palmAngle:[-180,180],turn:[-100,100],curl:[0,1]})
    for(const k of Object.keys(soldier.hands||{}))
      check(['palmAngle','turn','curl'].includes(k),'soldier.hands.'+k,'Unknown hand setting')
  }
  if(soldier?.face!==undefined && soldier.kit!=='imported')
    check(false,'soldier.face','Face landmarks apply to imported models')
  if(soldier?.kit==='imported') {
    check(typeof soldier.model==='string' && /^[a-z0-9_-]+\.glb$/i.test(soldier.model),'soldier.model','Expected a local GLB filename')
    check(soldier.proportions===undefined,'soldier.proportions','Imported characters use their own joint dimensions')
    if(soldier.face!==undefined) {
      const {face}=soldier
      numeric(face,'soldier.face',{eyeX:[.02,.05],eyeY:[-.1,.25],eyeZ:[.02,.22],mouthY:[-.23,.2]})
      check(range(face?.eyeY-face?.mouthY,.045,.11),'soldier.face.mouthY','Expected 45–110 mm below the eyes')
      if(face?.piece!==undefined)numeric(face,'soldier.face',{piece:[0,255,true]})
      for(const k of Object.keys(face||{}))
        check(['eyeX','eyeY','eyeZ','mouthY','piece'].includes(k),'soldier.face.'+k,'Unknown face landmark')
    }
    for(const k of ['bones','surfaces']) {
      const map=soldier[k]
      if(map===undefined)continue
      const field='soldier.'+k
      check(map && typeof map==='object' && !Array.isArray(map),field,'Expected a region map')
      for(const [id,value] of Object.entries(map||{})) {
        check(regions.includes(id),field+'.'+id,'Unknown region')
        if(k==='bones')check(typeof value==='string' && value.trim().length>0,field+'.'+id,'Expected a bone name')
        else check(['skin','cloth','vest','plate'].includes(value),field+'.'+id,'Expected skin, cloth, vest or plate')
      }
    }
  }
  for(const k of ['shell','undersuit','accent','visor'])
    check(/^#[\da-f]{6}$/i.test(v.soldier?.[k]),'soldier.'+k,'Expected #rrggbb')
  const fit=v.soldier?.proportions
  if(fit!==undefined) {
    const path='soldier.proportions'
    check(fit && typeof fit==='object' && !Array.isArray(fit),path,'Expected an object')
    for(const k of Object.keys(fit||{})) {
      if(Object.hasOwn(proportionRanges,k))numeric(fit,path,{[k]:proportionRanges[k]})
      else check(false,path+'.'+k,'Unknown proportion')
    }
  }
  if(character) {
    check(v.kind==='character','kind','Expected character')
    return errors
  }
  if(v.squad!==undefined) {
    const ids=v.squad
    check(Array.isArray(ids) && ids.length===3 && new Set(ids).size===3 &&
      ids.every(id=>typeof id==='string' && /^[a-z0-9_-]+$/i.test(id)),
      'squad','Expected three distinct character IDs, left, reserve and right')
  }
  check(/^\d{2}$/.test(v.bay) && typeof v.bay==='string','bay','Expected two digits')
  name(v.name,'name')
  for(const key of ['spawn','subject']) {
    const pos=v[key]
    check(Array.isArray(pos) && pos.length===3 && range(pos[0],-6,6) && pos[1]===0 && range(pos[2],-9,9),key,'Expected [x,0,z] in the hall')
  }
  for(const key of ['crates','drums']) {
    const list=v[key], stack=key==='crates'
    check(Array.isArray(list) && list.length<=50,key,'Expected an array of up to 50 placements')
    if(Array.isArray(list)) list.forEach((a,i)=>check(Array.isArray(a) && a.length===(stack?3:2) && range(a[0],-9,9) && range(a[1],-12,12) && (!stack || (Number.isInteger(a[2]) && range(a[2],1,3))),key+'['+i+']',stack?'Expected [x,z,layers]':'Expected [x,z]'))
  }
  if(v.drill!==undefined)errors.push(...drillProblems(v.drill,v))
  if(v.chase!==undefined) {
    check(v.chase && typeof v.chase==='object' && !Array.isArray(v.chase),'chase','Expected an object')
    for(const k of Object.keys(v.chase||{}))check(Object.hasOwn(chaseDefaults,k),'chase.'+k,'Unknown setting')
    numeric({...chaseDefaults,...v.chase},'chase',{speed:[1,4],grace:[0,8],stagger:[0,6],tags:[1,8,true],cooldown:[.5,6]})
  }
  if(v.lighting?.night!==undefined)check(typeof v.lighting.night==='boolean','lighting.night','Expected a boolean')
  if(v.animation!==undefined) {
    check(v.animation && typeof v.animation==='object' && !Array.isArray(v.animation),'animation','Expected an object')
    for(const k of Object.keys(v.animation||{}))check(Object.hasOwn(animationDefaults,k),'animation.'+k,'Unknown setting')
    numeric({...animationDefaults,...v.animation},'animation',{breathsPerMinute:[6,42],stepWidth:[0,.28],reaction:[0,2],injury:[0,1]})
  }
  numeric(v.lighting,'lighting',{sun:[0,15],ambient:[0,4],mist:[0,.12],exposure:[.1,4]})
  numeric(v.damage,'damage',{breakAfter:[1,6,true],gravity:[1,30],poolScale:[0,2],particles:[0,60,true]})
  if(v.damage?.gibs!==undefined)
    numeric(v.damage,'damage',{gibs:[0,12,true]})
  if(v.damage?.wave!==undefined)for(const {field,message} of waveProblems(v.damage.wave))
    check(false,'damage.wave'+(field?'.'+field:''),message)
  for(const mode of modes) {
    const o=v.modes?.[mode], field='modes.'+mode
    numeric(o,field,{lifetime:[0,600],maxStains:[0,256,true],view:[45,110]})
    if(o?.stepSeconds!==undefined)numeric(o,field,{stepSeconds:[.6,1.5]})
    check(typeof o?.autoJump==='boolean',field+'.autoJump','Expected boolean')
    const m=o?.movement
    check(m && typeof m==='object' && !Array.isArray(m),field+'.movement','Expected an object')
    for(const [k,n] of Object.entries(m||{})) {
      const spec={jump_buffer_ticks:[1,64,true],step_height:[0,.55],max_speed_cap:[1,42],ground_max_speed:[1,25],gravity:[1,60],jump_velocity:[0,16]}
      check(movementKeys.includes(k),field+'.movement.'+k,'Unknown setting')
      numeric(m,field+'.movement',{[k]:spec[k]||[0,200]})
    }
  }
  return errors
}

export const problems=config=>validate(config,false)
export const characterProblems=config=>validate(config,true)

export function tune(sim, profile) {
  const p = {...base,...profile.movement}
  sim.configure(...movementKeys.map(k=>p[k]), Number(profile.autoJump))
}
export function createMotion(bytes) {
  const sim = new WebAssembly.Instance(new WebAssembly.Module(bytes)).exports
  const state = new Float32Array(sim.memory.buffer,sim.spawn(0,0,0),8)
  function box(x,y,z,w,h,d) {
    if(!sim.add_box(x,y,z,w,h,d)) throw Error('Invalid collision box or too many colliders')
  }
  return {sim,state,box}
}
