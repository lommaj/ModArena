import * as T from 'three/webgpu'
import { metal, rng, vec } from './mesh.js'

const budget=72,tau=2*Math.PI
const axes=['x','y','z']

// Closed rings form a torn core and smaller strands. The thin angular
// shell fragment uses a folded outer face with a brighter broken edge.
function debris(kind) {
  const xyz=[],indices=[],colors=[],uv=[]
  const random=rng(714+kind),tint=new T.Color()
  const hard=kind===2,n=hard?6:10
  function strip(rows) {
    const start=xyz.length/3
    for(const [j,[x,y,z,r,h,color]] of rows.entries()) {
      const base=xyz.length/3
      for(let i=0;i<n;i++) {
        const a=tau*i/n,bump=.8+.34*random()
        xyz.push(x+random()*.085,y+Math.cos(a)*r*bump,z+Math.sin(a)*h*bump)
        tint.setHex(color).multiplyScalar(.61+.6*random())
        colors.push(tint.r,tint.g,tint.b)
        uv.push(x*.46+.46,.5+.38*Math.sin(a))
        const p=base+i,q=base+(i+1)%n
        if(j)indices.push(p-n,q-n,p,p,q-n,q)
      }
    }
    const end=xyz.length/3-n
    for(let i=1;i<n-1;i++)indices.push(start,start+i+1,start+i,end,end+i,end+i+1)
  }
  if(hard)strip([
    [-1,0,-.22,.31,.4,0x90847a],[-.65,-.04,0,.96,.98,0x454742],
    [.25,.03,.12,.73,.89,0x242c2e],[.6,.32,.15,.55,.8,0x657377],[.86,.8,.33,.16,.39,0xa3a5a2]
  ])
  else {
    strip([
      [-.97,.34,0,.18,.26,0x540c1c],[-.65,-.12,.08,.63,.65,0x9c2832],
      [-.28,0,0,.97,.98,0x791628],[.12,-.12,-.05,.83,.86,0x5d0b18],
      [.48,.07,.1,.64,.73,0xba4c43],[.84,.31,.04,.33,.29,0x550c1a]
    ])
    strip([
      [-.74,.41,.11,.1,.13,0x711023],[-.34,.75,.25,.28,.37,0xab3740],
      [.18,.46,.36,.23,.32,kind?0xd69f7c:0x751628],[.65,.49,.18,.18,.25,0xb45349],
      [.99,.22,.09,.04,.05,0x740f1b]
    ])
    if(kind===1)strip([
      [-.88,.05,-.21,.18,.23,0x772228],[.13,-.29,-.54,.44,.39,0xb8624c],
      [.67,-.18,-.27,.32,.35,0xefbb8f],[.98,-.31,-.31,.18,.19,0x885046]
    ])
  }
  const geo=new T.BufferGeometry()
  geo.setAttribute('position',new T.Float32BufferAttribute(xyz,3))
  geo.setAttribute('color',new T.Float32BufferAttribute(colors,3))
  geo.setAttribute('uv',new T.Float32BufferAttribute(uv,2))
  geo.setIndex(indices)
  geo.computeVertexNormals()
  return geo
}

// Sweep the centre against expanded boxes. A normal chosen by earliest
// entry works on all six faces, even on thin stair treads. If a source was
// already touching a wall, recover to the nearest face first.
function sweep(pos,d,r,obstacles,hit) {
  let first=1
  hit.box=null
  const x0=Math.min(pos.x,pos.x+d.x)-r,x1=Math.max(pos.x,pos.x+d.x)+r
  const y0=Math.min(pos.y,pos.y+d.y)-r,y1=Math.max(pos.y,pos.y+d.y)+r
  const z0=Math.min(pos.z,pos.z+d.z)-r,z1=Math.max(pos.z,pos.z+d.z)+r
  for(const box of obstacles) {
    const {min,max}=box
    if(min.x>x1 || min.y>y1 || min.z>z1 || max.x<x0 || max.y<y0 || max.z<z0)continue
    let enter=-Infinity,exit=first,face,sign,nearest=Infinity,inside,side
    for(const k of axes) {
      const a=min[k]-r-pos[k],b=max[k]+r-pos[k]
      if(-a<nearest){nearest=-a;inside=k;side=-1}
      if(b<nearest){nearest=b;inside=k;side=1}
      if(!d[k])continue
      const t=(d[k]>0?a:b)/d[k]
      if(t>enter){enter=t;face=k;sign=d[k]>0?-1:1}
      exit=Math.min(exit,(d[k]>0?b:a)/d[k])
    }
    if(exit<0 || enter>exit)continue
    if(enter<0){face=inside;sign=side}
    first=Math.max(0,enter)
    hit.box=box
    hit.normal.setScalar(0)[face]=sign
    hit.point.copy(pos).addScaledVector(d,first).clamp(min,max)
    hit.point[face]=sign>0?max[face]:min[face]
    hit.depth=enter<0?nearest:0
  }
  return first
}

// One scene-wide circular pool. The chips do not add rigid bodies or
// interfere with the joint solver. Render once after all fixed ticks.
export function fragments(scene,m,obstacles,patches,gravity=9.81) {
  const soft=metal(0xffffff,.015,.32,{vertexColors:true,normalMap:m?.grain??null})
  const rigid=metal(0xffffff,.54,.47,{vertexColors:true,flatShading:true})
  const batches=[soft,soft,rigid].map((material,kind)=>{
    const batch=new T.InstancedMesh(debris(kind),material,budget)
    batch.frustumCulled=false
    batch.castShadow=batch.receiveShadow=true
    batch.count=0
    scene.add(batch)
    return batch
  })
  const pool=Array.from({length:budget},()=>({
    pos:vec(),v:vec(),angle:vec(),spin:vec(),scale:vec(),life:0
  }))
  const transform=new T.Object3D(),delta=vec()
  const hit={point:vec(),normal:vec(),box:null}
  let next=0,live=0,dirty=false,random=rng(9401)

  function emit(origin,velocity,normal,surface,count) {
    for(let i=0;i<Math.min(12,count);i++) {
      const p=pool[next]
      next=(next+1)%budget
      if(!p.life)live++
      p.hard=surface==='plate' || (surface==='vest' && i%3===1)
      p.mark=!p.hard && i%3===0
      p.kind=p.hard?2:random()<.28?1:0
      const size=.014+.024*random()**2
      p.r=size*(p.hard?.28:.69)
      p.scale.set(size*(1.12+.62*random()),p.r,size*(.53+.42*random()))
      p.pos.copy(origin)
      p.v.copy(velocity).addScaledVector(normal,.55+2*random())
      p.v.x+=4.2*(random()-.5)
      p.v.y+=3*random()-.44
      p.v.z+=4.2*(random()-.5)
      p.angle.set(tau*random(),tau*random(),tau*random())
      p.spin.set(random()-.5,random()-.5,random()-.5).multiplyScalar(40)
      p.asleep=false
      p.life=8+4*random()
      dirty=true
    }
  }
  function wave(origin,field) {
    for(const p of pool)if(p.life) {
      const force=field(p.pos)
      if(force<=0)continue
      delta.subVectors(p.pos,origin).normalize()
      delta.y+=.57
      p.v.addScaledVector(delta,7*force)
      p.spin.set(delta.z,.43,-delta.x).multiplyScalar(17*force)
      p.asleep=false
    }
  }
  function step(dt) {
    if(!live || dt<=0)return
    for(const p of pool)if(p.life) {
      p.life=Math.max(0,p.life-dt)
      if(!p.life){live--;dirty=true;continue}
      if(p.asleep){
        if(p.life<.45)dirty=true
        continue
      }
      dirty=true
      p.v.y-=gravity*dt
      p.angle.addScaledVector(p.spin,dt)
      let time=dt
      for(let contact=0;contact<3 && time>0;contact++) {
        delta.copy(p.v).multiplyScalar(time)
        const fraction=sweep(p.pos,delta,p.r,obstacles,hit)
        p.pos.addScaledVector(delta,fraction)
        if(!hit.box)break
        const n=hit.normal
        p.pos.addScaledVector(n,hit.depth+.00005)
        time*=1-fraction
        const speed=-p.v.dot(n)
        if(speed<=0)continue
        if(p.mark && speed>1) {
          patches?.add(hit,p.r*5,p.v)
          p.mark=false
        }
        p.v.addScaledVector(n,speed).multiplyScalar(p.hard?.81:.56)
          .addScaledVector(n,speed*(p.hard?.39:.19))
        p.spin.multiplyScalar(.63)
        if(n.y===1 && p.v.lengthSq()<.07) {
          p.asleep=true
          p.v.setScalar(0)
          p.angle.x=p.angle.z=0
          break
        }
      }
    }
  }
  function draw() {
    if(!dirty)return
    for(const b of batches)b.count=0
    for(const p of pool)if(p.life) {
      transform.position.copy(p.pos)
      transform.rotation.set(p.angle.x,p.angle.y,p.angle.z,'YXZ')
      transform.scale.copy(p.scale).multiplyScalar(Math.min(1,p.life/.45))
      transform.updateMatrix()
      const b=batches[p.kind]
      b.setMatrixAt(b.count++,transform.matrix)
    }
    for(const b of batches)if(b.count)b.instanceMatrix.needsUpdate=true
    dirty=false
  }
  function clear() {
    for(const p of pool)p.life=0
    for(const b of batches)b.count=0
    next=live=0
    dirty=false
    random=rng(9401)
  }
  return {emit,wave,step,draw,clear,get count(){return live}}
}
