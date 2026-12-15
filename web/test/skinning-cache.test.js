import { test } from 'node:test'
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import * as T from 'three/webgpu'
import cfg from '../public/mods/foundry.json' with {type:'json'}
import vega from '../public/characters/vega.json' with {type:'json'}
import { withCanvas } from './canvas.js'
import { parseCharacter } from '../src/glb.js'
import { retarget } from '../src/retarget.js'
import { buildSoldier } from '../src/soldier.js'
import { tissue } from '../src/tissue.js'
import { vec } from '../src/mesh.js'

async function setup() {
  const {soldier}=vega
  const b=await readFile(new URL('../public/models/'+soldier.model,import.meta.url))
  const model=retarget(await parseCharacter(b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength),{geometryOnly:true}),soldier)
  return withCanvas(()=>buildSoldier(new T.Scene(),{},{...cfg,soldier},[],model))
}

// Compare the cached pose to a forced fresh blend, including picking bounds.
function snapshot(g) {
  return [g.attributes.position.array.slice(),g.attributes.normal.array.slice(),
    g.boundingBox.clone(),g.boundingSphere.clone()]
}

test('a frozen imported rig leaves vertex buffers untouched until a link changes',async()=>{
  const rig=await setup()
  const arrays=rig.parts.flatMap(p=>p.meshes.flatMap(o=>[o.geometry.attributes.position,o.geometry.attributes.normal]))
  const versions=()=>arrays.map(a=>a.version)
  const hand=rig.limbs[0].wrist,g=hand.meshes[0].geometry
  hand.node.rotation.x=.23
  rig.bend()
  const start=versions(),attached=snapshot(g)
  for(let i=0;i<12;i++)rig.bend()
  assert.deepEqual(versions(),start)

  // Connectivity can change without a single transform changing.
  hand.cut=true
  rig.bend()
  const detached=snapshot(g)
  assert.notDeepEqual(detached[0],attached[0])
  assert.notDeepEqual(detached[1],attached[1])
  const stamp=g.attributes.position.version
  hand.node.rotation.y+=.38
  rig.bend()
  assert.equal(g.attributes.position.version,stamp)
  assert.deepEqual(snapshot(g),detached)
  hand.cut=false
  rig.bend()
  const rejoined=snapshot(g)
  assert.notDeepEqual(rejoined[0],detached[0])
  g.attributes.position.needsUpdate=true
  rig.bend()
  assert.deepEqual(snapshot(g),rejoined)
  hand.node.rotation.y-=.38
  rig.bend()
  assert.deepEqual(snapshot(g),attached)
})

test('weighted facial expressions, damage and restore invalidate only the affected piece',async()=>{
  const rig=await setup(),skin=tissue(rig)
  const head=rig.head,g=head.meshes[0].geometry
  const foot=rig.limbs[0].ankle.meshes[0].geometry.attributes.position
  const face=rig.motion.face
  rig.bend()
  const initial=snapshot(g),v=foot.version,blink=face.blink
  face.blink=1
  rig.bend()
  const closed=snapshot(g)
  assert.notDeepEqual(initial[0],closed[0])
  const pos=g.attributes.position,stamp=pos.version
  face.gaze+=.1
  rig.bend()
  assert.equal(pos.version,stamp)
  assert.deepEqual(snapshot(g),closed)

  const {eyeX,eyeY,eyeZ}=vega.soldier.face
  skin.damage(head,vec(eyeX,eyeY,eyeZ),vec(0,0,1),.025,false)
  rig.bend()
  const damaged=snapshot(g),wounded=pos.version
  assert.notDeepEqual(damaged[0],closed[0])
  rig.bend()
  assert.equal(pos.version,wounded)
  assert.deepEqual(snapshot(g),damaged)
  pos.needsUpdate=true
  rig.bend()
  assert.deepEqual(snapshot(g),damaged)
  skin.restore()
  rig.bend()
  assert.deepEqual(snapshot(g),closed)
  face.blink=blink
  rig.bend()
  assert.deepEqual(snapshot(g),initial)
  assert.equal(foot.version,v)
})
