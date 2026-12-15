import * as T from 'three/webgpu'
import { vec } from './mesh.js'

// The reference meshes have already been batched in joint-local coordinates.
// Copy only intersecting triangles and keep their source indices. This binds a
// wound to all later face, muscle, cloth and cut displacements without recasting.
export function patchGeometry(source,point,axis,gravity,size,spread=false) {
  const up=gravity.clone().negate().addScaledVector(axis,gravity.dot(axis))
  if(up.lengthSq()<.0001)up.set(1,0,0).projectOnPlane(axis)
  if(up.lengthSq()<.0001)up.set(0,0,1).projectOnPlane(axis)
  up.normalize()
  const right=vec().crossVectors(up,axis).normalize()
  const pos=source.attributes.position,srcNormal=source.attributes.normal
  const vertices=[],uv=[],a=vec(),b=vec(),c=vec(),normal=vec(),ac=vec()
  const count=source.index?.count??pos.count
  const id=i=>source.index?source.index.getX(i):i
  for(let i=0;i<count;i+=3) {
    const ia=id(i),ib=id(i+1),ic=id(i+2)
    a.fromBufferAttribute(pos,ia).sub(point)
    b.fromBufferAttribute(pos,ib).sub(point)
    c.fromBufferAttribute(pos,ic).sub(point)
    if(normal.subVectors(b,a).cross(ac.subVectors(c,a)).dot(axis)<=0)continue
    if(Math.min(Math.abs(a.dot(axis)),Math.abs(b.dot(axis)),Math.abs(c.dot(axis)))>size*.32)continue
    const u=a.dot(right)/size+.5,v=a.dot(up)/size+.598
    const u1=b.dot(right)/size+.5,v1=b.dot(up)/size+.598
    const u2=c.dot(right)/size+.5,v2=c.dot(up)/size+.598
    if(Math.min(u,u1,u2)>1||Math.max(u,u1,u2)<0||Math.min(v,v1,v2)>1||Math.max(v,v1,v2)<0)continue
    vertices.push(ia,ib,ic)
    uv.push(u,v,u1,v1,u2,v2)
  }
  if(!vertices.length)return null
  const geometry=new T.BufferGeometry()
  const xyz=new T.BufferAttribute(new Float32Array(vertices.length*3),3)
  const n=new T.BufferAttribute(new Float32Array(vertices.length*3),3)
  const tc=new T.Float32BufferAttribute(uv,2)
  geometry.setAttribute('position',xyz)
  geometry.setAttribute('normal',n)
  geometry.setAttribute('uv',tc)
  let time=spread?0:4
  function update(dt) {
    if(time<4) {
      time+=dt
      const wet=1+.6*Math.exp(-time*2.2)
      for(let k=0;k<vertices.length;k++)tc.setXY(k,.5+(uv[k*2]-.5)*wet,.598+(uv[k*2+1]-.598)*wet)
      tc.needsUpdate=true
    }
    for(let k=0;k<vertices.length;k++) {
      const j=vertices[k]
      xyz.copyAt(k,pos,j)
      n.copyAt(k,srcNormal,j)
    }
    xyz.needsUpdate=n.needsUpdate=true
  }
  update(0)
  return {geometry,update}
}
