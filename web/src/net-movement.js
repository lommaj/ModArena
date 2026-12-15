import { createMotion,tune,modes } from './config.js'

// Both ends advance identical fixed ticks. The wire carries button intentions
// and a viewing angle. Movement direction, acceleration and speed are derived.
export function netPlayer(bytes,cfg,boxes,profile) {
  if(!modes.includes(profile))throw Error('Unknown movement profile')
  const {sim,state,box}=createMotion(bytes)
  for(const b of boxes)box(...b)
  tune(sim,cfg.modes[profile])
  sim.spawn(...cfg.spawn)
  function advance({forward,right,yaw,jump,crouch}=idle) {
    const length=Math.hypot(right,forward)||1,s=Math.sin(yaw),c=Math.cos(yaw)
    sim.advance((right*c-forward*s)/length,(-right*s-forward*c)/length,
      jump,crouch,right!==0 && !forward,forward>0 && !right)
  }
  function snapshot(tick) {
    return {tick,state:Array.from(state),buttons:sim.jump_state()}
  }
  function restore(packet) {
    state.set(packet.state)
    sim.restore_jump(packet.buttons)
  }
  return {state,advance,snapshot,restore}
}

const idle={right:0,forward:0,yaw:0,jump:false,crouch:false}
const axis=n=>n===-1 || n===0 || n===1
const valid=p=>Number.isSafeInteger(p?.tick) && p.tick>0 &&
  axis(p.forward) && axis(p.right) && Number.isFinite(p.yaw) &&
  typeof p.jump==='boolean' && typeof p.crouch==='boolean' && Object.keys(p).length===6
export const leadLimit=32

// A server tick consumes exactly one slot, even when the packet was lost.
// An old packet cannot retroactively move a player or extend a held button.
export function authority(player) {
  const queue=new Map()
  let tick=0
  const stats={missing:0,late:0,duplicate:0,future:0,invalid:0}
  function submit(packet) {
    if(!valid(packet))stats.invalid++
    else if(packet.tick<=tick)stats.late++
    else if(packet.tick>tick+leadLimit)stats.future++
    else if(queue.has(packet.tick))stats.duplicate++
    else {
      queue.set(packet.tick,{...packet})
      return true
    }
    return false
  }
  function step() {
    const cmd=queue.get(++tick)
    if(!cmd)stats.missing++
    queue.delete(tick)
    player.advance(cmd)
  }
  return {submit,step,stats,get tick(){return tick},snapshot:()=>player.snapshot(tick)}
}

export function prediction(player) {
  const pending=[]
  let tick=0,ack=-1
  function predict(controls) {
    const packet={...controls,tick:tick+1}
    if(!valid(packet))throw Error('Invalid movement input')
    if(pending.length>=leadLimit)throw Error('Waiting for a movement snapshot')
    pending.push(packet)
    tick++
    player.advance(packet)
    return {...packet}
  }
  function reconcile(packet) {
    if(!Number.isSafeInteger(packet?.tick) || packet.tick<=ack ||
      !Array.isArray(packet.state) || packet.state.length!==8 || !packet.state.every(Number.isFinite) ||
      !Number.isInteger(packet.buttons) || packet.buttons<0 || packet.buttons>129)return false
    const [x,y,z]=player.state
    ack=packet.tick
    tick=Math.max(tick,ack)
    player.restore(packet)
    while(pending.length && pending[0].tick<=ack)pending.shift()
    for(const cmd of pending)player.advance(cmd)
    const correction=Math.hypot(x-player.state[0],y-player.state[1],z-player.state[2])
    return {replayed:pending.length,correction}
  }
  return {predict,reconcile,get tick(){return tick},snapshot:()=>player.snapshot(tick)}
}
