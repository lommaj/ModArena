import * as T from 'three/webgpu'
import { mesh,metal,rng,vec } from './mesh.js'

// Bind the broken tip to the animated triangle that received the cut.
function sliver(hit,index,approach,materials) {
  const random=rng(7201+index*691)
  const length=.046+Math.min(approach,7)*.009+random()*.039
  const width=length*(.14+random()*.16)
  const outline=[[-.38,-.14],[.27,-.17],[.59,.19+random()*.22],[.21,.36+random()*.24],
    [random()-.92,1],[-.5,.25+random()*.37]]
  const shape=new T.Shape(outline.map(([x,y])=>new T.Vector2(x*width,y*length)))
  const geo=new T.ExtrudeGeometry(shape,{depth:.004,bevelEnabled:false})
  geo.translate(0,0,-.002)
  const pos=geo.attributes.position,tint=[]
  for(let i=0;i<pos.count;i++) {
    const wet=1-T.MathUtils.smoothstep(pos.getY(i)/length,0,.4+pos.getX(i)/width*.28)
    tint.push(1-.65*wet,1-.99*wet,1-.98*wet)
  }
  geo.setAttribute('color',new T.Float32BufferAttribute(tint,3))
  const mount=new T.Group()
  mount.name='Embedded glass'
  const glass=mesh(mount,geo,materials)
  glass.castShadow=false
  glass.rotation.set(Math.PI/2-(.53+random()*.51),random()*1.2-.6,random()*Math.PI*2,'ZXY')
  const {a,b,c}=hit.face,weights=hit.barycoord
  const vertices=hit.object.geometry.attributes.position
  const v=vec(),u=vec(),w=vec(),forward=vec(0,0,1)
  mount.userData.follow=()=>{
    v.fromBufferAttribute(vertices,a)
    u.fromBufferAttribute(vertices,b)
    w.fromBufferAttribute(vertices,c)
    mount.position.copy(v).multiplyScalar(weights.x).addScaledVector(u,weights.y).addScaledVector(w,weights.z)
    const normal=u.sub(v).cross(w.sub(v)).normalize()
    if(normal.lengthSq())mount.quaternion.setFromUnitVectors(forward,normal)
  }
  return mount
}

// Colliders approximate a uniform, especially at the cuffs and collar.
// Project from the contact onto the actual triangles of that region only.
function surfaceHit(part,point,normal,velocity) {
  part.node.updateMatrixWorld(true)
  const toward=part.node.localToWorld(part.center.clone()).sub(point)
  const span=part.size.length()
  const ray=new T.Raycaster()
  for(const dir of [normal.clone().negate(),velocity.clone(),toward]) {
    dir.normalize()
    ray.set(point.clone().addScaledVector(dir,-span),dir)
    const hit=ray.intersectObjects(part.meshes,false)[0]
    if(hit && hit.point.distanceTo(point)<Math.min(.135,span*.48))return hit
  }
}

function snapshot() {
  return {v:vec(),spin:vec(),center:vec()}
}

function capture(body,state) {
  state.v.copy(body.linvel())
  state.spin.copy(body.angvel())
  state.center.copy(body.worldCom())
}

function velocityAt(state,point,out) {
  return out.subVectors(point,state.center).cross(state.spin).negate().add(state.v)
}

// Each flying shard can make one new cut. Keep the incoming velocity,
// including rotation, since the solver has already deflected it by sync().
export function glassContacts(world,pieces) {
  const materials=[
    metal(0x8dbbc3,.23,.12,{vertexColors:true,transparent:true,opacity:.35,depthWrite:false}),
    metal(0xc5eef3,.24,.1,{vertexColors:true,emissive:0x1d272a})
  ]
  const targets=new Map(),actors=new Map(),seen=new Set(),perPart=new Map()
  const motion=pieces.map(snapshot)
  const velocity=vec(),otherVelocity=vec(),normal=vec()
  const maxCuts=12,maxEmbedded=8
  let cuts=0,embedded=0,rig
  function sample(actor,proxies) {
    rig=actor
    targets.clear()
    if(cuts>=maxCuts)return
    for(const part of rig.parts) {
      if(part.surface==='plate' || !part.meshes?.length)continue
      const collider=part.body?.collider(0)??proxies.get(part)
      targets.set(collider.handle,part)
      if(part.body) {
        if(!actors.has(part))actors.set(part,snapshot())
        capture(part.body,actors.get(part))
      }
    }
    for(const [i,p] of pieces.entries())if(p.body && !seen.has(p))capture(p.body,motion[i])
  }
  function contact(p,state) {
    const collider=p.body.collider(0)
    let best
    world.contactPairsWith(collider,other=>{
      const part=targets.get(other.handle)
      if(!part || (perPart.get(part)??0)>=3)return
      world.contactPair(collider,other,(manifold,flipped)=>{
        normal.copy(manifold.normal())
        if(!flipped)normal.negate()
        for(let i=0;i<manifold.numSolverContacts();i++) {
          const point=manifold.solverContactPoint(i)
          velocityAt(state,point,velocity)
          if(part.body)velocity.sub(velocityAt(actors.get(part),point,otherVelocity))
          const approach=-velocity.dot(normal)
          if(approach<1 || velocity.lengthSq()<4 || (best && approach<=best.approach))continue
          best={part,point:vec().copy(point),normal:normal.clone(),velocity:velocity.clone(),approach}
        }
      })
    })
    return best
  }
  function resolve(onImpact) {
    if(!targets.size)return
    let posed=false
    for(const [index,piece] of pieces.entries()) {
      if(cuts>=maxCuts)break
      if(!piece.body || seen.has(piece))continue
      const event=contact(piece,motion[index])
      if(!event)continue
      const {part,point,normal,velocity,approach}=event
      if(!posed) {rig.bend();posed=true}
      const hit=surfaceHit(part,point,normal,velocity)
      if(!hit)continue
      seen.add(piece)
      const lodged=embedded<maxEmbedded && approach>=(part.surface==='vest'?3.4:3.15) && approach>velocity.length()*.52
      if(lodged) {
        // Retire the flying body outside Rapier's contact iterator. Only
        // the small embedded remnant follows the animated surface.
        world.removeRigidBody(piece.body)
        piece.body=null
        piece.node.visible=false
        embedded++
      }
      cuts++
      perPart.set(part,(perPart.get(part)??0)+1)
      const shard=lodged?sliver(hit,index,approach,materials):null
      onImpact({hit,part,dir:velocity.normalize(),shard,approach})
    }
  }
  function reset() {
    cuts=embedded=0
    targets.clear()
    actors.clear()
    seen.clear()
    perPart.clear()
  }
  return {sample,resolve,reset,get cuts(){return cuts},get embedded(){return embedded}}
}
