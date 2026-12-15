import * as T from 'three/webgpu'
import { attribute, texture, uv } from 'three/tsl'
import { vec, rng } from './mesh.js'

const slots=3, smoke=10, dust=14, sparks=26, tau=Math.PI*2
const clamp=T.MathUtils.clamp
const smooth=t=>t*t*(3-2*t)

// Bake a shaded, turbulent density field once. Spinning the individual
// billows breaks up their edges even when several share the same texture.
function plumeMap() {
  const n=128,data=new Uint8Array(n*n*4)
  const random=rng(821),values=Float32Array.from({length:4096},()=>random()-.5)
  const sample=(x,y)=>values[(x&63)+64*(y&63)]
  function noise(x,y) {
    const i=Math.floor(x),j=Math.floor(y),u=smooth(x-i),v=smooth(y-j)
    return (sample(i,j)*(1-u)+sample(i+1,j)*u)*(1-v)+
      (sample(i,j+1)*(1-u)+sample(i+1,j+1)*u)*v
  }
  const density=new Float32Array(n*n)
  for(let y=0;y<n;y++)for(let x=0;x<n;x++) {
    const u=(x+.5)*2/n-1,v=(y+.5)*2/n-1
    let f=0
    for(let k=3;k<60;k*=2)f+=noise(k*u+13,k*v+17)*2/k
    const d=Math.max(0,1-u*u-v*v)
    density[x+n*y]=smooth(clamp(d+f-.15,0,1))*d
  }
  for(let i=0;i<density.length;i++) {
    const v=density[i],edge=(density[i+n+1]??0)-(density[i-n-1]??0)
    const c=255*clamp(.85-.44*v+1.46*edge,.16,1)
    data[i*4]=data[i*4+1]=data[i*4+2]=c
    data[i*4+3]=255*v
  }
  const map=new T.DataTexture(data,n,n)
  map.magFilter=T.LinearFilter
  map.minFilter=T.LinearMipmapLinearFilter
  map.generateMipmaps=map.needsUpdate=true
  return map
}

function billows(scene,map,additive,capacity) {
  const geo=new T.PlaneGeometry()
  const material=new T.SpriteNodeMaterial({depthWrite:false,
    blending:additive?T.AdditiveBlending:T.NormalBlending})
  const centers=new T.InstancedBufferAttribute(new Float32Array(capacity*4),4)
  const tints=new T.InstancedBufferAttribute(new Float32Array(capacity*4),4)
  const sizes=new T.InstancedBufferAttribute(new Float32Array(capacity*2),2)
  geo.setAttribute('plumeCenter',centers)
  geo.setAttribute('plumeTint',tints)
  geo.setAttribute('plumeSize',sizes)
  const center=attribute('plumeCenter','vec4'),tint=attribute('plumeTint','vec4')
  const texel=texture(map,uv())
  material.positionNode=center.xyz
  material.rotationNode=center.w
  material.scaleNode=attribute('plumeSize','vec2')
  material.colorNode=texel.rgb.mul(tint.rgb)
  material.opacityNode=texel.a.mul(tint.a)
  const mesh=new T.InstancedMesh(geo,material,capacity)
  mesh.name=additive?'Pulse flash':'Pulse dust'
  mesh.frustumCulled=false
  mesh.renderOrder=additive?3:2
  mesh.count=0
  scene.add(mesh)
  function put(point,w,h,roll,r,g,b,opacity) {
    const i=mesh.count++
    centers.setXYZW(i,point.x,point.y,point.z,roll)
    sizes.setXY(i,w,h)
    tints.setXYZW(i,r,g,b,opacity)
  }
  function upload() {
    mesh.visible=!!mesh.count
    if(mesh.count)centers.needsUpdate=sizes.needsUpdate=tints.needsUpdate=true
  }
  return {mesh,put,upload}
}

// Only time and the initial spread are authoritative. Sampling at the draw
// boundary gives the same result on a seek and a single-step replay.
export function pulseFx(scene,obstacles=[]) {
  const map=plumeMap(),cloud=billows(scene,map,false,slots*(smoke+dust))
  const heat=billows(scene,map,true,slots*(smoke+1))
  const flecks=new T.InstancedMesh(new T.IcosahedronGeometry(1),
    new T.MeshBasicMaterial({color:0xff9c31,transparent:true,depthWrite:false,blending:T.AdditiveBlending}),slots*sparks)
  flecks.name='Pulse embers'
  flecks.renderOrder=4
  flecks.frustumCulled=false
  const light=new T.PointLight(0xffa758,0,4.2)
  light.name='Pulse light'
  scene.add(flecks,light)
  const bursts=Array.from({length:slots},()=>({origin:vec(),time:Infinity,
    seeds:Array.from({length:smoke+dust+sparks},()=>({dir:vec()}))}))
  const point=vec(),temp=new T.Object3D(),up=vec(0,1,0),tint=new T.Color()
  const ray=new T.Ray(),hit=vec()
  let next=0,dirty=true

  function clearance(p,dir,max) {
    ray.set(p,dir)
    for(const box of obstacles)if(ray.intersectBox(box,hit))
      max=Math.min(max,hit.distanceTo(p))
    return max
  }
  function fire(origin,radius,strength) {
    if(![origin?.x,origin?.y,origin?.z,radius,strength].every(Number.isFinite) || radius<=0 || strength<=0)return
    const b=bursts[next%slots],random=rng(7391+next++)
    b.origin.copy(origin)
    b.time=0
    b.weight=clamp(Math.sqrt(strength),.2,1.35)
    b.span=clamp(radius*.58,.36,2.7)*b.weight
    b.floor=clearance(origin,point.set(0,-1,0),Infinity)
    const phase=random()*tau
    for(const [i,s] of b.seeds.entries()) {
      const air=i<smoke,ember=i>=smoke+dust
      const a=phase+(i+random()*.8)*tau/(air?smoke:ember?sparks:dust)
      const rise=air?.15+random()*1.35:ember?random()*1.8-.22:0
      s.dir.set(Math.sin(a),rise,Math.cos(a)).normalize()
      s.spin=random()*2-1
      s.roll=random()*tau
      s.size=.68+random()*.63
      s.life=(air?.92:ember?.45:.5)*(.64+.63*random())
      s.range=b.span*(air?.16+random()*.32:.49+random()*.62)
      point.copy(origin)
      if(!air && !ember && b.floor<1.2)point.y+=.054-b.floor
      s.stop=clearance(point,s.dir,s.range)
    }
    dirty=true
  }
  function step(dt) {
    if(!(dt>0))return
    for(const b of bursts)if(b.time<1.2) {
      b.time+=dt
      dirty=true
    }
  }
  function draw() {
    if(!dirty)return
    dirty=false
    cloud.mesh.count=heat.mesh.count=flecks.count=light.intensity=0
    for(const b of bursts) {
      const {time:t,origin,weight,span}=b
      if(t>=1.2)continue
      const hot=Math.max(0,1-t/.145)**2*weight
      if(hot) {
        const d=(.78+t*5)*weight
        heat.put(origin,d*1.27,d,0,9,5.4,2.1,hot)
        if(65*hot>light.intensity) {
          light.intensity=65*hot
          light.position.copy(origin)
          light.position.y+=.1
        }
      }
      for(const [i,s] of b.seeds.entries()) {
        const u=t/s.life
        if(u>=1)continue
        const air=i<smoke,ember=i>=smoke+dust
        const advance=1-(1-u)**(air?3:ember?1.65:4)
        const travel=s.range*advance
        point.copy(origin).addScaledVector(s.dir,Math.min(travel,s.stop*.96))
        if(ember) {
          point.y-=4.9*t*t
          if(travel>s.stop || point.y<origin.y-b.floor)continue
          const w=.006*s.size*(1-u)*weight
          temp.position.copy(point)
          temp.quaternion.setFromUnitVectors(up,s.dir)
          temp.scale.set(w,w*(1+5*(1-u)),w)
          temp.updateMatrix()
          tint.setRGB(5.2*(1-u),1.4*(1-u)**2,.5*(1-u)**4)
          flecks.setMatrixAt(flecks.count,temp.matrix)
          flecks.setColorAt(flecks.count++,tint)
        } else if(air) {
          point.y+=t*t*.47
          const w=s.size*weight*(.34+1.06*Math.sqrt(u))
          const roll=s.roll+s.spin*t*1.45
          const c=.21+u*.28+s.spin*.044
          cloud.put(point,w,w*.89,roll,c,c*.84,c*.69,.58*(1-u)**1.6*weight)
          if(hot)heat.put(point,w*.86,w*.73,roll,5.1,1.48,.24,hot*.48)
        } else if(b.floor<1.2) {
          point.y+=.054-b.floor+.23*u
          const w=s.size*(.18+1.12*advance)*Math.min(1,span)
          cloud.put(point,w,w*(.21+.41*u),s.spin*.29,.56,.47,.36,
            .46*weight*(1-u)**2*(1-b.floor/1.2))
        }
      }
    }
    cloud.upload()
    heat.upload()
    flecks.visible=!!flecks.count
    if(flecks.count)flecks.instanceMatrix.needsUpdate=flecks.instanceColor.needsUpdate=true
  }
  function clear() {
    for(const b of bursts)b.time=Infinity
    next=0
    dirty=true
    draw()
  }
  clear()
  return {fire,step,draw,clear}
}
