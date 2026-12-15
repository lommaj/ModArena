import {test} from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import { panelStage } from '../src/panel-stage.js'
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
  return {stage,scene,world,boxes,sample,hit,step}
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
