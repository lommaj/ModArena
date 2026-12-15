import test from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import cfg from '../public/mods/foundry.json' with {type:'json'}
import atlas from '../public/characters/atlas.json' with {type:'json'}
import { vec, metal } from '../src/mesh.js'
import { withCanvas } from './canvas.js'
import { buildSoldier } from '../src/soldier.js'
import { STEP } from '../src/config.js'
import { chaseGait } from '../src/chase-gait.js'

function actor(soldier=cfg.soldier) {
  const scene=new T.Scene(),pose={x:2,z:-3,yaw:2.7,speed:0,alert:false}
  const head={scene:new T.Mesh(new T.SphereGeometry(.59,18,14),metal(0xffffff))}
  const m=new Proxy({head},{get(obj,key){return obj[key]??=metal(0xededed)}})
  const rig=withCanvas(()=>buildSoldier(scene,m,{...cfg,subject:[1.55,0,-.32],soldier},[]))
  rig.motion.setGait(chaseGait(rig,pose))
  rig.pose()
  function advance(speed=0,turn=0) {
    pose.yaw+=turn*STEP
    pose.yaw=Math.atan2(Math.sin(pose.yaw),Math.cos(pose.yaw))
    pose.x+=Math.sin(pose.yaw)*STEP*speed
    pose.z+=Math.cos(pose.yaw)*STEP*speed
    pose.speed=speed
    rig.motion.update(STEP,vec(1,1.64,2),false)
  }
  return {rig,pose,advance}
}

test('a chase plants world-space soles through turns, acceleration, flight and braking',()=>{
  const {rig,pose,advance}=actor(atlas.soldier)
  const contacts=[null,null]
  function segment(speed,turn,ticks) {
    const start=pose.speed
    let flight=0,steps=0,peak=0
    for(let i=1;i<=ticks;i++) {
      advance(start+(speed-start)*i/ticks,turn)
      let air=0
      for(const [j,{ankle}] of rig.limbs.entries()) {
        const foot=ankle.node.getWorldPosition(vec())
        const height=foot.y-rig.soles[j]
        assert.ok(height>=-.0001)
        if(height>1e-7) {
          peak=Math.max(peak,height)
          air++
          contacts[j]=null
        } else {
          const rotation=ankle.node.getWorldQuaternion(new T.Quaternion())
          const prev=contacts[j]
          if(prev) {
            assert.ok(foot.distanceTo(prev.foot)<.0001,'planted boot slid')
            assert.ok(rotation.angleTo(prev.rotation)<.0001,'planted boot twisted')
          } else steps++
          contacts[j]={foot,rotation}
        }
      }
      if(air===2)flight++
      const root=rig.hips.node.position
      assert.ok(Math.hypot(root.x-pose.x,root.z-pose.z)<.07)
      assert.ok(root.y>rig.restHeight-.14,'trailing leg pulled the pelvis down')
      assert.equal(rig.motion.speed,pose.speed)
    }
    return {flight,steps,peak}
  }
  assert.equal(segment(0,0,80).peak,0)
  assert.ok(segment(0,5,160).steps>=4)
  segment(1.1,0,120)
  const walk=segment(1.1,0,384)
  assert.ok(walk.steps>=5 && walk.flight===0 && walk.peak>.05)
  pose.alert=true
  segment(4,1,96)
  const run=segment(4,5,384)
  assert.ok(run.flight>40 && run.peak>.2 && run.steps>walk.steps)
  segment(3.25,-5,160)
  segment(0,0,96)
  segment(0,0,128)
  assert.deepEqual(segment(0,0,128),{flight:0,steps:0,peak:0})
  Object.assign(pose,{x:-4,z:2,yaw:1,speed:0,alert:false})
  rig.pose()
  assert.ok(rig.limbs.every(({ankle},i)=>Math.abs(ankle.node.getWorldPosition(vec()).y-rig.soles[i])<1e-6))
  assert.ok(Math.abs(rig.hips.node.position.x-pose.x)<.01)
})

test('a reverse pivot carries each boot continuously through the yaw seam',()=>{
  const {rig,advance}=actor(atlas.soldier)
  const previous=rig.limbs.map(l=>l.ankle.node.getWorldQuaternion(new T.Quaternion()))
  for(let tick=0;tick<180;tick++) {
    advance(0,tick<28?-1:5)
    for(const [i,{ankle}] of rig.limbs.entries()) {
      const rotation=ankle.node.getWorldQuaternion(new T.Quaternion())
      assert.ok(previous[i].angleTo(rotation)<.25)
      previous[i]=rotation
    }
  }
})

test('running leans forward, pumps opposite arms and blends an interrupted tag reach',()=>{
  const {rig,pose,advance}=actor()
  const [a,b]=rig.limbs
  const idle=rig.chest.node.rotation.x
  pose.alert=true
  let sweep=0
  for(let i=0;i<128;i++) {
    advance(3.25)
    sweep=Math.max(sweep,a.shoulder.node.rotation.x-b.shoulder.node.rotation.x)
  }
  assert.ok(rig.chest.node.rotation.x>idle+.1 && sweep>1.15)
  const forward=limb=>limb.wrist.node.getWorldPosition(vec()).sub(limb.shoulder.node.getWorldPosition(vec()))
    .dot(vec(Math.sin(pose.yaw),0,Math.cos(pose.yaw)))
  pose.reach=1
  for(let i=0;i<32;i++)advance(3.25)
  assert.ok(forward(a)>.49 && forward(b)<.4)
  rig.motion.hit(a.elbow,a.elbow.node.getWorldPosition(vec()),vec(0,0,1))
  for(let i=0;i<8;i++)advance(3.25)
  assert.ok(rig.motion.face.blink>.9 && a.recoil>b.recoil)
  a.wrist.cut=true
  for(let i=0;i<48;i++)advance(3.25)
  assert.ok(forward(a)<.4 && forward(b)>.46)
  b.elbow.cut=true
  for(let i=0;i<48;i++)advance(3.25)
  assert.ok(forward(a)<.4 && forward(b)<.4)
})
