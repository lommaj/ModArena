// Reproducible browser-side reference asset. Run in the dev preview console
// with (await import('/tools/kestrel.js')).download() to save the source GLB.
import * as T from 'three/webgpu'
import { GLTFExporter } from 'three/addons/exporters/GLTFExporter.js'
import { mergeGeometries,mergeVertices } from 'three/addons/utils/BufferGeometryUtils.js'
import { buildSoldier } from '../src/soldier.js'
import { loadMaterials } from '../src/materials.js'
import { box,pipe,shell,metal } from '../src/mesh.js'

function equipment(rig,m) {
  const head=rig.head.node,chest=rig.chest.node
  const wool=metal('#2b3235',.02,.95),rib=metal('#353c3d',.02,.96)
  wool.userData.detail=rib.userData.detail='weave'
  // Compress the hair underneath the knit shell.
  const face=m.head.scene.getObjectByProperty('isMesh',true).material
  const pos=rig.head.meshes.find(o=>o.material===face).geometry.attributes.position
  for(let i=0;i<pos.count;i++) {
    const y=pos.getY(i),t=T.MathUtils.smoothstep(y,.17,.217)
    pos.setXYZ(i,pos.getX(i)*(1-.19*t),y-.009*t,pos.getZ(i)*(1-.24*t))
  }
  // Soft watch cap with a rolled rib-knit cuff and a folded signal tab.
  shell(head,wool,[[.178,.085,.098,.01],[.19,.09,.1,.009],
    [.218,.089,.101,.008],[.229,.09,.101,.007],[.235,.088,.099,.006],
    [.248,.083,.094,.003],[.261,.076,.09,.002],[.271,.066,.084,-.002],
    [.283,.052,.067,-.009],[.29,.032,.045,-.017],[.292,.013,.021,-.024],
    [.291,.002,.009,-.026]],1,64,.01)
  shell(head,rib,[[.18,.086,.098,.012],[.184,.092,.102,.012],
    [.212,.094,.104,.01],[.217,.092,.104,.01],[.22,.088,.102,.01]],1,72)
  for(let i=0;i<116;i++) {
    const a=i*2*Math.PI/116,x=Math.sin(a),z=Math.cos(a)
    pipe(head,wool,[x*.092,.185,z*.102+.012],[x*.094,.212,z*.104+.01],.00088,5)
  }
  box(head,m.orange,[-.055,.2,.097],[.019,.028,.005],.002,[0,-.62,0])
  box(head,m.black,[-.057,.2,.1],[.009,.014,.003],.001,[0,-.62,0])
  const harness=metal('#66543d',.04,.83)
  for(const s of [-1,1]) {
    box(chest,harness,[s*.137,.347,.115],[.046,.14,.022],.008,[-.51,0,-.108*s])
    for(let i=0;i<3;i++)
      box(chest,m.black,[s*.137,.342+i*.012,.126-i*.006],[.051,.006,.008],.002,[-.51,0,-.108*s])
  }
  // Separate phone-sized zip pouch on the left side of the chest.
  box(chest,m.suit,[.092,.223,.172],[.079,.105,.018],.009)
  box(chest,m.webbing,[.092,.231,.183],[.071,.071,.012],.006)
  for(let j=0;j<2;j++)box(chest,harness,[.092,.215+.026*j,.192],[.067,.013,.009],.002)
  pipe(chest,m.black,[.063,.253,.19],[.055,.232,.202],.003)
}

export async function kestrel() {
  const cfg=await (await fetch('/mods/foundry.json')).json()
  cfg.bay='09'
  Object.assign(cfg.soldier,{shell:'#414d4c',undersuit:'#242c2f',accent:'#ef6628'})
  const scene=new T.Scene(),m=await loadMaterials(scene,cfg)
  m.cloth.color.set('#424748')
  m.webbing.color.set('#343638')
  const rig=buildSoldier(scene,m,cfg)
  for(const p of rig.parts)p.node.quaternion.identity()
  rig.bend()
  equipment(rig,m)
  scene.updateMatrixWorld(true)
  const parts=rig.parts,ids=['Hips','Spine','Head']
  for(const side of ['Right','Left'])
    for(const segment of ['Arm','ForeArm','Hand','UpLeg','Leg','Foot'])ids.push(side+segment)
  const source=new T.Scene(),bones=[]
  for(const [i,p] of parts.entries()) {
    const bone=new T.Bone()
    bone.name='mixamorig'+ids[i]
    bone.position.copy(p.node.position)
    const parent=p.parent?bones[parts.indexOf(p.parent)]:source
    parent.add(bone)
    bones.push(bone)
  }
  source.updateMatrixWorld(true)
  const skeleton=new T.Skeleton(bones)
  const byMaterial=new Map()
  for(const [i,part] of parts.entries())for(const obj of part.node.children) {
    if(!obj.isMesh || obj.material.transparent)continue
    const geo=obj.geometry.index?obj.geometry.toNonIndexed():obj.geometry.clone()
    const pos=geo.attributes.position
    const joints=new Uint16Array(pos.count*4),weights=new Float32Array(pos.count*4)
    const arm=ids[i].endsWith('Arm')
    const lower=ids[i].endsWith('ForeArm')
    for(let k=0;k<pos.count;k++) {
      let blend=0,other=0
      if(arm && obj.material===m.skin) {
        const d=lower?-pos.getY(k):pos.getY(k)+.316
        blend=.5*(1-T.MathUtils.smoothstep(d,0,.066))
        other=i+(lower?-1:1)
      }
      if(ids[i].endsWith('UpLeg'))blend=.49*T.MathUtils.smoothstep(pos.getY(k),-.122,-.018)
      joints[k*4]=i
      joints[k*4+1]=other
      weights[k*4]=1-blend
      weights[k*4+1]=blend
    }
    geo.setAttribute('skinIndex',new T.Uint16BufferAttribute(joints,4))
    geo.setAttribute('skinWeight',new T.Float32BufferAttribute(weights,4))
    geo.applyMatrix4(obj.matrixWorld)
    if(!byMaterial.has(obj.material))byMaterial.set(obj.material,[])
    byMaterial.get(obj.material).push(geo)
  }
  const face=m.head.scene.getObjectByProperty('isMesh',true).material
  for(const [mat,geos] of byMaterial) {
    const material=mat.clone()
    if(mat===face)material.userData.reconFaceScale=rig.head.scale.y
    if(mat.normalMap===m.grain)material.userData.detail='pores'
    if(mat.normalMap===m.suit.normalMap)material.userData.detail='weave'
    if(mat.map===m.skin.map || mat.map===m.suit.map)material.map=null
    if(mat!==face)material.normalMap=material.roughnessMap=material.metalnessMap=null
    const geometry=mergeVertices(mergeGeometries(geos),.000001)
    const mesh=new T.SkinnedMesh(geometry,material)
    mesh.bind(skeleton,new T.Matrix4())
    source.add(mesh)
  }
  return new GLTFExporter().parseAsync(source,{binary:true,maxTextureSize:1024})
}

export async function download() {
  const link=document.createElement('a')
  link.href=URL.createObjectURL(new Blob([await kestrel()],{type:'model/gltf-binary'}))
  link.download='kestrel.glb'
  link.click()
  setTimeout(()=>URL.revokeObjectURL(link.href),1000)
}
