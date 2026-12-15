import test from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import { ridgeProbe,lightRidge } from '../src/ridge-light.js'
import cfg from '../public/mods/foundry.json' with {type:'json'}

const ground=()=>0

test('the ridge probe responds to the sky and nearby canopy',()=>{
  const sample=(night,trees=[])=>ridgeProbe(ground,trees,new T.Vector3(0,1,0),night,384).sh.coefficients
  const open=sample(false),night=sample(true)
  const shaded=sample(false,[{x:2,z:0,y:0,height:7,radius:2}])
  for(const result of [open,night,shaded]) {
    assert.equal(result.length,9)
    assert.ok(result.every(v=>v.toArray().every(Number.isFinite)))
  }
  assert.ok(open[0].length()>night[0].length())
  assert.ok(open[0].length()>shaded[0].length())
})

test('toggling diffuse bounce leaves sunlight and reflections in place',()=>{
  const scene=new T.Scene()
  const enable=lightRidge(scene,cfg,ground,[],true)
  const key=scene.children.find(l=>l.isDirectionalLight)
  const probe=scene.children.find(l=>l.isLightProbe)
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
