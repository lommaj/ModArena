import { test } from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import { lineup, targetIndex } from '../src/squad.js'
import { kitMaterials } from '../src/materials.js'
import { vec, metal } from '../src/mesh.js'
import { problems, STEP } from '../src/config.js'
import { contacts, floorType } from '../src/contacts.js'
import { physicsStep, ragdoll } from '../src/ragdoll.js'
import cfg from '../public/mods/foundry.json' with {type:'json'}

await R.init()
const profile=id=>({soldier:{name:id}})

test('solo does not load squad assets and the primary stays in the middle',async()=>{
  const calls=[]
  const load=id=>{calls.push(id);return profile(id)}
  assert.deepEqual(await lineup(cfg,false,null,load),[cfg])
  assert.deepEqual(calls,[])
  const configs=await lineup(cfg,true,null,load)
  assert.deepEqual(calls,['vega','sentinel'])
  assert.deepEqual(configs.map(c=>c.soldier.name),['vega','Rook','sentinel'])
  assert.deepEqual(configs.map(c=>c.subject),[[-1.55,0,-.32],[0,0,0],[1.55,0,-.32]])
  assert.equal(cfg.animation.stepWidth,.265)
  assert.ok(configs.every(c=>c.animation.stepWidth*6+2*.46<1.55))
  for(const id of cfg.squad) {
    const group=await lineup({...cfg,...profile(id)},true,id,load)
    assert.equal(group[1].soldier.name,id)
    assert.equal(new Set(group.map(c=>c.soldier.name)).size,3)
  }
})

test('custom lineups validate IDs, preserve subject offsets and respect disabled sidesteps',async()=>{
  for(const squad of [false,[],['a','a','b'],['a',null,'b'],['a','../b','c'],['a','b','c','d']]) {
    assert.ok(problems({...cfg,squad}).some(p=>p.field==='squad'))
  }
  const mod={...cfg,subject:[2,0,1],squad:['atlas','rook','kestrel'],animation:{stepWidth:0}}
  assert.deepEqual(problems(mod),[])
  const group=await lineup(mod,true,null,profile)
  assert.deepEqual(group.map(c=>c.soldier.name),['atlas','Rook','kestrel'])
  assert.equal(group[0].animation.stepWidth,0)
  assert.equal(group[2].subject[0],3.55)
})

test('kit dyes and hit ownership stay separate for repeated character types',()=>{
  const m={}
  for(const key of ['armor','olive','suit','orange','visor'])m[key]=metal(0xffffff)
  const dyed=kitMaterials(m,cfg.soldier)
  assert.equal(dyed.armor.color.getHexString(),cfg.soldier.shell.slice(1))
  assert.equal(dyed.visor.emissive.getHexString(),cfg.soldier.visor.slice(1))
  assert.equal(m.armor.color.getHexString(),'ffffff')
  const scene=new T.Scene()
  const group=[0,1,2].map(i=>{
    const mesh=new T.Mesh(new T.BoxGeometry(.5,.5,.5))
    const part={id:'Chest',meshes:[mesh],hits:0}
    mesh.userData.part=part
    mesh.position.x=i
    scene.add(mesh)
    return {rig:{parts:[part]}}
  })
  const {meshes,owner}=targetIndex(group)
  scene.updateMatrixWorld()
  const ray=new T.Raycaster(vec(2,0,1),vec(0,0,-1))
  const hit=ray.intersectObjects(meshes,false)[0]
  assert.equal(owner(hit),group[2])
  scene.attach(hit.object)
  hit.object.userData.part.hits++
  assert.deepEqual(group.map(s=>s.rig.parts[0].hits),[0,0,1])
})

test('three collapsing rigs use a single clock and reset independently',()=>{
  const scene=new T.Scene(),world=new R.World(vec(0,-9.81,0))
  world.timestep=STEP
  const members=[-1,0,1].map(x=>{
    const joint=(parent,offset)=>({parent,node:new T.Group(),center:vec(),offset,size:vec(.2,.2,.2),mass:3})
    const hips=joint(null,vec(x,2,0)),chest=joint(hips,vec(0,.35,0))
    const rig={hips,chest,parts:[hips,chest],legs:[],pose(){}}
    return {rig,doll:ragdoll(scene,world,rig,2)}
  })
  const step=physicsStep(world,members.map(s=>s.doll))
  for(const {doll} of members)doll.fall()
  for(let tick=0;tick<32;tick++)step()
  for(const {rig} of members) {
    assert.ok(Math.abs(rig.hips.node.position.y-(2-.5*9.81*.25**2))<.025)
    assert.equal(rig.hips.node.position.y,rig.hips.body.translation().y)
  }
  members[1].doll.reset()
  assert.equal(world.bodies.len(),4)
  step()
  assert.equal(members[1].rig.hips.node.position.y,2)
  for(const {doll} of members)doll.reset()
  assert.equal(world.bodies.len(),0)
  world.free()
})

test('player sounds require ground contact and character sounds require a lifted boot or hard landing',()=>{
  assert.equal(floorType(vec(-3.52,0,7)),'metal')
  assert.equal(floorType(vec(8,1,3)),'metal')
  assert.equal(floorType(vec(8,0,6)),'concrete')
  const steps=[],lands=[]
  const sound={step:(p,s,m)=>steps.push(m),land:(p,s)=>lands.push(s),reset(){}}
  const ankle={node:new T.Group()},hips={mass:11}
  const rig={parts:[hips],hips,limbs:[{ankle}],soles:[.12]}
  const events=contacts(sound,[{rig}])
  for(let i=0;i<100;i++)events.player([0,1,0,5,-6,0,0,0])
  assert.deepEqual(steps,[])
  for(let i=0;i<40;i++)events.player([0,0,0,5,0,0,1,0])
  assert.deepEqual(steps,['concrete'])
  assert.deepEqual(lands,[6])
  for(const height of [.12,.15,.14,.121,.12]) {
    ankle.node.position.set(3.52,height,0)
    ankle.node.updateMatrixWorld()
    events.characters()
  }
  assert.deepEqual(steps,['concrete','metal'])
  for(const y of [-1,-3,-4,0,0]) {
    hips.node=ankle.node
    hips.body={linvel:()=>({y})}
    events.characters()
  }
  assert.deepEqual(lands,[6,4])
  events.reset()
})

test('overlap protection for one rig never suppresses contact with its neighbour',()=>{
  const scene=new T.Scene(),world=new R.World(vec())
  world.timestep=STEP
  function actor(x) {
    const joint=(parent,dx)=>({parent,node:new T.Group(),center:vec(),offset:vec(dx,1,0),size:vec(.2,.2,.2),mass:2,side:0})
    const hips=joint(null,x),chest=joint(hips,.12)
    chest.offset.y=0
    const doll=ragdoll(scene,world,{hips,chest,parts:[hips,chest],legs:[],pose(){}},2)
    doll.impact(chest,vec(0,0,-1),chest.node.getWorldPosition(vec()),true)
    return {doll,hips:hips.body.collider(0),chest:chest.body.collider(0)}
  }
  const a=actor(0),b=actor(.28)
  physicsStep(world,[a.doll,b.doll])()
  const touches=(p,q)=>{
    let touching=false
    world.contactPair(p,q,manifold=>{if(manifold.numContacts())touching=true})
    return touching
  }
  assert.equal(touches(a.hips,a.chest),false)
  assert.equal(touches(b.hips,b.chest),false)
  assert.equal(touches(a.chest,b.hips),true)
  world.free()
})
