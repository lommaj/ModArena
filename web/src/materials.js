import * as T from 'three/webgpu'
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js'
import { HDRLoader } from 'three/addons/loaders/HDRLoader.js'
import { metal, glow, canvasMap, rng } from './mesh.js'

// Layer dull, pitted paint with sharp scratches at a different frequency.
function wear() {
  const rand=rng(4726)
  const paint=canvasMap(1024,1024,(ctx,w,h)=>{
    const pixels=ctx.createImageData(w,h)
    for(let i=0;i<w*h;i++) {
      const v=181+74*rand()
      pixels.data[4*i]=pixels.data[4*i+1]=pixels.data[4*i+2]=v
      pixels.data[4*i+3]=255
    }
    ctx.putImageData(pixels,0,0)
    for(let i=0;i<4100;i++) {
      const x=w*rand(),y=h*rand(),r=rand()**7*26+2
      ctx.fillStyle=rand()<.3?'#ffffff46':'#110e0b16'
      ctx.beginPath()
      for(let k=0;k<17;k++){
        const a=k*2*Math.PI/17
        ctx.lineTo(x+r*rand()*Math.cos(a),y+r*rand()*Math.sin(a))
      }
      ctx.fill()
    }
    for(let i=0;i<630;i++) {
      const x=w*rand(),y=h*rand(),l=2+rand()**4*67
      ctx.strokeStyle=rand()<.36?'#19171397':'#fffcee91'
      ctx.lineWidth=rand()*2
      ctx.beginPath();ctx.moveTo(x,y);ctx.lineTo(x+l*(rand()-.5),y+l*(rand()-.5));ctx.stroke()
    }
  })
  paint.wrapS=paint.wrapT=T.RepeatWrapping
  return paint
}

// Tileable pigment variation for exposed skin and dyed cotton. Interpolate
// a few small noise grids so detail survives from portrait to full body.
function pigment(skin) {
  const rand=rng(skin?991:412)
  const texture=canvasMap(512,512,(ctx,w,h)=>{
    const pixels=ctx.createImageData(w,h)
    const layer=n=>{
      const grid=Float32Array.from({length:n*n},()=>rand()-.5)
      return (x,y)=>{
        const a=x*n/w,b=y*n/h,u=Math.floor(a),v=Math.floor(b)
        const i=v*n,j=(v+1)%n*n,k=(u+1)%n
        const f=a-u,g=b-v
        return (grid[i+u]*(1-f)+grid[i+k]*f)*(1-g)+(grid[j+u]*(1-f)+grid[j+k]*f)*g
      }
    }
    const broad=layer(8),grain=layer(62)
    for(let y=0;y<h;y++)for(let x=0;x<w;x++) {
      const i=(x+y*w)*4,tone=broad(x,y),detail=grain(x,y)
      const dye=skin?0:((y%4<2)===(x%4<2)?6:-6)
      const v=222+tone*27+detail*19+(rand()-.5)*32+dye
      pixels.data[i]=v+(skin?7:0)
      pixels.data[i+1]=v
      pixels.data[i+2]=v-(skin?5+tone*13:0)
      pixels.data[i+3]=255
    }
    ctx.putImageData(pixels,0,0)
  })
  texture.wrapS=texture.wrapT=T.RepeatWrapping
  return texture
}

// Fine mottling and winding fibres break up the larger folds on the cut.
// One repeatable texture is shared by all open ends of a character.
function cutGrain() {
  const random=rng(842)
  const texture=canvasMap(256,256,(ctx,w,h)=>{
    const image=ctx.createImageData(w,h)
    for(let y=0;y<h;y++)for(let x=0;x<w;x++) {
      const u=x*2*Math.PI/w,v=y*2*Math.PI/h
      const a=5*v+2*u+2*Math.sin(4*u+v)+Math.sin(7*v-2*u)
      const b=7*u-v+1.2*Math.cos(a)+.6*Math.sin(13*v+8*u)
      const fibre=Math.pow(Math.abs(Math.sin(4*a+b+.4*Math.cos(12*u))),10)
      const fleck=Math.sin(b)*Math.cos(1.7*Math.sin(a)+v)
      const p=193+24*Math.sin(a)+31*fleck+28*fibre+(random()-.5)*52
      const i=(x+y*w)*4
      image.data[i]=p+8
      image.data[i+1]=p+fibre*43
      image.data[i+2]=p+fibre*23
      image.data[i+3]=255
    }
    ctx.putImageData(image,0,0)
  })
  texture.wrapS=texture.wrapT=T.RepeatWrapping
  return texture
}

function pores(detail) {
  const random=rng(814)
  const map=canvasMap(1024,1024,(ctx,w,h)=>{
    if(detail)ctx.drawImage(detail.image,0,0,w,h)
    const image=detail?ctx.getImageData(0,0,w,h):ctx.createImageData(w,h)
    for(let i=0;i<image.data.length;i+=4) {
      const x=(random()-.5)*60+(detail?image.data[i]-128:0)
      const y=(random()-.5)*60+(detail?image.data[i+1]-128:0)
      image.data[i]=128+x
      image.data[i+1]=128+y
      image.data[i+2]=255-(x*x+y*y)/254
      image.data[i+3]=255
    }
    ctx.putImageData(image,0,0)
  },true)
  if(detail)map.flipY=detail.flipY
  map.wrapS=map.wrapT=T.RepeatWrapping
  return map
}

export async function loadMaterials(scene,cfg,needsHead=cfg.soldier.kit==='recon',outdoors=false) {
  const loader=new T.TextureLoader()
  async function load(name,color=false) {
    const tex=await loader.loadAsync('/textures/'+name+'.webp')
    tex.wrapS=tex.wrapT=T.RepeatWrapping
    tex.anisotropy=4
    if(color)tex.colorSpace=T.SRGBColorSpace
    return tex
  }
  async function surface(id,tile,tint,metalness,roughness,strength) {
    const [map,normalMap,roughnessMap]=await Promise.all([load(id+'_diff',true),load(id+'_nor_gl'),load(id+'_rough')])
    const m=metal(tint,metalness,roughness,{map,normalMap,roughnessMap,normalScale:new T.Vector2(strength,strength)})
    m.userData.tile=tile
    return m
  }
  const [floor,wall,steel,rust,weave,env,head]=await Promise.all([
    surface('concrete_floor',4.2,0x788991,.24,.64,.64),
    surface('factory_wall',5.1,0xacb5b9,.1,1,.9),
    surface('metal_plate_02',2,0xa1a6ae,.56,.91,.48),
    surface('rusty_metal_03',2.6,0x929698,.53,.92,.72),
    load('denim_fabric_nor_gl'),outdoors?null:new HDRLoader().loadAsync('/textures/old_depot.hdr'),
    needsHead?new GLTFLoader().loadAsync('/models/recon.glb'):null
  ])
  if(env)env.mapping=T.EquirectangularReflectionMapping
  scene.environment=env
  scene.environmentIntensity=.44*cfg.lighting.ambient
  const patina=wear()
  const painted=(color,m=.32,r=.61)=>{
    const x=metal(color,m,r,{map:patina,roughnessMap:rust.roughnessMap,normalMap:rust.normalMap,normalScale:new T.Vector2(.46,.46)})
    x.userData.tile=1.6
    return x
  }
  const stripeTex=canvasMap(512,64,(c,w,h)=>{
    c.fillStyle='#252729';c.fillRect(0,0,w,h)
    c.fillStyle='#d09437'
    for(let i=0;i<=w;i+=128){
      c.beginPath();c.moveTo(i-64,64);c.lineTo(i,0);c.lineTo(i+64,0);c.lineTo(i,64);c.fill()
    }
  })
  stripeTex.wrapS=T.RepeatWrapping
  const stripes=metal(0xffffff,.2,.7,{map:stripeTex})
  stripes.userData.tile=1.9
  const panel=painted('#34494f')
  const hem=cfg.soldier
  const cotton=pigment(false)
  const suit=metal(hem.undersuit,.02,.86,{map:cotton,normalMap:weave,normalScale:new T.Vector2(.62,.62)})
  const grain=pores()
  if(head) {
    const material=head.scene.getObjectByProperty('isMesh',true).material
    if(material.normalMap)material.normalMap=pores(material.normalMap)
  }
  const skin=metal('#c78a73',0,.63,{map:pigment(true),normalMap:grain,normalScale:new T.Vector2(.47,.47)})
  const fabric=color=>metal(color,0,.89,{map:cotton,normalMap:weave,normalScale:new T.Vector2(.84,.84)})
  const armor=painted(hem.shell,.53,.78)
  const guard=painted('#46545e',.53,.78)
  const orange=painted(hem.accent,.47,.68)
  // Keep fine surface variation at character scale.
  for(const m of [armor,guard,orange])m.userData.tile=.38
  return {
    floor,concrete:floor,wall,steel,rust,stripes,panel,skin,head,grain,webbing:fabric('#4c4737'),olive:fabric(hem.shell),cloth:fabric('#565746'),
    beam:painted(0x414748,.58),old:painted(0x98401f),dark:painted(0x252b31,.55),
    stripe:painted(0xc3903e,.1),chalk:painted(0xc3c7bb,.12),
    silver:metal(0x939f9f,.8,.4),rubber:metal(0x13191e,.05,.73),black:metal(0x182028,.53,.54),
    mist:glow(0xc4eaff,2.7),hot:glow(0xff8036,4),led:glow(0x7cd8ff,2.1),
    armor,suit,guard,orange,visor:metal(hem.visor,.87,.115,{emissive:hem.visor,emissiveIntensity:.072}),
    cut:metal(0xffffff,0,.4,{vertexColors:true,side:T.DoubleSide,
      map:cutGrain(),normalMap:grain,normalScale:new T.Vector2(.93,.93)}),
    wound:metal(0x69101b,.05,.31), tissue:metal(0x9b3032,.02,.54), cable:metal(0xc7b6a0,.22,.48)
  }
}

// Share textures and geometry inputs. Only the five kit dyes vary per wearer.
export function kitMaterials(m,soldier) {
  const kit={...m}
  for(const [key,tint] of Object.entries({armor:'shell',olive:'shell',suit:'undersuit',orange:'accent',visor:'visor'})) {
    kit[key]=m[key].clone()
    kit[key].color.set(soldier[tint])
  }
  kit.visor.emissive.set(soldier.visor)
  return kit
}
