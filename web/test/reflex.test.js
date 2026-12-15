import { test } from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import config from '../public/mods/foundry.json' with {type:'json'}
import { STEP } from '../src/config.js'
import { vec, metal } from '../src/mesh.js'
import { buildSoldier } from '../src/soldier.js'
import { ragdoll } from '../src/ragdoll.js'
import { withCanvas } from './canvas.js'

await R.init()

function subject(animation={}) {
  const scene=new T.Scene()
  const head={scene:new T.Mesh(new T.SphereGeometry(.59,18,14),metal(0xffffff))}
  const materials=new Proxy({head},{get(obj,key){return obj[key]??=metal(0xededed)}})
  const rig=withCanvas(()=>buildSoldier(scene,materials,{...config,animation}))
  const advance=(ticks,pacing=false)=>{
    for(let i=0;i<ticks;i++)rig.motion.update(STEP,null,pacing,.74)
  }
  const center=p=>p.node.localToWorld(p.center.clone())
  const hit=p=>{
    p.hits=(p.hits??0)+1
    rig.motion.hit(p,center(p),vec(0,0,-1))
  }
  const palm=l=>rig.chest.node.worldToLocal(center(l.wrist))
  return {rig,scene,advance,center,hit,palm}
}

test('the head turns away first, then follows the raised opposite hand on either side',()=>{
  for(const side of [-1,1]) {
    const {rig,advance,hit,palm}=subject()
    const hurt=rig.limbs.find(l=>l.s===side),free=rig.limbs.find(l=>l!==hurt)
    advance(76,true)
    const before=rig.head.node.rotation.y
    hit(hurt.shoulder)
    advance(13,true)
    const recoil=rig.head.node.rotation.y
    assert.ok(side*(recoil-before)<-.06)
    assert.ok(palm(free).y<0)
    for(let i=0;i<29;i++) {
      advance(1,true)
      assert.ok(palm(hurt).distanceTo(palm(free))>.14)
    }
    assert.ok(side*(rig.head.node.rotation.y-recoil)>.3)
    assert.ok(palm(free).y>palm(hurt).y+.12)
    assert.ok(palm(free).z>.24 && Math.abs(palm(free).x)<.08)
    advance(150,true)
    assert.ok(palm(free).y<-.15)
  }
})

test('a leg reflex moves weight onto the planted boot and eases out without foot drift',()=>{
  const {rig,advance,hit}=subject({injury:0})
  const control=subject()
  const [a,b]=rig.limbs
  const initial=rig.limbs.map(l=>l.ankle.node.getWorldPosition(vec()))
  const delta=()=>rig.hips.node.position.clone().sub(control.rig.hips.node.position)
  hit(a.hip)
  for(let tick=1;tick<=144;tick++) {
    advance(1)
    control.advance(1)
    for(const [i,l] of rig.limbs.entries())assert.ok(l.ankle.node.getWorldPosition(vec()).distanceTo(initial[i])<.0001)
    if(tick===1)assert.ok(Math.abs(delta().y)<.01)
    if(tick===19)assert.ok(delta().x>.04 && delta().y<-.065)
    if(tick===42)assert.ok(Math.abs(a.shoulder.node.rotation.z)>Math.abs(b.shoulder.node.rotation.z)+.15)
  }
  assert.ok(Math.abs(delta().x)<.001 && Math.abs(delta().y)<.012)

  // Repeat while the opposite boot is airborne. No sideways lurch.
  rig.pose()
  control.rig.pose()
  advance(7,true)
  control.advance(25,true)
  hit(a.hip)
  advance(18,true)
  assert.ok(b.ankle.node.getWorldPosition(vec()).y>rig.soles[1]+.05)
  assert.ok(Math.abs(delta().x)<.005)
})

test('a second hit raises the guard higher while physics retains the released joints',t=>{
  const {rig,scene,advance,center,palm}=subject()
  const world=new R.World(vec(0,-9.81,0))
  t.after(()=>world.free())
  const doll=ragdoll(scene,world,rig,2)
  const [a,b]=rig.limbs
  const impact=()=>doll.impact(a.elbow,vec(0,0,-1),center(a.elbow))
  advance(64)
  assert.equal(impact(),false)
  advance(41)
  const first=palm(b).y
  advance(32)
  const shoulder=a.shoulder.node.quaternion.clone()
  doll.sample(0)
  assert.equal(impact(),true)
  const released=[a.elbow,a.wrist].map(p=>p.node.quaternion.clone())
  // Deliberately leave the physics clock paused while the guard moves.
  advance(1)
  assert.ok(shoulder.angleTo(a.shoulder.node.quaternion)<.09)
  advance(40)
  assert.ok(palm(b).y>first+.03)
  for(const [i,p] of [a.elbow,a.wrist].entries())assert.ok(p.body && p.node.quaternion.equals(released[i]))
  doll.reset()
  const control=subject()
  advance(30)
  control.advance(30)
  assert.ok(palm(b).distanceTo(control.palm(control.rig.limbs[1]))<1e-7)
})

test('disabling both reaction and injury leaves the pacing pose unchanged',()=>{
  const {rig,advance,hit}=subject({reaction:0,injury:0})
  const control=subject()
  for(let tick=0;tick<240;tick++) {
    if(tick===76)hit(rig.limbs[1].shoulder)
    if(tick===174)hit(rig.limbs[0].hip)
    advance(1,true)
    control.advance(1,true)
    for(const [i,p] of rig.parts.entries()) {
      const other=control.rig.parts[i].node
      assert.ok(p.node.position.equals(other.position) && p.node.quaternion.equals(other.quaternion))
    }
  }
})
