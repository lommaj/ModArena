import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import { glassContacts } from './glass-contacts.js'
import { batch,box,canvasMap,mesh,metal,pipe,rng,vec } from './mesh.js'

const w=.96,h=.86
const depth={glass:.018,timber:.046}

function frame(m) {
  const group=new T.Group()
  for(const s of [-1,1]) {
    const x=s*(w+.048)
    box(group,m.beam,[x,0,0],[.096,1.88,.125],.008)
    box(group,m.dark,[x,-.85,0],[.17,.18,.45],.012)
    box(group,m.steel,[x,.935,0],[.106,.034,.135],.005)
    for(const y of [-.63,.64]) {
      box(group,m.old,[x,y,0],[.106,.26,.14],.005)
      box(group,m.chalk,[x,y,0],[.108,.057,.141])
      for(const offset of [-.09,.09])pipe(group,m.silver,[x,y+offset,.07],[x,y+offset,.079],.012,6)
    }
  }
  return batch(group)
}

// Shared panel coordinates keep the grain continuous across a split.
function lumber() {
  const random=rng(4921)
  const map=canvasMap(1024,1024,(c,width,height)=>{
    c.fillStyle='#a57c58'
    c.fillRect(0,0,width,height)
    for(let board=0;board<8;board++) {
      const left=board*128,kx=left+26+random()*76,ky=100+random()*824
      c.fillStyle='rgba(60,30,16,'+(random()*.45)+')'
      c.fillRect(left,0,128,height)
      for(let i=0;i<480;i++) {
        const x=left+random()*128,phase=random()*7
        c.strokeStyle=random()<.54?'#46211032':'#ffe3ae36'
        c.lineWidth=.4+random()*1.8
        c.beginPath()
        const start=random()*1400-400
        c.moveTo(x,start)
        for(let y=start;y<start+390;y+=7) {
          const bend=(x-kx)*1.6*Math.exp(-(((x-kx)/23)**2+((y-ky)/60)**2))
          c.lineTo(x+bend+3*Math.sin(y*.012+board)+Math.sin(y*.045+phase),y)
        }
        c.stroke()
      }
      for(let i=7;i>0;i--) {
        c.beginPath()
        c.ellipse(kx,ky,i*1.9,i*5.7,0,0,2*Math.PI)
        c.fillStyle=i%2?'#57331e65':'#d4905744'
        c.fill()
      }
    }
  })
  return metal(0xffffff,0,.81,{map})
}

function boards(add,face,edge) {
  const random=rng(416)
  for(let i=0;i<8;i++) {
    const a=-w+i*w/4+.004,b=a+w/4-.008,y=(random()-.5)*.56
    const count=5+Math.floor(random()*9),slope=(random()-.5)*.21
    const seam=Array.from({length:count+1},(_,j)=>{
      const t=(j+(j===0 || j===count?0:random()*.76-.38))/count
      return [a+(b-a)*t,y+slope*(t-.5)+(random()-.5)*.19]
    })
    // Keep each collision hull short of the interlocking teeth.
    for(const s of [-1,1]) {
      const end=[[a,s*h],[b,s*h]]
      const hull=[...end,[b,y+slope*.5+s*.078],[a,y-slope*.5+s*.078]]
      add([...end,...seam.slice().reverse()],hull,face,edge)
    }
  }
}

// Two irregular rings share their endpoints. Splitting alternate outer
// cells avoids a regular fan and keeps the complete pane at 40 bodies.
function shards(add,edge) {
  const random=rng(561),center=[.16,-.26],outer=[],inner=[]
  const corners=[[-w,-h],[w,-h],[w,h],[-w,h]]
  const faces=[.29,.38,.49].map(opacity=>metal(0x95c8d3,.36,.115,{transparent:true,opacity,depthWrite:false}))
  const cell=points=>add(points,points,faces[Math.floor(random()*3)],edge)
  for(let i=0;i<4;i++)for(let j=0;j<4;j++) {
    const t=j?(j+random()*.56-.28)/4:0
    const point=corners[i].map((v,k)=>v+(corners[(i+1)%4][k]-v)*t)
    const r=.24+random()*.29
    outer.push(point)
    inner.push(point.map((v,k)=>center[k]+r*(v-center[k])))
  }
  for(let i=0;i<16;i++) {
    const j=(i+1)%16
    cell([center,inner[i],inner[j]])
    if(i%2)cell([inner[i],outer[i],outer[j],inner[j]])
    else {
      cell([inner[i],outer[i],outer[j]])
      cell([inner[i],outer[j],inner[j]])
    }
  }
}

function build(scene,center,kind) {
  const glass=kind==='glass',d=depth[kind],random=rng(304),pieces=[]
  const group=new T.Group()
  scene.add(group)
  function add(points,hull,face,edge) {
    const pivot=vec()
    for(const [x,y] of hull)pivot.add(vec(x,y,0))
    pivot.multiplyScalar(1/hull.length)
    const shape=new T.Shape(points.map(p=>new T.Vector2(...p)))
    const geo=new T.ExtrudeGeometry(shape,{depth:d,bevelEnabled:false})
    const {uv,position}=geo.attributes
    for(let i=0;i<uv.count;i++)uv.setXY(i,.5+position.getX(i)/(2*w),.5+position.getY(i)/(2*h))
    geo.translate(-pivot.x,-pivot.y,-d/2)
    const node=mesh(group,geo,[face,edge])
    node.castShadow=node.receiveShadow=!glass
    const verts=[]
    let area=0
    for(const [i,[x,y]] of hull.entries()) {
      const [u,v]=hull[(i+1)%hull.length]
      area+=x*v-y*u
      for(const z of [-d/2,d/2])verts.push((x-pivot.x)*.965,(y-pivot.y)*.965,z)
    }
    const mass=Math.max(.035,Math.abs(area)*(glass?1.15:2.4))
    const shapeDesc=R.ColliderDesc.convexHull(new Float32Array(verts))
      .setMass(mass).setFriction(glass?.33:.68).setRestitution(glass?.29:.14)
    // Coplanar glass edges can wedge and launch each other on release.
    // Group 2 skips glass-to-glass pairs but still contacts the default world.
    if(glass)shapeDesc.setCollisionGroups(0x00020001)
    const spin=vec(random()-.5,random()-.5,random()-.5).multiplyScalar(glass?31:16)
    pieces.push({node,shapeDesc,spin,mass,offset:pivot.add(center),speed:.68+random()*.54,surface:glass?'plate':'cloth'})
  }
  if(glass)shards(add,metal(0xc3e1e4,.32,.14,{emissive:0x203d41}))
  else boards(add,lumber(),metal(0xa77447,0,.89))
  return {pieces,group}
}

export function panelStage(scene,world,m,subject,obstacles,enabled=true,material='glass') {
  const center=vec(...subject).add(vec(0,.94,1))
  const posts=frame(m),pane=new T.Group()
  posts.position.copy(center)
  pane.position.copy(center)
  scene.add(posts,pane)
  const tint=metal(0x6bbacc,.45,.11,{transparent:true,opacity:.33,depthWrite:false})
  box(pane,tint,[0,0,0],[2*w,2*h,depth.glass],.004)
  for(const y of [.38,.42])box(pane,m.chalk,[0,y,.011],[2*w,.013,.001])
  const panels={glass:build(scene,center,'glass'),timber:build(scene,center,'timber')}
  const props=[...panels.glass.pieces,...panels.timber.pieces]
  const glass=glassContacts(world,panels.glass.pieces)
  const mounts=[]
  let panel,stress,broken
  function mount(pos,size) {
    const bounds=new T.Box3().setFromCenterAndSize(pos,vec(...size))
    obstacles.push(bounds)
    const collider=world.createCollider(R.ColliderDesc.cuboid(...size.map(n=>n/2)).setTranslation(pos.x,pos.y,pos.z))
    return {bounds,collider}
  }
  function remove(item) {
    world.removeCollider(item.collider,true)
    const index=obstacles.indexOf(item.bounds)
    if(index!==-1)obstacles.splice(index,1)
  }
  // Standing parts have no rigid body. Match the posed bones until their
  // own ragdoll colliders take over, including partial transitions.
  const proxies=new Map(),rotation=new T.Quaternion(),point=vec()
  function beforeStep(rig) {
    if(!broken)return
    for(const p of rig.parts) {
      let proxy=proxies.get(p)
      if(p.body) {
        if(proxy) {
          world.removeCollider(proxy,true)
          proxies.delete(p)
        }
        continue
      }
      if(!proxy) {
        const {x,y,z}=p.size,r=Math.min(x,y,z)*.19
        proxy=world.createCollider(R.ColliderDesc.roundCuboid(x/2-r,y/2-r,z/2-r,r))
        proxies.set(p,proxy)
      }
      proxy.setRotation(p.node.getWorldQuaternion(rotation))
      proxy.setTranslation(point.copy(p.center).applyMatrix4(p.node.matrixWorld))
    }
    if(material==='glass')glass.sample(rig,proxies)
  }
  function reset() {
    glass.reset()
    for(const proxy of proxies.values())world.removeCollider(proxy,true)
    proxies.clear()
    if(panel)remove(panel)
    panel=null
    for(const item of mounts)remove(item)
    mounts.length=0
    for(const p of props) {
      if(p.body)world.removeRigidBody(p.body)
      p.body=null
      p.node.visible=true
      p.node.position.copy(p.offset)
      p.node.quaternion.identity()
    }
    broken=false
    stress=0
    posts.visible=enabled
    pane.visible=enabled && material==='glass'
    panels.glass.group.visible=false
    panels.timber.group.visible=enabled && material==='timber'
    if(!enabled)return
    for(const s of [-1,1])mounts.push(mount(center.clone().add(vec(s*(w+.048),0,0)),[.096,1.88,.125]))
    panel=mount(center,[2*w,2*h,depth[material]])
  }
  function wave(origin,field) {
    if(!enabled)return
    const {group,pieces}=panels[material]
    if(!broken) {
      // Sample the exposed face, never the interior of our own obstacle.
      const load=field(panel.bounds.clampPoint(origin,vec()))
      if(!load)return
      stress+=load
      if(material==='glass' && stress>.22) {
        pane.visible=false
        group.visible=true
      }
      if(stress<(material==='glass'?.61:1.04))return
      remove(panel)
      panel=null
      broken=true
    }
    for(const p of pieces) {
      if(!p.node.visible)continue
      const pos=p.node.position,load=field(pos)
      if(!p.body) {
        p.body=world.createRigidBody(R.RigidBodyDesc.dynamic()
          .setTranslation(pos.x,pos.y,pos.z).setCcdEnabled(true).setAngvel(p.spin.clone().multiplyScalar(load))
          .setLinearDamping(.48).setAngularDamping(.72))
        world.createCollider(p.shapeDesc,p.body)
      }
      if(!load)continue
      const impulse=pos.clone().sub(origin).normalize()
      impulse.y+=.34
      impulse.setLength(Math.min(9,load*p.speed*(material==='glass'?5.1:3.4))*p.mass)
      p.body.applyImpulse(impulse,true)
    }
  }
  function sync(onImpact) {
    if(!broken)return
    if(onImpact && material==='glass')glass.resolve(onImpact)
    for(const {node,body} of panels[material].pieces) {
      if(!body)continue
      node.position.copy(body.translation())
      node.quaternion.copy(body.rotation())
    }
  }
  if(!Object.hasOwn(panels,material))material='glass'
  return {props,glass,reset,wave,beforeStep,sync,get material(){return material},get enabled(){return enabled},
    get broken(){return broken},get cracked(){return !broken && panels.glass.group.visible},
    setBarrier(value){enabled=value},
    setMaterial(value){if(Object.hasOwn(panels,value))material=value}}
}
