import test from 'node:test'
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import * as T from 'three/webgpu'
import config from '../public/mods/foundry.json' with {type:'json'}
import vega from '../public/characters/vega.json' with {type:'json'}
import { withCanvas } from './canvas.js'
import { vec,metal } from '../src/mesh.js'
import { parseCharacter } from '../src/glb.js'
import { retarget } from '../src/retarget.js'
import { buildSoldier } from '../src/soldier.js'
import { traces } from '../src/traces.js'
import { opening } from '../src/wounds.js'

test('both sides agree in the bind plane of all fourteen Vega joints and release their meshes on reset',async()=>{
  const {soldier}=vega
  const b=await readFile(new URL('../public/models/'+soldier.model,import.meta.url))
  const meshes=await parseCharacter(b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength),{geometryOnly:true})
  const scene=new T.Scene(),cfg={...config,soldier}
  const m=new Proxy({},{get(obj,key){return obj[key]??=metal(0xffffff)}})
  const rig=withCanvas(()=>buildSoldier(scene,m,cfg,[],retarget(meshes,soldier)))
  const effects=withCanvas(()=>traces(scene,rig,m,[],cfg,()=>config.modes.arena))
  let disposed=0
  function projected(part) {
    const cap=part.node.children.find(c=>c.userData.follow)
    assert.equal(cap.children.length,2)
    for(const mesh of cap.children) {
      assert.equal(mesh.material,m.cut)
      const g=mesh.geometry,release=g.dispose.bind(g)
      g.dispose=()=>{disposed++;release()}
    }
    const {position}=cap.children[1].geometry.attributes
    assert.ok(position.count<256)
    cap.updateMatrixWorld(true)
    return Array.from({length:position.count},(_,i)=>
      vec(position.getX(i),position.getY(i),0).applyMatrix4(cap.matrix).applyMatrix4(part.slot.bind))
  }
  for(const p of rig.parts) {
    if(!p.parent)continue
    effects.open(p)
    const a=projected(p),b=projected(p.parent)
    assert.equal(a.length,b.length)
    assert.ok(a.every((point,i)=>point.distanceTo(b[i])<.00001),p.id)
    effects.clear()
  }
  assert.equal(disposed,14*2*2)
})

test('closed kit openings use different silhouettes for joint types and exposed armor',()=>{
  const m={cut:metal(0xffffff)},r=.061
  function build(joint,surface='cloth',seed=.08) {
    const cap=opening(m,()=>seed,r,surface,null,joint)
    const [patch,detail]=cap.children
    const {position,color}=detail.geometry.attributes
    for(let i=0;i<position.count;i++)
      assert.ok(Math.hypot(position.getX(i),position.getY(i))<.75*r)
    assert.ok(position.array.every(Number.isFinite))
    return {shape:position.array,pigment:color.array,face:patch.geometry.attributes.color.array}
  }
  const forearm=build('Forearm_L')
  assert.deepEqual(build('Forearm_L','cloth',.72),forearm)
  assert.notDeepEqual(build('Shin_R').shape,forearm.shape)
  assert.notDeepEqual(build('UpperArm_L').shape,forearm.shape)
  assert.notDeepEqual(build('Forearm_L','skin').face,forearm.face)
  assert.notDeepEqual(build('Forearm_L','plate').pigment,forearm.pigment)
  assert.notDeepEqual(build('Head').shape,build('Chest').shape)
})
