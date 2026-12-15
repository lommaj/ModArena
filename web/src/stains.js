import * as T from 'three/webgpu'
import { attribute, color, mix, normalMap, smoothstep, texture, uniform, uv, vec2 } from 'three/tsl'
import { canvasMap, rng, vec } from './mesh.js'
import { footprints, tread } from './footprints.js'

const limit=256, tau=2*Math.PI

// Three variants each of a tread, pool, impact with a directional tail and run
// down a wall. R stores thickness, G arrival time, B tread wear.
function atlas() {
  const random=rng(386)
  return canvasMap(768,1024,c=>{
    function pigment(depth,time) {
      return 'rgb('+Math.round(depth*255)+','+Math.round(time*255)+',0)'
    }
    function bead(x,y,w,h,angle,depth,time) {
      c.beginPath()
      c.ellipse(x,y,w,h,angle,0,tau)
      c.fillStyle=pigment(depth,time)
      c.fill()
    }
    function puddle(x,y,w,h,rough) {
      const phases=Array.from({length:5},()=>tau*random())
      const outline=Array.from({length:128},(_,i)=>{
        const a=tau*i/128
        const wave=.105*Math.cos(a*3+phases[0])+.063*Math.sin(a*5+phases[1])+
          .049*Math.cos(a*8+phases[2])+.024*Math.sin(a*15+phases[3])+.018*Math.sin(a*26+phases[4])
        return {x:w*Math.cos(a),y:h*Math.sin(a),wave}
      })
      // The first liquid is nearly circular. Narrow lobes advance outwards
      // at different speeds. Each contour keeps the same underlying phases.
      for(let k=48;k>0;k--) {
        const t=k/48
        c.beginPath()
        for(const p of outline) {
          const r=t*(1+rough*(p.wave*(.47+.53*t)+.034*(random()-.5)))
          c.lineTo(x+p.x*r,y+p.y*r)
        }
        c.fillStyle=pigment(.98-.69*t**4+.02*random(),t*t*.94)
        c.fill()
      }
    }
    for(let row=0;row<3;row++)for(let i=0;i<3;i++) {
      const x=128+256*i,y=384+256*row
      if(row===0) {
        puddle(x,y,84,80,.87+random()*.47)
        for(let j=0;j<43;j++) {
          const a=random()*tau,d=72+random()*38,r=.8+random()**3*6
          bead(x+d*Math.cos(a),y+d*Math.sin(a),r,r*.81,a,.5+random()*.36,.55+.43*random())
        }
      } else if(row===1) {
        for(let j=0;j<48;j++) {
          const a=tau*random(),d=48+random()*56,r=1+random()**3*6
          bead(x+d*Math.cos(a),y+d*Math.sin(a),r*1.46,r,a,.45+random()*.45,random()*.54)
        }
        for(let j=0;j<=i;j++) {
          const a=(random()-.5)*.36
          bead(x+43,y+(random()-.5)*28,21+random()*32,1+random()*3,a,.48,.24)
        }
        puddle(x-16,y,57,65,1.13)
      } else {
        for(let j=0;j<3;j++) {
          const left=x+39*(j-1),top=y-72,dy=(j===1?169:45+random()*99),r=2+random()*5
          const drift=(random()-.5)*22
          for(let k=0;k<=60;k++) {
            const t=k/60
            bead(left+drift*t+Math.sin(t*9)*2,top+dy*t,r*(1-.37*t),4,0,.63,t*.89)
          }
          bead(left+drift+1,top+dy,r*1.32,7,0,.93,.9)
        }
        puddle(x,y-72,68,28,1)
      }
    }
    for(let i=0;i<3;i++)tread(c,128+256*i,128,random)
  },true)
}

function stainMaterial(clock,floor) {
  const origin=attribute('stainOrigin','vec4'),axes=attribute('stainAxes','vec4')
  const params=attribute('stainTiming','vec4')
  const coord=origin.xy.add(axes.xy.mul(uv().x)).add(axes.zw.mul(uv().y))
  const texel=texture(atlas(),coord.clamp(.015,.985).add(origin.zw).div(vec2(3,4)))
  const load=attribute('stainLoad','vec4')
  const side=smoothstep(.32,.68,coord.x)
  const ink=mix(mix(load.x,load.y,side),mix(load.z,load.w,side),smoothstep(.38,.62,coord.y))
  const age=clock.sub(params.x)
  const arrival=texel.g.mul(params.y)
  const elapsed=age.sub(arrival)
  const depth=texel.r.mul(ink)
  const dry=smoothstep(.02,1,elapsed.mul(params.z).div(depth.mul(.7).add(.3)))
  const wet=mix(color(0x690a0f),color(0x380408),depth)
  const material=new T.MeshStandardNodeMaterial({
    alphaTest:.39,polygonOffset:true,polygonOffsetFactor:-1,polygonOffsetUnits:-1
  })
  material.opacityNode=texel.a.mul(smoothstep(-.025,.008,elapsed)).mul(smoothstep(.01,.10,ink.sub(texel.b)))
  const dried=mix(color(0x401814),color(0x210908),depth)
  material.colorNode=mix(wet,dried,dry).mul(params.w)
  material.roughnessNode=mix(depth.mul(-.22).add(.41),.83,dry)
  if(floor?.normalMap) {
    // Preserve the concrete grain at the same scale and registration as the
    // hall floor. Wet, thick fluid smooths over more of the underlying pores.
    const grain=attribute('stainGrain','vec4')
    const tileUV=grain.xy.add(uv().mul(grain.zw)).div(floor.userData.tile)
    const strength=mix(depth.mul(-.33).add(.45),.63,dry)
    material.normalNode=normalMap(texture(floor.normalMap,tileUV),vec2(strength))
  }
  return material
}

// Positions stay fixed after contact. Only the clock changes as the wet front
// advances across the surface, even if the originally sized decal was clipped.
export function stains(scene,profile,floor,obstacles=[]) {
  const clock=uniform(0)
  let random=rng(7201)
  const geometry=new T.PlaneGeometry()
  const attr=name=>{
    const a=new T.InstancedBufferAttribute(new Float32Array(4*limit),4)
    geometry.setAttribute(name,a)
    return a
  }
  const origin=attr('stainOrigin'),axes=attr('stainAxes'),timing=attr('stainTiming')
  const grain=attr('stainGrain'),load=attr('stainLoad')
  const mesh=new T.InstancedMesh(geometry,stainMaterial(clock,floor),limit)
  mesh.frustumCulled=false
  mesh.receiveShadow=true
  mesh.count=0
  scene.add(mesh)
  const buffers=[mesh.instanceMatrix,origin,axes,timing,grain,load]
  const born=new Float64Array(limit)
  const transfer=footprints(clock,obstacles,add),{pools}=transfer
  const u=vec(),v=vec(),center=vec(),matrix=new T.Matrix4()
  let dirty=false,oldest=Infinity
  function remove(i) {
    const last=--mesh.count
    pools.delete(i)
    if(last===i)return
    for(const buffer of buffers) {
      const n=buffer.itemSize
      buffer.array.copyWithin(i*n,last*n,(last+1)*n)
    }
    born[i]=born[last]
    if(pools.has(last)) {
      pools.set(i,pools.get(last))
      pools.delete(last)
    }
    dirty=true
  }
  function evict(pool) {
    let first=0
    for(let i=1;i<mesh.count;i++) {
      const protectedPool=pools.has(i)
      if(protectedPool===pools.has(first)?born[i]<born[first]:!protectedPool)first=i
    }
    if(!pool && pools.has(first))return false
    remove(first)
    return true
  }
  function add({point,normal,box},size,velocity=null,pool=false,trail=false,print=null) {
    const budget=Math.min(limit,profile().maxStains)
    if(!budget || size<=0)return
    const wall=normal.y===0
    // A right-handed pair of tangents aligned to the static box axes. A
    // vertical face always has +Y up, so rivulets cannot run sideways.
    if(wall)u.set(normal.z,0,-normal.x)
    else u.set(1,0,0)
    v.crossVectors(normal,u)
    const along=velocity?.dot(u)??0,across=velocity?.dot(v)??0
    const angle=print?print.yaw:wall?0:velocity?Math.atan2(across,along):random()*tau
    const c=Math.cos(angle),s=Math.sin(angle)
    const stretch=velocity?Math.min(1.1,Math.sqrt(along*along+across*across)*.36):0
    const width=print?print.width:size*(wall?.64:trail?1.27:pool?.94+random()*.18:1+stretch*.62)
    const height=print?size:wall?size*(1.35+random()):trail?Math.min(.114,size*.4):
      size*(pool?.71+random()*.27:.74+random()*.19)/(1+.27*stretch)
    center.copy(point)
    if(wall)center.y-=height*72/256
    const rx=(Math.abs(c)*width+Math.abs(s)*height)*.5
    const ry=(Math.abs(c)*height+Math.abs(s)*width)*.5
    const x=center.dot(u),y=center.dot(v)
    const x1=box.min.dot(u)-x,x2=box.max.dot(u)-x,y1=box.min.dot(v)-y,y2=box.max.dot(v)-y
    const left=Math.max(-rx,Math.min(x1,x2)),right=Math.min(rx,Math.max(x1,x2))
    const low=Math.max(-ry,Math.min(y1,y2)),high=Math.min(ry,Math.max(y1,y2))
    const w=right-left,h=high-low
    if(w<=0 || h<=0)return
    while(mesh.count>=budget)if(!evict(pool))return
    const i=mesh.count++
    center.addScaledVector(u,(left+right)*.5).addScaledVector(v,(low+high)*.5)
    // The flush paint and drain covers sit a few millimetres above the
    // nominal floor. Keep splashes on top of those details.
    const ground=normal.y===1 && Math.abs(point.y)<1e-5
    const lift=ground?(Math.abs(Math.abs(point.x)-3.52)<.245+rx?.0065:.0045):0
    center.addScaledVector(normal,lift+.00035+.00045*random())
    matrix.makeBasis(u.multiplyScalar(w),v.multiplyScalar(h),normal).setPosition(center)
    mesh.setMatrixAt(i,matrix)
    // Invert the original stamp transform at the clipped rectangle's lower
    // corner. The crop never squeezes the texture or moves the impact point.
    const scaleX=(print?.mirror??1)/width
    origin.setXYZW(i,.5+(left*c+low*s)*scaleX,.5+(low*c-left*s)/height,
      Math.floor(random()*3),print?3:wall?0:pool?2:1)
    grain.setXYZW(i,left-Math.min(x1,x2),low-Math.min(y1,y2),w,h)
    axes.setXYZW(i,w*c*scaleX,-w*s/height,h*s*scaleX,h*c/height)
    if(print)load.setXYZW(i,...print.load)
    else load.setXYZW(i,1,1,1,1)
    const spread=pool?1.85+random()*2.3:wall?.54+random()*1.2:.035
    const dry=(pool?13:wall?8:5)*(1+random()*.46)
    timing.setXYZW(i,clock.value,spread,1/dry,.78+random()*.35)
    born[i]=clock.value
    if(pool && normal.y===1)pools.set(i,{box,x:point.x,z:point.z,c,s,width,height,born:clock.value,spread,dry})
    oldest=Math.min(oldest,clock.value)
    dirty=true
  }
  function step(dt) {
    clock.value+=dt
    const {maxStains,lifetime}=profile()
    if(lifetime && clock.value-oldest>lifetime) {
      oldest=Infinity
      for(let i=mesh.count-1;i>=0;i--) {
        if(clock.value-born[i]>lifetime)remove(i)
        else oldest=Math.min(oldest,born[i])
      }
    }
    while(mesh.count>maxStains)evict(true)
  }
  function draw() {
    if(dirty && mesh.count)for(const buffer of buffers)buffer.needsUpdate=true
    dirty=false
  }
  function clear() {
    random=rng(7201)
    transfer.clear()
    mesh.count=0
    oldest=Infinity
    clock.value=0
    dirty=false
  }
  return {add,step,draw,clear,footprint:transfer.footprint}
}
