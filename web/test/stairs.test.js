import test from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import cfg from '../public/mods/foundry.json' with {type:'json'}
import { withCanvas } from './canvas.js'
import { hall } from '../src/hall.js'
import { chaseController } from '../src/chase.js'
import { stairs, stairHeight } from '../src/stairs.js'
import { STEP } from '../src/config.js'

const obstacles=[]
const materials=new Proxy({},{get:(o,key)=>o[key]??=new T.MeshStandardMaterial()})
withCanvas(()=>hall(new T.Scene(),materials,cfg,(x,y,z,w,h,d)=>{
  obstacles.push(new T.Box3().setFromCenterAndSize(new T.Vector3(x,y,z),new T.Vector3(w,h,d)))
}))
const gallery=[8.81,3.04,-10]
const below=[8.81,0,-10]

function chase(count) {
  const subjects=cfg.drill.routes.map((_,i)=>({damage:0,rig:{hips:{body:i>=count},legs:[]}}))
  return chaseController({...cfg,chase:{grace:0,stagger:0,tags:8}},subjects,obstacles)
}

test('the stair ramp follows the sixteen physical tread edges',()=>{
  for(let i=1;i<=stairs.count;i++) {
    const z=stairs.start-i*stairs.run
    assert.ok(obstacles.some(({min,max})=>Math.abs(min.z-z)<.001 &&
      Math.abs(max.z-z-stairs.run)<.001 && Math.abs(max.y-stairHeight(z))<.001 &&
      Math.abs((min.x+max.x)/2-stairs.x)<.001))
  }
})

test('the crew take the stairs in both directions to reach the same XZ on two floors',()=>{
  const sim=chase(3)
  const initial=structuredClone(sim.poses)
  for(const target of [gallery,below]) {
    let tag=false
    for(let i=0;i<16/STEP && !tag;i++) {
      const prev=sim.poses.map(p=>p.y)
      tag=sim.step(STEP,target)
      for(const [j,p] of sim.poses.entries()) {
        assert.ok(Math.abs(p.y-prev[j])<.025)
        if(p.y>0 && p.y<stairs.height) {
          assert.equal(p.y,stairHeight(p.z))
          assert.ok(p.onStairs && Math.abs(p.x-stairs.x)<.88)
        }
      }
      if(i<128 && target===below)assert.equal(sim.closest,-1)
    }
    assert.ok(tag)
    assert.ok(sim.poses.every(p=>p.y===target[1]))
  }
  sim.reset()
  assert.deepEqual(sim.poses,initial)
})

test('a runner can reverse on the stairs and pursue a player back onto the floor',()=>{
  const sim=chase(1),p=sim.poses[0]
  for(let i=0;i<12/STEP && p.y<1.4;i++)sim.step(STEP,gallery)
  assert.ok(p.y>=1.4 && p.onStairs)
  let tagged=false
  for(let i=0;i<12/STEP && !tagged;i++) {
    tagged=sim.step(STEP,cfg.spawn)
    assert.ok(p.y<2)
  }
  assert.ok(tagged)
  assert.equal(p.y,0)
  assert.equal(p.onStairs,false)
})
