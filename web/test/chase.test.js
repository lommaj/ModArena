import test from 'node:test'
import assert from 'node:assert/strict'
import cfg from '../public/mods/foundry.json' with {type:'json'}
import { STEP, problems } from '../src/config.js'
import { drillRun } from '../src/drill.js'
import { groundMap } from '../src/navigation.js'
import { chaseController } from '../src/chase.js'

function setup(chase={},boxes=[],count=3) {
  const subjects=cfg.drill.routes.map((_,i)=>({damage:0,rig:{hips:{body:i>=count},legs:[{hits:0}]}}))
  const sim=chaseController({...cfg,chase},subjects,boxes)
  function advance(t,state=cfg.spawn) {
    const events=[]
    for(let i=0;i<t/STEP;i++)if(sim.step(STEP,state))events.push(i*STEP)
    return events
  }
  return {sim,subjects,advance}
}

test('chase settings and night lighting are optional and validated by field',()=>{
  assert.deepEqual(problems({...cfg,chase:undefined}),[])
  const mod={...cfg,chase:{tags:1},lighting:{...cfg.lighting,night:false}}
  assert.deepEqual(problems(mod),[])
  for(const chase of [null,false,[],{speed:0},{speed:5},{tags:1.5},{grace:-.1},{stagger:8},{cooldown:0},{unknown:1}])
    assert.ok(problems({...cfg,chase}).some(e=>e.field.startsWith('chase')))
  mod.lighting.night=1
  assert.equal(problems(mod)[0].field,'lighting.night')
})

test('release is staggered, damage wakes a runner early and a hurt leg reduces their pace',()=>{
  const {sim,subjects,advance}=setup()
  const initial=structuredClone(sim.poses)
  advance(1)
  assert.deepEqual(sim.poses,initial)
  subjects[2].damage=1
  subjects[2].rig.legs[0].hits=1
  advance(.75)
  assert.deepEqual(sim.poses.map(p=>p.alert),[true,false,true])
  assert.ok(sim.poses[2].speed>1 && sim.poses[2].speed<sim.poses[0].speed)
  subjects[0].rig.hips.body={}
  const down=structuredClone(sim.poses[0])
  advance(1)
  assert.deepEqual(sim.poses[0],down)
  assert.ok(sim.poses[1].alert)
  sim.reset()
  assert.deepEqual(sim.poses,initial)
})

test('the crew share a tag cooldown and can only exhaust the tag budget once',()=>{
  const {sim,advance}=setup({grace:0,stagger:0})
  const times=advance(15)
  assert.equal(times.length,sim.rules.tags)
  for(let i=1;i<times.length;i++)assert.ok(times[i]-times[i-1]>sim.rules.cooldown)
  assert.equal(sim.remaining,0)
  sim.reset()
  assert.equal(sim.remaining,3)
  assert.equal(sim.sinceTag,Infinity)
  assert.deepEqual(advance(15),times)
})

test('a contact takes time and can be interrupted by a hit or a jump',()=>{
  const {sim,advance}=setup({grace:0},[],1)
  const p=sim.poses[0],player=[p.x,0,p.z+.9]
  p.yaw=0
  assert.deepEqual(advance(.17,player),[])
  assert.ok(p.reach>.8)
  sim.interrupt(0)
  assert.deepEqual(advance(.48,player),[])
  assert.deepEqual(advance(.6,[player[0],1.3,player[2]]),[])
  assert.equal(sim.closest,-1)
  assert.equal(advance(.25,player).length,1)
})

test('a thin barrier blocks tags, but pressing against a wall still leaves the player reachable',()=>{
  const divider={min:{x:-11,y:0,z:0},max:{x:11,y:2,z:.05}}
  const {sim,advance}=setup({grace:0},[divider],1)
  const p=sim.poses[0]
  Object.assign(p,{x:0,z:.45,yaw:Math.PI})
  assert.deepEqual(advance(2,[0,0,-.33]),[])
  assert.equal(sim.closest,-1)
  Object.assign(p,{x:0,z:1.3,yaw:Math.PI})
  assert.equal(advance(.5,[0,0,.38]).length,1)
})

test('pursuit can round the hall props and change direction without clipping or snapping',()=>{
  const boxes=[...cfg.crates.map(([x,z])=>[x,z,.59]),...cfg.drums.map(([x,z])=>[x,z,.295])]
    .map(([x,z,r])=>({min:{x:x-r,y:0,z:z-r},max:{x:x+r,y:1,z:z+r}}))
  const map=groundMap(boxes)
  const {sim}=setup({grace:0,tags:8},boxes,1)
  const p=sim.poses[0]
  for(const destination of [[-7,0,-4],[6,0,-7],[-3,0,7],[6,0,8]]) {
    let reached=false
    for(let tick=0;tick<12/STEP;tick++) {
      const {x,z,yaw}=p
      reached=sim.step(STEP,destination)
      assert.ok(map.clear(x,z,p.x,p.z))
      assert.ok(Math.abs(p.yaw-yaw)<=5*STEP+.00001)
      if(reached)break
    }
    assert.ok(reached,'unreachable '+destination)
  }
})

test('a failed run freezes score, progress and clock until reset',()=>{
  const run=drillRun(cfg.drill,3)
  run.start()
  run.impact(0,true,true)
  run.tick(2,0,0)
  run.fail()
  run.start()
  run.impact(1,true,true)
  run.tick(1,...cfg.drill.exit)
  assert.equal(run.state,'failed')
  assert.equal(run.cleared,1)
  assert.equal(run.elapsed,2)
  assert.equal(run.attempts,1)
  run.reset()
  assert.equal(run.state,'ready')
  assert.equal(run.cleared,0)
})
