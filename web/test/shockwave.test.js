import test from 'node:test'
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import { waveField, shockwave, waveSizes } from '../src/shockwave.js'
import { vec, metal } from '../src/mesh.js'
import { buildSoldier } from '../src/soldier.js'
import { ragdoll } from '../src/ragdoll.js'
import { parseCharacter } from '../src/glb.js'
import { retarget } from '../src/retarget.js'
import { STEP,problems } from '../src/config.js'
import { studyClock,studyProblems } from '../src/study.js'
import { withCanvas } from './canvas.js'
import cfg from '../public/mods/foundry.json' with {type:'json'}
import vega from '../public/characters/vega.json' with {type:'json'}
import script from '../public/studies/shockwave.json' with {type:'json'}

await R.init()
async function setup(t,soldier=cfg.soldier) {
  let model
  if(soldier.model) {
    const buf=await readFile(new URL('../public/models/'+soldier.model,import.meta.url))
    model=retarget(await parseCharacter(buf.buffer.slice(buf.byteOffset,buf.byteOffset+buf.byteLength),
      {geometryOnly:true}),soldier)
  }
  const scene=new T.Scene(),head={scene:new T.Mesh(new T.SphereGeometry(.59,18,14),metal(0xffffff))}
  const materials=new Proxy({head},{get:(o,k)=>o[k]??=metal(0xffffff)})
  const rig=withCanvas(()=>buildSoldier(scene,materials,{...cfg,soldier},[],model))
  const world=new R.World(vec(0,-9.81,0))
  t.after(()=>world.free())
  world.timestep=STEP
  world.createCollider(R.ColliderDesc.cuboid(11,.2,14).setTranslation(0,-.2,0))
  const doll=ragdoll(scene,world,rig,2)
  return {scene,rig,doll,world,materials}
}

test('changing size rebuilds the same paused Vega frame without carrying over damage',async t=>{
  const subject=await setup(t,vega.soldier)
  const {world,doll,rig}=subject
  let preset,count
  const clock=studyClock(script,{reset(){doll.reset();count=0},tick(event,silent){
    if(event) {
      assert.ok(silent)
      count=shockwave([subject],[],vec(...event.offset),waveSizes[preset])[0].cuts.length
    }
    rig.motion.update(STEP,vec(0,1.62,3),false,.74)
    if(!rig.hips.body)doll.sample(STEP)
    doll.step()
  }})
  clock.seek(83)
  for(const [id,n] of [['small',0],['medium',2],['large',5],['small',0]]) {
    preset=id
    clock.resample()
    for(let i=0;i<3;i++)clock.update(0)
    assert.equal(clock.time,83)
    assert.equal(clock.playing,false)
    assert.equal(count,n,id)
    assert.equal(world.bodies.len(),15)
    assert.equal(world.impulseJoints.len(),14-n)
  }
})

test('wave samples lose strength with distance and stop at hall surfaces',()=>{
  const wall=new T.Box3(vec(.6,0,-1),vec(.7,2,1)),origin=vec(0,.45,0)
  const field=waveField(origin,[wall],{strength:1,radius:3})
  assert.equal(field(origin),1)
  assert.ok(field(vec(.2,.45,0))>field(vec(.4,.45,0)))
  assert.equal(field(vec(1,.45,0)),0)
  assert.ok(field(vec(-1,.45,0))>0)
  assert.equal(field(vec(-3,.45,0)),0)
})
test('reject invalid wave and fragment settings before playback',()=>{
  assert.deepEqual(studyProblems(script),[])
  assert.deepEqual(problems(cfg),[])
  for(const [field,value] of [['strength',Infinity],['maxCuts',.5],['radius',-1],['offset',[0,1]],['region','Head']]) {
    const bad=structuredClone(script)
    bad.events[0][field]=value
    assert.ok(studyProblems(bad).some(e=>e.field==='events[0].'+field))
  }
  for(const bad of [null,0,[],{strength:0},{radius:101},{maxCuts:-1},{unknown:3}])
    assert.ok(problems({...cfg,damage:{...cfg.damage,wave:bad}}).length)
  for(const gibs of [-1,.6,13])assert.ok(problems({...cfg,damage:{...cfg.damage,gibs}}).length)
})

test('out of range and occluded actors stay animated, rethrowing preserves existing bodies',async t=>{
  const s=await setup(t),{rig,doll,world}=s
  const wall=new T.Box3(vec(-3,-1,.8),vec(3,3,1))
  shockwave([s],[],vec(7,0,0))
  shockwave([s],[wall],vec(0,.4,1.2))
  assert.equal(world.bodies.len(),0)
  shockwave([s],[],vec(0,.5,.6),{maxCuts:0})
  assert.equal(world.bodies.len(),15)
  assert.equal(world.impulseJoints.len(),14)
  const p=rig.limbs[0].wrist
  assert.equal(doll.detach(p),true)
  const id=p.body.handle,before=vec().copy(p.body.linvel())
  const origin=vec().copy(p.body.worldCom()).add(vec(-.26,0,0))
  shockwave([s],[],origin,{radius:.6,maxCuts:0})
  assert.equal(p.body.handle,id)
  assert.ok(p.body.linvel().x>before.x)
  assert.ok(Math.abs(p.body.linvel().z-before.z)<.001)
  assert.equal(doll.detach(p),false)
  assert.equal(world.impulseJoints.len(),13)
})

for(const {soldier} of [cfg,vega])test(soldier.name+' separates, tumbles and resets through repeated waves',async t=>{
  const subject=await setup(t,soldier)
  const {rig,world,doll}=subject
  const released=new Set()
  const clock=studyClock(script,{reset(){released.clear();doll.reset()},tick(event) {
    if(event) {
      const [report]=shockwave([subject],[],vec(...event.offset),event,(_,p)=>{
        assert.ok(p.cut && p.body && !p.joint)
        assert.ok(!released.has(p.id))
        released.add(p.id)
      })
      assert.ok(report.cuts.length<=event.maxCuts)
      if(event===script.events[0]) {
        assert.ok(report.collapse)
        assert.ok(released.size>=2)
        assert.ok(rig.parts.some(p=>vec().copy(p.body.angvel()).length()>.1))
        assert.ok(rig.hips.body.linvel().x>0 && rig.hips.body.linvel().z<0)
      }
    }
    rig.motion.update(STEP,vec(0,1.62,3),false,.74)
    if(!rig.hips.body)doll.sample(STEP)
    doll.step()
    for(const p of rig.parts) {
      assert.ok(p.node.position.length()<25)
      assert.ok(Math.abs(1-p.node.quaternion.lengthSq())<.001)
    }
  }})
  for(let n=0;n<3;n++) {
    clock.seek(script.duration)
    while(clock.time<clock.goal)clock.update(0)
    assert.equal(world.impulseJoints.len(),14-released.size)
    assert.equal(world.bodies.len(),15)
    clock.seek(0)
    clock.update(0)
    assert.equal(world.bodies.len(),0)
    assert.equal(world.colliders.len(),1)
    assert.equal(doll.pending.length,0)
  }
})
