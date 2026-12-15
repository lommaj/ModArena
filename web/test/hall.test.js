import { test } from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import cfg from '../public/mods/foundry.json' with {type:'json'}
import { hall } from '../src/hall.js'
import { withCanvas } from './canvas.js'

test('rotors turn behind fixed guards, outside both walkable end walls',()=>{
  const scene=new T.Scene(),walls=[]
  const m=new Proxy({},{get:(target,key)=>target[key]??=new T.MeshStandardMaterial()})
  const update=withCanvas(()=>hall(scene,m,cfg,(...box)=>walls.push(box)))
  const rotors=scene.children.filter(o=>o.name==='Turbine rotor')
  assert.equal(rotors.length,2)
  assert.equal(rotors[0].geometry,rotors[1].geometry)
  const guards=()=>{
    scene.updateMatrixWorld(true)
    return rotors.map(rotor=>{
      const {x,y,z}=rotor.position,s=Math.sign(z)
      const ray=new T.Raycaster(new T.Vector3(x+1.44,y,s*12),new T.Vector3(0,0,s))
      const hit=ray.intersectObjects(scene.children,true).find(h=>h.object.isMesh)
      assert.equal(hit.object.material,m.black)
      return hit.distance
    })
  }
  const initial=guards()
  update(.5)
  assert.deepEqual(guards(),initial)
  for(const rotor of rotors) {
    assert.ok(Math.abs(rotor.rotation.z)>.01)
    const {position:p}=rotor.geometry.attributes
    const z=rotor.position.z
    assert.ok(walls.some(([x,y,wz])=>x===0&&y===4.65&&wz===Math.sign(z)*14.2))
    for(let i=0;i<p.count;i++)assert.ok(Math.abs(z+p.getZ(i))>14)
  }
  update(0)
  for(const rotor of rotors)assert.equal(Math.abs(rotor.rotation.z),0)
})
