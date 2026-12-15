import { test } from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import { ridgeForest } from '../src/ridge-forest.js'
import { withCanvas } from './canvas.js'

const height=(x,z)=>Math.max(0,Math.hypot(x,z)-20)*.16
function forest(fast,webgpu) {
  const scene=new T.Scene()
  const update=withCanvas(()=>ridgeForest(scene,height,fast,webgpu))
  return {update,batches:scene.children}
}

test('ridge firs follow the sampled ground, leave an open clearing and preserve the mountain vista',()=>{
  const {update,batches}=forest(false)
  const trunks=[]
  assert.ok(update.trees.length>50)
  for(const mesh of batches) {
    assert.ok(mesh.isInstancedMesh)
    for(const a of Object.values(mesh.geometry.attributes))assert.ok(a.array.every(Number.isFinite))
    assert.ok(mesh.geometry.index.array.every(k=>k<mesh.geometry.attributes.position.count))
    for(let i=0;i<mesh.count;i++) {
      const [x,y,z]=mesh.instanceMatrix.array.subarray(i*16+12,i*16+15)
      assert.ok(Math.abs(y-height(x,z))<.0001)
      if(mesh.name==='Meadow grass') {
        assert.ok(Math.hypot(x,z)>4.39)
        continue
      }
      assert.ok(Math.abs(x)>11 || Math.abs(z)>14)
      const d=Math.hypot(x,z)
      assert.ok(d>=52 || z>=0 || Math.abs(x+.24*z)>-z*.28+2)
      if(d<40)trunks.push([x,y,z])
    }
  }
  assert.equal(trunks.length,update.trees.length)
  for(const {x,y,z,height,radius} of update.trees) {
    assert.ok(height>0 && radius>0)
    assert.ok(trunks.some(([u,v,w])=>Math.hypot(x-u,y-v,z-w)<.0001))
  }
})

test('ridge vegetation is repeatable, bounded and cheaper in fast mode',()=>{
  const full=forest(false),fast=forest(true)
  assert.deepEqual(full.update.trees,forest(false).update.trees)
  const cost=({batches})=>batches.reduce((n,m)=>n+m.count*m.geometry.index.count/3,0)
  assert.ok(full.batches.length<=9 && cost(full)<225000)
  assert.ok(cost(fast)<cost(full)*.55)
  for(const {batches,update} of [full,fast]) {
    const tuft=batches.at(-1).geometry.attributes.position
    update(.5)
    const previous=tuft.array.slice()
    update(3)
    if(update===full.update)assert.notDeepEqual(tuft.array,previous)
    else assert.deepEqual(tuft.array,previous)
    update(.5)
    assert.deepEqual(tuft.array,previous)
  }
})

test('WebGL batches keep every transform within a 16 KiB uniform block',()=>{
  const full=forest(false),fallback=forest(false,false)
  const transforms=({batches})=>batches.flatMap(m=>Array.from(m.instanceMatrix.array))
  assert.ok(fallback.batches.every(m=>m.instanceMatrix.array.byteLength<=16384))
  assert.deepEqual(transforms(fallback),transforms(full))
  assert.deepEqual(fallback.update.trees,full.update.trees)
})
