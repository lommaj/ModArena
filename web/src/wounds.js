import * as T from 'three/webgpu'
import { cutSurface } from './cut-surface.js'
import { patchGeometry } from './projection.js'
import { canvasMap, mesh, metal, rng, vec } from './mesh.js'

const tau=2*Math.PI

// A small library of asymmetric tears. A wet centre, feathered border and
// directionally scattered flecks share a projection, so the edges stay registered.
function woundMap(seed,cloth) {
  const random=rng(seed)
  return canvasMap(512,512,c=>{
    c.translate(256,206)
    function edge(width,height,color,roughness=.25) {
      c.beginPath()
      for(let j=0;j<150;j++) {
        const a=tau*j/150
        const k=1+roughness*(Math.sin(a*5+.2)+.5*Math.sin(a*9)+random()-.6)
        c.lineTo(Math.sin(a)*width*k,Math.cos(a)*height*k)
      }
      c.fillStyle=color
      c.fill()
    }
    function run(x,length,width) {
      const drift=(random()-.5)*24
      c.beginPath()
      c.moveTo(x,2)
      c.bezierCurveTo(x+14,54,x-12+drift,length*.72,x+drift,length)
      c.lineWidth=width
      c.strokeStyle='#51070acf'
      c.stroke()
      c.beginPath()
      c.ellipse(x+drift,length,width*.68,width,0,0,tau)
      c.fillStyle='#540308'
      c.fill()
    }
    if(!cloth)for(let i=0;i<4;i++)run((random()-.5)*72,77+random()*190,2+random()*7)
    for(let i=0;i<12;i++)edge(152-i*6,125-i*4,cloth?'#31070c14':'#5511180f')
    for(let i=0;i<390;i++) {
      const angle=tau*random(),r=213*random()**1.9
      const size=(1.2+random()**4*9)*(1-r/265)
      c.beginPath()
      c.ellipse(Math.sin(angle)*r,Math.cos(angle)*r*.87,size,size*(1+random()),-angle,0,tau)
      c.fillStyle=i%3?'#570810c4':'#891417a2'
      c.fill()
    }
    c.rotate((random()-.5)*1.38)
    edge(108,84,'#56090dbb')
    edge(87,59,'#721119e5')
    edge(81,40,'#42050c')
    for(let i=0;i<100;i++) {
      const x=(random()-.5)*160,y=(random()-.5)*64
      c.beginPath()
      c.moveTo(x,y)
      c.lineTo(x+(random()-.5)*33,y+Math.sign(y)*random()*(cloth?43:24))
      c.strokeStyle=cloth?(i%3?'#100d0ac9':'#b18e69b5'):(i%4?'#861720dd':'#df796999')
      c.lineWidth=1+random()*3
      c.stroke()
    }
    edge(66,26,'#280208',.33)
    edge(55,13,'#100107',.3)
  })
}

export function wounds() {
  const stains=[],materials=[]
  function add(part,obj,point,axis) {
    const cloth=part.surface!=='skin'
    const down=vec(0,-1,0).applyQuaternion(part.node.getWorldQuaternion(new T.Quaternion()).invert())
    const patch=patchGeometry(obj.geometry,point,axis,down,cloth?.174:.134,true)
    if(!patch)return
    const index=stains.length%4+(cloth?4:0)
    if(!materials[index])materials[index]=metal(0xffffff,.014,cloth?.55:.235,{
      map:woundMap(2107+index,cloth),transparent:true,depthWrite:false,polygonOffset:true,
      polygonOffsetFactor:-1,polygonOffsetUnits:-2,alphaTest:.012
    })
    patch.mesh=mesh(part.node,patch.geometry,materials[index])
    patch.mesh.frustumCulled=false
    patch.mesh.receiveShadow=true
    stains.push(patch)
  }
  function update(dt) {
    for(const patch of stains)patch.update(dt)
  }
  function clear() {
    for(const p of stains) {
      p.mesh.removeFromParent()
      p.geometry.dispose()
    }
    stains.length=0
  }
  return {add,update,clear}
}

export function opening(m,random,r,surface,profile=null,joint=profile?.joint) {
  const g=new T.Group()
  // The same joint on both halves must have the same folds and fracture.
  let seed=0
  for(const c of joint??'')seed=(Math.imul(31,seed)+c.charCodeAt(0))>>>0
  const phase=(joint?rng(seed)():random())*tau
  cutSurface(g,m.cut,r,phase,profile,surface,joint)
  return g
}
