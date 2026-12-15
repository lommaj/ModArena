import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import { batch,box,pipe,vec } from './mesh.js'

const slab=[.32,1.24,1.92],size=[.48,.28,.346]
const signs=[-1,1]

function divider(m) {
  const g=new T.Group(),[w,h,d]=slab
  box(g,m.concrete,[0,0,0],slab,.027)
  for(const s of signs) {
    // The bare central faces share their exact plane with the stain receiver.
    box(g,m.dark,[0,-h/2+.047,s*.63],[w+.015,.094,.25],.009)
    box(g,m.beam,[0,h/2-.035,s*.73],[w+.006,.07,.115],.008)
    const z=s*d/2
    box(g,m.old,[0,.016,z],[w-.04,h-.14,.019],.008)
    for(const y of [-.34,-.02,.3])box(g,m.chalk,[0,y,z+s*.01],[w-.04,.11,.003])
    for(const y of [-.488,.51])for(const x of [-.092,.092])
      pipe(g,m.dark,[x,y,z],[x,y,z+s*.016],.014,8)
    box(g,m.stripes,[s*w/2,.48,0],[.004,.094,d-.09])
    for(const y of [-.4,.32])for(const z of [-.74,0,.74]) {
      pipe(g,m.dark,[s*w/2,y,z],[s*(w/2+.003),y,z],.021,10)
      pipe(g,m.steel,[s*w/2,y,z],[s*(w/2+.006),y,z],.011,6)
    }
  }
  return batch(g)
}

function equipmentCase(m,heavy) {
  const g=new T.Group(),[w,h,d]=size,paint=heavy?m.panel:m.old
  box(g,paint,[0,0,0],[w-.018,h-.014,d-.02],.022)
  box(g,m.black,[0,.048,0],[w-.012,.013,d-.013],.006)
  for(const s of signs) {
    const x=s*(w/2-.044)
    for(const t of signs) {
      box(g,m.rubber,[x,t*(h/2-.018),0],[.048,.036,d],.008)
      box(g,m.dark,[x,0,t*(d/2-.01)],[.048,h-.04,.02],.005)
      box(g,m.silver,[s*.118,.044,t*(d/2-.009)],[.034,.059,.018],.005)
      box(g,m.black,[s*.118,.053,t*(d/2+.001)],[.024,.021,.005])
    }
    box(g,m.chalk,[0,-.022,s*(d/2-.009)],[.136,.048,.003])
    box(g,m.dark,[0,-.018,s*(d/2-.007)],[.103,.008,.003])
    box(g,m.rubber,[s*(w/2-.006),-.022,0],[.012,.051,.136],.005)
    for(const z of [-.112,0,.112])box(g,paint,[s*.076,.131,z],[.132,.018,.033],.006)
  }
  return batch(g)
}

// This fixture only lives in the study. A scene change rebuilds the movement
// world, so a removed divider cannot leave behind an invisible player wall.
export function barrierStage(scene,world,m,subject,obstacles,enabled=true) {
  const base=vec(...subject),center=base.clone().add(vec(.78,slab[1]/2,.025))
  const bounds=new T.Box3().setFromCenterAndSize(center,vec(...slab))
  const wall=divider(m)
  wall.position.copy(center)
  scene.add(wall)
  let collider
  function setBarrier(on) {
    wall.visible=on
    if(on===!!collider)return
    if(on) {
      obstacles.push(bounds)
      collider=world.createCollider(R.ColliderDesc.cuboid(...slab.map(n=>n/2))
        .setTranslation(center.x,center.y,center.z))
    } else {
      const index=obstacles.indexOf(bounds)
      if(index!==-1)obstacles.splice(index,1)
      world.removeCollider(collider,true)
      collider=null
    }
  }
  setBarrier(enabled)
  const cases=[]
  // Matched stacks let the lighter cases on top tumble independently.
  for(const top of [false,true]) {
    const model=equipmentCase(m,!top)
    for(const side of signs) {
      const node=side===1?model:model.clone()
      scene.add(node)
      const offset=base.clone().add(vec(side*1.28,top?.424:.142,.615))
      cases.push({node,offset,mass:top?2.4:13,surface:'plate'})
    }
  }
  function reset() {
    for(const item of cases) {
      const {node,offset,mass}=item
      if(item.body)world.removeRigidBody(item.body)
      node.position.copy(offset)
      node.quaternion.identity()
      const body=world.createRigidBody(R.RigidBodyDesc.dynamic()
        .setTranslation(offset.x,offset.y,offset.z)
        .setCcdEnabled(true).setLinearDamping(.22).setAngularDamping(.62))
      world.createCollider(R.ColliderDesc.roundCuboid(...size.map(n=>n/2-.012),.012)
        .setMass(mass).setFriction(.62).setRestitution(.16),body)
      item.body=body
    }
  }
  function wave(origin,field) {
    for(const {body,node,mass} of cases) {
      const center=node.position,load=field(center)
      if(!load)continue
      const direction=center.clone().sub(origin)
      if(direction.lengthSq()<1e-6)direction.set(0,1,0)
      direction.normalize()
      direction.y+=.58
      // Off-centre pushes follow the case's current orientation, including
      // when it has landed upside down. Do not erase the incoming spin.
      const point=vec(.026,-.083,.031).applyQuaternion(node.quaternion).add(center)
      const speed=Math.min(9,load*5.1*Math.sqrt(5/mass))
      body.applyImpulseAtPoint(direction.setLength(speed*mass),point,true)
    }
  }
  function sync() {
    for(const {node,body} of cases) {
      node.position.copy(body.translation())
      node.quaternion.copy(body.rotation())
    }
  }
  return {cases,reset,sync,wave,setBarrier,get enabled(){return wall.visible}}
}
