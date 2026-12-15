// All lengths in metres. Build small named assemblies, then merge by material.
import * as T from 'three/webgpu'
import { RoundedBoxGeometry } from 'three/addons/geometries/RoundedBoxGeometry.js'
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js'

export const vec = (x=0,y=0,z=0) => new T.Vector3(x,y,z)
export const metal = (color, metalness=.35, roughness=.56, extra={}) =>
  new T.MeshStandardMaterial({color,metalness,roughness,...extra})
export const glow = (color,strength=3) => new T.MeshStandardMaterial({color,emissive:color,emissiveIntensity:strength})
export function mesh(parent, geometry, material, pos=[0,0,0], euler=[0,0,0]) {
  const m=new T.Mesh(geometry,material)
  m.position.fromArray(pos)
  m.rotation.set(...euler)
  m.castShadow=m.receiveShadow=!material.transparent
  parent.add(m)
  return m
}
export function box(parent,m,pos,size,r=0,rotation) {
  const geo=r ? new RoundedBoxGeometry(...size,1,r) : new T.BoxGeometry(...size)
  const pitch=m.userData.tile
  if(pitch) {
    const {uv,normal}=geo.attributes
    for(let i=0;i<uv.count;i++) {
      const u= Math.abs(normal.getX(i))>.7 ? size[2] : size[0]
      const v= Math.abs(normal.getY(i))>.7 ? size[2] : size[1]
      uv.setXY(i,uv.getX(i)*u/pitch,uv.getY(i)*v/pitch)
    }
  }
  return mesh(parent,geo,m,pos,rotation)
}
export function oval(parent,m,pos,size,rotation) {
  const geo=new T.SphereGeometry(1,18,12)
  geo.scale(...size)
  return mesh(parent,geo,m,pos,rotation)
}
export function pipe(parent,m,a,b,r,segments=12) {
  const start=vec(...a),end=vec(...b)
  const len=start.distanceTo(end)
  const tube=mesh(parent,new T.CylinderGeometry(r,r,len,segments),m)
  tube.position.lerpVectors(start,end,.5)
  tube.quaternion.setFromUnitVectors(vec(0,1,0),end.sub(start).normalize())
  return tube
}
// Sections from bottom to top: height, half width, half depth, depth offset,
// optional lateral offset. A superellipse preserves bevels between facets.
export function shell(parent,mat,rings,power=.72,n=20,fold=0) {
  const pos=[],uv=[],idx=[]
  const curve=x=>Math.sign(x)*Math.pow(Math.abs(x),power)
  const height=rings.at(-1)[0]-rings[0][0]
  for(const [i,[y,w,d,z=0,x=0]] of rings.entries()) {
    for(let j=0;j<=n;j++) {
      const angle=2*Math.PI*j/n
      const f=1+fold*Math.sin(angle*5+i*2.3)*Math.cos(i*1.32)
      pos.push(x+w*curve(Math.sin(angle))*f,y,z+d*curve(Math.cos(angle))*f)
      uv.push(j/n,(y-rings[0][0])/height)
      const a=i*(n+1)+j,b=a+n+1
      if(i && j<n) idx.push(a-n-1,a-n,a,a-n,a+1,a)
    }
  }
  const high=(rings.length-1)*(n+1)
  for(let j=1;j<n-1;j++) idx.push(0,j+1,j,high,high+j,high+j+1)
  const geo=new T.BufferGeometry()
  geo.setAttribute('position',new T.Float32BufferAttribute(pos,3))
  geo.setAttribute('uv',new T.Float32BufferAttribute(uv,2))
  geo.setIndex(idx)
  geo.computeVertexNormals()
  return mesh(parent,geo,mat)
}
export function batch(group) {
  const batches=new Map()
  for(const obj of [...group.children]) {
    if(!obj.isMesh || obj.material.transparent) continue
    obj.updateMatrix()
    const g=obj.geometry.index ? obj.geometry.toNonIndexed() : obj.geometry
    g.applyMatrix4(obj.matrix)
    if(!batches.has(obj.material)) batches.set(obj.material,[])
    batches.get(obj.material).push(g)
    group.remove(obj)
    if(g!==obj.geometry) obj.geometry.dispose()
  }
  for(const [mat,geos] of batches) {
    const g=mergeGeometries(geos)
    mesh(group,g,mat)
    for(const geo of geos)geo.dispose()
  }
  return group
}
export function canvasMap(w,h,paint,linear=false) {
  const cnv=document.createElement('canvas')
  cnv.width=w;cnv.height=h
  paint(cnv.getContext('2d'),w,h)
  const texture=new T.CanvasTexture(cnv)
  if(!linear) texture.colorSpace=T.SRGBColorSpace
  texture.anisotropy=4
  return texture
}
export function label(text,color='#eee5d1',bg=null) {
  const map=canvasMap(512,160,(ctx,w,h)=>{
    if(bg){ctx.fillStyle=bg;ctx.fillRect(0,0,w,h)}
    ctx.fillStyle=color
    ctx.font='900 130px Helvetica Neue,Arial,sans-serif'
    ctx.textAlign='center';ctx.textBaseline='middle'
    ctx.fillText(text,w/2,h*.54,490)
  })
  return metal(0xffffff,.05,.72,{map,alphaTest:.38,side:T.DoubleSide,polygonOffset:true,polygonOffsetFactor:-1})
}
export function placard(parent,mat,pos,w,h,rotation) {
  const m=mesh(parent,new T.PlaneGeometry(w,h),mat,pos,rotation)
  m.castShadow=false
  return m
}
export function rng(seed) {
  return ()=>{seed=(Math.imul(1664525,seed)+1013904223)>>>0;return seed/4294967296}
}
