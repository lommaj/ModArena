import {test} from 'node:test'
import { readFile } from 'node:fs/promises'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import { panelStage } from '../src/panel-stage.js'
import { parseCharacter } from '../src/glb.js'
import { retarget } from '../src/retarget.js'
import { buildSoldier } from '../src/soldier.js'
import { ragdoll } from '../src/ragdoll.js'
import { traces } from '../src/traces.js'
import { glassHit } from '../src/study-hit.js'
import config from '../public/mods/foundry.json' with {type:'json'}
import vega from '../public/characters/vega.json' with {type:'json'}
import { waveField,waveSizes } from '../src/shockwave.js'
import { vec,metal } from '../src/mesh.js'
import { STEP } from '../src/config.js'
import { studyProblems } from '../src/study.js'
import { withCanvas } from './canvas.js'
import study from '../public/studies/materials.json' with {type:'json'}

await R.init()

function setup(t) {
  const scene=new T.Scene(),world=new R.World(vec(0,-9.81,0))
  t.after(()=>world.free())
  world.timestep=STEP
  world.createCollider(R.ColliderDesc.cuboid(11,.2,14).setTranslation(0,-.2,0))
  const boxes=[new T.Box3(vec(-11,-.4,-14),vec(11,0,14))]
  const m=new Proxy({},{get:(o,k)=>o[k]??=metal(0xffffff)})
  const stage=withCanvas(()=>panelStage(scene,world,m,[0,0,0],boxes,true,'invalid'))
  stage.reset()
  const origin=vec(...study.events[0].offset)
  const sample=size=>waveField(origin,boxes,waveSizes[size])
  function hit(size){stage.wave(origin,sample(size))}
  function step(n) {
    for(let i=0;i<n;i++) {
      world.step()
      stage.sync()
      for(const p of stage.props)if(p.body)assert.ok(vec().copy(p.body.linvel()).length()<20)
    }
  }
  return {stage,scene,world,boxes,sample,hit,step,m}
}

test('the panel script requires stationary characters',()=>{
  assert.deepEqual(studyProblems(study),[])
  assert.ok(studyProblems({...study,pace:true}).some(e=>e.field==='pace'))
})

test('glass and timber resist different loads, keep their supports and rewind without leaks',t=>{
  const {stage,scene,world,boxes,sample,hit,step}=setup(t)
  const nodes=scene.children.length
  assert.equal(stage.material,'glass')
  for(const [material,count] of [['glass',40],['timber',16],['glass',40]]) {
    stage.setMaterial(material)
    stage.reset()
    assert.equal(scene.children.length,nodes)
    assert.equal(world.bodies.len(),0)
    assert.equal(world.colliders.len(),4)
    assert.equal(boxes.length,4)
    assert.equal(sample('medium')(vec(0,1,0)),0)
    step(63)
    hit('medium')
    assert.equal(stage.broken,material==='glass')
    if(!stage.broken)hit('medium')
    assert.equal(world.bodies.len(),count)
    assert.equal(world.colliders.len(),count+3)
    assert.equal(boxes.length,3)
    assert.ok(sample('medium')(vec(0,1,0))>0)
    step(22)
    const parts=stage.props.filter(p=>p.body)
    assert.equal(parts.length,count)
    assert.ok(parts.every(p=>p.node.position.distanceTo(p.offset)>.02))
    assert.ok(parts.some(p=>p.node.quaternion.w<.99))
    hit('large')
    step(300)
    assert.ok(parts.every(p=>p.node.position.y>-.02))
    assert.equal(world.bodies.len(),count)
    stage.setBarrier(false)
    stage.reset()
    hit('large')
    assert.equal(world.bodies.len(),0)
    assert.equal(world.colliders.len(),1)
    assert.equal(boxes.length,1)
    stage.setBarrier(true)
  }
})

test('small waves accumulate stress and neither distance nor hidden panels trigger a break',t=>{
  const {stage,hit,world,boxes}=setup(t)
  for(const material of ['glass','timber']) {
    stage.setMaterial(material)
    stage.reset()
    const far=vec(0,0,15)
    stage.wave(far,waveField(far,boxes,waveSizes.large))
    hit('small')
    assert.equal(world.bodies.len(),0)
    hit('small')
    assert.equal(stage.broken,material==='glass')
    stage.reset()
    hit('large')
    assert.equal(stage.broken,true)
  }
})

test('debris collides with posed limbs until the actual rigid bodies take over',t=>{
  const {stage,world,hit}=setup(t)
  const node=new T.Group()
  node.position.set(.1,.8,-.2)
  const part={node,center:vec(0,.1,0),size:vec(.3,.4,.16)},rig={parts:[part]}
  hit('small')
  assert.ok(stage.cracked)
  stage.beforeStep(rig)
  assert.equal(world.colliders.len(),4)
  hit('small')
  const count=world.colliders.len()
  stage.beforeStep(rig)
  let proxy
  world.forEachCollider(c=>{if(!c.parent() && Math.abs(c.translation().z+.2)<.01)proxy=c})
  assert.ok(proxy)
  node.position.x+=.2
  stage.beforeStep(rig)
  assert.ok(vec().copy(proxy.translation()).distanceTo(vec(.3,.9,-.2))<1e-5)
  assert.equal(world.colliders.len(),count+1)
  part.body=world.createRigidBody(R.RigidBodyDesc.dynamic())
  stage.beforeStep(rig)
  assert.equal(world.colliders.len(),count)
  world.removeRigidBody(part.body)
  part.body=null
  stage.beforeStep(rig)
  stage.reset()
  assert.equal(world.colliders.len(),4)
})

test('glass follows Vega through recoil, ragdoll and a second pulse, then releases on rewind',async t=>{
  const {stage,world,scene,boxes,m,hit}=setup(t)
  const {soldier}=vega,cfg={...config,soldier}
  const file=await readFile(new URL('../public/models/'+soldier.model,import.meta.url))
  const source=await parseCharacter(file.buffer.slice(file.byteOffset,file.byteOffset+file.byteLength),{geometryOnly:true})
  const rig=withCanvas(()=>buildSoldier(scene,m,cfg,boxes,retarget(source,soldier)))
  const doll=ragdoll(scene,world,rig,cfg.damage.breakAfter)
  const fx=withCanvas(()=>traces(scene,rig,m,boxes,cfg,()=>cfg.modes.arena))
  const eye=vec(0,1.62,3),events=[]
  let released=0
  function advance(n) {
    withCanvas(()=>{
      for(let i=0;i<n;i++) {
        rig.motion.update(STEP,eye,false,cfg.modes.arena.stepSeconds)
        if(!rig.hips.body)doll.sample(STEP)
        stage.beforeStep(rig)
        doll.step()
        stage.sync(event=>{
          const source=glassHit({rig,fx},event)
          assert.equal(source.parent,event.part.node)
          if(event.shard) {
            assert.equal(source,event.shard)
            source.children[0].geometry.addEventListener('dispose',()=>released++)
          }
          events.push(event)
        })
        fx.step(STEP)
      }
      rig.bend()
      fx.draw(n*STEP)
    })
  }
  advance(63)
  hit('large')
  advance(75)
  const lodged=events.filter(e=>e.shard)
  assert.ok(lodged.length>1 && lodged.length<=8)
  assert.ok(lodged.length<events.length && events.length<=12)
  assert.equal(stage.glass.cuts,events.length)
  assert.equal(stage.glass.embedded,lodged.length)
  assert.equal(world.bodies.len(),40-lodged.length)
  assert.ok(rig.parts.every(p=>p.hits<=1 && !p.cut))
  assert.ok(rig.parts.filter(p=>p.hits).length>1)
  const prior=lodged.map(e=>e.shard.getWorldPosition(vec()))
  doll.fall()
  hit('large')
  advance(100)
  assert.equal(world.bodies.len(),40-stage.glass.embedded+rig.parts.length)
  for(const [i,{hit,part,shard}] of lodged.entries()) {
    assert.equal(shard.parent,part.node)
    assert.ok(shard.getWorldPosition(vec()).distanceTo(prior[i])>.025)
    const pos=hit.object.geometry.attributes.position,{a,b,c}=hit.face,bary=hit.barycoord
    const point=vec().fromBufferAttribute(pos,a).multiplyScalar(bary.x)
      .addScaledVector(vec().fromBufferAttribute(pos,b),bary.y)
      .addScaledVector(vec().fromBufferAttribute(pos,c),bary.z)
    assert.ok(point.distanceTo(shard.position)<1e-5)
  }
  doll.reset()
  fx.clear()
  stage.reset()
  assert.equal(released,events.filter(e=>e.shard).length)
  assert.ok(lodged.every(e=>!e.shard.parent))
  assert.equal(stage.glass.cuts,0)
  assert.equal(stage.glass.embedded,0)
  assert.equal(world.bodies.len(),0)
  assert.equal(world.colliders.len(),4)
  assert.ok(stage.props.every(p=>p.node.visible))
  events.length=0
  for(const p of rig.parts)p.surface='plate'
  hit('large')
  advance(75)
  assert.equal(events.length,0)
  assert.equal(world.bodies.len(),40)
  stage.setMaterial('timber')
  stage.reset()
  hit('large')
  advance(75)
  assert.equal(events.length,0)
})
