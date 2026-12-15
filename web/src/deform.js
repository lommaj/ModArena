import * as T from 'three/webgpu'

import { eyes } from './eyes.js'

const {smoothstep,clamp}=T.MathUtils
const falloff=(d,w)=>Math.exp(-d*d/(w*w))

// The imported head is static. These masks are in the fitted head's local
// coordinates, in metres, so the expression stays attached as the neck turns.
export function expression(x,y,z) {
  const u=Math.abs(x),s=Math.sign(x)
  if(z<.067 || y>.231 || u>.081)return
  const front=smoothstep(z,.067,.097)
  const eye=(u-.033)/.019
  const lid=front*(1-smoothstep(Math.abs(eye),.68,1.14))
  const crease=.165-.0014*eye*eye
  const edge=y-crease
  const close=lid*clamp(edge,-.004,.008)*(1-smoothstep(Math.abs(edge),.007,.016))
  const brow=falloff(u-.024,.022)*falloff(y-.183,.011)*front
  const cheek=falloff(u-.039,.023)*falloff(y-.146,.017)*front
  const jaw=(1-smoothstep(y,.078,.098))*smoothstep(z,.068,.118)
  const lip=falloff(y-.09,.011)*falloff(u-.021,.015)*front
  return (f,out)=>{
    const wince=f.strain*(1+.22*s*f.side)
    out[0]=s*wince*(lip*.004-brow*.0034)
    out[1]=-close*(f.blink+.29*(1-f.blink)*wince)
      +wince*(cheek*.0046-brow*.0052-lip*.002)-jaw*f.jaw*.0105
    out[2]=wince*(brow*.002+cheek*.0023)-jaw*f.jaw*.0037
  }
}

// Each deformer owns a rest pose and a separate, additive damage displacement.
// Updating an expression or a muscle must never heal a wound.
export function deform(geo,mask,fit={x:1,y:1,z:1}) {
  const attr=geo.attributes.position
  // A weighted head is reskinned from rest + damage before each expression.
  // Preserve the shared displacement buffer when attaching a facial mask.
  const base=geo.userData.motion
  const rest=base?.rest??attr.array.slice()
  const indices=[],masks=[],lookup=new Map()
  for(let i=0;i<attr.count;i++) {
    const x=attr.getX(i),y=attr.getY(i),z=attr.getZ(i)
    const key=x+','+y+','+z
    if(!lookup.has(key))lookup.set(key,mask(x/fit.x,y/fit.y,z/fit.z))
    const fn=lookup.get(key)
    if(fn){indices.push(i*3);masks.push(fn)}
  }
  const offset=base?.offset??new Float32Array(rest.length),out=[0,0,0]
  if(!base)geo.userData.motion={offset,rest}
  attr.setUsage(T.DynamicDrawUsage)
  return state=>{
    const a=attr.array
    for(let j=0;j<indices.length;j++) {
      const i=indices[j]
      masks[j](state,out)
      a[i]=(base?a[i]:rest[i]+offset[i])+out[0]*fit.x
      a[i+1]=(base?a[i+1]:rest[i+1]+offset[i+1])+out[1]*fit.y
      a[i+2]=(base?a[i+2]:rest[i+2]+offset[i+2])+out[2]*fit.z
    }
    attr.needsUpdate=true
  }
}

function flexMask(upper,s) {
  return (x,y,z)=>{
    const d=Math.hypot(x,z)
    if(d<.01 || (upper?y<-.299||y>-.095:y>-.01||y<-.2))return
    const forward=Math.max(0,z/d)
    const peak=upper?falloff(y+.188,.064):falloff(y+.101,.061)
    const taper=upper?smoothstep(-y,.133,.158):1
    const size=taper*peak*(upper?.0015+.006*forward**3:.0016+.0026*Math.max(0,s*x/d))
    return (amount,out)=>{
      out[0]=amount*size*x/d
      out[1]=amount*size*(upper?.26:-.15)
      out[2]=amount*size*z/d
    }
  }
}

function creaseMask(shin,s) {
  return (x,y,z)=>{
    const d=Math.hypot(x,z)
    if(d<.035 || (shin?y<-.244:y>-.26))return
    const a=Math.atan2(s*x,z)
    const wave=Math.sin(y*143+1.89*Math.sin(a*2.3)+s*a)
    const crease=falloff(y+(shin?.086:.362),.068)*(.4+.6*Math.max(0,-z/d))
    const size=wave*crease*.0048
    return (amount,out)=>{
      out[0]=amount*size*x/d
      out[1]=amount*size*.27
      out[2]=amount*size*z/d
    }
  }
}

// Blend the upper trouser legs into two halves of the same waistband. Work
// in pelvis space so the fly stays in place while either thigh swings.
function trouserMask(hip,rotation) {
  const s=hip.side,belt=hip.parent.scale,fit=hip.scale
  const p=new T.Vector3()
  const crease=creaseMask(false,s)
  return (x,y,z)=>{
    if(y<=-.123)return crease(x,y,z)
    const a=Math.atan2((z+.007)/.115,(x*s+.006)/.094)
    const angle=clamp(a*2/3,-Math.PI/2,Math.PI/2)
    const side=Math.max(0,Math.cos(angle))
    const inner=clamp(4*(Math.PI-Math.abs(a))/Math.PI,0,1)
    const width=.183-.011*smoothstep(y,-.035,.052)
    const depth=.125-.009*smoothstep(y,-.04,.052)
    const px=s*(width*side-.0015)*belt.x-hip.offset.x
    const pz=(Math.sin(angle)*inner*depth-.005)*belt.z
    const weight=smoothstep(y,-.123,-.02)
    return (_,out)=>{
      p.set(px,y*belt.y,pz).applyQuaternion(rotation)
      out[0]=weight*(p.x/fit.x-x)
      out[1]=weight*(p.y/fit.y-y)
      out[2]=weight*(p.z/fit.z-z)
    }
  }
}

// Landmarks use the normalized GLB's head-local metres. Map each axis
// separately, so the expression masks follow the new eye spacing and jaw.
export function faceMotion(part,source,scale,landmarks) {
  let fit={x:scale,y:scale,z:scale},mask=expression
  if(landmarks) {
    const {eyeX,eyeY,eyeZ,mouthY}=landmarks
    fit={x:eyeX/.033,y:(eyeY-mouthY)/.078,z:eyeX/.033}
    const dy=.168-eyeY/fit.y,dz=.108-eyeZ/fit.z
    // Restrict movement to the front of the face, below headgear and above
    // the collar. The vertex masks are built once in the bind pose.
    mask=(x,y,z)=>{
      const height=y+dy
      if(height>.19 || height<.052 || Math.abs(x)>.062)return
      return expression(x,height,z+dz)
    }
  }
  const weighted=source.userData.motion
  const head=deform(source,mask,fit)
  const gaze=eyes(part.node,source,scale,landmarks)
  // A changed expression needs fresh skinned positions. Remember values,
  // not the face object, which the animator mutates in place.
  let version,blink,strain,jaw,side,look
  const changed=f=>!f || f.blink!==blink || f.strain!==strain || f.jaw!==jaw || f.side!==side
  if(weighted)weighted.faceChanged=changed
  return state=>{
    const update=version!==source.attributes.position.version || changed(state)
    if(update) {
      head(state)
      version=source.attributes.position.version
      if(weighted)weighted.positionVersion=version
      blink=state.blink
      strain=state.strain
      jaw=state.jaw
      side=state.side
    }
    if(update || look!==state.gaze)gaze(state)
    look=state.gaze
  }
}

export function skinMotion(rig,m) {
  const geometry=(part,mat)=>part.meshes.find(o=>o.material===mat).geometry
  const source=geometry(rig.head,m.head.scene.getObjectByProperty('isMesh',true).material)
  const face=faceMotion(rig.head,source,rig.head.scale.y)
  const arms=rig.limbs.map(({s,shoulder,elbow,hip,knee})=>{
    const upper=deform(geometry(shoulder,m.skin),flexMask(true,s),shoulder.scale)
    const lower=deform(geometry(elbow,m.skin),flexMask(false,s),elbow.scale)
    const inverse=new T.Quaternion()
    const thigh=deform(geometry(hip,m.cloth),trouserMask(hip,inverse),hip.scale)
    const shin=deform(geometry(knee,m.cloth),creaseMask(true,s),knee.scale)
    return ()=>{
      const strength=elbow.cut||elbow.body?0:clamp(-elbow.node.rotation.x/1.58,0,1)
      upper(strength)
      lower(strength)
      const compression=knee.body?0:clamp(knee.node.rotation.x,0,1)
      inverse.copy(hip.node.quaternion).invert()
      if(hip.body)inverse.multiply(hip.parent.node.quaternion)
      if(hip.cut)inverse.identity()
      thigh(compression)
      shin(compression)
    }
  })
  return state=>{
    face(state)
    for(const run of arms)run()
  }
}
