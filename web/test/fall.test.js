import { test } from 'node:test'
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import config from '../public/mods/foundry.json' with {type:'json'}
import vega from '../public/characters/vega.json' with {type:'json'}
import { withCanvas } from './canvas.js'
import { STEP } from '../src/config.js'
import { vec,metal } from '../src/mesh.js'
import { buildSoldier } from '../src/soldier.js'
import { ragdoll } from '../src/ragdoll.js'
import { parseCharacter } from '../src/glb.js'
import { retarget } from '../src/retarget.js'

await R.init()

async function fixture(soldier=config.soldier) {
  const scene=new T.Scene(),world=new R.World(vec(0,-9.81,0))
  world.timestep=STEP
  world.createCollider(R.ColliderDesc.cuboid(11,.2,14).setTranslation(0,-.2,0))
  const face=new T.Mesh(new T.SphereGeometry(.59,18,14),metal(0xffffff))
  const materials=new Proxy({head:{scene:face}},{get(obj,key){return obj[key]??=metal(0xededed)}})
  let model
  if(soldier.model) {
    const b=await readFile(new URL('../public/models/'+soldier.model,import.meta.url))
    model=retarget(await parseCharacter(b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength),{geometryOnly:true}))
  }
  const rig=withCanvas(()=>buildSoldier(scene,materials,{...config,soldier},[],model))
  return {rig,world,doll:ragdoll(scene,world,rig,2)}
}

test('the shoulders can swing during a fall without twisting through a half turn',async()=>{
  for(const soldier of [config.soldier,vega.soldier]) {
    const {rig,world,doll}=await fixture(soldier)
    const q=new T.Quaternion()
    for(const ticks of [0,42]) {
      doll.reset()
      for(let i=0;i<ticks;i++) {
        rig.motion.update(STEP,vec(0,1.65,3),true)
        doll.sample(STEP)
      }
      doll.fall(ticks?vec(-.45,0,.89):vec(0,0,-1))
      let twist=0,swing=0
      for(let i=0;i<5/STEP;i++) {
        doll.step()
        for(const {shoulder} of rig.limbs) {
          q.copy(rig.chest.node.quaternion).invert().multiply(shoulder.node.quaternion)
          twist=Math.max(twist,2*Math.atan2(Math.abs(q.y),Math.abs(q.w)))
          swing=Math.max(swing,2*Math.asin(Math.hypot(q.x,q.z)))
        }
      }
      assert.ok(twist<2.1,'excessive shoulder twist '+twist)
      assert.ok(swing>.4 && swing<2.65,'shoulder swing '+swing)
      assert.ok(rig.chest.node.position.y<.4)
      for(const {shoulder} of rig.limbs) {
        assert.ok(vec().copy(shoulder.body.linvel()).length()<.05)
        assert.ok(vec().copy(shoulder.body.angvel()).length()<.2)
      }
    }
    world.free()
  }
})

test('a shoulder released mid-fall no longer exchanges torque with the torso',async()=>{
  const {rig,doll,world}=await fixture()
  const {shoulder}=rig.limbs[0]
  doll.fall()
  for(let i=0;i<28;i++)doll.step()
  const body=shoulder.body
  assert.ok(doll.impact(shoulder,vec(0,0,-1),shoulder.node.position,true))
  assert.equal(shoulder.body,body)
  assert.equal(shoulder.joint,null)
  const before=body.angvel()
  doll.sync()
  assert.deepEqual(body.angvel(),before)
  for(let i=0;i<300;i++)doll.step()
  assert.ok(shoulder.node.position.y<.45)
  doll.reset()
  assert.equal(shoulder.node.parent,rig.chest.node)
  assert.equal(world.impulseJoints.len(),0)
  world.free()
})
