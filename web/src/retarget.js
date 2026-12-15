import * as T from 'three/webgpu'
import { vec } from './mesh.js'
import { mapJoints,regions } from './rig-map.js'
import { fitWrist,relaxGlove } from './hands.js'
import { splitSkin } from './split-skin.js'

const down=vec(0,-1,0)
const isFiniteVector=v=>[v.x,v.y,v.z].every(Number.isFinite)

// The inverse bind matrices define a common space, independent of the file's
// active animation, bone roll, mesh origins and any armature wrapper nodes.
export function retarget(meshes,options={}) {
  const bind=new Map(),bounds=new T.Box3()
  for(const mesh of meshes) {
    const {geometry,skeleton}=mesh
    const {skinIndex,skinWeight,position}=geometry.attributes
    if(!skinIndex || !skinWeight || skinIndex.count!==position.count || skinWeight.count!==position.count)
      throw Error('Missing or inconsistent joint weights on '+mesh.name)
    geometry.computeBoundingBox()
    bounds.union(geometry.boundingBox.clone().applyMatrix4(mesh.bindMatrix))
    skeleton.bones.forEach((bone,i)=>{
      const p=vec().setFromMatrixPosition(skeleton.boneInverses[i].clone().invert())
      if(bind.has(bone) && p.distanceTo(bind.get(bone))>.0001)throw Error('Inconsistent bind poses for '+bone.name)
      bind.set(bone,p)
    })
  }
  const mapping=mapJoints([...bind.keys()],options.bones)
  const pivot=id=>bind.get(mapping.joint.get(id))
  const height=bounds.max.y-bounds.min.y
  if(!(height>0 && Number.isFinite(height)))throw Error('Invalid character bounds')
  const scale=1.82/height
  const sign=pivot('UpperArm_L').x>pivot('UpperArm_R').x?1:-1
  const root=pivot('Pelvis')
  const normalize=new T.Matrix4().makeScale(sign*scale,scale,sign*scale)
    .multiply(new T.Matrix4().makeTranslation(-root.x,-bounds.min.y,-root.z))
  for(const p of bind.values())p.applyMatrix4(normalize)
  const slots=new Map(regions.map(id=>[id,{id,pivot:pivot(id),rotation:new T.Quaternion(),
    pieces:[],bounds:new T.Box3()}]))
  const inferred=[]
  const get=id=>slots.get(id)
  if(!(root.y>.5 && root.y<1.3 && pivot('Head').y>pivot('Chest').y && pivot('Chest').y>root.y))
    throw Error('Expected an upright +Y humanoid with the chest above the pelvis. Check inverse bind matrices.')
  for(const side of ['L','R']) {
    const part=id=>get(id+'_'+side)
    const shoulder=part('UpperArm'),elbow=part('Forearm'),hand=part('Hand')
    const hip=part('Thigh'),knee=part('Shin'),foot=part('Foot')
    if(!hand.pivot) {
      hand.pivot=elbow.pivot.clone().lerp(shoulder.pivot,-.8)
      inferred.push(hand.id)
    }
    if(!foot.pivot) {
      foot.pivot=knee.pivot.clone().setY(.106)
      inferred.push(foot.id)
    }
    if(knee.pivot.y>=hip.pivot.y || foot.pivot.y>=knee.pivot.y || foot.pivot.y<=0 ||
       shoulder.pivot.x*(side==='L'?1:-1)<.04)throw Error('Invalid rest pose on side '+side)
    for(const [a,b] of [[shoulder,elbow],[elbow,hand],[hip,knee],[knee,foot]]) {
      const direction=b.pivot.clone().sub(a.pivot)
      if(!isFiniteVector(direction) || direction.length()<.08 || direction.length()>.68)
        throw Error('Check joint spacing between '+a.id+' and '+b.id)
      a.rotation.setFromUnitVectors(down,direction.normalize())
      if(inferred.includes(b.id))a.tip={slot:b,axis:direction}
    }
    hand.rotation.copy(elbow.rotation)
    if(options.hands)fitWrist(elbow,hand,side==='L'?1:-1,options.hands)
  }
  for(const r of slots.values()) {
    r.bind=new T.Matrix4().makeRotationFromQuaternion(r.rotation).setPosition(r.pivot)
    r.inverse=r.bind.clone().invert()
  }
  for(const mesh of meshes)splitSkin(mesh,normalize,slots,mapping.role)
  if(options.hands) {
    relaxGlove(get('Hand_L'),1,options.hands)
    relaxGlove(get('Hand_R'),-1,options.hands)
  }
  const report={bones:mapping.names,inferred,regions:{},triangles:0}
  for(const r of slots.values()) {
    const size=r.bounds.getSize(vec())
    if(!isFiniteVector(size)||Math.min(...size.toArray())<.005)
      throw Error('No usable volume for '+r.id+'. Check the bone map and weights, or export explicit hand and foot bones.')
    r.center=r.bounds.getCenter(vec())
    r.size=size.clone().multiplyScalar(.9).max(vec(.025,.025,.025))
    const triangles=r.pieces.reduce((n,p)=>n+p.geometry.index.count/3,0)
    report.triangles+=triangles
    report.regions[r.id]={triangles,collider:r.size.toArray().map(v=>+v.toFixed(4))}
  }
  if(options.face) {
    const {eyeX,eyeY,eyeZ,piece=0}=options.face
    const source=get('Head').pieces[piece]
    if(!source)throw Error('Unknown soldier.face.piece. Choose a mesh on the head.')
    for(const s of [-1,1]) {
      if(source.geometry.boundingBox.distanceToPoint(vec(s*eyeX,eyeY,eyeZ))>.01)
        throw Error('Eye landmarks lie outside the selected head mesh')
    }
  }
  return {slots,report,scale}
}
