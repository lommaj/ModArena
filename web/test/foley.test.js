import { test } from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import R from '@dimforge/rapier3d-compat'
import { STEP } from '../src/config.js'
import { contacts } from '../src/contacts.js'
import { createAudio } from '../src/audio.js'
import { vec } from '../src/mesh.js'

await R.init()

function fixture(t) {
  const world=new R.World(vec(0,-9.81,0))
  world.timestep=STEP
  world.createCollider(R.ColliderDesc.cuboid(10,.2,10).setTranslation(0,-.2,0))
  t.after(()=>world.free())
  const events=[],rig={hips:{},limbs:[],parts:[]}
  const sound={body(point,speed,mass,surface,floor,sliding) {
    events.push({point,speed,mass,surface,floor,sliding})
  },reset(){}}
  const contact=contacts(sound,[{rig}],null,world)
  function drop(x,mass,surface,vx=0,y=.9) {
    const body=world.createRigidBody(R.RigidBodyDesc.dynamic().setTranslation(x,y,0)
      .setLinvel(vx,0,0).setCcdEnabled(true).setAdditionalSolverIterations(5))
    world.createCollider(R.ColliderDesc.roundCuboid(.1,.1,.1,.05).setMass(mass),body)
    rig.parts.push({body,mass,cut:true,surface})
    return body
  }
  function advance(ticks,silent=false) {
    for(let i=0;i<ticks;i++) {
      world.step()
      contact.characters(silent)
    }
  }
  return {drop,advance,events,world}
}

test('a light detached piece makes a localized contact on steel and settles quietly',t=>{
  const {drop,advance,events}=fixture(t)
  drop(3.52,.84,'cloth')
  advance(40)
  assert.equal(events.length,0)
  advance(512)
  assert.equal(events.length,1)
  const [hit]=events
  assert.equal(hit.floor,'metal')
  assert.equal(hit.surface,'cloth')
  assert.equal(hit.mass,.84)
  assert.ok(hit.speed>3 && !hit.sliding)
  assert.ok(Math.abs(hit.point.x-3.52)<.15 && Math.abs(hit.point.y)<.01)
})

test('a simultaneous heavier contact wins and a slide produces short, spaced scrapes',t=>{
  const {drop,advance,events}=fixture(t)
  drop(-2,.84,'cloth')
  drop(1,24,'plate')
  advance(100)
  assert.equal(events.length,1)
  assert.equal(events[0].surface,'plate')
  assert.ok(events[0].point.x>0)
  drop(-5,2,'vest',3,.4)
  advance(200)
  const slides=events.filter(e=>e.sliding)
  assert.ok(slides.length>=1 && slides.length<=4)
  assert.ok(slides[0].point.x<0 && slides[0].floor==='concrete')
})

test('a sideways collision sounds at the wall while still airborne',t=>{
  const {drop,advance,events,world}=fixture(t)
  world.createCollider(R.ColliderDesc.cuboid(.1,2,2).setTranslation(1.1,2,0))
  drop(0,2,'vest',5,2)
  advance(30)
  assert.ok(events.length>0)
  assert.ok(Math.abs(events[0].point.x-1)<.01 && events[0].point.y>1)
  assert.ok(!events[0].sliding)
})

test('silent stepping preserves incoming velocity without replaying past contacts',t=>{
  const {drop,advance,events,world}=fixture(t)
  world.createCollider(R.ColliderDesc.cuboid(.5,.55,.5).setTranslation(1,.55,0))
  drop(1,4,'vest',0,2)
  advance(120,true)
  advance(20)
  assert.equal(events.length,0)
  drop(-2,2,'cloth')
  advance(47,true)
  advance(20)
  assert.equal(events.length,1)
  assert.equal(events[0].surface,'cloth')
})

test('silent boot contacts still transfer prints and consume the landing',()=>{
  const ankle={node:new T.Group(),center:vec()}
  const rig={hips:{offset:vec()},limbs:[{ankle}],soles:[.12],parts:[]}
  const prints=[],steps=[]
  const contact=contacts({step:()=>steps.push(1)},[{rig}],{
    footprint:(boot,point,yaw,pickup)=>prints.push(pickup)
  })
  for(const y of [.15,.12,.12]) {
    ankle.node.position.y=y
    ankle.node.updateMatrixWorld()
    contact.characters(prints.length<2)
  }
  assert.deepEqual(prints,[true,false])
  assert.equal(steps.length,0)
})

test('body cues follow mass, kit and floor while reserving voices for the torso and footsteps',async t=>{
  const original=globalThis.AudioContext,sources=[]
  const param=()=>({setTargetAtTime(){},cancelScheduledValues(){}})
  const node=()=>({connect(v){this.next=v;return v},disconnect(){}})
  let ctx
  globalThis.AudioContext=class {
    constructor(){ctx=this}
    currentTime=0
    sampleRate=48000
    state='running'
    async resume(){}
    async suspend(){}
    createGain(){return {...node(),gain:param()}}
    createConvolver(){return node()}
    createStereoPanner(){return {...node(),pan:param()}}
    createBuffer(n,length){
      const data=Array.from({length:n},()=>new Float32Array(length))
      return {getChannelData:i=>data[i]}
    }
    createBufferSource(){
      return {...node(),playbackRate:param(),start(){if(!this.loop)sources.push(this)},stop(){}}
    }
  }
  const sound=createAudio()
  t.after(()=>{
    sound.disable()
    if(original===undefined)delete globalThis.AudioContext
    else globalThis.AudioContext=original
  })
  assert.ok(await sound.enable())
  const p=vec(-1,0,0)
  for(const [kit,material] of [['plate','metal'],['cloth','metal'],['cloth','concrete']]) {
    ctx.currentTime+=.1
    sound.body(p,4,1,kit,material)
  }
  assert.equal(new Set(sources.map(s=>s.buffer)).size,3)
  ctx.currentTime+=.1
  for(let i=0;i<50;i++)sound.body(p,4,1,'cloth','concrete')
  sound.body(p,4,24,'vest','concrete')
  assert.equal(sources.length,4)
  assert.ok(sources[3].next.gain.value>sources[0].next.gain.value)
  assert.ok(sources[3].playbackRate.value<sources[0].playbackRate.value)
  assert.ok(sources[3].next.next.pan.value<0)
  sound.step(p,5,'concrete')
  assert.equal(sources.length,5)
  sound.reset()
  sound.body(p,4,1,'plate','metal',true)
  assert.equal(sources.length,6)
  assert.notEqual(sources[5].buffer,sources[0].buffer)
})
