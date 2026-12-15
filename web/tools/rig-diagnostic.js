import { readFile } from 'node:fs/promises'
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js'
import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import foundry from '../public/mods/foundry.json' with {type:'json'}
import { characterProblems, problems, STEP } from '../src/config.js'
import { vec, metal } from '../src/mesh.js'
import { parseCharacter } from '../src/glb.js'
import { retarget } from '../src/retarget.js'
import { regions } from '../src/rig-map.js'
import { buildSoldier } from '../src/soldier.js'
import { ragdoll } from '../src/ragdoll.js'
import { traces } from '../src/traces.js'
import { cutProfile } from '../src/cut-surface.js'
import { withCanvas } from '../test/canvas.js'
import { checkHandoff } from '../test/handoff.js'

// Called only after profile validation restricts imported models to local filenames.
async function bytes(name) {
  const buf=await readFile(new URL('../public/models/'+name,import.meta.url))
  return buf.buffer.slice(buf.byteOffset,buf.byteOffset+buf.byteLength)
}

async function build(scene,cfg,materials) {
  const {soldier}=cfg
  let model
  if(soldier.kit==='imported') {
    const meshes=await parseCharacter(await bytes(soldier.model),{geometryOnly:true})
    model=retarget(meshes,soldier)
  } else if(soldier.kit==='recon') {
    // Recon uses a static head. Preserve its actual mesh, skip image decoding.
    const loader=new GLTFLoader()
    loader.register(parser=>({name:'GeometryOnly',beforeRoot(){parser.json.materials=[{}]}}))
    materials.head=await loader.parseAsync(await bytes('recon.glb'),'')
  }
  const rig=withCanvas(()=>buildSoldier(scene,materials,cfg,[],model))
  return {rig,mapping:model?.report}
}

function seam(p) {
  const a=cutProfile(p,p.parent),b=cutProfile(p.parent,p)
  if(!a && !b)return 'fallback'
  if(!a || !b || a.edges.length!==b.edges.length || !(Math.abs(a.radius-b.radius)<.0001) ||
    !(a.center.clone().applyMatrix4(p.slot.bind).distanceTo(b.center.clone().applyMatrix4(p.parent.slot.bind))<.0001) ||
    !(a.axis.clone().applyQuaternion(p.slot.rotation).dot(b.axis.clone().applyQuaternion(p.parent.slot.rotation))<-.999))
    throw Error('The two cut profiles do not match in the bind pose')
  return 'shared'
}

function exercise(scene,world,cfg,rig,materials,report) {
  const doll=ragdoll(scene,world,rig,cfg.damage.breakAfter)
  const fx=withCanvas(()=>traces(scene,rig,materials,[],cfg,()=>cfg.modes.arena))
  const children=rig.parts.map(p=>p.node.children.length)
  checkHandoff(rig,doll)
  report.handoff=true

  const start=vec(...cfg.subject)
  function run(parts) {
    for(const part of parts) {
      // Isolated trials exercise the mod threshold. Chain trials mirror Shift-click,
      // avoiding multiple impulses in one frame on bodies already in motion.
      const force=parts.length>1
      const hit=()=>doll.impact(part,vec(0,0,-1),part.node.getWorldPosition(vec()),force)
      if(!force)for(let i=1;i<cfg.damage.breakAfter;i++)if(hit())throw Error(part.id+' broke early')
      if(!hit() || !part.cut || !part.body || part.joint)throw Error(part.id+' did not detach')
      fx.open(part)
      for(let i=0;i<8;i++)doll.step()
    }
    // Activate the remaining tree, including any previously detached descendants.
    doll.fall()
    if(world.bodies.len()!==rig.parts.length || world.impulseJoints.len()!==rig.parts.length-1-parts.length)
      throw Error('Unexpected body or joint count after collapse')
    for(let i=0;i<1/STEP;i++) {
      doll.step()
      for(const {id,node} of rig.parts) {
        // Allow ample travel past the floor contact while catching runaway bodies.
        if(!(node.position.distanceTo(start)<12 && Math.abs(node.quaternion.lengthSq()-1)<.001))
          throw Error(id+' unstable transform at tick '+(i+1))
      }
    }
    rig.bend()
    fx.draw()
    scene.traverse(obj=>{
      if(obj.isMesh && !obj.geometry.attributes.position.array.every(Number.isFinite))
        throw Error((obj.userData.part?.id??'Mesh')+' has non-finite vertices')
    })
    doll.reset()
    fx.clear()
    if(world.bodies.len() || world.impulseJoints.len() || world.colliders.len()!==1 || doll.pending.length)
      throw Error('Physics resources remained after reset')
    for(const [i,p] of rig.parts.entries()) {
      if(p.body || p.joint || p.cut || p.hits || p.node.parent!==(p.parent?.node??scene) ||
        p.node.children.length!==children[i])throw Error(p.id+' did not reset')
    }
    report.resets++
  }
  for(const p of rig.parts)if(p.parent) {
    report.stage='regions.'+p.id+'.isolated'
    run([p])
    report.regions[p.id].isolated=true
  }
  report.stage='chain'
  const {shoulder,elbow,wrist,hip,knee}=rig.limbs[0]
  const chain=[shoulder,elbow,wrist,hip,knee,rig.chest,rig.head]
  run(chain)
  report.chain=chain.map(p=>p.id)
}

export async function checkRig(data) {
  const character=data?.kind==='character'
  const errors=character?characterProblems(data):problems(data)
  const report={valid:false,errors,warnings:[]}
  if(errors.length)return report
  const cfg=character?{...foundry,soldier:data.soldier}:data
  const {name,kit}=cfg.soldier
  Object.assign(report,{name,kit,regions:{},seams:{shared:0,fallback:0},handoff:false,resets:0,chain:[]})
  let world
  try {
    report.stage=kit==='imported'?'soldier.model':'soldier.kit'
    const scene=new T.Scene()
    const materials=new Proxy({},{get:(o,key)=>o[key]??=metal(0xffffff)})
    const {rig,mapping}=await build(scene,cfg,materials)
    for(const id of regions) {
      report.stage='regions.'+id
      const p=rig.parts.find(p=>p.id===id)
      if(!p?.meshes.length || !p.size.toArray().every(n=>Number.isFinite(n)&&n>0))
        throw Error('Missing mesh or invalid collider')
      const entry=report.regions[id]={parent:p.parent?.id??null,bone:mapping?.bones[id],
        joint:!p.parent?'root':p.limits?'hinge':'ball',meshes:p.meshes.length}
      if(mapping?.inferred.includes(id))
        report.warnings.push({field:'soldier.bones.'+id,message:'Inferred joint position'})
      if(!p.parent)continue
      report.stage+='.seam'
      entry.seam=seam(p)
      report.seams[entry.seam]++
      if(mapping && entry.seam==='fallback')
        report.warnings.push({field:report.stage,message:'No shared edge. Using a fallback patch.'})
    }
    report.stage='handoff'
    await R.init()
    world=new R.World(vec(0,-cfg.damage.gravity,0))
    world.timestep=STEP
    world.createCollider(R.ColliderDesc.cuboid(20,.2,20).setTranslation(0,-.2,0))
    exercise(scene,world,cfg,rig,materials,report)
    report.valid=true
  } catch({message}) {
    let field=report.stage
    if(field==='soldier.model') {
      if(/bone/i.test(message)) {
        const id=regions.find(id=>message.endsWith(' for '+id))
        field=id?'soldier.bones.'+id:'soldier.bones'
      }
      if(/landmarks|soldier.face/.test(message))field=message.includes('soldier.face.piece')?'soldier.face.piece':'soldier.face'
    }
    errors.push({field,message})
  } finally {
    world?.free()
    delete report.stage
  }
  return report
}
