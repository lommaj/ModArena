import test from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import { ridgeProbe,ridgeField,lightRidge } from '../src/ridge-light.js'
import cfg from '../public/mods/foundry.json' with {type:'json'}

const ground=()=>0

test('the ridge probe responds to the sky and nearby canopy',()=>{
  const sample=(night,trees=[])=>ridgeProbe(ground,trees,new T.Vector3(0,1,0),night,384)
  const open=sample(false),night=sample(true)
  const shaded=sample(false,[{x:2,z:0,y:0,height:7,radius:2}])
  for(const result of [open,night,shaded]) {
    assert.equal(result.length,4)
    assert.ok(result.every(v=>v.toArray().every(Number.isFinite)))
  }
  assert.ok(open[0].length()>night[0].length())
  assert.ok(open[0].length()>shaded[0].length())
})

test('ridge atlas stores directional irradiance in three aligned half-float planes',()=>{
  const trees=[{x:11.2,z:-14,y:0,height:8,radius:3}]
  for(const fast of [true,false]) {
    const atlas=ridgeField(ground,trees,false,fast)
    const {data,width:w,height}=atlas.image,h=height/3
    assert.deepEqual([w,h],fast?[5,7]:[9,11])
    assert.equal(data.byteLength,w*h*24)
    assert.ok(data.every(v=>(v&0x7c00)!==0x7c00))
    for(const [i,j] of [[0,0],[w-1,0],[(w-1)/2,(h-1)/2],[0,h-1]]) {
      const point=new T.Vector3(i/(w-1)*22-11,1.24,j/(h-1)*28-14)
      const probe=ridgeProbe(ground,trees,point,false,fast?112:256)
      for(const [k,v] of probe.entries())for(const [channel,n] of v.toArray().entries())
        assert.equal(data[4*(i+j*w+channel*h*w)+k],T.DataUtils.toHalfFloat(n))
    }
    assert.ok(data[(w-1)*4]<data[0])
    atlas.dispose()
  }
})

test('toggling diffuse bounce leaves sunlight and reflections in place',()=>{
  const scene=new T.Scene()
  const enable=lightRidge(scene,cfg,ground,[],true)
  const key=scene.children.find(l=>l.isDirectionalLight)
  const probe=scene.children.find(l=>l.isAmbientLight)
  const direct=key.intensity,ambient=probe.intensity,sky=scene.environment
  assert.ok(direct>0 && ambient>0)
  assert.ok(sky.image.data.every(v=>(v&0x7c00)!==0x7c00))
  enable(false)
  assert.equal(probe.intensity,0)
  assert.equal(key.intensity,direct)
  assert.equal(scene.environment,sky)
  enable(true)
  assert.equal(probe.intensity,ambient)
  sky.dispose()
})
