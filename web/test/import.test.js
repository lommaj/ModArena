import { test } from 'node:test'
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import config from '../public/mods/foundry.json' with {type:'json'}
import { checkHandoff } from './handoff.js'
import { withCanvas } from './canvas.js'
import vega from '../public/characters/vega.json' with {type:'json'}
import profile from '../public/characters/kestrel.json' with {type:'json'}
import { characterProblems,problems,STEP } from '../src/config.js'
import { parseCharacter } from '../src/glb.js'
import { retarget } from '../src/retarget.js'
import { buildSoldier } from '../src/soldier.js'
import { ragdoll } from '../src/ragdoll.js'
import { cutProfile } from '../src/cut-surface.js'
import { traces } from '../src/traces.js'
import { tissue } from '../src/tissue.js'
import { mesh,metal,vec } from '../src/mesh.js'

await R.init()
async function readModel(filename) {
  const b=await readFile(new URL('../public/models/'+filename,import.meta.url))
  return parseCharacter(b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength),{geometryOnly:true})
}

test('a skinned GLB retains every triangle, plants both soles and detaches without stretching',async()=>{
  const meshes=await readModel(profile.soldier.model)
  const sourceTriangles=meshes.reduce((n,m)=>n+m.geometry.index.count/3,0)
  const model=retarget(meshes)
  assert.deepEqual(model.report.inferred,[])
  assert.equal(model.report.triangles,sourceTriangles)
  assert.equal(model.report.bones.UpperArm_L,'mixamorigLeftArm')
  const scene=new T.Scene()
  const rig=buildSoldier(scene,{}, {...config,soldier:profile.soldier},[],model)
  assert.equal(rig.parts.length,15)
  const world=new R.World(vec(0,-9.81,0))
  world.timestep=STEP
  world.createCollider(R.ColliderDesc.cuboid(6,.2,6).setTranslation(0,-.2,0))
  const body=ragdoll(scene,world,rig,2)
  const skin=tissue(rig)
  const advance=(ticks,pacing=false)=>{
    for(let i=0;i<ticks;i++){
      rig.motion.update(STEP,null,pacing)
      if(!rig.hips.body)body.sample(STEP)
      body.step()
    }
    rig.bend()
  }
  const {elbow,shoulder,wrist}=rig.limbs[0]
  const geo=elbow.slot.pieces.find(p=>p.links.length).geometry
  const pos=geo.attributes.position
  advance(42,true)
  advance(130)
  for(const {ankle} of rig.limbs)
    assert.ok(Math.abs(new T.Box3().setFromObject(ankle.node,true).min.y)<.001)
  const before=pos.array.slice()
  elbow.node.rotation.x=-1.41
  rig.bend()
  assert.notDeepEqual(pos.array,before)
  // At the common ring the two material islands must still meet in world space.
  function ring(part,y) {
    const g=part.slot.pieces.find(p=>p.links.length).geometry
    const vertices=[]
    for(let i=0;i<g.attributes.position.count;i++) {
      if(Math.abs(g.userData.motion.rest[3*i+1]-y)<.0001)
        vertices.push(part.node.localToWorld(vec().fromBufferAttribute(g.attributes.position,i)))
    }
    return vertices
  }
  const a=ring(shoulder,elbow.offset.y),b=ring(elbow,0)
  assert.ok(a.length>=48 && b.length>=48)
  assert.ok(a.every(p=>b.some(q=>p.distanceTo(q)<.0001)))
  skin.damage(elbow,vec(),vec(0,1,0),.06,true)
  assert.ok(body.impact(elbow,vec(0,0,-1),elbow.node.getWorldPosition(vec()),true))
  advance(32)
  assert.ok(wrist.body && !shoulder.body)
  const detached=pos.array.slice()
  assert.notDeepEqual(detached,geo.userData.motion.rest)
  advance(25)
  assert.deepEqual(pos.array,detached)
  body.fall()
  advance(128)
  assert.equal(world.bodies.len(),15)
  for(const p of rig.parts)assert.ok(p.node.position.toArray().every(Number.isFinite))
  body.reset()
  skin.restore()
  advance(0)
  assert.equal(world.bodies.len(),0)
  assert.equal(elbow.node.parent,shoulder.node)
  assert.ok(geo.userData.motion.offset.every(v=>v===0))
  world.free()
})

test('an alternate skeleton supports explicit names, inherited weights and inferred wrists and ankles',async()=>{
  const meshes=await readModel(profile.soldier.model)
  for(const bone of meshes[0].skeleton.bones) {
    if(/Hand|Foot/.test(bone.name))bone.userData.name='Helper'+bone.name
    if(bone.name.endsWith('Head'))bone.userData.name='Skull'
  }
  assert.throws(()=>retarget(meshes),/Missing bones: Head/)
  const {report}=retarget(meshes,{bones:{Head:'Skull'}})
  assert.equal(report.bones.Head,'Skull')
  assert.deepEqual(report.inferred.sort(),['Foot_L','Foot_R','Hand_L','Hand_R'])
  for(const {triangles,collider} of Object.values(report.regions)) {
    assert.ok(triangles>0)
    assert.ok(collider.every(v=>v>0 && Number.isFinite(v)))
  }
})

test('import rejects unrigged assets, external resources and invalid profiles',async()=>{
  await assert.rejects(readModel('recon.glb'),/No skin/)
  const json=new TextEncoder().encode(JSON.stringify({buffers:[{uri:'external.bin'}]}))
  const data=new ArrayBuffer(20+json.length),view=new DataView(data)
  ;[0x46546c67,2,data.byteLength,json.length,0x4e4f534a].forEach((n,i)=>view.setUint32(i*4,n,true))
  new Uint8Array(data,20).set(json)
  await assert.rejects(parseCharacter(data),/Embed all/)
  assert.deepEqual(characterProblems(profile),[])
  const invalid=structuredClone(profile)
  Object.assign(invalid.soldier,{model:'../test.glb',bones:{Finger:'finger'},surfaces:{Head:'glass'}})
  assert.deepEqual(characterProblems(invalid).map(e=>e.field),['soldier.model','soldier.bones.Finger','soldier.surfaces.Head'])
})

test('reset restores an imported material’s original vertex colors',()=>{
  const g=new T.PlaneGeometry(.04,.04)
  g.setAttribute('color',new T.Float32BufferAttribute(new Float32Array(16).fill(.45),4))
  const original=g.attributes.color.array.slice()
  const p={surface:'cloth',meshes:[mesh(new T.Group(),g,metal(0xffffff))]}
  const skin=tissue({parts:[p]})
  skin.damage(p,vec(),vec(0,0,1),.06,false)
  assert.notDeepEqual(g.attributes.color.array,original)
  skin.restore()
  assert.deepEqual(g.attributes.color.array,original)
})

test('Vega maps a descending spine and preserves facial movement over skinning and damage',async()=>{
  const {soldier}=vega
  assert.deepEqual(characterProblems(vega),[])
  const model=retarget(await readModel(soldier.model),soldier)
  assert.deepEqual(model.report.inferred,[])
  assert.equal(model.report.bones.Chest,'Spine02')
  const rig=withCanvas(()=>buildSoldier(new T.Scene(),{},{...config,soldier},[],model))
  assert.ok(rig.limbs.every(l=>l.clearance>0 && l.clearance<=.16))
  const skin=tissue(rig)
  const head=rig.head
  assert.equal(head.node.children.length,head.meshes.length+2)
  const geo=head.meshes[0].geometry
  assert.ok(head.slot.pieces[0].links.some(l=>l.target===rig.chest.slot))
  const {position}=geo.attributes
  rig.bend()
  const rest=position.array.slice()
  rig.motion.face.blink=1
  rig.bend()
  assert.ok(position.array.some((v,i)=>i%3===1 && Math.abs(v-rest[i])>.002))
  rig.motion.face.blink=0
  rig.bend()
  assert.deepEqual(position.array,rest)
  const {eyeX,eyeY,eyeZ}=soldier.face
  skin.damage(head,vec(eyeX,eyeY,eyeZ),vec(0,0,1),.025,false)
  rig.motion.face.blink=1
  rig.bend()
  const hurt=position.array.slice()
  rig.bend()
  assert.deepEqual(position.array,hurt,'a frame must not accumulate old expressions')
  rig.motion.face.blink=0
  rig.bend()
  assert.ok(position.array.some((v,i)=>i%3===2 && v<rest[i]-.001))
  skin.restore()
  rig.bend()
  assert.deepEqual(position.array,rest)
  for(let i=0;i<90;i++)rig.motion.update(STEP,vec(1,1.6,3),true)
  rig.bend()
  for(const p of rig.parts)for(const {geometry} of p.meshes) {
    const pos=geometry.attributes.position
    for(let i=0;i<pos.count;i+=37) {
      const point=vec().fromBufferAttribute(pos,i)
      assert.ok(geometry.boundingSphere.containsPoint(point))
    }
  }
})

test('character profiles reject invalid facial landmarks',()=>{
  const copy=structuredClone(vega)
  Object.assign(copy.soldier.face,{mouthY:.094,eyeX:0,piece:-1,unknown:5})
  assert.deepEqual(characterProblems(copy).map(e=>e.field),[
    'soldier.face.eyeX','soldier.face.mouthY','soldier.face.piece','soldier.face.unknown'
  ])
  const procedural=structuredClone(config)
  procedural.soldier.face=vega.soldier.face
  assert.deepEqual(problems(procedural).map(e=>e.field),['soldier.face'])
})

test('Vega releases to physics without snapping off-axis joints or repelling a glove from the vest',async()=>{
  const {soldier}=vega
  const model=retarget(await readModel(soldier.model),soldier)
  const scene=new T.Scene()
  const rig=withCanvas(()=>buildSoldier(scene,{},{...config,soldier},[],model))
  const world=new R.World(vec(0,-9.81,0))
  world.timestep=STEP
  world.createCollider(R.ColliderDesc.cuboid(11,.2,14).setTranslation(0,-.2,0))
  checkHandoff(rig,ragdoll(scene,world,rig,2))
  world.free()
})

test('Vega rolls both palms inward, curls the fingers and keeps each cuff joined in motion',async()=>{
  const {soldier}=vega
  const meshes=await readModel(soldier.model)
  const raw=retarget(meshes)
  const fit=retarget(meshes,soldier)
  assert.equal(fit.report.triangles,raw.report.triangles)
  for(const s of [-1,1]) {
    const id=s===1?'Hand_L':'Hand_R',flat=raw.slots.get(id),hand=fit.slots.get(id)
    const roll=hand.rotation.clone().invert().multiply(flat.rotation)
    const angle=T.MathUtils.degToRad(soldier.hands.palmAngle)
    const palm=vec(-s*Math.sin(angle),0,Math.cos(angle)).applyQuaternion(roll)
    assert.ok(s*palm.x<-.95)
    const before=flat.pieces[0].geometry.attributes.position
    const {position,normal}=hand.pieces[0].geometry.attributes
    let tips=0
    for(let i=0;i<position.count;i++) {
      const p=vec().fromBufferAttribute(before,i).applyQuaternion(roll)
      const q=vec().fromBufferAttribute(position,i)
      assert.ok(hand.bounds.containsPoint(q))
      assert.ok(Math.abs(vec().fromBufferAttribute(normal,i).length()-1)<.001)
      if(p.y>-.04)assert.ok(p.distanceTo(q)<.00001)
      if(p.y<-.158) {
        assert.ok(s*(p.x-q.x)>.02 && q.y>p.y)
        tips++
      }
    }
    assert.ok(tips>100)
  }
  const rig=withCanvas(()=>buildSoldier(new T.Scene(),{},{...config,soldier},[],fit))
  for(let i=0;i<40;i++)rig.motion.update(STEP,null,true)
  rig.bend()
  // Duplicated boundary vertices must still coincide after arm swing.
  function points(part) {
    const pos=part.meshes[0].geometry.attributes.position
    return new Set(Array.from({length:pos.count},(_,i)=>
      vec().fromBufferAttribute(pos,i).applyMatrix4(part.node.matrixWorld)
        .toArray().map(v=>Math.round(v*10000)).join(',')))
  }
  for(const {wrist,elbow} of rig.limbs) {
    const cuff=points(elbow)
    assert.ok([...points(wrist)].filter(p=>cuff.has(p)).length>50)
  }
})

test('hand fitting is opt-in for imported models and enforces calibration ranges',()=>{
  const copy=structuredClone(vega)
  copy.soldier.hands={palmAngle:-200,turn:101,curl:1.2,tilt:0}
  assert.deepEqual(characterProblems(copy).map(e=>e.field),[
    'soldier.hands.palmAngle','soldier.hands.turn','soldier.hands.curl','soldier.hands.tilt'
  ])
  const procedural=structuredClone(config)
  procedural.soldier.hands=vega.soldier.hands
  assert.deepEqual(problems(procedural).map(e=>e.field),['soldier.hands'])
})

test('Vega has matching closed contours on both sides of all fourteen joints',async()=>{
  const {soldier}=vega
  const meshes=await readModel(soldier.model)
  const model=retarget(meshes,soldier)
  assert.equal(model.report.triangles,meshes.reduce((n,m)=>n+m.geometry.index.count/3,0))
  const rig=withCanvas(()=>buildSoldier(new T.Scene(),{},{...config,soldier},[],model))
  for(const p of rig.parts) {
    if(!p.parent)continue
    const a=cutProfile(p,p.parent),b=cutProfile(p.parent,p)
    assert.ok(a && b,p.id)
    assert.equal(a.edges.length,b.edges.length)
    assert.ok(Math.abs(a.radius-b.radius)<.0001,p.id)
    const center=a.center.clone().applyMatrix4(p.slot.bind)
    assert.ok(center.distanceTo(b.center.clone().applyMatrix4(p.parent.slot.bind))<.0001)
    const normal=a.axis.clone().applyQuaternion(p.slot.rotation)
    assert.ok(normal.dot(b.axis.clone().applyQuaternion(p.parent.slot.rotation))<-.999)
    // UV duplicates may have different vertex indices at the same location.
    const counts=new Map()
    for(const i of a.edges) {
      const key=a.vertices[i].point.toArray().map(n=>Math.round(n*1e5)).join(',')
      counts.set(key,(counts.get(key)||0)+1)
    }
    assert.ok([...counts.values()].every(n=>n===2),p.id+' has an open or branching edge')
  }
  const neck=cutProfile(rig.head,rig.chest)
  assert.ok(neck.radius>.06 && neck.radius<.08)
  assert.ok(neck.radius<rig.head.size.x*.36,'the neck must not be helmet-sized')
})

test('a separated edge follows later deformation without repainting the whole region, then resets',async()=>{
  const {soldier}=vega
  const scene=new T.Scene(),cfg={...config,soldier}
  const model=retarget(await readModel(soldier.model),soldier)
  const m=new Proxy({},{get(obj,key){return obj[key]??=metal(0xffffff)}})
  const rig=withCanvas(()=>buildSoldier(scene,m,cfg,[],model))
  const effects=withCanvas(()=>traces(scene,rig,m,[],cfg,()=>config.modes.arena))
  const head=rig.head,profile=cutProfile(head,rig.chest)
  const geo=head.meshes[0].geometry,colors=geo.attributes.color
  const original=colors.array.slice()
  const surface=p=>p.node.children.find(c=>c.userData.follow)
  head.cut=true
  effects.open(head)
  rig.bend()
  effects.draw(0)
  const closure=surface(head)
  assert.ok(closure && surface(rig.chest))
  const mesh=closure.children.find(o=>o.material===m.cut)
  const pos=mesh.geometry.attributes.position
  const rim=new Set(profile.vertices.map(v=>v.id))
  for(let i=0;i<colors.count;i++) {
    if(rim.has(i))assert.ok(colors.getY(i)<.05)
    else assert.equal(colors.getY(i),original[3*i+1])
  }
  function checkEdge() {
    closure.updateMatrixWorld(true)
    for(const [i,{id}] of profile.vertices.entries()) {
      const projected=vec().fromBufferAttribute(pos,i).applyMatrix4(closure.matrix)
      assert.ok(projected.distanceTo(vec().fromBufferAttribute(geo.attributes.position,id))<.00001)
    }
  }
  checkEdge()
  const before=pos.array.slice()
  const hit=profile.vertices[0]
  const point=head.node.localToWorld(vec().fromBufferAttribute(geo.attributes.position,hit.id))
  const normal=profile.axis.clone().transformDirection(head.node.matrixWorld)
  head.hits=2
  withCanvas(()=>effects.mark(head,point,normal,head.meshes[0]))
  rig.bend()
  effects.draw(STEP)
  checkEdge()
  assert.notDeepEqual(pos.array,before)
  effects.clear()
  assert.deepEqual(colors.array,original)
  assert.ok(!surface(head) && !surface(rig.chest))
})
