import * as T from 'three/webgpu'
import { cutDetail } from './cut-detail.js'
import { mesh,vec } from './mesh.js'

// Measure the actual partition in this part's local frame. Edge lengths
// weight the centre so dense UV islands don't pull it off to one side.
export function cutProfile(part,other) {
  const vertices=[],edges=[]
  const center=vec(),axis=vec(),cross=vec()
  let length=0
  for(const {geometry,seams} of part.slot?.pieces??[]) {
    const boundary=seams?.get(other.id)
    if(!boundary)continue
    const remap=new Map()
    const position=geometry.attributes.position,rest=geometry.userData.motion?.rest??position.array
    for(const id of boundary) {
      if(!remap.has(id)) {
        const point=vec().fromArray(rest,id*3)
        remap.set(id,vertices.length)
        vertices.push({geometry,id,point})
      }
      edges.push(remap.get(id))
    }
  }
  if(edges.length<6)return null
  for(let i=0;i<edges.length;i+=2) {
    const a=vertices[edges[i]].point,b=vertices[edges[i+1]].point
    const d=a.distanceTo(b)
    center.addScaledVector(a,d*.5).addScaledVector(b,d*.5)
    length+=d
  }
  if(!length)return null
  center.divideScalar(length)
  for(const v of vertices)v.point.sub(center)
  for(let i=0;i<edges.length;i+=2)
    axis.add(cross.crossVectors(vertices[edges[i]].point,vertices[edges[i+1]].point))
  const radius=Math.sqrt(axis.length()/(2*Math.PI))
  if(radius<.005)return null
  axis.normalize()
  const inverse=new T.Quaternion().setFromUnitVectors(axis,vec(0,0,1))
  for(const v of vertices)v.point.applyQuaternion(inverse)
  // The two local frames face opposite ways. Project the character's
  // bind-pose forward onto the cut so both sides agree on front and back.
  const side=part.parent===other?1:-1
  const rotation=part.slot.rotation??new T.Quaternion()
  const normal=axis.clone().applyQuaternion(rotation).multiplyScalar(side)
  const across=vec().crossVectors(normal,Math.abs(normal.z)<.95?vec(0,0,1):vec(0,1,0))
    .normalize().applyQuaternion(rotation.clone().invert()).applyQuaternion(inverse)
  return {center,axis,radius,vertices,edges,inverse,across,side,joint:side===1?part.id:other.id}
}

// Separate solid parts have no shared topology. Nest a shallow, scalloped
// patch into the end of each part, with no cylindrical wall around it.
function outline(r,phase) {
  const vertices=[],edges=[],count=47
  for(let i=0;i<count;i++) {
    const a=i*2*Math.PI/count
    const d=r*(.925+.073*Math.sin(a*3+phase)+.052*Math.cos(a*7-phase)+.031*Math.sin(a*16))
    vertices.push({point:vec(d*Math.cos(a),d*Math.sin(a)*.94,-.08*r)})
    edges.push(i,(i+1)%count)
  }
  return {vertices,edges}
}

// The outer rows inherit the exposed edge, including its depth. Fade to
// a shared interior in joint space so later rim motion cannot pull the
// folds apart from the detail rooted there.
export function cutSurface(group,mat,r,phase,profile,surface='skin',joint='') {
  const {vertices,edges,across=vec(1,0,0),side=1}=profile??outline(r,phase)
  const rows=[1,.957,.902,.826,.73,.625,.515,.401,.29,.18,.082]
  const influence=rows.map(f=>T.MathUtils.smoothstep(f,.49,1))
  const n=vertices.length,tip=rows.length*n
  const geometry=new T.BufferGeometry()
  const position=new T.BufferAttribute(new Float32Array((tip+1)*3),3)
  const color=new T.BufferAttribute(new Float32Array((tip+1)*3),3)
  const uv=new T.BufferAttribute(new Float32Array((tip+1)*2),2)
  const indices=[],shade=new T.Color()
  const plate=surface==='plate',fabric=surface==='cloth'||surface==='vest'
  const base=profile?-.098:.097
  // Keep broad, irregular lobes in the rest pose. Pigment follows the
  // raised ridges and fissures instead of assigning colours by row.
  function sample(k,x,y,z,f,weight) {
    const u=(x*across.x+y*across.y)/r,v=side*(y*across.x-x*across.y)/r
    const a=7*u+2.3*v+phase+1.24*Math.sin(5*v-phase)
    const b=8*v-1.7*u+.84*Math.sin(6*u+phase)
    const fibre=Math.sin(33*u+13*v+2*Math.cos(b)+phase)
    const lobe=.56*Math.sin(a)+.44*Math.cos(b)
    const cleft=Math.max(0,1-3.9*Math.abs(lobe+.23+.085*fibre))
    const fold=.066*lobe+.021*fibre-.072*cleft
    const lip=T.MathUtils.smoothstep(f+.047*Math.cos(a)-.028*fibre,fabric?.72:.81,.99)
    const height=base+fold+lip*(.064+.052*Math.sin(b))
    const blend=T.MathUtils.smoothstep(f,.87,1)
    position.setXYZ(k,x,y,z*weight+r*(1-blend)*height)
    uv.setXY(k,.5+u*.57,.5+v*.57)
    const tint=plate?(lip>.53?0x75828b:0x313039):
      fabric && lip>.33?(surface==='vest'?0x625746:0x69453c):
      lobe>.53?0xb75045:lobe<-.25?0x62101e:0x942029
    shade.setHex(tint).multiplyScalar((.96+.31*lobe+.21*fibre)*(1-.79*cleft)*(1-.53*blend))
    color.setXYZ(k,shade.r,shade.g,shade.b)
  }
  let clearance=1
  for(let i=0;i<n;i++) {
    const {x,y,z}=vertices[i].point
    clearance=Math.min(clearance,Math.hypot(x,y)/r)
    for(let j=0;j<rows.length;j++) {
      const f=rows[j]
      sample(j*n+i,x*f,y*f,z,f,influence[j])
    }
  }
  sample(tip,0,0,0,0,0)
  for(let i=0;i<edges.length;i+=2) {
    let a=edges[i],b=edges[i+1]
    for(let j=1;j<rows.length;j++) {
      indices.push(a,b,a+n,b,b+n,a+n)
      a+=n;b+=n
    }
    indices.push(a,b,tip)
  }
  geometry.setAttribute('position',position)
  geometry.setAttribute('color',color)
  geometry.setAttribute('uv',uv)
  geometry.setIndex(indices)
  geometry.computeVertexNormals()
  const obj=mesh(group,geometry,mat)
  cutDetail(group,mat,r,base,phase,surface,joint,across,side,clearance)
  if(!profile)return
  obj.frustumCulled=false
  const original=position.array.slice(),delta=vec()
  group.userData.follow=()=>{
    let moved=false
    for(let i=0;i<n;i++) {
      const {geometry:source,id,point}=vertices[i]
      delta.fromBufferAttribute(source.attributes.position,id).sub(profile.center).applyQuaternion(profile.inverse)
      if(Math.abs(position.getX(i)-delta.x)+Math.abs(position.getY(i)-delta.y)+
        Math.abs(position.getZ(i)-delta.z)<.000001)continue
      moved=true
      delta.sub(point)
      for(let j=0;j<rows.length;j++) {
        const k=j*n+i,f=influence[j]
        position.setXYZ(k,original[k*3]+delta.x*f,original[k*3+1]+delta.y*f,original[k*3+2]+delta.z*f)
      }
    }
    if(moved) {
      position.needsUpdate=true
      geometry.computeVertexNormals()
    }
  }
}
