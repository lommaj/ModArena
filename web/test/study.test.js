import test from 'node:test'
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import cfg from '../public/mods/foundry.json' with {type:'json'}
import contact from '../public/studies/contact.json' with {type:'json'}
import split from '../public/studies/split.json' with {type:'json'}
import cascade from '../public/studies/cascade.json' with {type:'json'}
import vega from '../public/characters/vega.json' with {type:'json'}
import kestrel from '../public/characters/kestrel.json' with {type:'json'}
import sentinel from '../public/characters/sentinel.json' with {type:'json'}
import { STEP } from '../src/config.js'
import { studyClock,studyProblems } from '../src/study.js'
import { studyHit } from '../src/study-hit.js'
import { buildSoldier } from '../src/soldier.js'
import { parseCharacter } from '../src/glb.js'
import { retarget } from '../src/retarget.js'
import { ragdoll } from '../src/ragdoll.js'
import { metal,vec } from '../src/mesh.js'
import { withCanvas } from './canvas.js'

const scripts=[contact,split,cascade]
test('study presets validate and identify the bad event or field',()=>{
  for(const script of scripts)assert.deepEqual(studyProblems(script),[])
  for(const bad of [null,{},[],{...contact,events:[null]},{...contact,events:[]},{...split,duration:1025}])
    assert.ok(studyProblems(bad).length)
  for(const [field,value] of [['tick',64],['tick',500],['region','Pelvis'],['region','Unknown'],
    ['direction',[0,0,0]],['direction',[0,1,NaN]],['direction',''],['action','unknown'],['extra',true]]) {
    const script=structuredClone(split)
    script.events[1][field]=value
    assert.ok(studyProblems(script).some(e=>e.field==='events[1].'+field))
  }
})

test('seeking replays inputs quietly, never skips a boundary and bounds work per frame',()=>{
  let steps=0,resets=0
  const events=[]
  const clock=studyClock(split,{
    reset(){steps=0;resets++;events.length=0},
    tick(event,silent){steps++;if(event)events.push([steps,event.region,silent])}
  })
  clock.seek(137)
  clock.update(0)
  assert.equal(steps,32)
  while(clock.time<137)clock.update(0)
  assert.deepEqual(events,[[64,'Forearm_R',true],[137,'Forearm_R',true]])
  clock.seek(63)
  while(clock.time!==63)clock.update(0)
  assert.equal(resets,1)
  assert.deepEqual(events,[])
  clock.play()
  clock.update(2*STEP)
  assert.deepEqual(events,[[64,'Forearm_R',false]])
  clock.pause()
  clock.update(.1)
  assert.equal(clock.time,64)
  clock.seek(800)
  while(clock.time<split.duration)clock.update(0)
  assert.equal(clock.playing,false)
  clock.play()
  clock.cycle()
  clock.update(STEP)
  assert.equal(clock.time,1)
  assert.equal(clock.speed,1)
  assert.equal(resets,2)
})

await R.init()
for(const {soldier} of [cfg,vega,kestrel,sentinel])test(soldier.name+' resolves study impacts on the correct posed regions',async()=>{
  let model
  if(soldier.model) {
    const bytes=await readFile(new URL('../public/models/'+soldier.model,import.meta.url))
    const meshes=await parseCharacter(bytes.buffer.slice(bytes.byteOffset,bytes.byteOffset+bytes.byteLength),{geometryOnly:true})
    model=retarget(meshes,soldier)
  }
  const scene=new T.Scene(),head={scene:new T.Mesh(new T.SphereGeometry(.59,18,14),metal(0xffffff))}
  const materials=new Proxy({head},{get:(o,k)=>o[k]??=metal(0xffffff)})
  const rig=withCanvas(()=>buildSoldier(scene,materials,{...cfg,soldier},[],model))
  const world=new R.World(vec(0,-9.81,0))
  world.timestep=STEP
  world.createCollider(R.ColliderDesc.cuboid(11,.2,14).setTranslation(0,-.2,0))
  const doll=ragdoll(scene,world,rig,cfg.damage.breakAfter)
  const eye=vec(0,1.62,3)
  try {
    for(const script of scripts) {
      doll.reset()
      const clock=studyClock(script,{reset:doll.reset,tick(event) {
        if(event) {
          const dir=vec(...(event.direction??[0,0,-1])).normalize()
          if(event.action==='fall')doll.fall(dir)
          else {
            rig.bend()
            const hit=studyHit(rig,event.region,dir)
            assert.equal(hit?.object.userData.part.id,event.region,script.name+' at '+event.tick)
            doll.impact(hit.object.userData.part,dir,hit.point,event.action==='split')
          }
        }
        rig.motion.update(STEP,eye,script.pace,cfg.modes.arena.stepSeconds)
        if(!rig.hips.body)doll.sample(STEP)
        doll.step()
      }})
      clock.seek(script.duration)
      while(clock.time<clock.goal)clock.update(0)
      assert.ok(rig.hips.body)
      assert.equal(rig.parts.filter(p=>p.cut).length,script.events.filter(e=>e.action==='split').length)
    }
  } finally {world.free()}
})
