import * as T from 'three/webgpu'
import { vec } from './mesh.js'

const {clamp,smoothstep,lerp,damp}=T.MathUtils
const down=vec(0,-1,0),right=vec(1,0,0),up=vec(0,1,0)
const target=vec(),rotation=new T.Quaternion(),turn=new T.Quaternion()
const flex=new T.Quaternion(),inverse=new T.Quaternion(),hipOffset=vec()

// The solver works in the moving pelvis frame. Cancel that transform again
// at the boot so a planted sole keeps its world orientation, even during sway.
export function plant(limb,foot,pitch=0,heading=limb.s*.204) {
  const {hip,knee,ankle}=limb
  const root=hip.parent.node,a=-knee.offset.y,b=-ankle.offset.y
  inverse.copy(root.quaternion).invert()
  target.copy(foot).sub(root.position).applyQuaternion(inverse).sub(hip.offset)
  const d=clamp(target.length(),Math.abs(a-b)+.001,a+b-.0001)
  const kneeAngle=Math.acos(clamp((d*d-a*a-b*b)/(2*a*b),-1,1))
  const hipAngle=Math.atan2(b*Math.sin(kneeAngle),a+b*Math.cos(kneeAngle))
  turn.setFromAxisAngle(up,heading-root.rotation.y)
  rotation.setFromUnitVectors(down,target.normalize()).multiply(turn)
  hip.node.quaternion.copy(rotation).multiply(flex.setFromAxisAngle(right,-hipAngle))
  knee.node.rotation.set(kneeAngle,0,0)
  ankle.node.quaternion.copy(rotation).multiply(flex.setFromAxisAngle(right,kneeAngle-hipAngle))
    .invert().multiply(inverse).multiply(turn.setFromAxisAngle(up,heading))
    .multiply(flex.setFromAxisAngle(right,pitch))
}

// Zero acceleration at both ends keeps a boot from jolting at contact.
function ease(t) {
  t=clamp(t,0,1)
  return t*t*t*(10+t*(6*t-15))
}
const arch=t=>16*t*t*(1-t)*(1-t)

export function footwork(stride,stature=1,width=1,soles=null) {
  const feet=[vec(),vec()],pitch=[0,0],offset=vec()
  let x=0,step=0,phase=0,dir=1,brace=0,support=0
  function reset() { x=step=phase=brace=0;dir=1 }
  function catchStep(direction,strength) {
    // Don't replace a foot target mid-swing. A moving character can instead
    // absorb the impulse through the existing stride and bent knees.
    if(phase || brace || strength<=0)return
    offset.copy(direction).setY(0)
    if(offset.lengthSq()<.04)return
    support=Math.abs(offset.x)>.48?Math.sign(offset.x):Math.sign(offset.z)
    offset.normalize().multiplyScalar(.205*stature*Math.min(1,strength))
    offset.x=support*Math.max(.02*stature,offset.x*support)
    brace=1
  }
  function move(dt,pacing,seconds=.81,limp=0,both=0) {
    const recovering=brace>0
    if(recovering)brace=Math.max(0,brace-dt/.98)
    else if((pacing || phase>0) && stride>0) {
      // Spend less time bearing weight on an injured leg.
      const load=limp*dir*(2*smoothstep(phase,.38,.62)-1)
      phase+=dt/(seconds*(1+.24*Math.abs(limp)+.35*both-.16*load))
    }
    if(phase>=1) {
      phase-=1
      step+=dir
      x=step*stride
      if(Math.abs(step)>=3)dir=-Math.sign(step)
      if(!pacing)phase=0
    }
    const depth=clamp(stride/.2,0,1)
    const travel=dir*stride*ease((phase-.075)/.85)
    const sway=dir*depth*(arch(clamp(phase/.5,0,1))-arch(clamp((phase-.5)/.5,0,1)))
    const t=1-brace
    const balance=recovering?ease(t/.38)-ease((t-.51)/.45):0
    let lift=0
    for(let i=0;i<2;i++) {
      const side=2*i-1,lead=side===dir
      const u=clamp((phase-(lead?.09:.555))/.365,0,1)
      const out=recovering && side===support?clamp((t-.055)/.29,0,1):0
      const back=recovering && side===support?clamp((t-.599)/.315,0,1):0
      const reach=ease(out)-ease(back)
      const arc=arch(u)*depth,catchLift=arch(out)+arch(back)
      const height=arc*(lead?.068:.048)*(1-.37*(both+Math.max(0,side*limp)))+.059*catchLift
      lift+=arc+catchLift
      pitch[i]=.105*(arc*(1-2*u)+arch(out)*(1-2*out)+arch(back)*(1-2*back))
      feet[i].set(x+side*.184*width+dir*stride*ease(u)+offset.x*reach,
        (soles?.[i]??.121*stature)+height*stature,side*.093*stature+offset.z*reach)
    }
    return {feet,pitch,x:x+travel+offset.x*balance*.47,z:offset.z*balance*.46,sway,lift,
      drive:dir*depth*arch(phase),brace:balance}
  }
  return {move,reset,catchStep}
}

export function animate(rig,settings,stride,idlePhase=0) {
  const {hips,head,chest,limbs,legs}=rig
  const steps=footwork(stride,limbs[0].ankle.scale.y,hips.scale.x,rig.soles)
  const push=vec(),velocity=vec(),twist=vec(),spin=vec(),aim=vec()
  const impacts=[]
  let time,blinkAt,stress,startle,painSide,guard,look,downTime,flinch,weight,nod,nodSpeed
  let gait=null,facing=0,speed=0,supportHeights
  const face={blink:0,strain:0,jaw:0,side:0,gaze:0}
  function reset() {
    steps.reset()
    gait?.reset()
    facing=0
    for(const v of [push,velocity,twist,spin])v.set(0,0,0)
    time=idlePhase
    impacts.length=0
    stress=startle=painSide=guard=downTime=flinch=weight=nod=nodSpeed=0
    look=-.22
    blinkAt=1.43+idlePhase*1.61
    for(const l of limbs) {
      l.recoil=l.speed=l.favorArm=l.favorLeg=l.reach=0
      l.available=1
    }
    Object.assign(face,{blink:0,strain:0,jaw:0,side:0,gaze:0})
  }
  function hit(p,point,dir) {
    if(hips.body || p.body)return
    const contact=point.clone().sub(chest.node.localToWorld(chest.center.clone()))
    if(gait) {
      turn.setFromAxisAngle(up,-facing)
      contact.applyQuaternion(turn)
      dir=dir.clone().applyQuaternion(turn)
    }
    const leg=legs.includes(p),arm=!!p.side && !leg
    const force=settings.reaction*(p===head?1.24:leg?.64:1)
    if(!force)return
    const side=p.side || Math.sign(contact.x)
    // Keep the previous motion as the new one starts. A second impact
    // before recovery elicits a stronger response, even on the other side.
    impacts.push({at:time,side,leg,arm,power:Math.min(1.35,settings.reaction*(1+.58*stress))})
    if(!gait && !arm && !leg && rig.canBrace)steps.catchStep(dir,force)
    nodSpeed=clamp(nodSpeed+dir.z*(p===head?6:leg?-.9:1.45)*force,-9,9)
    velocity.addScaledVector(dir,force*.94).clampLength(0,1.65)
    spin.addScaledVector(contact.cross(dir),force*12).clampLength(0,6.2)
    for(const limb of limbs) {
      const kick=leg?1.8:arm && side===limb.s?7:side===limb.s?4.5:1.5
      limb.speed=Math.min(9,limb.speed+kick*force)
    }
    startle=1
    stress=Math.min(1,stress+.8)
    painSide=side
  }
  function update(dt,eye,pacing,seconds) {
    time+=dt
    if(hips.body) {
      downTime+=dt
      face.blink=smoothstep(downTime,0,.19)
      face.strain*=Math.exp(-4*dt)
      face.jaw=damp(face.jaw,.28,3,dt)
      return
    }
    // Damped spring integration is done at the same fixed tick as the ragdoll.
    velocity.addScaledVector(push,-205*dt).multiplyScalar(Math.exp(-17*dt))
    push.addScaledVector(velocity,dt)
    spin.addScaledVector(twist,-148*dt).multiplyScalar(Math.exp(-14*dt))
    twist.addScaledVector(spin,dt)
    nodSpeed=(nodSpeed-265*nod*dt)*Math.exp(-15*dt)
    nod+=nodSpeed*dt
    flinch=damp(flinch,stress,23,dt)
    startle*=Math.exp(-7.2*dt)
    stress*=Math.exp(-1.21*dt)
    while(impacts.length && time-impacts[0].at>=.87)impacts.shift()
    let hurt=0,loss=0,limp=0
    for(const l of limbs) {
      const {shoulder,elbow,wrist,hip,knee,ankle}=l
      l.cover=l.fold=l.balance=0
      const missing=shoulder.cut || elbow.cut || wrist.cut
      if(missing){loss++;hurt+=l.s}
      // Fade the surviving upper arm out of a gesture on release.
      // Detached joints themselves belong exclusively to physics.
      l.available=damp(l.available,missing?0:1,24,dt)
      const arm=shoulder.hits || elbow.hits || wrist.hits
      const leg=hip.hits || knee.hits || ankle.hits
      l.favorArm=damp(l.favorArm,arm && !missing?settings.injury:0,5,dt)
      l.favorLeg=damp(l.favorLeg,leg?settings.injury:0,8,dt)
      limp+=l.s*l.favorLeg
    }
    guard=damp(guard,hurt,5.5,dt)
    const breath=Math.sin(time*settings.breathsPerMinute*Math.PI/30-.32*Math.sin(time*1.75))
    const shift=Math.sin(.92*time)+.32*Math.sin(time*2.12)
    const both=Math.min(limbs[0].favorLeg,limbs[1].favorLeg)
    const step=gait?gait.move(dt,limp,both):steps.move(dt,pacing,seconds,limp,both)
    supportHeights=step.support
    facing=step.yaw??0
    speed=step.speed??0
    const run=step.run??0,alert=step.alert??0,bank=step.bank??0
    // The initial torque leads the recoil. Unload a sore leg only when
    // its opposite boot can take weight, then let the hands and eyes follow.
    let buckle=0,transfer=0,away=0,glance=0
    for(const {at,side,leg,arm,power} of impacts) {
      const t=time-at
      const recoil=power*ease(t/.108)*(1-ease((t-.11)/.32))
      const response=power*ease((t-.048)/.25)*(1-ease((t-.35)/.52))
      away+=side*recoil
      if(arm || leg)glance+=side*response
      if(leg) {
        const i=side>0?0:1
        const support=1-smoothstep(step.feet[i].y-rig.soles[i]-(supportHeights?.[i]??0),0,.05)
        buckle+=recoil
        transfer+=side*support*recoil
      }
      for(const l of limbs) {
        if(leg)l.balance+=response*(side===l.s?1:.38)
        else if(side===l.s || !side)l.fold+=response
        else l.cover+=response
      }
    }
    const still=1-.65*run
    weight=damp(weight,clamp(transfer,-1,1)*still,28,dt)
    away=clamp(away,-1.25,1.25)
    glance=clamp(glance,-1.25,1.25)*still
    const bounce=step.bounce??(.013*step.lift-.019*Math.abs(step.drive))
    const base=hips.offset
    const crouch=.042*flinch+.022*loss+.059*Math.min(1,buckle)+.015*step.brace+.022*(limbs[0].favorLeg+limbs[1].favorLeg)
    const load=.052*step.sway+.045*limp+.052*weight
    const x=shift*.013-load+push.x*.39,z=push.z*.38+.005*Math.sin(time)
    const c=Math.cos(facing),s=Math.sin(facing)
    const roll=gait?.115*step.drive:0
    hips.node.position.set(base.x+step.x+x*c+z*s,
      base.y+rig.restHeight+(step.elevation??0)+.005*breath-crouch+bounce,
      base.z+step.z+z*c-x*s)
    hips.node.rotation.set(0,facing+.069*step.sway+.024*step.drive-roll,-.059*step.sway-.035*limp-.055*weight)
    // Lower the pelvis near the widest stance, before either knee locks.
    // Blend the last 2 cm of reach to avoid snapping on contact.
    for(let i=0;i<limbs.length;i++) {
      const {hip,knee,ankle}=limbs[i],foot=step.feet[i],root=hips.node.position
      const reach=-knee.offset.y-ankle.offset.y-.003
      hipOffset.copy(hip.offset).applyQuaternion(hips.node.quaternion)
      const dx=foot.x+base.x-root.x-hipOffset.x,dz=foot.z+base.z-root.z-hipOffset.z
      const ceiling=foot.y+base.y-hipOffset.y+Math.sqrt(Math.max(0,reach*reach-dx*dx-dz*dz))
      const margin=ceiling-root.y
      if(margin<.02)root.y-=margin<-.02?-margin:(.02-margin)**2/.08
    }
    // Keep the eyes level as the runner leans into a stride or turn.
    const lean=.126*run+.031*alert
    const pitch=(gait?.165:.093)+lean+.022*breath+twist.x+push.z*1.8+.1*flinch+.088*Math.abs(guard)
    chest.node.rotation.set(clamp(pitch,-.31,.49),
      .059+.031*breath+twist.y-.15*step.sway-.038*step.drive+roll*2,
      .019+shift*.032-guard*.107+twist.z-push.x*1.53+.108*step.sway+.084*limp-.038*step.drive+bank+.104*away+.046*weight)
    let gaze=0
    if(eye) {
      aim.copy(eye).sub(hips.node.position)
      const angle=Math.atan2(aim.x,aim.z)-facing
      const yaw=Math.atan2(Math.sin(angle),Math.cos(angle))
      const goal=Math.abs(yaw)<1.64?clamp(yaw,-.6,.6):-.18
      look=damp(look,goal,3.8,dt)
      gaze=clamp((look-goal)*.16,-.043,.043)
    }
    // The eyes lead the head when the viewer crosses the character's gaze.
    face.gaze=damp(face.gaze,gaze+.008*Math.tanh(9*Math.sin(time*1.68)),28,dt)
    const tuck=.16*Math.abs(guard)+.147*flinch+.16*Math.abs(glance)
    head.node.rotation.set(clamp(-.083-lean*.84+.014*breath+nod+twist.x*.57+tuck,-.48,.56),
      look+.043*step.sway+.059*Math.sin(time*.76)+guard*.26-.24*away+.3*glance+twist.y*.55,
      .014-.021*shift+.102*away-.12*glance+twist.z*.38-.042*step.sway-.04*limp-bank*.67)
    let reach=step.reach??0
    for(let i=0;i<limbs.length;i++) {
      const l=limbs[i],{s,shoulder,elbow,wrist}=l
      l.speed=(l.speed-132*l.recoil*dt)*Math.exp(-13*dt)
      l.recoil+=l.speed*dt
      // Reach with the first intact arm. Blend the base pose before adding
      // recoil so a tag attempt can still be interrupted by a flinch.
      const intact=!(shoulder.cut || elbow.cut || wrist.cut)
      l.reach=damp(l.reach,intact?reach:0,26,dt)
      if(intact)reach=0
      const protect=Math.max(l.favorArm*.62,Math.max(0,-s*guard))
      const swing=s*(gait?(.41+.27*run)*step.drive:.16*step.sway+.058*step.drive)*(1-protect)
      const pump=(.44*run+.14*alert)*(1-protect)
      const spread=.094*Math.max(0,s*step.sway)+.085*Math.max(0,s*step.drive)
      const arm=(gait?.21:.072+.072*s)+breath*.031-.36*protect+swing+.24*pump
      const bend=(gait?-.77+.23*s*step.drive:-.568-s*.16)-.044*breath-protect*.96-swing*.45-pump
      // Keep the hurt hand low and on its own side. The other hand
      // travels higher, across the vest. Preserve a runner's active reach.
      const free=l.available*still*(1-l.reach)
      const fold=Math.min(1,l.fold*.83)*free
      const cover=Math.min(1,l.cover*.87)*free*(1-fold)
      const balance=Math.min(1,l.balance)*free
      const lift=lerp(lerp(arm,-.24,fold),-.87,cover)
      const inward=lerp(lerp(.23+.67*protect,.27,fold),.98,cover)
      const curl=lerp(lerp(bend,-1.71,fold),-1.83,cover)
      const out=.253+l.clearance*(1-protect)+l.recoil+.032*flinch+spread+.36*balance+.061*cover
      if(!shoulder.body)shoulder.node.rotation.set(lerp(lift,-1.52,l.reach),
        -s*lerp(inward,.14,l.reach),s*out)
      if(!elbow.body)elbow.node.rotation.set(clamp(lerp(curl,-.47,l.reach)-l.recoil*1.45,-2.32,.09),0,-.122*s)
      if(!wrist.body)wrist.node.rotation.set(.19-.24*l.recoil-.095*protect-swing*.24-.22*cover,
        s*(.16-.3*cover),-s*.13)
      plant(l,step.feet[i].add(base),step.pitch[i],step.heading?.[i])
    }
    if(time>blinkAt+.21)blinkAt=time+2.5+Math.sin(time*1.7)*.91
    const t=time-blinkAt
    const blink=smoothstep(t,0,.064)*(1-smoothstep(t,.082,.2))
    face.blink=Math.max(blink,smoothstep(startle,.21,.59))
    face.strain=Math.min(1,stress*1.39+.145*loss+.13*alert)
    face.jaw=.067*(1+breath)+Math.min(.85,.96*stress+.087*run)
    face.side=painSide
  }
  reset()
  return {reset,hit,update,face,get speed(){return speed},get supportHeights(){return supportHeights},setGait(value){gait=value}}
}
