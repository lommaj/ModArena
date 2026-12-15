import * as T from 'three/webgpu'
import { STEP, tune } from './config.js'
import { vec } from './mesh.js'
import { studyView } from './study-view.js'
import { shockwave, waveField, waveDefaults, waveSizes } from './shockwave.js'
import { pulseFx } from './pulse-fx.js'
import { fragments } from './fragments.js'
import { glassHit,studyHit } from './study-hit.js'
import { bodyContact } from './body-contact.js'
import { createAudio } from './audio.js'
import { contacts } from './contacts.js'
import { chaseController } from './chase.js'
import { chaseGait } from './chase-gait.js'
import { walkingGait } from './routes.js'
import { drillView, reviewPose } from './drill-view.js'
import { targetIndex } from './squad.js'
import { ragdoll, physicsStep } from './ragdoll.js'
import { stains } from './stains.js'
import { traces } from './traces.js'

const el=id=>document.getElementById(id)
const clamp=T.MathUtils.clamp
const origin=new T.Vector2()
const hints={
  lab:[['Space','Play / pause'],[', .','Step'],['Drag','Orbit'],['Scroll','Zoom'],['R','Replay'],['Esc','Exit']],
  inspect:[['Drag','Orbit'],['Scroll','Zoom'],['Click','Impact'],['Shift + click','Detach'],['F','Collapse'],['R','Reset']],
  review:[['Drag','Orbit'],['Right drag','Pan'],['Scroll','Zoom'],['[ ]','Select'],['Esc','Results']],
  complete:[['Enter','Run again'],['I','Inspect falls'],['T','Change profile'],['M','Sound']],
  failed:[['Enter','Retry'],['T','Change profile'],['N','Lighting'],['M','Sound']],
  paused:[['Enter','Resume'],['R','Reset'],['M','Sound']],
  drill:[['WASD','Move'],['Space','Jump'],['C','Crouch'],['Click','Impact'],['R','Retry'],['Esc','Pause']],
  walk:[['WASD','Move'],['Space','Jump'],['C','Crouch'],['Click','Impact'],['R','Reset'],['Esc','Release']]
}

export function play({cfg,canvas,camera,scene,subjects,world,motion,obstacles,timed,chase,changeView,script,studyId,walk,tactical,ridge=false,stage}) {
  const {sim,state}=motion
  let mode=tactical?'tactical':'arena', walking=timed || walk, drag=null, hidden=false,acc=0
  let portrait=false,pacing=false,slow=false,paceTime=0
  const profile=()=>cfg.modes[mode]
  const squad=subjects.length>1,primary=subjects[Math.floor(subjects.length/2)]
  const patches=stains(scene,profile,primary.materials.floor,obstacles)
  const debris=fragments(scene,primary.materials,obstacles,patches,cfg.damage.gravity)
  const flash=pulseFx(scene,obstacles)
  const waveOptions=el('waveOptions')
  const canWave=!timed && (!script || script.events.some(e=>e.action==='wave'))
  let size=new URLSearchParams(location.search).get('size')
  if(!Object.hasOwn(waveSizes,size))size='auto'
  function selectSize(value) {
    if(size!==value) {
      size=value
      const url=new URL(location.href)
      if(size==='auto')url.searchParams.delete('size')
      else url.searchParams.set('size',size)
      history.replaceState(history.state,'',url)
      lab?.clock.resample()
      canvas.focus()
    }
    for(const b of waveOptions.children)b.setAttribute('aria-pressed',String(b.dataset.size===size))
  }
  let active=primary,lab=null
  for(const b of waveOptions.children)b.onclick=()=>selectSize(b.dataset.size)
  selectSize(size)
  let manual=false,focused=false,simulated=0
  let refocus=script && new URLSearchParams(location.search).has('focus')
  const fill=script?new T.PointLight(0xfff1e1,0,1.65):null
  if(fill)scene.add(fill)
  const studyEye=script?vec(...cfg.subject).add(vec(0,1.62,3)):null
  const pursuit=chase?chaseController(cfg,subjects,obstacles):null
  const bodies=pursuit?bodyContact(motion,subjects,pursuit.poses,obstacles):null
  const drill=timed?drillView(scene,cfg,subjects,()=>mode,pursuit):null
  const running=()=>drill?.run.state==='running'
  for(const [i,subject] of subjects.entries()) {
    const {rig,materials,config}=subject
    if(timed)rig.motion.setGait(pursuit?chaseGait(rig,pursuit.poses[i]):walkingGait(cfg.drill.routes[i],rig))
    subject.doll=ragdoll(scene,world,rig,config.damage.breakAfter)
    subject.fx=traces(scene,rig,materials,obstacles,config,profile,patches,debris)
  }
  const stepBodies=physicsStep(world,subjects.map(s=>s.doll))
  const {meshes,owner}=targetIndex(subjects)
  const keys=new Set(),mouse=new T.Vector2(3,3),ray=new T.Raycaster()
  const audio=createAudio(ridge),sound=el('sound'),listenerForward=vec(),contact=contacts(audio,subjects,patches,world,stage?.props??stage?.cases)
  let audible=false
  sound.onclick=async()=>{
    if(audible) {
      audio.disable()
      audible=false
    } else {
      sound.disabled=true
      audible=await audio.enable()
      sound.disabled=false
      sound.title=audible?'Sound (M)':'Audio unavailable. Click to retry.'
    }
    sound.setAttribute('aria-pressed',String(audible))
    canvas.focus()
  }
  let reviewing=false,tracking=false,framing=false,dragLook=!canvas.requestPointerLock
  let yaw=0,pitch=0,eye=1.62,pendingJump=false
  let previewYaw=0,previewWidth=0
  const scale=Math.max(...subjects.map(s=>s.rig.heightScale))
  const panels=script?.stage==='panels'
  const homeDistance=(panels?4.75:stage?5.45:squad?4.65:script?4.08:3.79)*scale
  const homeAngle=panels?-.38:stage?-.165:squad?-.055:-.266
  const homePitch=stage?.116:ridge?-.025:.132
  const openingWave=script?.events.find(event=>event.action==='wave')
  let azimuth=homeAngle,altitude=homePitch,distance=homeDistance
  const start=vec(...cfg.subject).setY(scale*(panels?.92:stage?.63:squad?.81:1)),target=start.clone(),focus=start.clone()
  const picker=el('character')
  if(squad) {
    picker.setAttribute('aria-label','Focus squad member')
    picker.title='Focus squad member ([ or ])'
    subjects.forEach(({config},i)=>picker.add(new Option(config.soldier.name,i)))
    picker.onchange=()=>select(subjects[picker.selectedIndex])
  }
  function select(subject) {
    active=subject
    canvas.focus()
    if(reviewing)frameBody()
    else if(focused)frameImpact()
    else if(portrait)distance=.75*active.rig.head.scale.y
    hud()
  }
  function frameImpact() {
    const {anchor}=active
    if(!anchor)return
    const normal=anchor.normal.clone().transformDirection(anchor.node.matrixWorld)
    target.copy(anchor.point).applyMatrix4(anchor.node.matrixWorld)
    focus.copy(target)
    azimuth=Math.atan2(normal.x,normal.z)
    altitude=clamp(Math.asin(clamp(normal.y,-1,1)),-.8,1.34)
    distance=(anchor.distance??.72)*active.rig.heightScale
    portrait=tracking=framing=manual=false
  }
  function toggleFocus() {
    focused=!focused
    if(focused)frameImpact()
    else {
      distance=homeDistance
      azimuth=homeAngle
      altitude=homePitch
      focus.copy(start)
      manual=false
    }
    canvas.focus()
    hud()
  }
  function frameBody() {
    const pose=reviewPose(active.rig,obstacles,camera.aspect)
    portrait=framing=tracking=false
    focus.copy(pose.center)
    target.copy(focus)
    distance=pose.distance
    altitude=pose.altitude
    azimuth=pose.azimuth
  }
  function review(show) {
    if(drill?.run.state!=='complete')return
    reviewing=show
    walking=!show
    drag=null
    hidden=false
    tracking=portrait=false
    if(show)frameBody()
    canvas.focus()
    hud()
  }
  const canPace=()=>subjects.some(({rig})=>!rig.hips.body && rig.stride>=.01)
  const pointer=el('pointer')
  const locked=()=>document.pointerLockElement===canvas
  function lock() {
    if(!locked() && !dragLook)canvas.requestPointerLock()?.catch(()=>{dragLook=true})
  }
  function begin() {
    if(!timed || running())return
    if(drill.run.state!=='paused')reset()
    keys.clear()
    drag=null
    pendingJump=false
    acc=0
    hidden=false
    drill.run.start()
    drill.refresh()
    hud()
    canvas.focus()
    lock()
  }
  function pause() {
    lab?.clock.pause()
    if(!running())return
    drill.run.pause()
    keys.clear()
    drag=null
    pendingJump=false
    hidden=false
    drill.refresh()
    hud()
    if(locked())document.exitPointerLock()
  }
  document.addEventListener('pointerlockerror',()=>{dragLook=true})
  document.addEventListener('pointerlockchange',()=>{
    if(locked()){
      dragLook=false
      if(timed && !running())document.exitPointerLock()
    } else pause()
  })
  document.addEventListener('visibilitychange',()=>{if(document.hidden)pause()})
  function hud() {
    const {rig,config}=active
    if(squad)picker.selectedIndex=subjects.indexOf(active)
    el('hud').hidden=hidden
    el('inspect').setAttribute('aria-pressed',String(!walking && !timed))
    el('walk').setAttribute('aria-pressed',String(walking && !timed))
    el('reticle').hidden=!walking || timed
    document.querySelector('aside').hidden=timed && !reviewing
    if(timed) {
      el('hud').dataset.run=reviewing?'review':drill.run.state
      el('run').hidden=reviewing
      el('night').disabled=el('profile').disabled=reviewing || running() || drill.run.state==='paused'
      el('next').hidden=el('results').hidden=!reviewing
      el('squad').hidden=el('pace').hidden=el('slow').hidden=reviewing
    }
    el('study').hidden=walking
    waveOptions.hidden=!canWave || walking
    el('wave').hidden=el('labOpen').hidden=!!lab || timed
    if(lab) {
      el('pace').hidden=el('slow').hidden=true
      el('labFocus').hidden=false
      el('labFocus').disabled=!active.anchor
      el('labFocus').setAttribute('aria-pressed',String(focused))
    }
    el('character').hidden=walking || el('character').length<2
    el('portrait').setAttribute('aria-pressed',String(portrait))
    el('pace').setAttribute('aria-pressed',String(pacing))
    el('pace').disabled=!canPace()
    el('slow').setAttribute('aria-pressed',String(slow))
    el('profile').textContent=mode
    let layout=walking?'walk':'inspect'
    if(timed)layout=Object.hasOwn(hints,drill.run.state)?drill.run.state:'drill'
    if(reviewing)layout='review'
    if(lab)layout='lab'
    el('controls').replaceChildren(...hints[layout].map(([key,action])=>{
      const item=document.createElement('span'),button=document.createElement('kbd')
      button.textContent=key
      item.append(button,action)
      return item
    }))
    el('name').textContent=walking?mode:config.soldier.name
    const cut=rig.parts.filter(p=>p.cut).length,hit=rig.parts.filter(p=>p.hits).length
    const label=walking?'Movement  /  128 Hz':rig.hips.body?'Ragdoll':config.soldier.kit==='imported'?'Imported  /  GLB':config.soldier.kit==='recon'?'Recon  /  Light kit':'Heavy kit'
    const index=subjects.indexOf(active)
    el('status').textContent=reviewing?'Run review  /  '+(index+1)+' of '+subjects.length:
      !walking && squad?['Left','Centre','Right'][index]+'  /  '+label:label
    if(!walking)el('detail').textContent=stage?.glass?.cuts?
      stage.glass.cuts+' cuts  /  '+stage.glass.embedded+' lodged  /  '+cut+' detached':
      cut+' detached  /  '+hit+' damaged  /  '+rig.parts.length+' regions'
  }
  function togglePortrait() {
    const {rig}=active
    if(walking)return
    framing=false
    focused=false
    portrait=!portrait
    tracking=!squad && !portrait && !!rig.hips.body
    if(portrait) {
      distance=.75*rig.head.scale.y
      if(reviewing)altitude=.84
      else {altitude=.046;azimuth=-.18}
      focus.copy(rig.head.center).applyMatrix4(rig.head.node.matrixWorld)
    } else if(reviewing)frameBody()
    else {
      if(squad)azimuth=homeAngle
      distance=homeDistance
      altitude=tracking?.63:homePitch
      focus.copy(start)
    }
    target.copy(focus)
    hud()
  }
  function togglePacing() {
    if(canPace())pacing=!pacing
    paceTime=0
    hud()
  }
  function toggleSlow() {
    if(!walking)slow=!slow
    hud()
  }
  // Lighting and character changes reload the scene. Keep in-place view
  // and profile changes in the URL so a reload restores the same settings.
  function remember(flag,on) {
    const url=new URL(location.href)
    if(on)url.searchParams.set(flag,on===true?'1':on)
    else url.searchParams.delete(flag)
    history.replaceState(history.state,'',url)
  }
  function switchView(walk) {
    walking=walk
    remember('walk',walk)
    if(walk)slow=false
    keys.clear();pendingJump=false;drag=null
    canvas.focus()
    if(walking)lock()
    else if(locked())document.exitPointerLock()
    hud()
  }
  function toggle() {
    if(timed && el('profile').disabled)return
    mode=mode==='arena'?'tactical':'arena'
    lab?.resetFrames()
    remember('tactical',mode==='tactical')
    tune(sim,profile())
    if(timed)reset()
    else hud()
  }
  function restoreSubjects() {
    patches.clear()
    debris.clear()
    flash.clear()
    for(const subject of subjects) {
      const {doll,fx}=subject
      subject.damage=0
      subject.anchor=null
      doll.reset()
      fx.clear()
    }
    stage?.reset()
    if(lab) {
      lab.stats.clear()
      lab.stats.tick(world.bodies.len(),0)
      lab.invalidate()
    }
    contact.reset()
    paceTime=simulated=0
    pacing=!!script?.pace
  }
  function reset() {
    if(timed){reviewing=false;walking=true;hidden=false}
    active=primary
    pursuit?.reset()
    restoreSubjects()
    drill?.reset()
    sim.spawn(...cfg.spawn)
    const [x,z]=timed?cfg.drill.exit:[cfg.subject[0],cfg.subject[2]]
    yaw=Math.atan2(state[0]-x,state[2]-z)
    previewYaw=yaw
    if(pursuit) {
      // Fit the outer two starting silhouettes, even in a narrow window.
      let left=0,right=0
      for(const p of pursuit.poses) {
        const dx=state[0]-p.x,dz=state[2]-p.z
        const angle=Math.atan2(dx,dz)-yaw,offset=Math.atan2(Math.sin(angle),Math.cos(angle))
        const margin=Math.atan2(.66,Math.hypot(dx,dz))
        left=Math.min(left,offset-margin)
        right=Math.max(right,offset+margin)
      }
      previewYaw+=(left+right)/2
      previewWidth=Math.tan(Math.min(1.2,(right-left)*.59))
    }
    pitch=timed?-.122:-.09;eye=1.62;pendingJump=false
    portrait=slow=false
    acc=0
    tracking=framing=false
    target.copy(start);focus.copy(start)
    azimuth=homeAngle;altitude=homePitch;distance=homeDistance
    hud()
  }
  function pick() {
    if(!walking && (drag||Math.abs(mouse.x)>1))return
    ray.setFromCamera(walking?origin:mouse,camera)
    const hit=ray.intersectObjects(meshes,false)[0]
    if(!hit)return
    if(walking) {
      const point=vec()
      for(const box of obstacles) {
        if(ray.ray.intersectBox(box,point) && point.distanceTo(camera.position)<hit.distance)return
      }
    }
    return hit
  }
  function collapse() {
    const {rig,doll}=active
    if(!rig.hips.body)doll.fall(camera.getWorldDirection(vec()))
    if(!canPace())pacing=false
    if(squad && portrait) {
      distance=homeDistance
      altitude=.132
      azimuth=homeAngle
      target.copy(start)
      focus.copy(start)
    }
    portrait=false
    tracking=framing=!squad
    hud()
  }
  function impact(force) {
    if(timed && !running())return
    const hit=pick()
    if(!hit) {
      drill?.impact(null,null,false,false)
      return
    }
    active=owner(hit)
    applyImpact(active,hit,ray.ray.direction.clone(),force,false)
  }
  function applyImpact(subject,hit,dir,force,silent) {
    const {rig,doll,fx}=subject
    const p=hit.object.userData.part
    const normal=hit.face.normal.clone().transformDirection(hit.object.matrixWorld)
    const down=!!rig.hips.body
    const valid=!down && !p.body
    const split=doll.impact(p,dir,hit.point,force && !timed)
    if(timed && valid) {
      subject.damage++
      if(subject.damage>=drill.limit)doll.fall(dir)
    }
    drill?.impact(subject,p,valid,valid && !!rig.hips.body)
    fx.mark(p,hit.point,normal,hit.object,split)
    const opening=split?fx.open(p):null
    if(lab)subject.anchor=opening?{node:opening,point:vec(),normal:vec(0,0,1)}:
      {node:p.node,point:p.node.worldToLocal(hit.point.clone()),
        normal:normal.clone().applyQuaternion(p.node.getWorldQuaternion(new T.Quaternion()).invert())}
    fx.burst(hit.point,dir,split,p.surface)
    if(!silent)audio.impact(hit.point,p.surface,split)
    if(lab)return
    if(timed && !down && rig.hips.body)audio.signal(drill.run.cleared)
    if(!down && rig.hips.body)collapse()
    else hud()
  }
  let glassChanged=false
  function glassImpact(event,silent) {
    const {part,hit,shard,approach}=event
    const source=glassHit(primary,event)
    if(!silent)audio.impact(hit.point,part.surface,false)
    const priority=(shard?20:0)+(part===primary.rig.chest?10:0)+approach
    if(source && priority>(primary.anchor?.priority??0)) {
      primary.anchor={node:source,point:vec(),normal:vec(0,0,1),distance:1.28,priority}
      if(focused)frameImpact()
    }
    glassChanged=true
  }
  function pulse(origin,settings={},silent=false) {
    const options={...waveDefaults,...cfg.damage.wave,...settings,...waveSizes[size]}
    flash.fire(origin,options.radius,options.strength)
    if(!silent)audio.wave(origin,options.strength)
    const field=waveField(origin,obstacles,options)
    debris.wave(origin,field)
    const reports=shockwave(subjects,obstacles,origin,options,(s,p,point,dir)=>{
      const opening=s.fx.open(p)
      s.fx.burst(point,dir,true,p.surface)
      s.anchor={node:opening,point:vec(),normal:vec(0,0,1)}
    })
    // A breaking panel still shields the actors and debris from this pulse.
    stage?.wave(origin,field)
    for(const {subject:s,collapse,cuts} of reports) {
      if(collapse && !cuts.length)s.anchor={node:s.rig.chest.node,point:s.rig.chest.center,normal:vec(0,0,1),distance:1.65}
    }
    if(!lab && active.rig.hips.body)collapse()
    if(!canPace())pacing=false
    hud()
  }
  // The inspector can pulse the surface under the cursor, including a
  // detached piece or the floor. The button always uses the selected rig.
  function inspectWave(cursor) {
    if(lab || timed || walking)return
    const center=active.rig.hips.node.getWorldPosition(vec())
    const origin=center.clone().add(vec(-.57,-.46,.5))
    if(cursor && Math.abs(mouse.x)<=1 && !drag) {
      const hit=pick()
      if(hit) {
        active=owner(hit)
        origin.copy(hit.point).addScaledVector(ray.ray.direction,-.18)
      } else if(ray.ray.direction.y<-.01) {
        const floor=ray.ray.at(-ray.ray.origin.y/ray.ray.direction.y,vec())
        if(floor.distanceTo(center)<7)origin.copy(floor)
      }
    }
    origin.y=Math.max(.08,origin.y)
    pulse(origin)
  }
  el('wave').onclick=()=>{inspectWave(false);canvas.focus()}
  el('labFocus').onclick=toggleFocus
  el('labOpen').onclick=()=>changeView('study')
  el('portrait').onclick=togglePortrait
  el('pace').onclick=togglePacing
  el('slow').onclick=toggleSlow
  el('walk').onclick=()=>timed || lab?changeView('walk'):switchView(true)
  el('inspect').onclick=()=>timed || lab?changeView(null):switchView(false)
  if(timed) {
    el(chase?'chase':'drill').onclick=()=>{if(running())pause()}
    el('runGo').onclick=begin
    el('review').onclick=()=>review(true)
    el('results').onclick=()=>review(false)
    el('next').onclick=()=>select(subjects[(subjects.indexOf(active)+1)%subjects.length])
  }
  el('profile').onclick=()=>{toggle();canvas.focus()}
  addEventListener('keydown',e=>{
    if(e.metaKey||e.altKey||e.ctrlKey||e.target?.tagName==='SELECT')return
    if(e.code==='Space' && e.target.tagName!=='BUTTON')e.preventDefault()
    if(!timed && !e.repeat && e.code==='KeyE'){el('bay').click();return}
    if(ridge && !e.repeat && e.code==='KeyI'){el('indirect').click();return}
    if(e.repeat && !(lab && ['Period','Comma'].includes(e.code)))return
    if(canWave && !walking && /^Digit[0-3]$/.test(e.code)) {
      selectSize(waveOptions.children[Number(e.code.at(-1))].dataset.size)
      return
    }
    if(lab) {
      if(e.target?.tagName==='BUTTON' && e.code==='Space')return
      if(lab.command(e.code,e.repeat))return
      if(e.code==='KeyF'){el('labFocus').click();return}
      if(e.code==='KeyV'){changeView('walk');return}
      if(!['KeyN','KeyM','KeyH','KeyB','KeyT','KeyG','BracketLeft','BracketRight'].includes(e.code))return
    }
    if(!timed && !walking && e.code==='KeyL'){el('labOpen').click();return}
    if(e.code==='KeyN'){el('night').click();return}
    if(reviewing) {
      if(e.code==='Escape'){review(false);return}
      if(e.code==='KeyR'){begin();return}
      if(!['KeyM','KeyH','KeyB','BracketLeft','BracketRight'].includes(e.code))return
    } else if(timed) {
      if(e.code==='Enter' && e.target.tagName!=='BUTTON'){begin();return}
      if(e.code==='KeyI'){review(true);return}
      if(e.code==='Escape'){pause();return}
      if(e.code==='KeyR'){
        const live=running()
        reset()
        if(live){drill.run.start();drill.refresh();hud()}
        return
      }
      if(e.code==='KeyT'){toggle();return}
      if(e.code==='KeyM'){sound.click();return}
      if(!running() || !['KeyW','KeyA','KeyS','KeyD','KeyC','Space','KeyH'].includes(e.code))return
    }
    keys.add(e.code)
    if(e.code==='Space')pendingJump=true
    if(e.code==='KeyM')sound.click()
    if(e.code==='KeyG' && !walking)el('squad').click()
    if(squad && !walking && ['BracketLeft','BracketRight'].includes(e.code)) {
      const delta=e.code==='BracketLeft'?-1:1
      select(subjects[(subjects.indexOf(active)+delta+subjects.length)%subjects.length])
    }
    if(e.code==='KeyQ')inspectWave(true)
    if(e.code==='KeyF')collapse()
    if(e.code==='KeyP')togglePacing()
    if(e.code==='KeyB')togglePortrait()
    if(e.code==='KeyX')toggleSlow()
    if(e.code==='KeyR')reset()
    if(e.code==='KeyT')toggle()
    if(e.code==='KeyV')switchView(!walking)
    if(e.code==='KeyH'){hidden=!hidden;hud()}
  })
  addEventListener('keyup',e=>keys.delete(e.code))
  addEventListener('blur',()=>{pause();keys.clear();drag=null;pendingJump=false})
  canvas.oncontextmenu=e=>e.preventDefault()
  function locate(e) {
    mouse.set(e.clientX/innerWidth*2-1,1-e.clientY/innerHeight*2)
  }
  canvas.onpointerdown=e=>{
    if(timed && !reviewing && !running()) {
      if(e.button===0 && ['ready','paused'].includes(drill.run.state))begin()
      return
    }
    if(walking && locked()){
      if(e.button===0)impact(e.shiftKey)
      return
    }
    locate(e)
    canvas.setPointerCapture(e.pointerId)
    drag={x:e.clientX,y:e.clientY,moved:false,button:e.button}
  }
  canvas.onpointermove=e=>{
    if(!locked())locate(e)
    if(!drag && !(walking && locked()))return
    if(drag && !drag.moved){
      if(Math.hypot(e.clientX-drag.x,e.clientY-drag.y)<3)return
      drag.moved=true
    }
    framing=false
    if(lab)manual=true
    if(walking) {
      yaw-=e.movementX*.0021
      pitch=clamp(pitch-e.movementY*.0021,-1.54,1.54)
    } else if(drag.button===0) {
      azimuth-=e.movementX*.006
      altitude=clamp(altitude+e.movementY*.006,-.51,1.47)
    } else {
      focused=tracking=portrait=false
      hud()
      const scale=distance*.75/innerHeight
      focus.addScaledVector(vec(1,0,0).applyQuaternion(camera.quaternion),-e.movementX*scale)
      focus.addScaledVector(vec(0,1,0).applyQuaternion(camera.quaternion),e.movementY*scale)
      focus.y=clamp(focus.y,.08,1.98)
    }
  }
  canvas.onpointerup=e=>{
    const clicked=drag && !drag.moved && drag.button===0
    drag=null
    if(!clicked || lab)return
    if(walking && !locked() && !dragLook){lock();return}
    impact(e.shiftKey)
  }
  canvas.onpointercancel=()=>{drag=null}
  canvas.onpointerleave=()=>{mouse.x=3}
  canvas.onwheel=e=>{
    if(walking)return
    e.preventDefault()
    locate(e)
    const hit=pick()
    if(lab)manual=true
    tracking=framing=false
    const next=clamp(distance*Math.exp(e.deltaY*.0014),.56,stage?12:6.2)
    if(next<distance && hit)focus.lerp(hit.point,1-next/distance)
    if(!reviewing && next>distance && (squad || !active.rig.hips.body))focus.lerp(start,Math.min(1,(next-distance)/Math.max(.05,homeDistance-distance)))
    if(portrait || focused){portrait=focused=false;hud()}
    distance=next
  }
  function advance() {
    const right=Number(keys.has('KeyD'))-Number(keys.has('KeyA'))
    const forward=Number(keys.has('KeyW'))-Number(keys.has('KeyS'))
    const length=Math.hypot(right,forward)||1,s=Math.sin(yaw),c=Math.cos(yaw)
    bodies?.before()
    sim.advance((right*c-forward*s)/length,(-right*s-forward*c)/length,
      pendingJump||keys.has('Space'),keys.has('KeyC'),right!==0 && !forward,forward>0 && !right)
    bodies?.after()
    contact.player(state,yaw)
    pendingJump=false
  }
  function updateCamera(dt) {
    const {rig}=active
    let view=walking?profile().view:39
    if(timed && !reviewing && drill.run.state==='complete') {
      view=58
      drill.overview(camera)
    } else if(timed && drill.run.state==='ready') {
      view=clamp(360/Math.PI*Math.atan(previewWidth/camera.aspect),49,120)
      camera.position.set(state[0],1.39,state[2])
      camera.rotation.set(pursuit?-.145:-.095,previewYaw,0,'YXZ')
    } else if(walking) {
      eye=T.MathUtils.damp(eye,state[7]?1.029:1.62,17,dt)
      camera.position.set(state[0],state[1]+eye,state[2])
      camera.rotation.set(pitch,yaw,0,'YXZ')
      const speed=Math.hypot(state[3],state[5]).toFixed(1)
      if(!timed)el('detail').textContent=speed+' m/s  /  '+(locked()?(state[7]?'Crouch':state[6]?'Ground':'Air'):dragLook?'Drag to look':'Click to capture')
    } else {
      if(portrait)focus.copy(rig.head.center).applyMatrix4(rig.head.node.matrixWorld)
      if(focused && active.anchor)focus.copy(active.anchor.point).applyMatrix4(active.anchor.node.matrixWorld)
      else if(stage && openingWave && !portrait && !manual) {
        // Use the event clock, independent of size and barrier state. A cut
        // to the same tick gets the same view even after a long seek.
        const since=lab.clock.time-openingWave.tick
        const pull=T.MathUtils.smoothstep(since,-15,76)
        const fall=T.MathUtils.smoothstep(since,99,176)
        distance=homeDistance+pull*(panels?1.45:3.65)-fall*.85
        azimuth=homeAngle+.18*pull
        altitude=homePitch+.16*fall
        focus.copy(start)
        focus.y+=panels?pull*.23-fall*.48:pull*.91-fall*.94
        if(panels)focus.z+=.42
        focus.z-=pull*.55
        target.copy(focus)
      } else if(lab && !stage && !portrait && !manual) {
        // Tilt down with the falling group. Keep the full squad in the
        // frame when the selection changes or one member goes down first.
        focus.set(0,0,0)
        for(const s of subjects)focus.add(s.rig.hips.node.position)
        focus.divideScalar(subjects.length)
        const fall=T.MathUtils.smoothstep(1-focus.y,.1,.79)
        focus.y=Math.max(.24,focus.y-(squad?.15:.092))
        altitude=homePitch+.65*fall
      } else if(tracking) {
        const root=rig.hips.node.position
        focus.copy(root).setY(Math.max(.34,root.y))
        if(framing) {
          // Ease out from a portrait and follow the falling pelvis. Manual
          // orbit or zoom takes over immediately, including during slow motion.
          const rate=slow?4:10
          distance=T.MathUtils.damp(distance,Math.max(3.65,distance),rate*1.5,dt)
          altitude=T.MathUtils.damp(altitude,Math.max(.63,altitude),rate,dt)
        }
      }
      target.lerp(focus,1-Math.exp(-(portrait?23:9)*dt))
      // Widen the lens on narrow screens before the camera backs through the
      // shutter or ceiling. Blend the group fit out for close inspection.
      const width=.65+(squad && !reviewing?.72*T.MathUtils.smoothstep(distance,1,4.2):0)
      const desired=distance*Math.max(1,width/camera.aspect)
      const dist=Math.min(7.8,desired)
      if(desired>dist)view=360/Math.PI*Math.atan(Math.tan(view*Math.PI/360)*desired/dist)
      camera.position.setFromSphericalCoords(dist,Math.PI/2-altitude,azimuth).add(target)
      camera.position.y=Math.max(.085,camera.position.y)
      camera.lookAt(target)
    }
    if(view!==camera.fov){camera.fov=view;camera.updateProjectionMatrix()}
    camera.updateMatrixWorld()
    if(fill) {
      fill.position.set(.25,.12,0).applyQuaternion(camera.quaternion).add(camera.position)
      fill.intensity=focused?.68:0
    }
  }
  function hover() {
    const hit=!hidden && !walking && pick()
    pointer.hidden=!hit
    canvas.style.cursor=lab?(drag?'grabbing':'grab'):timed && !reviewing && !running()?'default':walking?'crosshair':drag?'grabbing':hit?'crosshair':'grab'
    if(!hit)return
    const p=hit.object.userData.part
    const prefix=squad?owner(hit).config.soldier.name+' / ':''
    const label=prefix+p.node.name+' / '+(p.cut?'Detached':p.hits?'Damaged':p.surface)
    if(pointer.textContent!==label)pointer.textContent=label
    pointer.style.left=Math.max(6,Math.min(innerWidth-pointer.offsetWidth-6,(1+mouse.x)*innerWidth/2+18))+'px'
    pointer.style.top=Math.min(innerHeight-42,(1-mouse.y)*innerHeight/2+15)+'px'
  }
  function cue(event,silent) {
    if(event.action==='wave') {
      const {action,tick,offset,...settings}=event
      pulse(vec(...cfg.subject).add(vec(...offset)),settings,silent)
      return
    }
    const dir=vec(...(event.direction??[0,0,-1])).normalize()
    for(const subject of subjects) {
      const {rig,doll}=subject
      if(event.action==='fall') {
        doll.fall(dir)
        subject.anchor={node:rig.chest.node,point:rig.chest.center,normal:vec(0,0,1),distance:1.65}
        continue
      }
      rig.bend()
      const hit=studyHit(rig,event.region,dir)
      if(hit)applyImpact(subject,hit,dir,event.action==='split',silent)
      else console.warn('Study could not reach '+event.region+' on '+subject.config.soldier.name)
    }
    hud()
  }
  function step(event,silent=false) {
    if(event) {
      cue(event,silent)
      if(focused)frameImpact()
    }
    if(walking && (!timed || running()))advance()
    if(pursuit && running() && pursuit.step(STEP,state))audio.tag(!pursuit.remaining)
    if(drill?.tick(STEP,state)) {
      if(drill.run.state==='complete')audio.signal()
      keys.clear()
      drag=null
      hidden=false
      hud()
      if(locked())document.exitPointerLock()
      acc=STEP
    }
    if(pacing)paceTime+=STEP
    for(const [i,{rig,doll}] of subjects.entries()) {
      rig.motion.update(STEP,studyEye??camera.position,pacing && paceTime>=i*.19,profile().stepSeconds)
      if(!rig.hips.body)doll.sample(STEP)
    }
    stage?.beforeStep?.(primary.rig)
    stepBodies()
    stage?.sync(event=>glassImpact(event,silent))
    contact.characters(silent)
    flash.step(STEP)
    debris.step(STEP)
    patches.step(STEP)
    for(const {fx} of subjects)fx.step(STEP)
    if(lab)lab.stats.tick(world.bodies.len(),debris.count)
    simulated+=STEP
  }
  if(script)lab=studyView(script,studyId,{
    focus:()=>canvas.focus(),exit:()=>changeView(null),tick:step,stage,remember,
    settings() {
      const url=new URL(location.href)
      return {mod:url.searchParams.get('mod')||'foundry',profile:mode,
        characters:subjects.map(s=>s.config.soldier.name),size:canWave?size:undefined,
        scene:ridge?'ridge':'hall',night:cfg.lighting.night,
        indirect:ridge?!url.searchParams.has('direct'):undefined,
        backend:el('backend').textContent,fast:url.searchParams.has('fast'),
        width:canvas.width,height:canvas.height}
    },
    reset(){
      if(focused){refocus=true;toggleFocus()}
      restoreSubjects()
      hud()
    }
  })
  tune(sim,profile())
  reset()
  return function update(dt,interval) {
    const frozen=reviewing || drill?.run.state==='paused' || drill?.run.state==='failed'
    simulated=0
    if(lab) {
      lab.stats.frame(interval,lab.clock.playing,lab.clock.time!==lab.clock.goal)
      lab.clock.update(dt)
      if(glassChanged){hud();glassChanged=false}
      if(refocus && lab.clock.time===lab.clock.goal) {
        refocus=false
        if(active.anchor && !focused)toggleFocus()
      }
      lab.syncLink(focused)
      lab.draw()
    } else {
      acc+=frozen?0:dt*(slow?.25:1)
      while(acc>=STEP) {
        step()
        acc-=STEP
      }
    }
    for(const {rig,fx} of subjects) {
      rig.bend()
      for(const p of rig.parts)if(p.body)p.node.updateMatrixWorld(true)
      fx.draw(simulated)
      rig.hips.node.updateMatrixWorld(true)
    }
    flash.draw()
    debris.draw()
    patches.draw()
    updateCamera(dt)
    drill?.draw(state,yaw,dragLook)
    audio.update(camera.position,camera.getWorldDirection(listenerForward),lab?0:dt)
    hover()
    return walking?0:distance
  }
}
