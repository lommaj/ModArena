import { test } from 'node:test'
import { checkHandoff } from './handoff.js'
import { withCanvas } from './canvas.js'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import config from '../public/mods/foundry.json' with {type:'json'}
import atlas from '../public/characters/atlas.json' with {type:'json'}
import { characterProblems, problems, STEP } from '../src/config.js'
import { vec, metal } from '../src/mesh.js'
import { footwork } from '../src/animation.js'
import { deform, expression } from '../src/deform.js'
import { patchGeometry } from '../src/projection.js'
import { buildSoldier } from '../src/soldier.js'
import { tissue } from '../src/tissue.js'
import { ragdoll } from '../src/ragdoll.js'
import { opening } from '../src/wounds.js'

await R.init()

// Supply plain materials and a placeholder head so the same rig can be tested
// without a GPU, an image decoder or a browser. Stub paint operations for labels and irises.
function fixture(kit='recon',obstacles=[],proportions) {
  const scene=new T.Scene()
  const face=new T.Mesh(new T.SphereGeometry(.59,18,14),metal(0xffffff))
  const materials=new Proxy({head:{scene:face}},{
    get(obj,key){return obj[key]??=metal(0xededed)}
  })
  const cfg=structuredClone(config)
  cfg.soldier.kit=kit
  cfg.soldier.proportions=proportions
  return withCanvas(()=>{
    const rig=buildSoldier(scene,materials,cfg,obstacles)
    const world=new R.World(vec(0,-9.81,0))
    world.timestep=STEP
    world.createCollider(R.ColliderDesc.cuboid(11,.2,14).setTranslation(0,-.2,0))
    const body=ragdoll(scene,world,rig,2)
    const advance=(n,pacing=true)=>{
      for(let i=0;i<n;i++){
        rig.motion.update(STEP,vec(0,1.65,3),pacing)
        if(!rig.hips.body)body.sample(STEP)
        body.step()
      }
      rig.bend()
    }
    return {rig,world,materials,body,advance}
  })
}

test('a stop request completes the step with both feet planted',()=>{
  const steps=footwork(.265)
  for(let tick=0;tick<30;tick++)steps.move(STEP,true)
  let last
  for(let tick=0;tick<128;tick++)last=steps.move(STEP,false)
  assert.equal(last.x,.265)
  for(const f of last.feet)assert.equal(f.y,.121)
  assert.deepEqual(steps.move(STEP,false),last)
  steps.reset()
  assert.equal(steps.move(0,false).x,0)
})

test('planted feet stay on the floor during breathing and across changes of direction',()=>{
  const {rig,advance,world}=fixture()
  let error=0
  const feet=footwork(rig.stride)
  for(let i=0;i<1340;i++) {
    const expected=feet.move(STEP,true)
    rig.motion.update(STEP,vec(0,1.58,4),true)
    rig.limbs.forEach(({ankle},index)=>{
      const actual=ankle.node.getWorldPosition(vec())
      error=Math.max(error,actual.distanceTo(expected.feet[index]))
    })
  }
  assert.ok(error<.003,'max foot error was '+error+' m')
  advance(30,false)
  world.free()
})

test('Rook hands off a turned pose without snapping at either wrist or hip',()=>{
  const {rig,body,world}=fixture()
  checkHandoff(rig,body)
  world.free()
})

test('the animation handoff includes linear and angular velocities on both kits',()=>{
  for(const kit of ['recon','heavy']) {
    const {rig,body,advance,world}=fixture(kit)
    advance(44)
    // Pelvis roll moves the centre of mass independently of its pivot.
    const center=()=>rig.hips.node.localToWorld(rig.hips.center.clone())
    const before=center()
    advance(1)
    const expected=center().sub(before).divideScalar(STEP)
    body.fall(vec(0,0,-1))
    assert.equal(world.bodies.len(),15)
    assert.ok(expected.x>.22)
    assert.ok(Math.abs(rig.hips.body.linvel().x-expected.x)<.001)
    assert.ok(vec().copy(rig.limbs[0].hip.body.angvel()).length()>.002)
    advance(300)
    for(const p of rig.parts)assert.ok(Number.isFinite(p.node.position.y) && p.node.position.y>-.15)
    body.reset()
    assert.equal(world.bodies.len(),0)
    assert.equal(rig.hips.node.position.x,0)
    world.free()
  }
})

test('impact bracing responds on the affected side and relaxes over time',()=>{
  const {rig,body,advance,world,materials}=fixture()
  const arm=rig.limbs[1].shoulder
  const contact=arm.node.getWorldPosition(vec())
  body.impact(arm,vec(0,0,-1),contact)
  advance(8,false)
  assert.ok(rig.motion.face.blink>.9 && rig.motion.face.strain>.9)
  assert.ok(rig.limbs[1].recoil>rig.limbs[0].recoil)
  advance(500,false)
  assert.ok(rig.motion.face.strain<.02)
  body.impact(arm,vec(0,0,-1),arm.node.getWorldPosition(vec()))
  assert.ok(arm.cut)
  const cap=opening(materials,()=>.42,.063,'skin')
  assert.ok(cap.children.length>1)
  for(const mesh of cap.children)assert.ok(mesh.geometry.attributes.position.array.every(Number.isFinite))
  advance(20,false)
  assert.ok(arm.node.position.y<1.59)
  body.reset()
  assert.equal(rig.motion.face.strain,0)
  assert.equal(arm.node.parent,rig.chest.node)
  world.free()
})

test('a kit without shared edges uses a shallow textured surface with no upright outer wall',()=>{
  const {materials,world}=fixture()
  const radius=.06
  const cap=opening(materials,()=>.42,radius,'skin')
  const patch=cap.children.find(o=>o.material===materials.cut)
  const {position,color,uv}=patch.geometry.attributes
  let depth=0
  for(let i=0;i<position.count;i++) {
    if(Math.hypot(position.getX(i),position.getY(i))>.82*radius)
      depth=Math.max(depth,Math.abs(position.getZ(i)))
  }
  assert.ok(depth<.3*radius)
  assert.ok(new Set(color.array).size>100)
  assert.equal(uv.count,position.count)
  world.free()
})

test('an animated wound follows the surface, survives expressions and resets exactly',()=>{
  const mesh=new T.Mesh(new T.PlaneGeometry(.1,.1,16,16).translate(0,.16,.109),metal(0xffffff))
  const part={surface:'skin',meshes:[mesh]}
  const geo=mesh.geometry,pos=geo.attributes.position
  const original=pos.array.slice()
  const move=deform(geo,expression)
  const skin=tissue({parts:[part]})
  const point=vec(.03,.166,.109),axis=vec(0,0,1)
  const frame={side:1,blink:1,jaw:.5,strain:.8}
  move(frame)
  assert.notDeepEqual(pos.array,original)
  skin.damage(part,point,axis,.037,false)
  const patch=patchGeometry(geo,point,axis,vec(0,-1,0),.05,true)
  const initial=patch.geometry.attributes.position.array.slice()
  move({side:0,blink:0,strain:0,jaw:0})
  patch.update(.5)
  assert.notDeepEqual(patch.geometry.attributes.position.array,initial)
  assert.ok(pos.array.some((x,i)=>i%3===2 && x<original[i]-.002))
  skin.restore()
  assert.deepEqual(pos.array,original)
  assert.ok(geo.userData.motion.offset.every(n=>n===0))
})

test('old mods retain defaults and new animation controls are validated',()=>{
  const cfg=structuredClone(config)
  delete cfg.animation
  assert.deepEqual(problems(cfg),[])
  cfg.animation={stepWidth:1,breath:0}
  assert.deepEqual(problems(cfg).map(e=>e.field).sort(),['animation.breath','animation.stepWidth'])
  const {rig,world}=fixture('recon',[new T.Box3(vec(.53,0,-1),vec(1,1,1))])
  assert.ok(rig.stride<.03)
  world.free()
})

test('character files and inline proportions have the same validation rules',()=>{
  assert.deepEqual(characterProblems(atlas),[])
  assert.deepEqual(problems({...config,soldier:atlas.soldier}),[])
  assert.deepEqual(characterProblems(config).map(e=>e.field),['kind'])
  const soldier={...atlas.soldier,proportions:{stature:5,armLength:null,buld:.99}}
  for(const errors of [characterProblems({...atlas,soldier}),problems({...config,soldier})]) {
    assert.deepEqual(errors.map(e=>e.field),['soldier.proportions.stature',
      'soldier.proportions.armLength','soldier.proportions.buld'])
  }
})

test('alternate proportions keep the soles planted and colliders aligned on both kits',()=>{
  for(const kit of ['recon','heavy']) {
    const fit=atlas.soldier.proportions
    const {rig,world,advance,body}=fixture(kit,[],fit)
    assert.equal(rig.parts.length,15)
    assert.ok(rig.heightScale<1)
    assert.ok(rig.limbs[0].knee.offset.y>-.42)
    assert.ok(Math.abs(rig.limbs[0].elbow.offset.y+.316*fit.armLength*fit.stature)<1e-6)
    const expected=footwork(rig.stride,fit.stature,rig.hips.scale.x)
    for(let i=0;i<720;i++){
      const frame=expected.move(STEP,true)
      rig.motion.update(STEP,null,true)
      for(const [j,{ankle}] of rig.limbs.entries()) {
        assert.ok(ankle.node.getWorldPosition(vec()).distanceTo(frame.feet[j])<.003)
      }
    }
    advance(130,false)
    for(const {ankle} of rig.limbs) {
      const bounds=new T.Box3().setFromObject(ankle.node,true)
      assert.ok(Math.abs(bounds.min.y)<.002)
    }
    const centers=rig.parts.map(p=>p.node.localToWorld(p.center.clone()))
    body.fall()
    for(const [i,p] of rig.parts.entries()) {
      assert.ok(centers[i].distanceTo(p.body.worldCom())<1e-5)
      assert.ok(p.node.scale.distanceTo(vec(1,1,1))<1e-12)
    }
    advance(180)
    assert.ok(rig.parts.every(p=>Number.isFinite(p.node.position.y)))
    world.free()
  }
})

test('fitted elbow rings coincide through flex, detach, collapse and reset',()=>{
  const {rig,body,world,materials,advance}=fixture('recon',[],atlas.soldier.proportions)
  const {shoulder,elbow,wrist}=rig.limbs[0]
  function ring(part,y) {
    const geo=part.meshes.find(m=>m.material===materials.skin).geometry
    const {position}=geo.attributes,points=[]
    for(let i=0;i<position.count;i++) {
      if(Math.abs(geo.userData.motion.rest[i*3+1]-y)<.0001)
        points.push(part.node.localToWorld(vec().fromBufferAttribute(position,i)))
    }
    return points
  }
  function checkSeam() {
    rig.bend()
    const a=ring(shoulder,elbow.offset.y),b=ring(elbow,0)
    assert.ok(a.length>=48 && b.length>=48)
    assert.ok(a.every(p=>b.some(q=>p.distanceTo(q)<1e-6)))
  }
  advance(50)
  checkSeam()
  elbow.node.rotation.x=-1.62
  checkSeam()
  assert.ok(body.impact(elbow,vec(0,0,-1),elbow.node.getWorldPosition(vec()),true))
  assert.ok(elbow.cut && wrist.body && !shoulder.body)
  advance(20)
  body.fall()
  assert.equal(world.bodies.len(),15)
  advance(30)
  body.reset()
  assert.equal(world.bodies.len(),0)
  checkSeam()
  world.free()
})

test('fitted expression masks keep the same normalized displacement',()=>{
  const frame={blink:.4,strain:.9,jaw:.25,side:-1}
  const original=new T.PlaneGeometry(.1,.14,12,12).translate(0,.14,.109)
  const fit=vec(.88,.88,.88)
  const scaled=original.clone().scale(fit.x,fit.y,fit.z)
  deform(original,expression)(frame)
  deform(scaled,expression,fit)(frame)
  const a=original.attributes.position.array,b=scaled.attributes.position.array
  assert.ok(a.every((n,i)=>Math.abs(n*fit.x-b[i])<1e-6))
})

test('arena and tactical steps transfer weight without sliding the supporting boot',()=>{
  const {rig,world}=fixture()
  const durations=[]
  for(const {stepSeconds} of Object.values(config.modes)) {
    rig.pose()
    let elapsed=0,tilt=0,unloaded=false
    const initial=rig.limbs.map(l=>l.ankle.node.getWorldPosition(vec()))
    for(let i=0;i<200;i++) {
      rig.motion.update(STEP,null,i<20,stepSeconds)
      elapsed+=STEP
      const [a,b]=rig.limbs.map(l=>l.ankle.node.getWorldPosition(vec()))
      if(b.y>.126) {
        if(!unloaded)assert.ok(rig.hips.node.position.x<0)
        unloaded=true
        assert.ok(a.distanceTo(initial[0])<.0001)
      }
      for(const [j,l] of rig.limbs.entries()) {
        const up=vec(0,1,0).applyQuaternion(l.ankle.node.getWorldQuaternion(new T.Quaternion()))
        if([a,b][j].y<.12101)assert.ok(up.y>.99999)
        tilt=Math.max(tilt,Math.abs(up.z))
      }
      if(a.x>initial[0].x+.2649 && a.y<.12101)break
    }
    assert.ok(unloaded && tilt>.02)
    assert.ok(elapsed>.89*stepSeconds && elapsed<stepSeconds)
    durations.push(elapsed)
  }
  assert.ok(durations[1]>durations[0]*1.3)
  world.free()
})

test('a standing impact takes a single recovery step, keeps one boot down and replants',()=>{
  const {rig,body,advance,world}=fixture()
  const feet=()=>rig.limbs.map(l=>l.ankle.node.getWorldPosition(vec()))
  const initial=feet()
  const hit=()=>body.impact(rig.chest,vec(0,0,-1),rig.chest.node.getWorldPosition(vec()))
  hit()
  let distance=0,height=0
  for(let i=0;i<150;i++) {
    rig.motion.update(STEP,null,false)
    const [a,b]=feet()
    assert.ok(b.distanceTo(initial[1])<.0001)
    distance=Math.max(distance,initial[0].z-a.z)
    height=Math.max(height,a.y-initial[0].y)
  }
  assert.ok(distance>.18 && height>.05)
  assert.ok(feet()[0].distanceTo(initial[0])<.0001)
  body.reset()
  advance(28)
  const before=feet()
  hit()
  advance(1)
  feet().forEach((p,i)=>assert.ok(p.distanceTo(before[i])<.02,'no mid-stride teleport'))
  body.reset()
  assert.ok(feet()[0].distanceTo(initial[0])<.0001)
  world.free()
})

test('limb injuries leave a sided guard or limp after the initial flinch and reset clears both',()=>{
  const {rig,body,advance,world}=fixture()
  const [a,b]=rig.limbs
  const hit=p=>body.impact(p,vec(0,0,-1),p.node.getWorldPosition(vec()))
  hit(a.knee)
  hit(b.elbow)
  advance(500,false)
  assert.ok(rig.motion.face.strain<.02)
  assert.ok(rig.hips.node.position.x>.025)
  assert.ok(b.elbow.node.rotation.x<-1.1 && a.elbow.node.rotation.x>-.65)
  assert.equal(b.favorLeg,0)
  assert.equal(a.favorArm,0)
  advance(104,true)
  // At the uninjured stride time, the trailing boot is still in swing.
  assert.ok(a.ankle.node.getWorldPosition(vec()).y>.13)
  body.reset()
  assert.equal(a.favorLeg,0)
  assert.equal(b.favorArm,0)
  assert.equal(rig.hips.node.position.x,0)
  world.free()
})

test('animation overrides respect clearance and reject unsafe timing and injury scales',()=>{
  const cfg=structuredClone(config)
  cfg.animation.injury=1.1
  cfg.modes.arena.stepSeconds=.02
  assert.deepEqual(problems(cfg).map(e=>e.field),['animation.injury','modes.arena.stepSeconds'])
  const {rig,world}=fixture('recon',[new T.Box3(vec(-.3,0,-.55),vec(.3,1,-.49))])
  assert.equal(rig.canBrace,false)
  world.free()
})
