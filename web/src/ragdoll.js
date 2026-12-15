import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import { vec } from './mesh.js'

// Swing is the direction the arm points in the torso frame. Twist is the
// remaining rotation around the upper arm's own long axis. Separating them
// lets an arm lift overhead without opening up the range of axial rotation.
const relative=new T.Quaternion(),inverse=new T.Quaternion(),turn=new T.Quaternion()
const along=vec(0,1,0),target=vec(),rate=vec()
function shoulderLimit(p,inertia,dt) {
  const {parent,body,side}=p
  if(body.isSleeping())return
  rate.copy(body.angvel()).sub(parent.body.angvel())
  // Release the motor under static load. A shoulder pinned to the floor
  // should sleep instead of fighting the contact solver on every step.
  const travel=target.copy(parent.body.linvel()).length()
  const recovery=Math.min(18,16*travel+rate.length()*.7)
  relative.copy(parent.node.quaternion).invert().multiply(p.node.quaternion)
  const twist=2*Math.atan2(relative.w<0?-relative.y:relative.y,Math.abs(relative.w))
  turn.setFromAxisAngle(along,-twist)
  relative.multiply(turn)
  const {x,z,w}=relative
  const len=Math.hypot(x,z),swing=2*Math.atan2(len,Math.abs(w))
  // An elliptical cone allows more reach forward and out than back or in.
  const reach=x*w<0?2.05:.82
  const spread=z*w*side<0?.47:1.74
  const limit=len?len/Math.hypot(x/reach,z/spread):0
  const bend=Math.max(0,swing-limit)
  const excessTwist=twist-T.MathUtils.clamp(twist,-.91,.91)
  // Dampen relative spin even inside the cone. Outside, drive back toward
  // the boundary at a bounded speed. Use local inertia so a fitted sleeve
  // or a different imported body has the same response.
  inverse.copy(p.node.quaternion).invert()
  rate.applyQuaternion(inverse)
  target.set(x,0,z).normalize().applyQuaternion(turn)
    .multiplyScalar((w<0?1:-1)*Math.min(recovery,55*bend))
    .sub(rate).multiplyScalar(1-Math.exp(-dt*(bend?100:30)))
  target.y=(-T.MathUtils.clamp(65*excessTwist,-recovery,recovery)-rate.y)*(1-Math.exp(-dt*(excessTwist?230:85)))
  target.multiply(inertia).applyQuaternion(p.node.quaternion)
  body.applyTorqueImpulse(target,false)
  parent.body.applyTorqueImpulse(target.negate(),false)
}

// The authored tree is immutable. Active rigid bodies live directly under the
// scene, leaving an intact parent chain available for later splits and resets.
export function ragdoll(scene,world,rig,threshold) {
  const {parts,hips,chest}=rig
  const children=new Map(parts.map(p=>[p,parts.filter(child=>child.parent===p)]))
  // Sample world-space motion at each collider's centre while its pose is
  // animated. The pivot can be stationary even when the hand is moving fast.
  const samples=new Map(parts.map(p=>[p,{
    center:vec(),rotation:new T.Quaternion(),visual:new T.Quaternion(),linear:vec(),angular:vec()
  }]))
  const axis=vec(1,0,0)
  const center=vec(),rotation=new T.Quaternion(),delta=new T.Quaternion()
  function sample(dt) {
    hips.node.updateMatrixWorld(true)
    for(const p of parts) {
      if(p.body)continue
      const sample=samples.get(p)
      center.copy(p.center).applyMatrix4(p.node.matrixWorld)
      rotation.setFromRotationMatrix(p.node.matrixWorld)
      if(dt) {
        sample.linear.subVectors(center,sample.center).multiplyScalar(1/dt).clampLength(0,4)
        delta.copy(sample.rotation).invert().premultiply(rotation)
        sample.angular.set(delta.x,delta.y,delta.z).multiplyScalar((delta.w<0?-2:2)/dt).clampLength(0,12)
      } else {
        sample.linear.setScalar(0)
        sample.angular.setScalar(0)
      }
      sample.center.copy(center)
      sample.rotation.copy(rotation)
    }
  }
  // Ignore only a pair that overlaps at release. The same part IDs can occur
  // on other characters, so a region-wide collision mask would be too broad.
  const pending=[]
  function release(a,b) {
    const ca=a.body.collider(0),cb=b.body.collider(0)
    if(!ca.contactCollider(cb,0))return
    ca.setActiveHooks(R.ActiveHooks.FILTER_CONTACT_PAIRS)
    cb.setActiveHooks(R.ActiveHooks.FILTER_CONTACT_PAIRS)
    pending.push([ca,cb])
  }
  function clearHook(collider) {
    if(!pending.some(([a,b])=>a===collider || b===collider))
      collider.setActiveHooks(R.ActiveHooks.NONE)
  }
  const reset=()=>{
    pending.length=0
    for(const p of parts) {
      if(p.body)world.removeRigidBody(p.body)
      p.joint=p.body=null
      p.cut=false
      p.hits=0
      const parent=p.parent?.node||scene
      parent.add(p.node)
      p.node.position.copy(p.offset)
      p.node.quaternion.identity()
      p.node.scale.setScalar(1)
    }
    rig.pose(0)
    sample(0)
  }
  reset()
  function activate(p) {
    if(p.body)return
    const connected=p.parent && !p.cut
    const {linear,angular,visual}=samples.get(p)
    // A revolute joint allows only pitch. Keep the current yaw and roll in
    // the visual and collider frame, so neither snaps to the hinge at release.
    const q=p.node.quaternion
    const pitch=connected && p.limits?T.MathUtils.clamp(2*Math.atan2(q.x,q.w),...p.limits):0
    scene.attach(p.node)
    const {x,y,z}=p.node.position
    rotation.copy(q)
    visual.identity()
    if(connected && p.limits) {
      rotation.copy(p.parent.body.rotation()).multiply(delta.setFromAxisAngle(axis,pitch))
      visual.copy(rotation).invert().multiply(q).normalize()
    }
    center.copy(p.center).applyQuaternion(visual)
    p.body=world.createRigidBody(R.RigidBodyDesc.dynamic()
      .setTranslation(x,y,z).setRotation(rotation).setCcdEnabled(true)
      .setLinvel(linear.x,linear.y,linear.z).setAngvel(angular)
      .setLinearDamping(.18).setAngularDamping(1.65).setAdditionalSolverIterations(5))
    const {x:w,y:h,z:d}=p.size, r=Math.min(w,h,d)*.19
    world.createCollider(R.ColliderDesc.roundCuboid(w/2-r,h/2-r,d/2-r,r)
      .setTranslation(center.x,center.y,center.z).setRotation(visual)
      .setMass(p.mass).setFriction(.76).setRestitution(.05),p.body)
    if(connected) {
      const anchor=p.offset.clone().applyQuaternion(samples.get(p.parent).visual)
      const desc=p.limits ? R.JointData.revolute(anchor,vec(),axis)
        : R.JointData.spherical(anchor,vec())
      p.joint=world.createImpulseJoint(desc,p.parent.body,p.body,true)
      p.joint.setContactsEnabled(false)
      if(!p.limits && p.parent===chest && p.side)samples.get(p).inertia=vec().copy(p.body.principalInertia())
      if(p.limits) {
        p.joint.setLimits(...p.limits)
        p.joint.configureMotorVelocity(0,4)
      }
    }
    for(const other of parts) {
      if(!other.body || other===p || (connected && other===p.parent))continue
      release(p,other)
    }
    for(const next of children.get(p))activate(next)
  }
  function fall(direction=vec(.32,0,-1)) {
    if(hips.body)return
    activate(hips)
    const push=direction.clone().setY(0)
    if(push.lengthSq()<.01)push.set(.2,0,-1)
    chest.body.applyImpulse(push.normalize().multiplyScalar(.7*chest.mass),true)
    hips.body.applyImpulse(push.multiplyScalar(.23),true)
  }
  // Breaking a joint and applying momentum are independent operations.
  // The radial solver must not inherit the direct impact's extra kick.
  function detach(p) {
    if(!p.parent || p.cut)return false
    p.cut=true
    if(p.joint) {
      release(p,p.parent)
      world.removeImpulseJoint(p.joint,true)
      p.joint=null
    }
    activate(p)
    return true
  }
  function impact(p,direction,point,force=false) {
    p.hits++
    if(!p.body)rig.motion?.hit(p,point,direction)
    const split=(force||p.hits>=threshold) && detach(p)
    const lostSupport=p===hips || p===chest || p===rig.head || rig.legs.includes(p)
    if(lostSupport && (force || p.hits>=threshold))fall(direction)
    if(p.body) {
      const push=direction.clone().multiplyScalar(Math.min(p.mass*1.9,6))
      if(split) {
        push.y+=.82*p.mass
        const outward=vec(p.side,0,0).applyQuaternion(p.node.quaternion)
        push.addScaledVector(outward,.68*p.mass)
      }
      // A bounded offset avoids adding excess spin to small detached pieces.
      const arm=point.clone().sub(p.body.worldCom()).clampLength(0,.07)
      p.body.applyImpulseAtPoint(push,arm.add(p.body.worldCom()),true)
    }
    return split
  }
  function prepare() {
    for(let i=pending.length-1;i>=0;i--) {
      const [a,b]=pending[i]
      if(a.contactCollider(b,.003))continue
      pending.splice(i,1)
      clearHook(a)
      clearHook(b)
    }
  }
  function sync() {
    for(const p of parts) {
      if(!p.body)continue
      p.node.position.copy(p.body.translation())
      const {visual,inertia}=samples.get(p)
      p.node.quaternion.copy(p.body.rotation()).multiply(visual).normalize()
      // Parent-first sync feeds the next tick, without a second pose pass.
      if(p.joint && inertia)shoulderLimit(p,inertia,world.timestep)
    }
  }
  const doll={impact,fall,detach,mobilize:()=>activate(hips),reset,sample,prepare,sync,pending}
  const step=physicsStep(world,[doll])
  return {...doll,step}
}

// All active bodies share one Rapier clock, including detached parts.
// Rapier requires an event queue for hooks. No collision events are enabled,
// so one scratch queue suffices across synchronous steps.
let events
export function physicsStep(world,dolls) {
  const hooks={
    filterContactPair(x,y) {
      for(const {pending} of dolls)for(const [a,b] of pending) {
        if((a.handle===x && b.handle===y) || (a.handle===y && b.handle===x))return null
      }
      return R.SolverFlags.COMPUTE_IMPULSE
    },
    filterIntersectionPair(){return true}
  }
  return ()=>{
    if(!world.bodies.len())return
    for(const doll of dolls)doll.prepare()
    if(dolls.some(doll=>doll.pending.length))world.step(events??=new R.EventQueue(true),hooks)
    else world.step()
    for(const doll of dolls)doll.sync()
  }
}
