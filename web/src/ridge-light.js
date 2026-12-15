import * as T from 'three/webgpu'
import { normalWorld,positionWorld,renderGroup,texture,uniform,vec2,vec3,vec4 } from 'three/tsl'
import { vec,rng } from './mesh.js'

const sun=vec(-40,24,-38).normalize(),moon=vec(27,32,38).normalize()
const tau=2*Math.PI
const table=Float32Array.from({length:256*256},rng(7731))

function cloudNoise(x,z) {
  const i=Math.floor(x),j=Math.floor(z)
  const a=(j&255)*256,b=((j+1)&255)*256,k=i&255,l=(i+1)&255
  let u=x-i,v=z-j
  u=u*u*(3-2*u)
  v=v*v*(3-2*v)
  return (table[a+k]*(1-u)+table[a+l]*u)*(1-v)+(table[b+k]*(1-u)+table[b+l]*u)*v
}

// Linear radiance. Sample the same sky for reflections and the diffuse probe.
// Keep the bright solar disc out of the probe. A shadowed sun handles that path.
function sky(dir,night,out,disc) {
  const h=Math.max(0,dir.y)
  const horizon=Math.exp(-6*h)
  const alignment=Math.max(0,dir.dot(night?moon:sun))
  const warmth=alignment**6,glare=alignment**64
  if(dir.y<0)return night?out.set(.008,.012,.021):out.set(.145,.105,.072)
  const x=dir.x*3/(h+.09),z=dir.z*3/(h+.09)
  let f=0,weight=.57,scale=1
  for(let i=0;i<5;i++) {
    f+=weight*cloudNoise(x*scale,z*scale)
    weight*=.5
    scale*=2.08
  }
  const cloud=T.MathUtils.smoothstep(f,.43,.71)*T.MathUtils.smoothstep(h,.012,.1)
  if(night)out.set(.014+.103*horizon,.028+.152*horizon,.088+.235*horizon)
    .multiplyScalar(1-.36*cloud)
  else {
    out.set(.108+.85*horizon,.32+.56*horizon,.69+.23*horizon)
    out.x+=(.65+1.42*horizon)*warmth+1.73*glare
    out.y+=.51*warmth+.93*glare
    out.z+=.125*warmth+.39*glare
    const v=.52+.45*(1-f)+.46*warmth
    out.x+=(v+.34+.36*warmth-out.x)*cloud
    out.y+=(v+.23-out.y)*cloud
    out.z+=(v+.17-.19*warmth-out.z)*cloud
  }
  if(disc && alignment>.995) {
    const glow=alignment**850*(night?.34:5)+T.MathUtils.smoothstep(alignment,.99991,.999956)*(night?4:32)
    out.x+=glow
    out.y+=glow*(night?1.3:.85)
    out.z+=glow*(night?1.8:.53)
  }
  return out
}

export function ridgeSky(night,fast) {
  const width=fast?512:1024,height=width/2
  const data=new Uint16Array(width*height*4),half=T.DataUtils.toHalfFloat
  const dir=vec(),color=vec()
  for(let j=0;j<height;j++) {
    const v=((j+.5)/height-.5)*Math.PI
    for(let i=0;i<width;i++) {
      const a=((i+.5)/width-.5)*tau
      dir.set(Math.cos(a)*Math.cos(v),Math.sin(v),Math.sin(a)*Math.cos(v))
      sky(dir,night,color,true)
      const k=(j*width+i)*4
      data[k]=half(color.x)
      data[k+1]=half(color.y)
      data[k+2]=half(color.z)
      data[k+3]=half(1)
    }
  }
  const map=new T.DataTexture(data,width,height,T.RGBAFormat,T.HalfFloatType)
  map.colorSpace=T.LinearSRGBColorSpace
  map.mapping=T.EquirectangularReflectionMapping
  map.magFilter=map.minFilter=T.LinearFilter
  map.needsUpdate=true
  return map
}

// Bake one low-frequency lighting sample at character height. Trace the
// terrain, approximating the many individual fir boughs with tapered crowns.
// For a surface hit integrate a diffuse bounce using the local slope and
// the ground's approximate reflectance. No per-frame ray queries.
export function ridgeProbe(height,trees,point,night,samples=768) {
  const coefficients=[vec(),vec(),vec(),vec()]
  const dir=vec(),light=vec(),normal=vec()
  for(let i=0;i<samples;i++) {
    const y=1-2*(i+.5)/samples,angle=i*2.3999632297,r=Math.sqrt(1-y*y)
    dir.set(r*Math.sin(angle),y,r*Math.cos(angle))
    sky(dir,night,light,false)
    let reach=300
    for(let d=.35;d<300;d=d*1.14+.24) {
      const x=point.x+dir.x*d,z=point.z+dir.z*d
      if(point.y+dir.y*d>height(x,z))continue
      reach=d
      normal.set(height(x-.5,z)-height(x+.5,z),1,height(x,z-.5)-height(x,z+.5)).normalize()
      const direct=Math.max(0,normal.dot(night?moon:sun))
      if(night)light.set(.046,.061,.094)
      else light.set(.29,.21,.14).multiplyScalar(.39+1.72*direct)
      break
    }
    for(const tree of trees) {
      const dx=tree.x-point.x,dz=tree.z-point.z
      const d=(dx*dir.x+dz*dir.z)/(r*r)
      if(d<0 || d>reach)continue
      const t=(point.y+dir.y*d-tree.y)/tree.height
      if(t<.1 || t>1 || (dx-dir.x*d)**2+(dz-dir.z*d)**2>(tree.radius*(1-t))**2)continue
      light.set(.065,.095,.058).multiplyScalar(night?.08:1)
      break
    }
    // Project the first two SH bands and convolve with a cosine lobe.
    // The coefficients evaluate as constant + x*N.x + y*N.y + z*N.z.
    const weight=Math.PI/samples
    coefficients[0].addScaledVector(light,weight)
    coefficients[1].addScaledVector(light,2*weight*dir.x)
    coefficients[2].addScaledVector(light,2*weight*dir.y)
    coefficients[3].addScaledVector(light,2*weight*dir.z)
  }
  return coefficients
}

// Three half-float planes hold the RGB irradiance across the walkable area.
// Pack the four directional coefficients into RGBA so a shaded pixel needs
// just three bilinear samples. There is no per-rig upload or probe switching.
export function ridgeField(height,trees,night,fast) {
  const w=fast?5:9,h=fast?7:11
  const data=new Uint16Array(w*h*12)
  const pos=vec(),channels=['x','y','z']
  for(let j=0;j<h;j++)for(let i=0;i<w;i++) {
    pos.set(22*i/(w-1)-11,1.24,28*j/(h-1)-14)
    const probe=ridgeProbe(height,trees,pos,night,fast?112:256)
    for(let c=0;c<3;c++)for(let k=0;k<4;k++) {
      data[((c*h+j)*w+i)*4+k]=T.DataUtils.toHalfFloat(probe[k][channels[c]])
    }
  }
  const map=new T.DataTexture(data,w,h*3,T.RGBAFormat,T.HalfFloatType)
  map.minFilter=map.magFilter=T.LinearFilter
  map.needsUpdate=true
  return map
}

function diffuseField(map,gain) {
  const w=map.image.width,h=map.image.height/3
  // Clamp to texel centres so the edge of the clearing never blends into
  // the next colour plane. Moving and detached meshes use their own pixels.
  const grid=positionWorld.xz.div(vec2(22,28)).add(.5).clamp(0,1)
  const uv=grid.mul(vec2(w-1,h-1)).add(.5).div(vec2(w,3*h))
  const axis=vec4(1,normalWorld)
  const channel=i=>texture(map,uv.add(vec2(0,i/3))).dot(axis)
  return vec3(channel(0),channel(1),channel(2)).max(0).mul(gain)
}

export function lightRidge(scene,cfg,height,trees,fast,indirect=true) {
  const {night,ambient,sun:power}=cfg.lighting
  scene.fog=new T.FogExp2(night?0x304364:0x98b0c2,night?.009:.0053)
  scene.background=scene.environment=ridgeSky(night,fast)
  scene.environmentIntensity=ambient*.28
  scene.backgroundIntensity=night?1:.81
  const gain=uniform(0).setGroup(renderGroup)
  const bounce=new T.AmbientLight()
  bounce.name='Ridge diffuse field'
  bounce.colorNode=diffuseField(ridgeField(height,trees,night,fast),gain)
  const key=new T.DirectionalLight(night?0xbbdaff:0xffdfab,power*(night?.73:1.76))
  key.position.copy(night?moon:sun).multiplyScalar(58)
  key.castShadow=true
  const size=fast?1024:2048
  key.shadow.mapSize.set(size,size)
  Object.assign(key.shadow.camera,{left:-17,right:17,bottom:-17,top:17,near:1,far:110})
  key.shadow.normalBias=.018
  key.shadow.bias=-.00012
  scene.add(key,bounce)
  function enable(on){gain.value=bounce.intensity=on?ambient*(night?3.8:2.27):0}
  enable(indirect)
  return enable
}
