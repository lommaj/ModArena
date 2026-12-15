import * as T from 'three/webgpu'
import { vec } from './mesh.js'

// Keep each triangle exactly once. Vertices along a partition are duplicated,
// with their original weights, so either side can later move independently.
export function splitSkin(mesh,normalize,slots,role) {
  const src=mesh.geometry
  const {position,skinWeight,skinIndex}=src.attributes
  const groups=[...slots.values()],n=groups.length
  if(!Number.isInteger((src.index?.count??position.count)/3))throw Error('Incomplete triangle on '+mesh.name)
  const targets=mesh.skeleton.bones.map(b=>slots.get(role.get(b)))
  const transform=normalize.clone().multiply(mesh.bindMatrix)
  const weights=new Float32Array(position.count*n)
  const v=vec(),points=new Map(),weld=new Uint32Array(position.count)
  for(let i=0;i<position.count;i++) {
    v.fromBufferAttribute(position,i).applyMatrix4(transform)
    // UV islands can duplicate positions. Weld for adjacency only, leaving
    // the rendered attributes and weights separate on each side.
    // Pack 17 bits per axis in normalized metres (0.05 mm precision).
    // Keep an exact key for unusually wide meshes outside that range.
    const key=Math.max(Math.abs(v.x),Math.abs(v.y),Math.abs(v.z))<3
      ?(Math.round(v.x*20000)*131072+Math.round(v.y*20000))*131072+Math.round(v.z*20000)
      :v.x+','+v.y+','+v.z
    if(!points.has(key))points.set(key,i)
    weld[i]=points.get(key)
    let total=0
    for(let j=0;j<4;j++) {
      const w=skinWeight.getComponent(i,j)
      if(w===0)continue
      const b=skinIndex.getComponent(i,j),slot=targets[b]
      if(!slot)throw Error('Unmapped joint '+(mesh.skeleton.bones[b]?.name??b)+' on '+mesh.name)
      if(w<0||!Number.isFinite(w))throw Error('Invalid skin weights on '+mesh.name)
      // A 12-bone Godot rig includes gloves and boots in the forearm/shin.
      // Blend a short band across each inferred wrist or ankle.
      let end=0
      if(slot.tip) {
        const {axis,slot:tip}=slot.tip
        end=w*T.MathUtils.smoothstep(v.dot(axis)-tip.pivot.dot(axis),-.035,.035)
        weights[i*n+groups.indexOf(tip)]+=end
      }
      weights[i*n+groups.indexOf(slot)]+=w-end
      total+=w
    }
    if(!total)throw Error('Unweighted vertex on '+mesh.name)
    for(let k=0;k<n;k++)weights[i*n+k]/=total
  }
  const buckets=groups.map(()=>[])
  // Only vertices owned by two or more of the 15 regions can be on a cut.
  // Pair their directed edges across the two output meshes at import time.
  const owners=new Uint16Array(position.count),pending=new Map()
  const count=src.index?.count??position.count
  const at=i=>src.index?src.index.getX(i):i
  for(let i=0;i<count;i+=3) {
    const a=at(i),b=at(i+1),c=at(i+2)
    if(Math.max(a,b,c)>=position.count)throw Error('Vertex index out of bounds on '+mesh.name)
    let best=-1,score=0
    for(let k=0;k<n;k++) {
      const w=weights[a*n+k]+weights[b*n+k]+weights[c*n+k]
      if(w>score){best=k;score=w}
    }
    if(best<0)throw Error('Invalid triangle in '+mesh.name)
    buckets[best].push(a,b,c)
    const bit=1<<best
    owners[weld[a]]|=bit;owners[weld[b]]|=bit;owners[weld[c]]|=bit
  }
  // A continuous garment may join the two thighs at the inseam. Give
  // the pelvis the triangles touching that junction, so each leg has a
  // closed boundary against its parent even if the other leg stays on.
  const pelvis=groups.indexOf(slots.get('Pelvis'))
  const thighs=['Thigh_L','Thigh_R'].map(id=>groups.indexOf(slots.get(id)))
  const pair=(1<<thighs[0])|(1<<thighs[1])
  const shared=i=>(owners[weld[i]]&pair)===pair
  for(const k of thighs) {
    const indices=buckets[k]
    let keep=0
    for(let i=0;i<indices.length;i+=3) {
      const a=indices[i],b=indices[i+1],c=indices[i+2]
      if(shared(a)||shared(b)||shared(c)) {
        buckets[pelvis].push(a,b,c)
        owners[weld[a]]|=1<<pelvis;owners[weld[b]]|=1<<pelvis;owners[weld[c]]|=1<<pelvis
      } else {
        indices[keep++]=a;indices[keep++]=b;indices[keep++]=c
      }
    }
    indices.length=keep
  }
  if(!src.attributes.normal)src.computeVertexNormals()
  for(const [k,indices] of buckets.entries()) {
    if(!indices.length)continue
    const slot=groups[k],remap=new Map(),ids=[]
    const geometry=new T.BufferGeometry()
    geometry.setIndex(indices.map(i=>{
      if(!remap.has(i)){remap.set(i,ids.length);ids.push(i)}
      return remap.get(i)
    }))
    for(const key of ['position','normal','uv','uv1','uv2','uv3','color']) {
      const attr=src.attributes[key]
      if(!attr)continue
      const data=new Float32Array(ids.length*attr.itemSize)
      for(const [i,id] of ids.entries())for(let j=0;j<attr.itemSize;j++)
        data[i*attr.itemSize+j]=attr.getComponent(id,j)
      geometry.setAttribute(key,new T.BufferAttribute(data,attr.itemSize))
    }
    geometry.applyMatrix4(slot.inverse.clone().multiply(transform))
    geometry.computeBoundingBox()
    slot.bounds.union(geometry.boundingBox)
    const links=[]
    for(let other=0;other<n;other++) {
      if(other===k)continue
      const affected=[]
      for(let i=0;i<ids.length;i++) {
        const w=weights[ids[i]*n+other]
        if(w>0)affected.push(i,w)
      }
      if(affected.length)links.push({target:groups[other],affected:new Float32Array(affected)})
    }
    const seams=new Map()
    const edge=(a,b)=>{
      const u=weld[a],v=weld[b]
      if(u===v || !(owners[u]&owners[v]&~(1<<k)))return
      const key=Math.min(u,v)*position.count+Math.max(u,v)
      const other=pending.get(key)
      if(!other) {
        pending.set(key,{slot,seams,a:remap.get(a),b:remap.get(b)})
        return
      }
      pending.delete(key)
      if(other.slot===slot)return
      if(!seams.has(other.slot.id))seams.set(other.slot.id,[])
      if(!other.seams.has(slot.id))other.seams.set(slot.id,[])
      // Reverse the exposed edge so a closing face points out of its owner.
      seams.get(other.slot.id).push(remap.get(b),remap.get(a))
      other.seams.get(slot.id).push(other.b,other.a)
    }
    for(let i=0;i<indices.length;i+=3) {
      const a=indices[i],b=indices[i+1],c=indices[i+2]
      edge(a,b);edge(b,c);edge(c,a)
    }
    slot.pieces.push({geometry,material:mesh.material,links,seams})
  }
}

// In owner-local coordinates the owner's contribution is the rest vertex.
// Add weighted deltas for other joints only while both regions are connected.
function component(p) {
  while(p.parent && !p.cut)p=p.parent
  return p
}

function animatePiece(owner,{geometry,links}) {
  const {position,normal}=geometry.attributes
  const rest=position.array.slice(),normals=normal.array.slice()
  const offset=new Float32Array(rest.length)
  const motion=geometry.userData.motion={rest,offset}
  const relative=new T.Matrix4(),inv=new T.Matrix4()
  const sphere=geometry.boundingSphere??=new T.Sphere()
  const box=geometry.boundingBox
  let normalVersion
  for(const link of links) {
    link.bind=link.target.inverse.clone().multiply(owner.bind)
    link.transform=new T.Matrix4()
    link.connected=false
  }
  return face=>{
    const p=owner.part,root=component(p)
    // Damage and restore write both the offset and the position attribute.
    // Keep the buffers untouched when the entire local blend is unchanged.
    let changed=position.version!==motion.positionVersion || normal.version!==normalVersion || motion.faceChanged?.(face)
    inv.copy(p.node.matrixWorld).invert()
    for(const link of links) {
      const part=link.target.part
      const connected=component(part)===root
      if(connected!==link.connected)changed=true
      link.connected=connected
      if(!connected)continue
      relative.multiplyMatrices(inv,part.node.matrixWorld).multiply(link.bind)
      if(!relative.equals(link.transform)) {
        link.transform.copy(relative)
        changed=true
      }
    }
    if(!changed)return
    const a=position.array,b=normal.array
    for(let i=0;i<a.length;i++)a[i]=rest[i]+offset[i]
    b.set(normals)
    for(const {affected,connected,transform} of links) {
      if(!connected)continue
      // All runtime joint transforms are rigid. Positions and normals share
      // the linear delta R - I, with translation applied only to positions.
      const e=transform.elements,xx=e[0]-1,yy=e[5]-1,zz=e[10]-1
      for(let j=0;j<affected.length;j+=2) {
        const i=affected[j]*3,w=affected[j+1]
        const x=rest[i],y=rest[i+1],z=rest[i+2]
        const nx=normals[i],ny=normals[i+1],nz=normals[i+2]
        a[i]+=w*(xx*x+e[4]*y+e[8]*z+e[12])
        a[i+1]+=w*(e[1]*x+yy*y+e[9]*z+e[13])
        a[i+2]+=w*(e[2]*x+e[6]*y+zz*z+e[14])
        b[i]+=w*(xx*nx+e[4]*ny+e[8]*nz)
        b[i+1]+=w*(e[1]*nx+yy*ny+e[9]*nz)
        b[i+2]+=w*(e[2]*nx+e[6]*ny+zz*nz)
      }
    }
    position.needsUpdate=normal.needsUpdate=true
    motion.positionVersion=position.version
    normalVersion=normal.version
    // One scan of the updated buffer bounds both picking and frustum culling.
    let lx=Infinity,ly=Infinity,lz=Infinity,hx=-Infinity,hy=-Infinity,hz=-Infinity
    for(let i=0;i<a.length;i+=3) {
      lx=Math.min(lx,a[i]);hx=Math.max(hx,a[i])
      ly=Math.min(ly,a[i+1]);hy=Math.max(hy,a[i+1])
      lz=Math.min(lz,a[i+2]);hz=Math.max(hz,a[i+2])
    }
    box.min.set(lx,ly,lz)
    box.max.set(hx,hy,hz)
    box.getBoundingSphere(sphere)
  }
}

export function importedMotion(slots) {
  const updates=[]
  for(const slot of slots.values())for(const piece of slot.pieces)
    if(piece.links.length)updates.push(animatePiece(slot,piece))
  return face=>{
    for(const {part} of slots.values())if(!part.parent || part.body)part.node.updateMatrixWorld(true)
    for(const update of updates)update(face)
  }
}
