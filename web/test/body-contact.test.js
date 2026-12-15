import test from 'node:test'
import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import cfg from '../public/mods/foundry.json' with {type:'json'}
import { createMotion, HZ, tune } from '../src/config.js'
import { bodyContact } from '../src/body-contact.js'

const bytes=readFileSync(new URL('../public/move.wasm',import.meta.url))
const close=(actual,expected)=>assert.ok(Math.abs(actual-expected)<.0001,actual+' vs '+expected)

function setup(poses=[{x:0,z:0}],mode='arena') {
  const motion=createMotion(bytes),{sim,state}=motion
  const subjects=poses.map(()=>({rig:{hips:{},heightScale:1}}))
  const obstacles=[]
  function box(x,y,z,w,h,d) {
    motion.box(x,y,z,w,h,d)
    obstacles.push({min:{x:x-w/2,y:y-h/2,z:z-d/2},max:{x:x+w/2,y:y+h/2,z:z+d/2}})
  }
  box(0,-.5,0,100,1,100)
  sim.spawn(0,0,2)
  tune(sim,cfg.modes[mode])
  const contact=bodyContact(motion,subjects,poses,obstacles)
  function run(ticks,dx=0,dz=0,jump=false,crouch=false) {
    for(let i=0;i<ticks;i++) {
      contact.before()
      sim.advance(dx,dz,jump,crouch,!!dx&&!dz,!dx&&dz<0)
      contact.after()
    }
  }
  return {sim,state,subjects,poses,box,run}
}

test('standing runners block both movement profiles and release space on the tick they fall',()=>{
  for(const mode of ['arena','tactical'])for(const crouch of [false,true]) {
    const {state,subjects,sim,run}=setup(undefined,mode)
    sim.spawn(0,0,.9)
    run(HZ*2,0,-1,false,crouch)
    close(state[2],.69)
    close(state[5],0)
    assert.equal(state[7],Number(crouch))
    subjects[0].rig.hips.body={}
    run(1,0,-1,false,crouch)
    assert.ok(state[2]<.69)
    run(HZ,0,-1)
    assert.ok(state[2]<0)
  }
})

test('a glancing strafe keeps its tangential speed and can go around the runner',()=>{
  const {state,sim,run}=setup()
  sim.spawn(0,0,.69)
  state[3]=5
  state[5]=-5
  run(1)
  close(state[2],.69)
  close(state[3],5)
  close(state[5],0)
  run(16,1)
  run(HZ,0,-1)
  assert.ok(state[2]<0)
})

test('at the speed cap a shallow sweep can hit even with both endpoints clear',()=>{
  const {state,sim,run}=setup()
  sim.spawn(-.16,0,.68)
  state[3]=42
  run(1)
  assert.ok(state[2]>.69)
  assert.ok(state[3]>35 && state[5]>0)
})

test('a low jump stays blocked, a high crossing clears the fitted runner',()=>{
  const {state,sim,subjects,run}=setup()
  run(1)
  run(HZ,0,-1,true)
  close(state[2],.69)
  subjects[0].rig.heightScale=.9
  sim.spawn(0,1.75,.72)
  state[5]=-10
  run(1)
  assert.ok(state[2]<.69)
  assert.ok(state[4]<0)
  assert.equal(state[6],0)
})

test('recovery from a moving runner or coincident spawn stays finite and preserves escape',()=>{
  const {state,poses,run}=setup()
  poses[0].z=1.5
  run(1)
  close(state[2],2.19)
  poses[0].z=state[2]
  run(1)
  close(state[2],2.88)
  run(1,0,1)
  assert.ok(state[5]>0)
})

test('corrections respect walls, low ceilings and a second runner',()=>{
  const {state,sim,run,box}=setup([{x:.4,z:0}])
  box(-.83,1,0,1,2,8)
  box(0,1.5,0,4,.2,4)
  sim.spawn(0,0,1)
  run(HZ,0,-1,false,true)
  close(state[0],0)
  close(state[5],0)
  assert.ok(Math.hypot(state[0]-.4,state[2])>=.6899)
  assert.ok(state[2]>.55 && state[2]<.58)
  assert.equal(state[7],1)
  const pair=setup([{x:-.37,z:0},{x:.37,z:0}])
  pair.run(HZ,0,-1)
  for(const p of pair.poses)assert.ok(Math.hypot(pair.state[0]-p.x,pair.state[2])>=.6899)
  assert.ok(pair.state[2]>.56)
})

test('free acceleration, crouch, jumping and stair traversal match unmodified WASM',()=>{
  const player=setup([{x:3,z:0}]),ref=setup()
  for(const m of [player,ref])m.box(0,.1,0,2,.2,1)
  for(let i=0;i<2*HZ;i++) {
    const jump=i===46,crouch=i<32
    player.run(1,0,-1,jump,crouch)
    ref.sim.advance(0,-1,jump,crouch,0,1)
    assert.deepEqual(player.state,ref.state)
  }
})

test('a sprint cannot squeeze through a pair with insufficient clearance',()=>{
  const {state,sim,run}=setup([{x:-.68,z:0},{x:.68,z:0}])
  sim.spawn(0,.5,.34)
  state[5]=-42
  run(HZ,0,-1)
  assert.ok(state[2]>.11)
})

test('a gallery runner blocks the gallery but leaves the floor below clear',()=>{
  const {state,run}=setup([{x:0,y:3.04,z:0}])
  run(HZ,0,-1)
  assert.ok(state[2]<0)
  const top=setup([{x:0,y:3.04,z:0}])
  top.box(0,2.94,0,4,.2,8)
  top.sim.spawn(0,3.04,2)
  top.run(HZ,0,-1)
  close(top.state[2],.69)
  close(top.state[1],3.04)
})
