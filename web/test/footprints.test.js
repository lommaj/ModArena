import test from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import { contacts } from '../src/contacts.js'
import { createAudio } from '../src/audio.js'
import { STEP } from '../src/config.js'
import { vec } from '../src/mesh.js'
import { stains } from '../src/stains.js'
import { withCanvas } from './canvas.js'

const floor=new T.Box3(vec(-12,-.2,-12),vec(12,0,12))
const stair=new T.Box3(vec(2,.01,2),vec(2.5,.19,2.38))
const hit=(x=0,z=0)=>({point:vec(x,0,z),normal:vec(0,1,0),box:floor})
function fixture() {
  const scene=new T.Scene(),profile={lifetime:0,maxStains:32}
  const effects=withCanvas(()=>stains(scene,()=>profile,null,[floor,stair]))
  const mesh=scene.children[0]
  const matrix=i=>{
    const m=new T.Matrix4()
    mesh.getMatrixAt(i,m)
    return m
  }
  const {stainLoad:load,stainAxes:axes,stainOrigin:origin}=mesh.geometry.attributes
  return {effects,profile,mesh,matrix,load,axes,origin}
}

test('a wet toe leaves partial, weakening treads and prints cannot reload another boot',()=>{
  const {effects,mesh,origin,load}=fixture()
  const right={side:-1},left={side:1}
  effects.add(hit(0,-.11),.25,null,true)
  effects.step(4)
  effects.footprint(right,vec(),0)
  effects.footprint(left,vec(.5,0,0),0)
  assert.equal(mesh.count,1)
  effects.footprint(right,vec(1,0,0),0)
  assert.equal(origin.getW(1),3)
  assert.equal(load.getX(1),0)
  assert.equal(load.getY(1),0)
  assert.ok(load.getZ(1)>.45 && load.getW(1)>.45)
  for(const x of [1,2])effects.footprint(left,vec(x,0,0),0)
  assert.equal(mesh.count,2)
  for(let i=0;i<10;i++)effects.footprint(right,vec(i+2,0,0),0)
  assert.ok(mesh.count>=3 && mesh.count<=5)
  for(let i=2;i<mesh.count;i++)assert.ok(load.getW(i)<load.getW(i-1))
})

test('pickup respects the spreading front, dry pools, time on the boot and reset',()=>{
  const {effects,mesh}=fixture()
  const boot={side:1}
  effects.add(hit(),1,null,true)
  const cross=()=>{
    effects.footprint(boot,vec(.13,0,0),0)
    effects.footprint(boot,vec(1,0,0),0)
  }
  cross()
  assert.equal(mesh.count,1)
  effects.step(4)
  effects.footprint(boot,vec(),0)
  effects.step(9)
  effects.footprint(boot,vec(1,0,0),0)
  effects.step(30)
  cross()
  assert.equal(mesh.count,1)
  effects.add(hit(),1,null,true)
  effects.step(4)
  effects.footprint(boot,vec(),0)
  effects.clear()
  cross()
  assert.equal(mesh.count,0)
})

test('pool pickup survives a swapped slot, competes with splashes and expires with the budget',()=>{
  const {effects,profile,mesh,origin}=fixture()
  const boot={side:1}
  profile.maxStains=2
  effects.add(hit(1),.3)
  effects.add(hit(),1,null,true)
  effects.step(4)
  effects.add(hit(1),.3)
  effects.footprint(boot,vec(),0)
  effects.footprint(boot,vec(2,0,0),0)
  assert.equal(mesh.count,2)
  assert.equal(origin.getW(0),2)
  assert.equal(origin.getW(1),3)
  profile.maxStains=1
  effects.step(.2)
  effects.footprint(boot,vec(3,0,0),0)
  assert.equal(mesh.count,1)
  assert.equal(origin.getW(0),2)
  profile.lifetime=1
  effects.step(.2)
  assert.equal(mesh.count,0)
  const clean={side:-1}
  effects.footprint(clean,vec(),0)
  effects.footprint(clean,vec(2,0,0),0)
  assert.equal(mesh.count,0)
})

test('a print clips to its new tread without picking up a pool through the stair',()=>{
  const {effects,mesh,matrix}=fixture()
  const boot={side:1}
  effects.add(hit(2.05,2.03),1,null,true)
  effects.step(4)
  const edge=vec(2.05,.19,2.03)
  effects.footprint(boot,edge,0)
  effects.footprint(boot,vec(1,0,0),0)
  assert.equal(mesh.count,1)
  effects.footprint(boot,vec(2.05,0,2.03),0)
  effects.footprint(boot,edge,.7)
  assert.equal(mesh.count,2)
  for(const u of [-.5,.5])for(const v of [-.5,.5]) {
    const p=vec(u,v,0).applyMatrix4(matrix(1))
    assert.ok(stair.distanceToPoint(p)<.001 && p.y>stair.max.y)
  }
})

test('muted capsule crosses a pool between strides, alternates feet and faces the player yaw',()=>{
  const {effects,mesh,matrix,axes}=fixture()
  const events=contacts(createAudio(),[],effects)
  effects.add(hit(),.85,null,true)
  effects.step(4)
  for(let i=0;i<32;i++)events.player([0,.4,0,-10,-4,0,0,0],Math.PI/2)
  events.player([1,0,0,0,0,0,1,0],Math.PI/2)
  assert.equal(mesh.count,1)
  for(let i=0;i<100;i++) {
    events.player([1-i*10*STEP,0,0,-10,0,0,1,0],Math.PI/2)
    effects.step(STEP)
  }
  assert.equal(mesh.count,4)
  for(let i=1;i<mesh.count;i++) {
    const {elements:m}=matrix(i)
    assert.ok(m[12]<-1 && axes.getY(i)<0)
    assert.equal(Math.sign(m[14]),i%2?-1:1)
    assert.equal(Math.sign(axes.getZ(i)),i%2?1:-1)
  }
})

test('the animated boot transfers at its sole centre and world heading only once per landing',()=>{
  const {effects,mesh,matrix,axes}=fixture()
  effects.add(hit(),.8,null,true)
  effects.step(4)
  const ankle={node:new T.Group(),center:vec(0,-.04,.057),side:-1,size:vec(.13,.15,.31)}
  const rig={hips:{offset:vec()},parts:[],limbs:[{ankle}],soles:[.12]}
  const events=contacts(createAudio(),[{rig}],effects)
  function pose(x,y) {
    ankle.node.position.set(x,y,0)
    ankle.node.rotation.y=Math.PI/2
    ankle.node.updateMatrixWorld()
    events.characters()
  }
  pose(0,.12)
  pose(0,.14)
  pose(1,.15)
  pose(1,.12)
  pose(1,.12)
  assert.equal(mesh.count,2)
  assert.ok(Math.abs(matrix(1).elements[12]-1.057)<1e-5)
  assert.ok(axes.getY(1)>.99)
  ankle.cut=true
  pose(1,.14)
  pose(2,.12)
  assert.equal(mesh.count,2)
})
