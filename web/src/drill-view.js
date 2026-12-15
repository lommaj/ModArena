import * as T from 'three/webgpu'
import { batch, box, glow, label, placard } from './mesh.js'
import { drillRun, seconds } from './drill.js'

const el=id=>document.getElementById(id)

function finish(scene,m,[x,z]) {
  const strip=glow(0xff712c,1.6)
  const g=new T.Group()
  const panel=label('FINISH','#deddd1','#252a2c')
  placard(g,panel,[x,.009,z],1.42,.38,[-Math.PI/2,0,0])
  for(const side of [-1,1]) {
    box(g,m.dark,[x,.003,z+side*.645],[2.95,.006,.13])
    box(g,strip,[x,.008,z+side*.645],[2.9,.006,.046])
    box(g,strip,[x+side*1.42,.008,z],[.046,.006,1.27])
    for(let i=0;i<3;i++)for(const half of [-1,1])
      box(g,strip,[x+side*(.87+i*.18),.007,z+.102*half],[.074,.008,.24],0,[0,-half*side*.49,0])
  }
  scene.add(batch(g))
  return open=>{
    strip.color.set(open?0x64ffac:0xff712c)
    strip.emissive.copy(strip.color)
  }
}

// Keep separate local records for different course geometry, rosters and
// movement settings. Failure to access browser storage never blocks play.
function records(cfg,subjects,mode,chase) {
  const course=[cfg.name,cfg.drill,cfg.spawn,cfg.crates,cfg.drums,
    subjects.map(s=>s.config.soldier),cfg.animation,cfg.damage,mode,cfg.modes[mode]]
  if(chase || cfg.lighting.night)course.push({chase:chase?.rules,night:cfg.lighting.night})
  const key='qf.hall.v1.'+JSON.stringify(course)
  return {
    load(){
      try {
        const value=Number(localStorage.getItem(key))
        if(value>0 && Number.isFinite(value))return value
      } catch {}
      return Infinity
    },
    save(value){try {localStorage.setItem(key,String(value))} catch {}}
  }
}

export function drillView(scene,cfg,subjects,mode,chase) {
  const run=drillRun(cfg.drill,subjects.length)
  const light=finish(scene,subjects[0].materials,cfg.drill.exit)
  const rows=subjects.map(s=>{
    const row=document.createElement('span')
    row.textContent=s.config.soldier.name
    row.append(document.createElement('time'))
    return row
  })
  const go=el('runGo'),cross=el('cross'),note=el('feedback')
  const direction=el('direction'),tag=el('tag'),warning=el('warning'),lives=el('lives')
  const name=i=>subjects[i].config.soldier.name
  if(chase) {
    el('run').setAttribute('aria-label','Chase')
    for(let i=0;i<chase.rules.tags;i++)lives.append(document.createElement('i'))
  }
  el('rosterLive').replaceChildren(...rows)
  el('run').hidden=false
  let best,store,lastHit=-1
  const limit=cfg.damage.breakAfter+1
  function refresh() {
    const playing=run.state==='running',done=run.state==='complete'
    const failed=run.state==='failed'
    lives.hidden=!chase || !(playing || done)
    tag.hidden=warning.hidden=true
    el('review').hidden=!done
    el('runLive').hidden=!playing && !done
    el('speed').hidden=done
    el('objective').hidden=done
    el('runBrief').hidden=playing
    cross.hidden=note.hidden=!playing
    direction.hidden=!playing || !run.open
    el('clockLabel').textContent=done?'Final time':failed?'Survived':'Time'
    el('best').textContent='Best  /  '+(best===Infinity?'—':seconds(best))
    el('objective').textContent=run.open?'Reach the finish':'Down  /  '+run.cleared+' of '+subjects.length
    light(run.open)
    if(playing)return
    const paused=run.state==='paused'
    go.textContent=done?'Run again':failed?'Try again':paused?'Resume':chase?'Start chase':'Start run'
    const label=chase?(cfg.lighting.night?'Night shift':'Day shift'):'Timed drill'
    el('runStage').textContent=done && best===run.elapsed?'Personal best':mode()+'  /  '+label
    el('runTitle').textContent=done?'Run complete':failed?'Caught':paused?'Paused':chase?'Chase':'Hall run'
    const stats=run.hits+' hits from '+run.attempts+' clicks · '+run.accuracy+'% accuracy'
    el('runHelp').textContent=failed?name(chase.tagger)+' caught you. '+run.cleared+' of '+subjects.length+' down · '+run.accuracy+'% accuracy':
      done?stats:paused?'Resume when you’re ready. The clock is stopped.':
      chase?'Keep moving. '+(chase.rules.tags===1?'One tag ends':chase.rules.tags+' tags end')+' the run. Drop all three in up to '+limit+' hits each, then cross the green finish.':
      'Drop all three, then cross the glowing finish. Each takes up to '+limit+' hits.'
  }
  function reset() {
    run.reset()
    store=records(cfg,subjects,mode(),chase)
    best=store.load()
    note.textContent=''
    el('clock').textContent=seconds(0)
    lastHit=-1
    delete cross.dataset.hit
    for(const row of rows) {
      row.classList.remove('cleared')
      row.querySelector('time').textContent=''
    }
    refresh()
  }
  function impact(subject,part,valid,down) {
    const i=subjects.indexOf(subject)
    run.impact(i,valid,down)
    if(!valid)return
    if(chase && !down)chase.interrupt(i)
    if(down) {
      rows[i].classList.add('cleared')
      rows[i].querySelector('time').textContent=seconds(run.split(i))
    }
    lastHit=run.elapsed
    cross.dataset.hit=note.dataset.hit=down?'down':'hit'
    note.textContent=subject.config.soldier.name+'  /  '+(down?'Down':part.node.name)
    if(down)refresh()
  }
  function danger(state,yaw) {
    if(lives.dataset.remaining!==String(chase.remaining)) {
      lives.dataset.remaining=chase.remaining
      lives.setAttribute('aria-label',chase.remaining+' tags left')
      Array.from(lives.children).forEach((pip,i)=>pip.classList.toggle('spent',i>=chase.remaining))
    }
    tag.hidden=chase.sinceTag>=.9
    if(!tag.hidden) {
      const message='Tagged  /  '+name(chase.tagger)
      if(tag.textContent!==message)tag.textContent=message
      tag.style.opacity=Math.min(1,(.9-chase.sinceTag)*4)
    }
    warning.hidden=chase.closest<0 || run.open
    if(!warning.hidden) {
      const p=chase.poses[chase.closest]
      const dir=yaw+Math.atan2(p.x-state[0],state[2]-p.z)
      warning.style.transform='translate(-50%,-50%) rotate('+dir+'rad)'
      warning.style.opacity=Math.min(1,(4-chase.range)*.51)
      warning.classList.toggle('urgent',chase.range<1.65 && chase.sinceTag>chase.rules.cooldown)
    }
  }
  function draw(state,yaw,dragLook) {
    el('clock').textContent=seconds(run.elapsed)
    if(run.state!=='running')return
    if(chase)danger(state,yaw)
    if(run.elapsed-lastHit>.16)delete cross.dataset.hit
    if(run.elapsed-lastHit>.58 && note.textContent)note.textContent=''
    el('speed').textContent=Math.hypot(state[3],state[5]).toFixed(1)+' m/s'+(dragLook?'  /  Drag to look':'')
    if(run.open) {
      const dx=cfg.drill.exit[0]-state[0],dz=cfg.drill.exit[1]-state[2]
      direction.querySelector('b').style.transform='rotate('+(yaw+Math.atan2(dx,-dz))+'rad)'
      direction.querySelector('span').textContent='Finish  /  '+Math.hypot(dx,dz).toFixed(1)+' m'
    }
  }
  // Look back over the completed course, with the finish just in front
  // of the camera and the rest of the hall in view.
  function overview(camera) {
    const [x,z]=cfg.drill.exit
    const [cx,cz]=cfg.drill.routes[1].center
    camera.position.set(x+Math.sign(cx-x || 1)*1.8,3.26,z-Math.sign(cz-z)*.76)
    camera.lookAt(cx,.27,cz)
  }
  function tick(dt,state) {
    if(run.state!=='running')return false
    run.tick(dt,state[0],state[2])
    if(chase && !chase.remaining)run.fail()
    if(run.state==='running')return false
    if(run.state==='complete' && run.elapsed<best) {
      best=run.elapsed
      store.save(best)
    }
    refresh()
    return true
  }
  return {run,limit,reset,impact,tick,draw,refresh,overview}
}

// Pick the first unobstructed broadside angle. If every view is partially
// blocked, prefer one that still shows the core of the body. Only run this
// search on selection so the user always has direct control of the orbit.
export function reviewPose(rig,obstacles,aspect) {
  const {hips,chest,head}=rig
  const center=hips.node.position.clone()
  if(chest.cut && chest.node.position.distanceTo(center)<1.7)center.lerp(chest.node.position,.45)
  center.y=Math.max(.34,center.y)
  const marks=[]
  for(const p of rig.parts) {
    const point=p.node.localToWorld(p.center.clone())
    if(point.distanceTo(center)<1.45)marks.push({point,weight:p===hips||p===chest||p===head?4:1})
  }
  const front=head.node.position
  const angle=Math.atan2(front.x-center.x,front.z-center.z)
  const distance=2.6*rig.heightScale
  const radius=distance*Math.max(1,.65/aspect)
  const ray=new T.Ray(),hit=new T.Vector3()
  let best,blocked=Infinity
  for(const altitude of [.91,1.23,1.46])for(const offset of [1.91,-1.91,1.22,-1.22,.48,-.48,Math.PI,0]) {
    const azimuth=angle+offset
    ray.origin.setFromSphericalCoords(radius,Math.PI/2-altitude,azimuth).add(center)
    let penalty=0
    for(const {point,weight} of marks) {
      ray.direction.subVectors(point,ray.origin).normalize()
      const limit=point.distanceTo(ray.origin)
      if(obstacles.some(box=>ray.intersectBox(box,hit) && hit.distanceTo(ray.origin)<limit))
        penalty+=weight
    }
    if(penalty<blocked) {
      best={center,azimuth,altitude,distance}
      blocked=penalty
      if(!blocked)return best
    }
  }
  return best
}
