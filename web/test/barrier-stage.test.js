import {test} from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import { barrierStage } from '../src/barrier-stage.js'
import { waveField,waveSizes,shockwave } from '../src/shockwave.js'
import { vec,metal } from '../src/mesh.js'
import { STEP } from '../src/config.js'
import { studyClock,studyProblems } from '../src/study.js'
import { studyStats } from '../src/study-stats.js'
import { physicsStep,ragdoll } from '../src/ragdoll.js'
import { buildSoldier } from '../src/soldier.js'
import { contacts } from '../src/contacts.js'
import { withCanvas } from './canvas.js'
import { lineup } from '../src/squad.js'
import cfg from '../public/mods/foundry.json' with {type:'json'}
import study from '../public/studies/barrier.json' with {type:'json'}

await R.init()

function setup(t) {
  const scene=new T.Scene(),world=new R.World(vec(0,-9.81,0))
  t.after(()=>world.free())
  world.timestep=STEP
  world.createCollider(R.ColliderDesc.cuboid(11,.2,14).setTranslation(0,-.2,0))
  const boxes=[new T.Box3(vec(-11,-.4,-14),vec(11,0,14))]
  const head={scene:new T.Mesh(new T.SphereGeometry(.58,12,8),metal(0xffffff))}
  const m=new Proxy({head},{get:(o,k)=>o[k]??=metal(0xffffff)})
  const stage=barrierStage(scene,world,m,cfg.subject,boxes)
  stage.reset()
  return {scene,m,world,boxes,stage}
}

test('barrier studies load stationary squads and reject unsupported stage names',()=>{
  assert.deepEqual(studyProblems(study),[])
  for(const [field,value] of [['stage',null],['stage','missing'],['pace',true]]) {
    assert.ok(studyProblems({...study,[field]:value}).some(e=>e.field===field))
  }
})

test('matched case stacks receive the field, rotate, sound on landing and rebuild cleanly',t=>{
  const {scene,world,boxes,stage}=setup(t)
  const {cases}=stage,initial=scene.children.length
  const hits=[],foley=contacts({body:(p,v,m,s)=>hits.push({v,m,s}),reset(){}},[],null,world,cases)
  const origin=vec(...study.events[0].offset)
  const advance=n=>{
    for(let i=0;i<n;i++) {
      world.step()
      stage.sync()
      foley.characters()
    }
  }
  for(const enabled of [true,false,true,false]) {
    stage.setBarrier(enabled)
    stage.setBarrier(enabled)
    stage.reset()
    foley.reset()
    hits.length=0
    assert.equal(world.bodies.len(),4)
    assert.equal(boxes.length,enabled?2:1)
    assert.equal(world.colliders.len(),boxes.length+4)
    assert.equal(scene.children.length,initial)
    advance(63)
    assert.ok(cases.every(c=>c.node.position.distanceTo(c.offset)<.02))
    stage.wave(origin,waveField(origin,boxes,waveSizes.medium))
    const speed=i=>vec().copy(cases[i].body.linvel()).length()
    assert.ok(speed(2)>speed(0) && speed(0)>1)
    assert.ok(vec().copy(cases[2].body.angvel()).length()>1)
    assert.ok(enabled?speed(3)<.02:Math.abs(speed(2)-speed(3))<.03)
    advance(245)
    assert.ok(hits.some(h=>h.s==='plate' && h.v>1))
    for(const {node,body} of cases) {
      assert.ok(node.position.y>.1)
      assert.equal(node.position.distanceTo(body.translation()),0)
    }
    if(enabled)assert.ok(cases[3].node.position.distanceTo(cases[3].offset)<.025)
  }
})

test('one fixed clock rebuilds three full rigs and dynamic props when toggling the divider',async t=>{
  const {world,boxes,stage,scene,m}=setup(t)
  const group=await lineup(cfg,true,null,async()=>cfg)
  const subjects=group.map(config=>{
    const rig=withCanvas(()=>buildSoldier(scene,m,config,boxes))
    return {rig,doll:ragdoll(scene,world,rig,cfg.damage.breakAfter)}
  })
  const advance=physicsStep(world,subjects.map(s=>s.doll))
  const eye=vec(0,1.62,3)
  const timer=studyClock(study,{
    reset() {
      for(const s of subjects)s.doll.reset()
      stage.reset()
    },
    tick(event,silent) {
      assert.ok(silent)
      if(event) {
        const p=vec(...event.offset)
        stage.wave(p,waveField(p,boxes,waveSizes.large))
        shockwave(subjects,boxes,p,waveSizes.large)
      }
      for(const {rig,doll} of subjects) {
        rig.motion.update(STEP,eye,false,.74)
        if(!rig.hips.body)doll.sample(STEP)
      }
      advance()
      stage.sync()
    }
  })
  function seek(tick) {
    timer.seek(tick)
    while(timer.time!==timer.goal)timer.update(0)
  }
  for(const enabled of [true,false,true]) {
    stage.setBarrier(enabled)
    timer.resample()
    seek(80)
    assert.equal(world.bodies.len(),enabled?34:49)
    assert.equal(!!subjects[2].rig.hips.body,!enabled)
    assert.equal(world.colliders.len(),world.bodies.len()+boxes.length)
    seek(280)
    assert.equal(world.bodies.len(),49)
    seek(0)
    assert.equal(world.bodies.len(),4)
    assert.equal(world.impulseJoints.len(),0)
    assert.equal(world.colliders.len(),boxes.length+4)
  }
})

test('study statistics exclude pause and seeks, retain real stalls and clear old peaks',()=>{
  const stats=studyStats()
  for(const dt of [42,16,16,250,20])stats.frame(dt,true,false)
  stats.frame(450,false,false)
  stats.frame(200,true,false)
  stats.tick(49,72)
  stats.tick(34,12)
  assert.deepEqual(stats.snapshot(),{bodies:34,peakBodies:49,fragments:12,peakFragments:72,frames:4,p50:16,p95:250})
  stats.frame(111,false,true)
  assert.equal(stats.snapshot().frames,0)
  stats.clear()
  stats.tick(4,0)
  assert.deepEqual(stats.snapshot(),{bodies:4,peakBodies:4,fragments:0,peakFragments:0,frames:0,p50:null,p95:null})
})

test('interval export keeps playback order and the most recent 4096 frames',()=>{
  const stats=studyStats()
  stats.tick(49,70)
  for(let i=0;i<4110;i++)stats.frame(i,true,false)
  const values=stats.intervals()
  assert.equal(values.length,4096)
  assert.equal(values[0],14)
  assert.equal(values.at(-1),4109)
  stats.resetFrames()
  assert.deepEqual(stats.intervals(),[])
  assert.equal(stats.snapshot().peakBodies,49)
})
