import test from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import { vec } from '../src/mesh.js'
import { stains } from '../src/stains.js'
import { traces } from '../src/traces.js'
import { withCanvas } from './canvas.js'

function fixture(scene=new T.Scene()) {
  const profile={lifetime:0,maxStains:64}
  const effects=withCanvas(()=>stains(scene,()=>profile))
  return {effects,profile,mesh:scene.children.at(-1)}
}
const box=new T.Box3(vec(-.16,0,-.11),vec(.16,.22,.11))
const hit={point:vec(.15,.22,.1),normal:vec(0,1,0),box}

test('crop all six box faces and keep the impact registered in the original stamp',()=>{
  const {effects,mesh}=fixture()
  const {stainOrigin:origin,stainAxes:axes}=mesh.geometry.attributes
  for(const axis of ['x','y','z'])for(const sign of [-1,1]) {
    const i=mesh.count
    const point=vec(.15,.21,.1),normal=vec()
    normal[axis]=sign
    point[axis]=(sign>0?box.max:box.min)[axis]
    effects.add({point,normal,box},.81,vec(1,-1,2))
    const matrix=new T.Matrix4()
    mesh.getMatrixAt(i,matrix)
    for(const u of [-.5,.5])for(const v of [-.5,.5]) {
      const corner=vec(u,v,0).applyMatrix4(matrix)
      assert.ok(box.distanceToPoint(corner)<.001)
      const height=corner[axis]-point[axis]
      assert.ok(height*sign>0 && height*sign<.001)
    }
    const local=point.clone().applyMatrix4(matrix.invert())
    const u=local.x+.5,v=local.y+.5
    const stampX=origin.getX(i)+u*axes.getX(i)+v*axes.getZ(i)
    const stampY=origin.getY(i)+u*axes.getY(i)+v*axes.getW(i)
    assert.ok(Math.abs(stampX-.5)<1e-6)
    assert.ok(Math.abs(stampY-(axis==='y'?.5:.5+72/256))<1e-6)
    assert.equal(origin.getW(i),axis==='y'?1:0)
  }
  assert.equal(mesh.count,6)
})

test('profile changes protect pools, respect expiry and zero lifetime, and isolate each character',()=>{
  const scene=new T.Scene()
  const {effects,profile,mesh}=fixture(scene)
  const other=fixture(scene)
  profile.maxStains=2
  effects.add(hit,.9,null,true)
  effects.step(2)
  effects.add(hit,.07)
  effects.step(1)
  effects.add(hit,.16)
  other.effects.add(hit,.18)
  assert.equal(mesh.count,2)
  profile.maxStains=1
  effects.step(30)
  effects.draw()
  assert.equal(mesh.count,1)
  assert.equal(mesh.geometry.attributes.stainOrigin.getW(0),2)
  const version=mesh.instanceMatrix.version
  effects.step(1)
  effects.draw()
  assert.equal(mesh.instanceMatrix.version,version)
  profile.lifetime=33
  effects.step(.1)
  assert.equal(mesh.count,0)
  profile.maxStains=0
  effects.add(hit,.4)
  assert.equal(mesh.count,0)
  profile.maxStains=256
  for(let i=0;i<300;i++)effects.add(hit,.3)
  assert.equal(mesh.count,mesh.instanceMatrix.count)
  effects.clear()
  assert.equal(mesh.count,0)
  assert.equal(other.mesh.count,1)
})

test('a sliding source leaves a trail, then a pool on the nearest tread, and clears on reset',()=>{
  const scene=new T.Scene(),node=new T.Group(),part={node,meshes:[],hits:1,surface:'skin'}
  const floor=new T.Box3(vec(-1,-.1,-1),vec(1,.09,1))
  const cfg={damage:{particles:0,gravity:9.81,poolScale:1,breakAfter:2}}
  const effects=withCanvas(()=>traces(scene,{parts:[part]},{},[box,floor],cfg,()=>({maxStains:4,lifetime:0})))
  const mesh=scene.children[0]
  node.position.set(-.06,.28,0)
  const geo=new T.PlaneGeometry(.08,.08)
  withCanvas(()=>effects.mark(part,node.position.clone(),vec(0,0,1),{geometry:geo}))
  effects.step(.24)
  node.position.x=.07
  effects.step(.6)
  effects.step(.6)
  effects.draw()
  assert.equal(mesh.count,2)
  const {stainOrigin}=mesh.geometry.attributes
  assert.equal(stainOrigin.getW(0),1)
  assert.equal(stainOrigin.getW(1),2)
  for(let i=0;i<2;i++) {
    const matrix=new T.Matrix4()
    mesh.getMatrixAt(i,matrix)
    assert.ok(Math.abs(matrix.elements[13]-.22)<.001)
  }
  effects.clear()
  assert.ok(scene.children.every(m=>m.count===0))
})

test('two rigs can share one hall budget without advancing or clearing each other’s decals',()=>{
  const scene=new T.Scene()
  const {effects,profile,mesh}=fixture(scene)
  profile.maxStains=5
  profile.lifetime=2
  const cfg={damage:{particles:60,gravity:9.81,poolScale:1,breakAfter:2}}
  const floor=new T.Box3(vec(-5,-1,-5),vec(5,0,5))
  const actor=()=>traces(scene,{parts:[]},{},[floor],cfg,()=>profile,effects)
  const a=actor(),b=actor()
  assert.equal(scene.children.length,5)
  for(let i=0;i<6;i++)a.burst(vec(-1,.1,0),vec(0,-1,0),true,'skin')
  b.burst(vec(1,.1,0),vec(0,-1,0),true,'skin')
  a.draw()
  b.draw()
  assert.equal(scene.children[1].count,220)
  assert.equal(scene.children[3].count,60)
  a.step(.6)
  b.step(.6)
  effects.draw()
  assert.equal(mesh.count,5)
  a.clear()
  b.clear()
  effects.step(1.99)
  assert.equal(mesh.count,5)
  effects.step(.02)
  assert.equal(mesh.count,0)
})

test('floor deposits sit above the painted ring and raised grate slots',()=>{
  const {effects,mesh}=fixture()
  const floor=new T.Box3(vec(-11,-.4,-14),vec(11,0,14))
  const matrix=new T.Matrix4()
  for(const [x,height] of [[1.48,.0045],[-3.52,.0065],[3.52,.0065]]) {
    effects.add({box:floor,point:vec(x,0,0),normal:vec(0,1,0)},.3)
    mesh.getMatrixAt(mesh.count-1,matrix)
    assert.ok(matrix.elements[13]>height && matrix.elements[13]<height+.001)
  }
})
