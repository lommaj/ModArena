import test from 'node:test'
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import { withCanvas } from './canvas.js'
import { reviewPose } from '../src/drill-view.js'
import { drillRun, seconds } from '../src/drill.js'
import { problems, STEP } from '../src/config.js'
import { metal, vec } from '../src/mesh.js'
import { walkingGait, routePoint } from '../src/routes.js'
import { buildSoldier } from '../src/soldier.js'
import { parseCharacter } from '../src/glb.js'
import { retarget } from '../src/retarget.js'
import { ragdoll } from '../src/ragdoll.js'
import cfg from '../public/mods/foundry.json' with {type:'json'}

await R.init()

test('drills can be omitted and invalid route fields and obstructed paths are reported',()=>{
  assert.deepEqual(problems(cfg),[])
  assert.deepEqual(problems({...cfg,drill:undefined}),[])
  for(const drill of [null,{},[],{routes:[null,{},2]}])
    assert.ok(problems({...cfg,drill}).length)
  const bad=structuredClone(cfg)
  bad.drill.exit=[-1,0]
  bad.drill.routes[1].radius=.01
  bad.drill.routes[2].center=[0,0]
  bad.drill.routes[2].speed=12
  bad.drill.routes[2].phase=-.1
  bad.crates.push([0,0,1])
  const errors=problems(bad)
  assert.ok(errors.some(e=>e.message.includes('crates')))
  assert.ok(errors.some(e=>e.message.includes('Overlaps drill.routes')))
  for(const field of ['routes[1].radius','routes[2].speed','routes[2].phase'])
    assert.ok(errors.some(e=>e.field==='drill.'+field))
})

test('score only live hits, stop the clock on pause, require the finish and reset each attempt',()=>{
  const run=drillRun(cfg.drill,3)
  const tick=()=>run.tick(.25,...cfg.drill.exit)
  tick()
  assert.equal(run.elapsed,0)
  run.start()
  run.impact(0,true,true)
  run.impact(0,true,true)
  run.impact(1,false,false)
  run.impact(-1,false,false)
  tick()
  assert.equal(run.hits,1)
  assert.equal(run.split(0),0)
  assert.equal(run.split(1),undefined)
  assert.equal(run.attempts,4)
  assert.equal(run.accuracy,25)
  assert.equal(run.cleared,1)
  run.pause()
  tick()
  run.impact(1,true,true)
  assert.equal(run.cleared,1)
  assert.equal(run.elapsed,.25)
  run.start()
  run.impact(1,true,true)
  run.impact(2,true,true)
  run.tick(.5,0,3)
  assert.ok(run.open)
  assert.equal(run.split(2),.25)
  assert.equal(run.state,'running')
  tick()
  assert.equal(run.state,'complete')
  run.start()
  tick()
  assert.equal(run.elapsed,1)
  assert.equal(seconds(67.125),'01:07.12')
  run.reset()
  assert.equal(run.state,'ready')
  assert.equal(run.split(0),undefined)
  assert.equal(run.cleared+run.attempts+run.elapsed,0)
})

test('course distance, tangent and heading stay continuous at turns and across either loop seam',()=>{
  for(const route of cfg.drill.routes) {
    const circumference=route.straight*2+2*Math.PI*route.radius
    for(let i=-200;i<200;i++) {
      const d=i/200*circumference
      const a=routePoint(route,d),b=routePoint(route,d+.002)
      assert.ok(Math.abs(b.x-a.x-.002*Math.sin(a.yaw))<.000003)
      assert.ok(Math.abs(b.z-a.z-.002*Math.cos(a.yaw))<.000003)
      const c=routePoint(route,d+circumference)
      assert.ok(Math.hypot(c.x-a.x,c.z-a.z)<1e-9)
    }
  }
})

async function actor(id,route) {
  const {soldier}=JSON.parse(await readFile(new URL('../public/characters/'+id+'.json',import.meta.url)))
  const scene=new T.Scene()
  const head={scene:new T.Mesh(new T.SphereGeometry(.59,18,14),metal(0xffffff))}
  const m=new Proxy({head},{get(obj,key){return obj[key]??=metal(0xededed)}})
  let model=null
  if(soldier.model) {
    const file=await readFile(new URL('../public/models/'+soldier.model,import.meta.url))
    model=retarget(await parseCharacter(file.buffer.slice(file.byteOffset,file.byteOffset+file.byteLength),{geometryOnly:true}),soldier)
  }
  const rig=withCanvas(()=>buildSoldier(scene,m,{...cfg,subject:[1.55,0,-.32],soldier},[],model))
  rig.motion.setGait(walkingGait(route,rig))
  const world=new R.World(vec(0,-9.81,0))
  world.timestep=STEP
  const doll=ragdoll(scene,world,rig,cfg.damage.breakAfter)
  return {rig,world,doll}
}

for(const [i,id] of ['vega','rook','sentinel','kestrel','atlas'].entries())
  test(id+' plants its feet through a loop, slows with injury, and hands moving joints to physics',async()=>{
    const route=cfg.drill.routes[i%3]
    const {rig,world,doll}=await actor(id,route)
    const start=rig.hips.node.position.clone(),eye=vec(0,1.6,4)
    const prev=[null,null],grounded=[0,0]
    const ticks=Math.ceil((route.straight*2+2*Math.PI*route.radius)/route.speed/STEP)
    let worstSlide=0
    for(let n=0;n<ticks+1;n++) {
      rig.motion.update(STEP,eye,false)
      doll.sample(STEP)
      for(const [j,{ankle}] of rig.limbs.entries()) {
        const foot=ankle.node.getWorldPosition(vec())
        const height=foot.y-rig.soles[j]
        assert.ok(height>=-.0001)
        if(height<.000001) {
          if(prev[j])worstSlide=Math.max(worstSlide,foot.distanceTo(prev[j]))
          prev[j]=foot
          grounded[j]++
        } else prev[j]=null
      }
    }
    assert.ok(worstSlide<.0001,'slide in metres '+worstSlide)
    assert.ok(grounded.every(n=>n>ticks*.5 && n<ticks*.6))
    const leg=rig.limbs[0].knee
    doll.impact(leg,vec(0,0,-1),leg.node.getWorldPosition(vec()))
    for(let n=0;n<55;n++){
      rig.motion.update(STEP,eye,false)
      doll.sample(STEP)
    }
    assert.ok(rig.motion.speed<route.speed*.94)
    const frozen=rig.parts.map(p=>p.node.getWorldPosition(vec()))
    doll.fall()
    assert.ok(vec().copy(rig.hips.body.linvel()).length()>.25)
    rig.parts.forEach((p,i)=>assert.ok(frozen[i].distanceTo(p.node.position)<.0001))
    for(let tick=0;tick<8;tick++)doll.step()
    assert.ok(rig.parts.every(p=>p.node.position.toArray().every(Number.isFinite)))
    doll.reset()
    assert.ok(start.distanceTo(rig.hips.node.position)<1e-8)
    assert.ok(!rig.parts.some(p=>p.hits||p.body))
    world.free()
  })

test('the review camera finds a clear side when a prop blocks the first view',()=>{
  const limb=(z)=>{
    const node=new T.Group()
    node.position.set(0,.28,z)
    return {node,center:vec()}
  }
  const parts=[limb(0),limb(.24),limb(.68)]
  const [hips,chest,head]=parts
  const rig={hips,chest,head,parts,heightScale:1}
  const crate=new T.Box3(vec(.24,0,-.9),vec(1.42,1.14,.28))
  const blocked=pose=>{
    const eye=vec().setFromSphericalCoords(pose.distance,Math.PI/2-pose.altitude,pose.azimuth).add(pose.center)
    return parts.some(p=>new T.Ray(eye,p.node.position.clone().sub(eye).normalize()).intersectBox(crate,vec()))
  }
  assert.ok(blocked(reviewPose(rig,[],1.6)))
  assert.ok(!blocked(reviewPose(rig,[crate],1.6)))
})
