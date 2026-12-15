import { vec } from './mesh.js'

const pi=Math.PI
const mod=(x,n)=>x-n*Math.floor(x/n)
const clamp=t=>Math.max(0,Math.min(1,t))
const smooth=t=>t*t*(3-2*t)

// A horizontal loop consists of two straights and two semicircles. Sampling
// in metres keeps speed constant around bends and across the loop seam.
export function routePoint(route,metres,out={}) {
  const {center:[x,z],straight,radius:r,phase,reverse}=route
  const half=straight+pi*r,length=2*half
  const d=mod(phase*length+(reverse?-metres:metres),length)
  const side=d<half?1:-1
  const s=d<half?d:d-half
  const a=Math.max(0,(s-straight)/r)
  out.x=x+side*(Math.min(straight,s)-straight/2+r*Math.sin(a))
  out.z=z+side*r*Math.cos(a)
  out.yaw=a+side*pi/2+(reverse?pi:0)
  return out
}

const wrap=a=>Math.atan2(Math.sin(a),Math.cos(a))

// Each stance is anchored at a fixed distance on the curve. While the other
// foot swings, neither the ground contact nor its heading follows the pelvis.
export function walkingGait(route,rig) {
  const base=rig.hips.offset
  const leg=Math.min(...rig.limbs.map(({knee,ankle})=>-knee.offset.y-ankle.offset.y))
  const stride=Math.min(.63,leg*.66)
  const width=.137*rig.hips.scale.x
  const root={},a={},b={}
  const step={feet:[vec(),vec()],pitch:[0,0],heading:[0,0],brace:0,drive:0,sway:0}
  let travelled=0
  function anchor(out,n,side) {
    routePoint(route,n*stride,out)
    out.x+=side*width*Math.cos(out.yaw)
    out.z-=side*width*Math.sin(out.yaw)
    out.yaw+=side*.105
  }
  function move(dt,limp=0,both=0) {
    const favor=Math.cos(pi*travelled/stride)*limp
    const speed=route.speed*(1-.22*Math.abs(limp)-.38*both-.09*favor)
    travelled+=dt*speed
    const phase=travelled/stride
    routePoint(route,travelled,root)
    step.x=root.x-base.x
    step.z=root.z-base.z
    step.yaw=root.yaw
    step.drive=Math.sin(pi*phase)
    step.sway=.62*Math.cos(pi*phase)
    step.lift=0
    step.speed=speed
    for(let i=0;i<2;i++) {
      const side=2*i-1
      const uPhase=mod(phase-i,2)
      const n=Math.round(phase-uPhase)
      const u=clamp((uPhase-.555)/.89)
      const t=smooth(u)
      anchor(a,n,side)
      anchor(b,n+2,side)
      // A heel lifts first and the toe leads at landing. Round the inside
      // of a bend so the feet never cross during the swing.
      const lift=16*u*u*(1-u)*(1-u)
      const yaw=a.yaw+wrap(b.yaw-a.yaw)*t
      const arc=.5*(1-t)*t*stride*wrap(b.yaw-a.yaw)
      const height=lift*leg*(.115+.035*(1-2*u))*(1-.39*(both+Math.max(0,side*limp)))
      step.feet[i].set(a.x+(b.x-a.x)*t-base.x-arc*Math.cos(yaw),
        rig.soles[i]+height,a.z+(b.z-a.z)*t-base.z+arc*Math.sin(yaw))
      step.heading[i]=yaw
      step.pitch[i]=lift*(.17+.55*(1-2*u))
      step.lift+=lift
    }
    return step
  }
  return {move,reset(){travelled=0}}
}
