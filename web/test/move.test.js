import { test } from 'node:test'
import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import cfg from '../public/mods/foundry.json' with {type:'json'}
import { createMotion, tune, problems, HZ } from '../src/config.js'

const bytes=readFileSync(new URL('../public/move.wasm',import.meta.url))
function player(name='arena'){
  const {box,state,sim}=createMotion(bytes)
  box(0,-.5,0,100,1,100)
  tune(sim,cfg.modes[name])
  function run(ticks,x=0,z=0,jump=0,duck=0) {
    for(let i=0;i<ticks;i++)sim.advance(x,z,jump,duck,!!x&&!z,!x&&z<0)
  }
  run(1)
  return {box,state,run,sim}
}

test('the published mod validates and bad overrides report their field',()=>{
  assert.deepEqual(problems(cfg),[])
  const bad=structuredClone(cfg)
  bad.soldier.kit='unknown'
  bad.modes.tactical.movement.typo=4
  bad.damage.breakAfter=1.3
  bad.crates=[[2,3,-1]]
  const fields=problems(bad).map(e=>e.field)
  for(const field of ['soldier.kit','modes.tactical.movement.typo','damage.breakAfter','crates[0]'])assert.ok(fields.includes(field))
  for(const x of [null,{},true,'bad'])assert.ok(problems(x).length>0)
})
test('arena and tactical load distinct acceleration, speed, friction and held jump behavior',()=>{
  for(const [name,expected] of [['arena',10],['tactical',4.2]]) {
    const {run,state}=player(name)
    run(HZ,0,-1)
    assert.ok(Math.abs(-state[5]-expected)<.001)
    run(HZ)
    assert.equal(state[5],0)
    run(HZ,0,0,1)
    assert.equal(state[6],Number(name==='tactical'))
  }
})
test('arena keeps momentum perpendicular to a pure air strafe',()=>{
  const {run,state}=player()
  run(42,0,-1)
  run(10,1,0,1)
  assert.equal(state[5],-10)
  assert.ok(Math.abs(state[3]-.95)<.001)
  assert.ok(state[1]>0)
})
test('both profiles step up the full stair run and stop against a wall',()=>{
  for(const mode of ['arena','tactical']) {
    const {run,box,state}=player(mode)
    for(let i=0;i<16;i++)box(0,(i+1)*.19-.1,-1-i*.42,2.6,.2,.42)
    box(0,2.94,-9.5,2.6,.2,4.1)
    box(0,5,-10,.9,4,.24)
    run(HZ*3,0,-1)
    assert.ok(Math.abs(state[1]-3.04)<.001)
    assert.ok(Math.abs(state[2]+9.55)<.001)
    assert.equal(state[6],1)
  }
})
test('crouch accelerates from rest in both movement profiles and stops on release',()=>{
  for(const [mode,speed] of [['arena',5.2],['tactical',1.9]]) {
    const {run,state}=player(mode)
    run(HZ,0,-1,0,1)
    assert.ok(Math.abs(state[5]+speed)<.001,mode+' crouch speed '+(-state[5]))
    run(HZ,0,0,0,1)
    assert.equal(state[5],0)
  }
})
test('crouch cannot stand up through a low surface',()=>{
  const {box,run,state}=player()
  box(0,1.51,-2,4,.2,2)
  run(48,0,-1,0,1)
  run(2)
  assert.equal(state[7],1)
  run(80,0,-1)
  assert.equal(state[7],0)
})
test('contacts do not allow an oversized step and collision capacity is checked',()=>{
  const {run,box,state}=player()
  box(0,.38,-1,1,.76,.25)
  run(100,0,-1)
  assert.equal(state[1],0)
  assert.ok(state[2]>-.56)
  for(let i=0;i<510;i++)box(20,1,1,1,1,1)
  assert.throws(()=>box(20,1,1,1,1,1))
})
