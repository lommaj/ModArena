import { test } from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import foundry from '../public/mods/foundry.json' with {type:'json'}
import { hall } from '../src/hall.js'
import { withCanvas } from './canvas.js'

function build(lighting) {
  const scene=new T.Scene(),walls=[]
  const m=new Proxy({},{get:(target,key)=>target[key]??=new T.MeshStandardMaterial()})
  const cfg={...foundry,lighting}
  const update=withCanvas(()=>hall(scene,m,cfg,(...box)=>walls.push(box)))
  update(1)
  const lights=scene.children.filter(o=>o.isLight)
  return {scene,walls,lights,sun:lights.find(o=>o.isDirectionalLight),
    sky:lights.find(o=>o.isHemisphereLight)}
}

test('night changes the light while retaining daylight collisions and light budget',()=>{
  const lighting={...foundry.lighting}
  delete lighting.night
  const day=build(lighting),off=build({...lighting,night:false}),night=build({...lighting,night:true})
  assert.deepEqual(day.walls,night.walls)
  assert.equal(day.sun.intensity,lighting.sun)
  assert.deepEqual(day.scene.background,off.scene.background)
  assert.deepEqual(day.sun.color,off.sun.color)
  assert.ok(day.sun.color.r>day.sun.color.b)
  assert.ok(night.sun.color.b>night.sun.color.r)
  assert.ok(night.sun.intensity<day.sun.intensity)
  assert.notDeepEqual(night.scene.fog.color,day.scene.fog.color)
  assert.equal(night.lights.length,day.lights.length)
  assert.deepEqual(night.lights.filter(l=>l.castShadow),[night.sun])
  assert.deepEqual(night.sun.shadow.mapSize,day.sun.shadow.mapSize)
})

test('night respects disabled sky, moon and a custom mist density',()=>{
  const lighting={...foundry.lighting,night:true,sun:0,ambient:0,mist:.034}
  const {scene,sun,sky}=build(lighting)
  assert.equal(scene.fog.density,lighting.mist)
  assert.equal(sun.intensity,0)
  assert.equal(sky.intensity,0)
  assert.equal(scene.environmentIntensity,0)
})
