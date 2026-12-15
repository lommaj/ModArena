import { chaseDefaults } from './config.js'
import { pursuitMap } from './navigation.js'
import { routePoint } from './routes.js'

const clamp=(v,low,high)=>Math.max(low,Math.min(high,v))
const distance=(p,x,z)=>Math.hypot(x-p.x,z-p.z)
const wrap=a=>Math.atan2(Math.sin(a),Math.cos(a))

// Called only on live simulation ticks. Animation reads these poses after
// steering, before sampling joint velocities for any ragdoll handoff.
export function chaseController(cfg,subjects,obstacles) {
  const rules={...chaseDefaults,...cfg.chase}
  const path=pursuitMap(obstacles)
  const poses=subjects.map(()=>({})),aim={}
  let time,refresh,lastTag,tagger,remaining,closest,range
  function reset() {
    time=refresh=0
    remaining=rules.tags
    tagger=closest=-1
    lastTag=-Infinity
    range=Infinity
    poses.forEach((p,i)=>{
      routePoint(cfg.drill.routes[i],0,p)
      path.place(p,false)
      p.yaw=Math.atan2(cfg.spawn[0]-p.x,cfg.spawn[2]-p.z)
      p.speed=p.contact=p.recover=p.brake=p.reach=0
      p.alert=false
    })
  }
  reset()

  function interrupt(i) {
    const p=poses[i]
    p.contact=0
    p.brake=Math.max(p.brake,time+.24)
    p.recover=Math.max(p.recover,time+.36)
  }

  function steer(p,i,dt,x,z) {
    const rig=subjects[i].rig
    const found=path.seek(p,x,z,aim)
    let dx=found?aim.x-p.x:0,dz=found?aim.z-p.z:0
    const d=Math.hypot(dx,dz)
    // Ease to a stop at arm's length. Only reserve space around the actual
    // player, never around an intermediate waypoint.
    const approaching=found && aim.x===x && aim.z===z
    const stop=approaching?.85:.015
    const speed=rules.speed*(rig.legs.some(leg=>leg.hits)?.65:1)
    let wanted=Math.min(speed,Math.max(0,d-stop)*5)
    if(d>.001){dx/=d;dz/=d}
    // Spread out around the player. A fallen actor releases their space.
    let repelX=0,repelZ=0
    for(let j=0;j<poses.length;j++) {
      if(i===j || subjects[j].rig.hips.body)continue
      const other=poses[j],r=distance(other,p.x,p.z)
      if(r>=1.28 || r<.001 || Math.abs(p.y-other.y)>1.1)continue
      const force=(1.28-r)/r
      repelX+=force*(p.x-other.x)
      repelZ+=force*(p.z-other.z)
    }
    if(d>.86) {
      dx+=repelX*1.8
      dz+=repelZ*1.8
    }
    const turn=wrap(Math.atan2(dx,dz)-p.yaw)
    if(d>.025)p.yaw+=clamp(turn,-5*dt,5*dt)
    wanted*=Math.max(0,Math.cos(turn))
    if(time<p.brake)wanted=0
    const pace=p.speed+clamp(wanted-p.speed,-13*dt,8*dt)
    const a=p.x,b=p.z
    const push=approaching && d<.75?6*(.75-d)/Math.max(.01,d):0
    const u=a+dt*(pace*Math.sin(p.yaw)+repelX*1.2+push*(a-x))
    const v=b+dt*(pace*Math.cos(p.yaw)+repelZ*1.2+push*(b-z))
    if(aim.clear(a,b,u,v)) {
      p.x=u
      p.z=v
    } else if(aim.clear(a,b,u,b))p.x=u
    else if(aim.clear(a,b,a,v))p.z=v
    path.place(p,aim.upper)
    p.speed=Math.min(speed,distance(p,a,b)/dt)
  }

  function step(dt,state) {
    if(!remaining)return false
    const [x,y,z]=state
    time+=dt
    if(time>=refresh) {
      path.target(x,y,z)
      refresh=time+.09
    }
    closest=-1
    range=Infinity
    let tagged=false
    for(let i=0;i<poses.length;i++) {
      const p=poses[i],s=subjects[i]
      if(s.rig.hips.body)continue
      p.alert=time>=rules.grace+i*rules.stagger || s.damage>0
      if(!p.alert)continue
      steer(p,i,dt,x,z)
      const r=distance(p,x,z)
      const near=r<4 && Math.abs(y-p.y)<1.1 && aim.clear(p.x,p.z,x,z,0)
      if(near && r<range){range=r;closest=i}
      const facing=wrap(Math.atan2(x-p.x,z-p.z)-p.yaw)
      // Require sustained contact, with one shared grace period so three
      // simultaneous touches can't end a run in a single tick.
      const ready=near && Math.abs(facing)<1 && time>=p.recover && time-lastTag>=rules.cooldown
      const reach=ready?clamp((1.46-r)*2.7,0,1):0
      p.reach+=clamp(reach-p.reach,-dt*4,dt*6)
      p.contact=ready && r<1.04?p.contact+dt:0
      if(p.contact>=.22) {
        tagger=i
        lastTag=time
        remaining--
        p.contact=0
        p.brake=time+rules.cooldown*.78
        p.recover=time+rules.cooldown*1.22
        tagged=true
      }
    }
    return tagged
  }
  return {rules,poses,reset,step,interrupt,
    get remaining(){return remaining},get sinceTag(){return time-lastTag},
    get tagger(){return tagger},get closest(){return closest},get range(){return range}}
}
