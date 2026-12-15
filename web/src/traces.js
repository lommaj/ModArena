import * as T from 'three/webgpu'
import { batch, oval, pipe, rng, vec } from './mesh.js'

import { opening, wounds } from './wounds.js'
import { cutProfile } from './cut-surface.js'
import { stains } from './stains.js'
import { tissue } from './tissue.js'

const tau=2*Math.PI, up=vec(0,1,0), forward=vec(0,0,1)
// All effects are cosmetic. Each mark is attached in local space so it follows
// a section when it changes parent or becomes a dynamic body.
function fracture(m,random) {
  const g=new T.Group()
  oval(g,m.black,[0,0,-.007],[.042,.034,.017])
  oval(g,m.wound,[0,0,.003],[.031,.026,.014])
  for(let i=0;i<14;i++) {
    const a=i*tau/14,c=Math.cos(a),s=Math.sin(a)
    const r=.024+.014*random()
    oval(g,i%4?m.guard:m.silver,[c*r,s*r*.83,.004],[.012,.006,.005],[0,.31,a])
    if(i%3===0)pipe(g,m.black,[c*r,s*r,.002],[c*r*1.76,s*r*1.41,.003],.0017,5)
  }
  return batch(g)
}

// If supplied, the hall advances, draws and resets the shared decals once for
// the whole squad. Each character still owns its spray, sources and wounds.
export function traces(scene,rig,m,obstacles,cfg,profile,sharedStains=null,debris=null) {
  const flesh=tissue(rig),injuries=wounds()
  let random=rng(3183)
  const marks=[],bleeds=[]
  const patches=sharedStains??stains(scene,profile,m.floor)
  const spray=Array.from({length:220},()=>({pos:vec(),v:vec(),age:0,r:0,chip:false}))
  let active=0
  const surface=new T.Ray(),end=vec(),delta=vec(),sourcePos=vec(),down=vec(0,-.267,0)
  const hit={point:vec(),normal:vec(),box:null}
  const temp=new T.Object3D()
  const drops=new T.InstancedMesh(new T.IcosahedronGeometry(1,1),m.wound,224)
  const chips=new T.InstancedMesh(new T.TetrahedronGeometry(1),m.armor,72)
  for(const inst of [drops,chips]) {
    inst.frustumCulled=false
    inst.count=0
    inst.receiveShadow=true
    scene.add(inst)
  }
  function mount(part,obj,pos,normal,roll=true) {
    part.node.add(obj)
    obj.position.copy(pos)
    obj.quaternion.setFromUnitVectors(forward,normal)
    if(roll)obj.rotateZ(random()*tau)
    marks.push(obj)
    for(const child of obj.children)child.userData.part=part
    return obj
  }
  function mark(p,point,normal,obj,opened=false,glass=null) {
    // A second impact can shed more pieces from an already loose section.
    if(!opened && !glass && p.cut)scatter(p,point,normal,Math.min(3,cfg.damage.gibs??6))
    // Allow additional marks on a fallen section, with a per-part upper bound.
    if(glass || p.hits<=Math.max(4,cfg.damage.breakAfter)) {
      const q=p.node.getWorldQuaternion(new T.Quaternion()).invert()
      const spot=p.node.worldToLocal(point.clone())
      const axis=normal.clone().applyQuaternion(q)
      if(p.surface==='plate')mount(p,fracture(m,random),spot,axis)
      else {
        flesh.damage(p,spot,axis,glass?.026:.037,false)
        injuries.add(p,obj,spot,axis,!!glass)
        const source=glass?.shard??new T.Object3D()
        source.position.copy(spot)
        source.quaternion.setFromUnitVectors(forward,axis)
        p.node.add(source)
        marks.push(source)
        bleed(source,.016,true)
        return source
      }
    }
  }
  function scatter(p,point,normal,count) {
    if(!debris || !count || !p.body)return
    const arm=point.clone().sub(p.body.worldCom())
    const velocity=vec().crossVectors(p.body.angvel(),arm).add(p.body.linvel())
    debris.emit(point,velocity,normal,p.surface,count)
  }
  function open(p) {
    const size=Math.min(p.size.x,p.size.z)
    const fallback=size*(p===rig.head?.39:.48)
    const axis=p===rig.chest||p===rig.head?up.clone():vec(0,-1,0)
    const shoulder=p.parent===rig.chest && p.side
    if(shoulder)axis.set(p.side,-.22,0).normalize()
    function close(part,other,point,direction) {
      const profile=cutProfile(part,other)
      const r=profile?.radius??fallback
      if(profile) {
        if(part.surface!=='plate')flesh.edge(profile)
      } else {
        // On closed kit meshes the joint can be buried under a collar or
        // cuff. Start at the visible end instead of crushing it to the pivot.
        part.node.updateMatrixWorld(true)
        const start=part.node.localToWorld(point.clone().addScaledVector(direction,r))
        const ray=direction.clone().negate().transformDirection(part.node.matrixWorld)
        const end=new T.Raycaster(start,ray,0,r*1.5).intersectObjects(part.meshes,false)[0]
        if(end)point=part.node.worldToLocal(end.point)
        flesh.damage(part,point,direction,r,true)
      }
      const obj=opening(m,random,r,p.surface,profile,p.id)
      const source=mount(part,obj,profile?.center??point,profile?.axis??direction,false)
      bleed(source,r,false)
      return source
    }
    const anchor=close(p.parent,p,p.offset,axis)
    const detached=close(p,p.parent,vec(),shoulder?up:axis.clone().negate())
    if(debris)scatter(p,detached.getWorldPosition(vec()),detached.getWorldDirection(vec()),cfg.damage.gibs??6)
    return anchor
  }
  function bleed(source,r,minor) {
    bleeds.push({source,r,minor,time:0,pooled:false,next:minor?.23:0,last:vec(),box:null})
  }
  function emit(point,chip,r) {
    const a=spray[active++]
    a.pos.copy(point)
    a.age=0
    a.r=r
    a.chip=chip
    return a.v
  }
  function burst(point,dir,split,surface,limit=spray.length) {
    const count=Math.min(cfg.damage.particles,spray.length,limit)
    active=Math.min(active,spray.length-count)
    for(let i=0;i<count;i++) {
      const chip=(surface==='plate'||surface==='vest') && i<Math.ceil(count*.19)
      const v=emit(point,chip,(.005+random()**2*.015)*(split?1.1:.83))
      v.copy(dir).multiplyScalar((chip?-1:1)*(.31+random()*1.8))
      v.add(delta.set((random()-.5)*3.8,random()*3.26-.7,(random()-.5)*3.8))
      if(!split)v.multiplyScalar(.74)
    }
  }
  // Reject most obstacles with the swept segment's bounds. The contact and
  // scratch vectors are used synchronously and belong to this character.
  function contact(pos,delta) {
    let nearest=delta.lengthSq()
    if(!nearest)return
    surface.origin.copy(pos)
    surface.direction.copy(delta).normalize()
    const x=pos.x+delta.x,y=pos.y+delta.y,z=pos.z+delta.z
    const x0=Math.min(x,pos.x),x1=Math.max(x,pos.x)
    const y0=Math.min(y,pos.y),y1=Math.max(y,pos.y)
    const z0=Math.min(z,pos.z),z1=Math.max(z,pos.z)
    hit.box=null
    for(const box of obstacles) {
      const {min,max}=box
      if(max.y<y0 || min.y>y1 || max.x<x0 || min.x>x1 || max.z<z0 || min.z>z1)continue
      if(!surface.intersectBox(box,end))continue
      const dist=end.distanceToSquared(pos)
      if(dist>nearest+1e-12)continue
      // Only inward crossings leave a mark. Check the moving axes, so that
      // a vertical segment right on a step edge still finds the top face.
      const n=hit.normal
      if(delta.y && Math.abs(end.y-(delta.y<0?max.y:min.y))<1e-7)n.set(0,-Math.sign(delta.y),0)
      else if(delta.x && Math.abs(end.x-(delta.x<0?max.x:min.x))<1e-7)n.set(-Math.sign(delta.x),0,0)
      else if(delta.z && Math.abs(end.z-(delta.z<0?max.z:min.z))<1e-7)n.set(0,0,-Math.sign(delta.z))
      else continue
      nearest=dist
      hit.box=box
      hit.point.copy(end)
    }
    if(hit.box)return hit
  }
  function deposit(b,pos) {
    const floor=contact(pos,down)
    if(!floor || floor.normal.y!==1) {
      b.box=null
      return
    }
    // A moving section draws a trail instead of feeding a pool at the first
    // point it passed over. Never connect samples across a gap or stair edge.
    if(floor.box===b.box) {
      delta.subVectors(floor.point,b.last)
      const travel=delta.length()
      if(travel<.035 && !b.pooled) {
        patches.add(floor,(b.minor?.23:.54+b.r*5)*cfg.damage.poolScale,null,true)
        b.pooled=true
      } else if(travel>=.035 && travel<.48 && pos.y-floor.point.y<.16) {
        floor.point.lerp(b.last,.5)
        patches.add(floor,travel,delta,false,true)
        floor.point.addScaledVector(delta,.5)
      }
    }
    b.box=floor.box
    b.last.copy(floor.point)
  }
  function step(dt) {
    if(!sharedStains)patches.step(dt)
    for(const b of bleeds) {
      if(b.time>3.1 && (b.pooled||b.minor))continue
      b.time+=dt
      if(b.next>b.time)continue
      b.next=b.time+(b.minor?.43:b.time>3.1?.6:.1)+random()*.12
      b.source.getWorldPosition(sourcePos)
      if(cfg.damage.poolScale)deposit(b,sourcePos)
      else b.pooled=true
      if(b.time<3.1 && cfg.damage.particles && active<spray.length) {
        const v=emit(sourcePos,false,(b.minor?.003:.006)+random()*.005)
        b.source.getWorldDirection(v).multiplyScalar(.22+random()*.62)
      }
    }
    for(let i=active-1;i>=0;i--) {
      const a=spray[i]
      a.v.y-=cfg.damage.gravity*dt
      a.age+=dt
      delta.copy(a.v).multiplyScalar(dt)
      const collision=contact(a.pos,delta)
      if(collision || a.age>3) {
        if(collision && !a.chip)patches.add(collision,a.r*(5+random()*11),a.v)
        spray[i]=spray[--active]
        spray[active]=a
      } else a.pos.add(delta)
    }
  }
  function draw(dt=0) {
    injuries.update(dt)
    for(const mark of marks)mark.userData.follow?.()
    drops.count=chips.count=0
    for(let i=0;i<active;i++) {
      const a=spray[i]
      const inst=a.chip?chips:drops
      if(inst.count===inst.instanceMatrix.count)continue
      temp.position.copy(a.pos)
      if(a.chip)temp.rotation.set(a.age*23,0,a.age*12)
      else temp.quaternion.setFromUnitVectors(forward,delta.copy(a.v).normalize())
      if(a.chip)temp.scale.set(a.r,a.r*.57,a.r*1.6)
      else {
        const stretch=1+Math.min(1.3,a.v.length()*.48)
        const width=a.r*.52/Math.sqrt(stretch)
        temp.scale.set(width,width,a.r*.52*stretch)
      }
      temp.updateMatrix()
      inst.setMatrixAt(inst.count++,temp.matrix)
    }
    if(!sharedStains)patches.draw()
    for(const inst of [drops,chips])if(inst.count)inst.instanceMatrix.needsUpdate=true
  }
  function clear() {
    for(const mark of marks) {
      mark.removeFromParent()
      for(const child of mark.children)child.geometry.dispose()
    }
    random=rng(3183)
    injuries.clear()
    flesh.restore()
    marks.length=bleeds.length=active=0
    if(!sharedStains)patches.clear()
    draw()
  }
  return {mark,open,burst,step,draw,clear}
}
