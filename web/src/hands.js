import * as T from 'three/webgpu'
import { vec } from './mesh.js'

const up=vec(0,1,0)
const {smoothstep,degToRad}=T.MathUtils

// Adjust the rest frames, so animation and physics agree about the wrist.
// Share the roll with the forearm to avoid twisting just the glove cuff.
export function fitWrist(elbow,hand,side,{turn}) {
  const roll=new T.Quaternion()
  elbow.rotation.multiply(roll.setFromAxisAngle(up,side*degToRad(turn)*.34))
  hand.rotation.multiply(roll.setFromAxisAngle(up,side*degToRad(turn)))
}

// Some imported hands have no individual finger joints. Fit an open glove
// once, before collider sizing and skinning. The palm frame is mirrored:
// u runs toward the thumb, d runs down the fingers, v faces out of the palm.
export function relaxGlove(slot,side,{palmAngle,turn,curl}) {
  if(!curl)return
  const angle=degToRad(palmAngle+turn),c=Math.cos(angle),s=Math.sin(angle)
  const length=-slot.bounds.min.y
  if(length<=0)return
  slot.bounds.makeEmpty()
  for(const {geometry} of slot.pieces) {
    const {position,normal}=geometry.attributes
    for(let i=0;i<position.count;i++) {
      let d=-position.getY(i)/length
      if(d<.27)continue
      const x=side*position.getX(i)/length,z=position.getZ(i)/length
      const u=c*x+s*z,v=c*z-s*x
      const nx=side*normal.getX(i),nz=normal.getZ(i)
      let across=c*nx+s*nz,depth=c*nz-s*nx,down=-normal.getY(i)
      const thumb=smoothstep(u,.14,.27)*smoothstep(v,.035,.11)
      const little=1-smoothstep(u,-.4,.14)
      const knuckle=.5-.088*little
      const span=.48-.12*little*little
      let width=u,bend=v
      if(thumb>0) {
        // Fold the thumb diagonally across the palm, leaving a gap at the index.
        const a=thumb*curl*(.29*smoothstep(d,.27,.47)+.19*smoothstep(d,.48,.63))
        const sin=Math.sin(a),cos=Math.cos(a)
        width=.1+(u-.1)*cos-(d-.3)*sin
        d=.3+(d-.3)*cos+(u-.1)*sin
        bend+=.038*thumb*curl*smoothstep(d,.3,.66)
        const rotated=across*cos-down*sin
        down=down*cos+across*sin
        across=rotated
      }
      if(thumb<1) {
        // Bend from the tips back toward the knuckles so each joint carries
        // everything beyond it. Vary the arc and finger length across the hand.
        const amount=(1-thumb)*curl
        const center=-.02+little*.059
        const base=d
        for(const [fraction,flex] of [[.76,.2+.06*little],[.45,.53+.13*little],[0,.39+.075*little]]) {
          const pivot=knuckle+fraction*span
          const a=amount*flex*smoothstep(base,pivot-.066,pivot+.066)
          const sin=Math.sin(a),cos=Math.cos(a)
          const next=pivot+(d-pivot)*cos-(bend-center)*sin
          bend=center+(bend-center)*cos+(d-pivot)*sin
          d=next
          const rotated=down*cos-depth*sin
          depth=depth*cos+down*sin
          down=rotated
        }
        width-=amount*(u+.08)*.13*smoothstep(base,knuckle,.95)
      }
      position.setXYZ(i,side*(c*width-s*bend)*length,-d*length,(s*width+c*bend)*length)
      normal.setXYZ(i,side*(c*across-s*depth),-down,s*across+c*depth)
    }
    geometry.computeBoundingBox()
    slot.bounds.union(geometry.boundingBox)
  }
}
