import { MathUtils } from 'three/webgpu'
import { vec } from './mesh.js'

const {clamp,damp,smoothstep}=MathUtils
const wrap=a=>Math.atan2(Math.sin(a),Math.cos(a))

// Steering owns the path. Only a swinging boot may follow a change of course.
// Store contacts in world space, separate from the solver's reusable vectors.
export function chaseGait(rig,pose) {
  const base=rig.hips.offset
  const leg=Math.min(...rig.limbs.map(({knee,ankle})=>-knee.offset.y-ankle.offset.y))
  const boots=rig.limbs.map(({s})=>({s,from:vec(),to:vec(),point:vec()}))
  const step={feet:[vec(),vec()],pitch:[0,0],heading:[0,0],brace:0,lift:0}
  const goal=vec()
  let x,z,yaw,phase,next,rate,activity,cycling
  function reset() {
    x=pose.x
    z=pose.z
    yaw=pose.yaw
    phase=activity=step.run=step.bank=step.alert=0
    cycling=false
    rate=2
    for(const boot of boots) {
      const width=boot.s*.15*rig.hips.scale.x
      boot.point.set(x+width*Math.cos(yaw),0,z-width*Math.sin(yaw))
      boot.heading=yaw+boot.s*.11
      boot.swing=false
    }
  }

  function launch(boot,duration,height) {
    boot.from.copy(boot.point)
    boot.start=phase
    boot.duration=duration
    boot.height=height
    boot.direction=boot.heading
    boot.swing=true
  }

  function move(dt,limp=0,both=0) {
    const vx=dt?(pose.x-x)/dt:0,vz=dt?(pose.z-z)/dt:0
    const turn=dt?clamp(wrap(pose.yaw-yaw)/dt,-7,7):0
    x=pose.x
    z=pose.z
    yaw=pose.yaw
    step.x=x-base.x
    step.z=z-base.z
    step.yaw=yaw
    step.speed=pose.speed
    const speed=Math.hypot(vx,vz)
    const run=smoothstep(speed,1.45,3.1)
    const moving=speed>.13 || Math.abs(turn)>.65
    const effort=Math.max(smoothstep(speed,0,1.2),.28*smoothstep(Math.abs(turn),.6,3))
    activity=damp(activity,effort,11,dt)
    step.run=damp(step.run,run,10,dt)
    step.alert=damp(step.alert,pose.alert?1:0,9,dt)
    step.bank=damp(step.bank,clamp(-turn*speed*.035,-.19,.19),9,dt)
    step.reach=clamp(pose.reach??0,0,1)

    // Phase advances by one per footfall. Walking has overlapping contacts,
    // running has a short flight. Shorter legs take more frequent steps.
    const half=.555-.245*run
    const width=(.15-.043*run)*rig.hips.scale.x
    if(moving)rate=Math.max((1.32+.58*speed)*.87/leg,Math.min(4.6,Math.abs(turn)*.85))
    else rate=Math.max(rate,2.6)
    if(cycling) {
      phase+=rate*dt
      // Push off early if acceleration would drag a planted leg past its
      // comfortable reach. Keep the landing in sync with the opposite arm.
      const support=boots[next%2]
      const behind=vx*(x-support.point.x)+vz*(z-support.point.z)
      if(moving && !support.swing && (phase>=next+half || behind>(.41-.06*run)*leg*speed)) {
        launch(support,Math.max(.5,next+2-half-phase),1)
        next++
      }
      if(!moving && !boots.some(b=>b.swing))cycling=false
    }
    if(!cycling && dt) {
      // Take a short first step from rest, or gather one trailing boot at
      // a time after braking. Small gaze changes shouldn't cause shuffling.
      let free=1,worst=0
      for(let i=0;i<2;i++) {
        const b=boots[i]
        const distance=Math.hypot(b.point.x-x-b.s*width*Math.cos(yaw),b.point.z-z+b.s*width*Math.sin(yaw))
        const error=Math.max(distance,.2*Math.abs(wrap(yaw+b.s*.11-b.heading)))
        if(error>worst){worst=error;free=i}
      }
      if(moving || worst>.072) {
        phase=next=1-free
        cycling=true
        launch(boots[free],1-half,moving?.66:.43)
      }
    }
    const angle=phase*Math.PI
    step.drive=activity*Math.sin(angle)
    step.sway=activity*(.62-.34*step.run)*Math.cos(angle)
    step.bounce=leg*(activity*(.012-.034*Math.sin(angle)**2)+
      step.run*(.079*Math.sin(angle)**2-.084)-.014*step.alert)
    for(let i=0;i<2;i++) {
      const b=boots[i],side=b.s
      let height=0,pitch=0
      if(b.swing) {
        const u=Math.min(1,(phase-b.start)/b.duration)
        const t=u*u*(3-2*u)
        // Aim at the middle of the next support interval. Re-plan as the
        // runner turns, easing out corrections just before touchdown.
        const ahead=((1-u)*b.duration+half)/rate
        const bend=clamp(turn*ahead,-.9,.9)
        const c=Math.cos(bend*.5),s=Math.sin(bend*.5)
        goal.set(x+(vx*c+vz*s)*ahead+side*width*Math.cos(yaw+bend),
          0,z+(vz*c-vx*s)*ahead-side*width*Math.sin(yaw+bend))
        const angle=bend+side*(.11-.067*run)
        // Unwrap once at lift-off. If the target crosses the opposite
        // direction mid-swing, keep turning rather than flipping the boot.
        if(!u) {
          b.to.copy(goal)
          b.facing=b.direction+wrap(yaw-b.direction)+angle
        } else {
          const weight=1-Math.exp(-42*(1-u)*dt)
          b.to.lerp(goal,weight)
          b.facing+=wrap(yaw+angle-b.facing)*weight
        }
        b.point.lerpVectors(b.from,b.to,t)
        b.heading=b.direction+(b.facing-b.direction)*t
        const injury=both+Math.max(0,limp*side)
        const arc=16*u*u*(1-u)*(1-u)*b.height*(1-.38*injury)
        height=leg*arc*(.11+.19*step.run+.024*(1-2*u))
        pitch=arc*(.11+.30*(1-2*u)+.74*step.run*(1-u))
        b.swing=u<1
      }
      step.feet[i].set(b.point.x-base.x,rig.soles[i]+height,b.point.z-base.z)
      step.heading[i]=b.heading
      step.pitch[i]=pitch
    }
    return step
  }
  reset()
  return {move,reset}
}
