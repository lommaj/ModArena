import * as T from 'three/webgpu'
import { vec } from './mesh.js'

// Work in joint-local space. Duplicate vertices in a triangle soup receive the
// same displacement, so bevels and UV seams don't come apart as the rim recedes.
export function tissue(rig) {
  // Prepare the colored vertex layout once so an impact doesn't change the
  // shader and buffer layout of a live mesh during the frame.
  const materials=new Map(),originalColors=new Map(),tinted=new Set()
  for(const p of rig.parts) {
    if(p.surface==='plate')continue
    for(const obj of p.meshes) {
      const geo=obj.geometry
      if(geo.attributes.color)originalColors.set(geo,geo.attributes.color.array.slice())
      else geo.setAttribute('color',new T.BufferAttribute(new Float32Array(geo.attributes.position.count*3).fill(1),3))
      if(!materials.has(obj.material)) {
        const mat=obj.material.clone()
        mat.vertexColors=true
        materials.set(obj.material,mat)
      }
      obj.material=materials.get(obj.material)
    }
  }
  const changed=new Map()
  const d=vec()
  function damage(part,origin,axis,r,cut) {
    if(part.surface==='plate')return
    for(const obj of part.meshes) {
      const geo=obj.geometry,pos=geo.attributes.position
      const radius=cut?r*1.36:r
      const colors=geo.attributes.color
      for(let i=0;i<pos.count;i++) {
        d.fromBufferAttribute(pos,i).sub(origin)
        if(d.lengthSq()>radius*radius)continue
        if(!changed.has(obj)) {
          changed.set(obj,geo.userData.motion?.rest||pos.array.slice())
        }
        const depth=axis.dot(d)
        const radial=Math.sqrt(Math.max(0,d.lengthSq()-depth*depth))
        const noise=Math.sin(d.x*231+d.z*149)*Math.cos(d.y*171+d.z*84)
        const proximity=cut?Math.max(radial/radius,Math.abs(depth)/(.66*r)):d.length()/radius
        const mix=T.MathUtils.smoothstep(1-proximity+.1*noise,0,.45)
        const blood=mix*(.95+.05*noise)
        colors.setXYZ(i,colors.getX(i)*(1-.68*blood),colors.getY(i)*(1-.985*blood),colors.getZ(i)*(1-.973*blood))
        const recess=cut?r*(.075+.055*noise):r*.22
        const amount=recess*mix*(1-T.MathUtils.smoothstep(radial,.86*r,1.35*r))
        const shift=geo.userData.motion?.offset
        if(shift) {
          shift[3*i]-=axis.x*amount
          shift[3*i+1]-=axis.y*amount
          shift[3*i+2]-=axis.z*amount
        }
        pos.setXYZ(i,pos.getX(i)-axis.x*amount,pos.getY(i)-axis.y*amount,pos.getZ(i)-axis.z*amount)
      }
      if(changed.has(obj)) {
        tinted.add(geo)
        colors.needsUpdate=pos.needsUpdate=true
        geo.computeBoundingSphere()
      }
    }
  }
  // The imported contour is already open. Tint only its edge vertices and
  // let the original material and interpolated colours soften the transition.
  function edge(profile) {
    for(const {geometry,id,point} of profile.vertices) {
      const colors=geometry.attributes.color
      if(!colors)continue
      tinted.add(geometry)
      const dark=.22+.11*Math.sin(point.x*347+point.y*173+point.z*233)
      colors.setXYZ(id,colors.getX(id)*dark,colors.getY(id)*.018,colors.getZ(id)*.024)
      colors.needsUpdate=true
    }
  }
  function restore() {
    for(const [obj,saved] of changed) {
      const geo=obj.geometry
      geo.userData.motion?.offset.fill(0)
      geo.attributes.position.array.set(saved)
      geo.attributes.position.needsUpdate=true
      geo.computeBoundingSphere()
    }
    for(const geo of tinted) {
      if(originalColors.has(geo))geo.attributes.color.array.set(originalColors.get(geo))
      else geo.attributes.color.array.fill(1)
      geo.attributes.color.needsUpdate=true
    }
    tinted.clear()
    changed.clear()
  }
  return {damage,edge,restore}
}
