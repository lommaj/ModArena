import { test } from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import { STEP } from '../src/config.js'
import { vec,metal,shell } from '../src/mesh.js'
import { elbowSkin } from '../src/recon.js'
import { ragdoll } from '../src/ragdoll.js'
import { tissue } from '../src/tissue.js'

await R.init()
function fixture() {
  const scene=new T.Scene(),world=new R.World(vec(0,-9.81,0)),parts=[]
  world.timestep=STEP
  world.createCollider(R.ColliderDesc.cuboid(10,.2,10).setTranslation(0,-.2,0))
  function part(parent,x,y) {
    const p={node:new T.Group(),parent,offset:vec(x,y,0),center:vec(),size:vec(.125,.16,.131),mass:1,side:1,limits:[-.5,1.3]}
    parts.push(p)
    return p
  }
  const hips=part(null,0,1),chest=part(hips,0,.22),head=part(chest,0,.21)
  const arm=part(chest,.23,0),hand=part(arm,0,-.19),leg=part(hips,.11,-.19)
  const doll=ragdoll(scene,world,{parts,hips,chest,head,legs:[leg],pose(){}},2)
  const hit=(p,force=false)=>doll.impact(p,vec(0,0,-1),p.node.getWorldPosition(vec()),force)
  return {world,doll,hit,parts,hips,chest,arm,hand,leg}
}
test('separation, later collapse, repeated cuts, and reset preserve a single body per region',()=>{
  const {world,doll,hit,parts,hips,chest,arm,hand,leg}=fixture()
  assert.equal(hit(arm),false)
  assert.equal(world.bodies.len(),0)
  assert.equal(hit(arm),true)
  assert.equal(world.bodies.len(),2)
  assert.ok(hand.joint)
  const id=hand.body.handle
  for(let i=0;i<10;i++)doll.step()
  assert.equal(hit(hand,true),true)
  assert.equal(hand.joint,null)
  assert.equal(hit(hand,true),false)
  assert.equal(hips.body,null)
  assert.equal(hit(leg,true),true)
  doll.fall()
  assert.equal(world.bodies.len(),parts.length)
  assert.equal(hand.body.handle,id)
  assert.equal(hit(chest,true),true)
  for(let i=0;i<300;i++)doll.step()
  for(const p of parts)assert.ok(p.node.position.y>-.04 && p.node.position.y<1)
  doll.reset()
  assert.equal(world.bodies.len(),0)
  assert.equal(world.impulseJoints.len(),0)
  assert.equal(world.colliders.len(),1)
  assert.equal(hand.node.parent,arm.node)
  assert.deepEqual(hand.node.position,hand.offset)
  for(const p of parts)assert.ok(!p.cut && !p.hits && !p.body)
  world.free()
})
test('elbow skin blends through flexion, separates and recovers after deformation',()=>{
  const skin=metal(0xe5bda0),upper=new T.Group(),lower=new T.Group()
  upper.add(lower)
  lower.position.set(0,-.316,0)
  const a=shell(upper,skin,[[-.316,.054,.057,-.004],[0,.07,.07]],1,32)
  const b=shell(lower,skin,[[-.21,.044,.044],[0,.054,.057,-.004]],1,32)
  const top={node:upper,meshes:[a]},bottom={node:lower,meshes:[b],offset:lower.position}
  const bend=elbowSkin(top,bottom,skin)
  const flesh=tissue({parts:[top,bottom]})
  lower.rotation.x=-.81
  bend()
  const ring=vec().fromBufferAttribute(a.geometry.attributes.position,0)
  const other=lower.localToWorld(vec().fromBufferAttribute(b.geometry.attributes.position,33))
  assert.ok(ring.distanceTo(other)<.004)
  const before=b.geometry.attributes.position.array.slice()
  bottom.cut=true
  flesh.damage(bottom,vec(),vec(0,1,0),.06,true)
  bend()
  assert.notDeepEqual(b.geometry.attributes.position.array,before)
  flesh.restore()
  assert.deepEqual(b.geometry.attributes.position.array,before)
  assert.ok(b.geometry.attributes.color.array.every(x=>x===1))
})

test('overlap protection expires when a detached piece clears its former parent',()=>{
  const {world,doll,arm,hand,hit}=fixture()
  hand.offset.y=-.12
  doll.reset()
  hit(arm,true)
  doll.impact(hand,vec(0,0,1),hand.node.getWorldPosition(vec()),true)
  const protectedPart=p=>Boolean(p.body.collider(0).activeHooks() & R.ActiveHooks.FILTER_CONTACT_PAIRS)
  assert.ok(protectedPart(hand) && protectedPart(arm))
  for(let i=0;i<50;i++)doll.step()
  assert.ok(!protectedPart(arm) && !protectedPart(hand))
  doll.reset()
  hit(arm,true)
  assert.equal(protectedPart(hand),false)
  world.free()
})
