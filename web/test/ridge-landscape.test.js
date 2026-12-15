import test from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import { ridgeLandscape } from '../src/ridge-landscape.js'

function build(fast) {
  const document=globalThis.document
  const scene=new T.Scene(),m={floor:new T.MeshStandardMaterial()}
  const context={
    createImageData:(w,h)=>({data:new Uint8ClampedArray(w*h*4)}),
    putImageData(image){assert.ok(image.data.some(v=>v>0 && v<255))}
  }
  globalThis.document={createElement:()=>({getContext:()=>context})}
  try {
    const {height}=ridgeLandscape(scene,m,fast)
    return {scene,m,height}
  } finally {
    if(document===undefined)delete globalThis.document
    else globalThis.document=document
  }
}

for(const fast of [false,true])test('ridge '+(fast?'fast':'full')+' keeps clearance, planting heights and geometry budget',()=>{
  const {scene,m,height}=build(fast)
  const ground=scene.getObjectByName('Ridge terrain')
  assert.equal(scene.children.length,2)
  assert.equal(ground.material,m.floor)
  assert.equal(ground.material.normalMap.image.width,fast?512:1024)
  let triangles=0
  for(const item of scene.children) {
    const {index,attributes}=item.geometry
    triangles+=index.count/3
    for(const attr of Object.values(attributes))assert.ok(attr.array.every(Number.isFinite))
  }
  assert.ok(triangles<(fast?81000:181000))
  for(let x=-11;x<=11;x+=.5)for(let z=-14;z<=14;z+=.5)assert.equal(height(x,z),0)
  const ray=new T.Raycaster(new T.Vector3(),new T.Vector3(0,-1,0))
  for(const [x,z] of [[-13.72,18.43],[25,-47.9],[-9.3,-140],[80.15,76.33],[95.7,-152],[-241,185]]) {
    ray.ray.origin.set(x,120,z)
    const hit=ray.intersectObject(ground)[0]
    assert.ok(Math.abs(hit.point.y-height(x,z))<.0001)
  }
  assert.ok(height(-9.3,-140)>20)
})
