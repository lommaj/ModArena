import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import { vec } from '../src/mesh.js'
import { STEP } from '../src/config.js'

// Sample an idle, both swing phases, double support and a change of direction.
// Turn the head off axis so a hinge can't silently erase its starting yaw.
export function checkHandoff(rig,body) {
  for(const ticks of [0,23,45,68,100,180,350]) {
    body.reset()
    for(let i=0;i<ticks;i++) {
      rig.motion.update(STEP,vec(3,1.6,4),true)
      body.sample(STEP)
    }
    const starts=rig.parts.map(p=>p.node.getWorldQuaternion(new T.Quaternion()))
    body.fall(vec(0,0,-1))
    for(const p of rig.parts) {
      const center=p.node.localToWorld(p.center.clone())
      assert.ok(center.distanceTo(p.body.worldCom())<.00001,p.id+' collider moved on release')
    }
    body.step()
    for(const [i,p] of rig.parts.entries()) {
      const degrees=starts[i].angleTo(p.node.quaternion)*180/Math.PI
      assert.ok(degrees<4,p.id+' snapped by '+degrees+' degrees after '+ticks+' ticks')
      assert.ok(vec().copy(p.body.linvel()).length()<4,p.id+' launched on release')
    }
  }
  body.reset()
}
