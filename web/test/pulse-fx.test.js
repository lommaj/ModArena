import { test } from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import { vec } from '../src/mesh.js'
import { STEP } from '../src/config.js'
import { pulseFx } from '../src/pulse-fx.js'
import { createAudio } from '../src/audio.js'

const floor=new T.Box3(vec(-11,-1,-14),vec(11,0,14))
function fixture(obstacles=[floor]) {
  const scene=new T.Scene(),fx=pulseFx(scene,obstacles)
  const [dust,heat,sparks,light]=scene.children
  function advance(n,redraw=false) {
    for(let i=0;i<n;i++) {
      fx.step(STEP)
      if(redraw)fx.draw()
    }
    fx.draw()
  }
  function sample() {
    return [dust.count,heat.count,sparks.count,light.intensity,light.position.toArray(),
      ...[dust,heat].flatMap(mesh=>['plumeCenter','plumeTint','plumeSize'].map(key=>{
        const attr=mesh.geometry.attributes[key]
        return attr.array.slice(0,mesh.count*attr.itemSize)
      })),sparks.instanceMatrix.array.slice(0,16*sparks.count),
      sparks.instanceColor?.array.slice(0,3*sparks.count)]
  }
  return {scene,fx,dust,heat,sparks,light,advance,sample}
}

test('pulse brightness, room dust and embers follow simulation time on pause and seek',()=>{
  const {fx,dust,heat,sparks,light,advance,sample}=fixture()
  const origin=vec(-.64,.4,.56)
  fx.fire(origin,3.7,1.26)
  advance(7,true)
  assert.ok(heat.count>0 && sparks.count>0 && dust.count>0 && light.intensity>0)
  assert.equal(light.position.x,origin.x)
  const start=sample(),attr=dust.geometry.attributes.plumeTint,version=attr.version
  for(let i=0;i<60;i++){fx.step(0);fx.draw()}
  assert.deepEqual(sample(),start)
  assert.equal(attr.version,version)
  advance(22)
  assert.equal(light.intensity,0)
  assert.equal(heat.count,0)
  assert.ok(dust.count)
  fx.clear()
  fx.fire(origin,3.7,1.26)
  advance(7)
  assert.deepEqual(sample(),start)
  advance(154)
  for(const batch of [dust,heat,sparks])assert.ok(!batch.visible && batch.count===0)
})

test('bursts reuse scene objects, are bounded on rapid fire and clear without residue',()=>{
  const {fx,scene,light,advance}=fixture()
  const batches=scene.children.filter(o=>o.isInstancedMesh)
  fx.fire(vec(0,0,NaN),3,1)
  fx.fire(vec(),2,Infinity)
  fx.draw()
  assert.equal(light.intensity,0)
  for(let i=0;i<50;i++) {
    fx.fire(vec(0,.7,0),10,2)
    advance(1)
    for(const mesh of batches)assert.ok(mesh.count>0 && mesh.count<=mesh.instanceMatrix.count)
  }
  assert.equal(scene.children.length,4)
  assert.equal(batches.length,3)
  fx.clear()
  assert.equal(light.intensity,0)
  assert.ok(batches.every(o=>o.count===0 && !o.visible))
})

test('nearby walls limit plume centres and elevated pulses skip the floor wash',()=>{
  const wall=new T.Box3(vec(.09,0,-3),vec(.12,6,3))
  const {fx,dust,advance}=fixture([floor,wall])
  fx.fire(vec(0,.3,0),4.8,1.4)
  advance(18)
  const lower=dust.count
  const centers=dust.geometry.attributes.plumeCenter
  for(let i=0;i<lower;i++)assert.ok(centers.getX(i)<.09)
  fx.clear()
  fx.fire(vec(0,3.8,0),4.8,1.4)
  advance(18)
  assert.ok(dust.count>0 && dust.count<lower)
})

test('wave uses a single spatial voice with cooldown, common budget, mute and reset',async t=>{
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
      return {...node(),playbackRate:param(),start(){if(!this.loop)sources.push(this)},stop(){this.stopped=true}}
    }
  }
  const audio=createAudio(),p=vec(1,0,0)
  t.after(()=>{
    audio.disable()
    if(original===undefined)delete globalThis.AudioContext
    else globalThis.AudioContext=original
  })
  audio.wave(p,1)
  assert.equal(ctx,undefined)
  assert.ok(await audio.enable())
  audio.wave(p,NaN)
  audio.wave(p,0)
  assert.equal(sources.length,0)
  for(let i=0;i<40;i++)audio.wave(p,.2)
  assert.equal(sources.length,1)
  assert.ok(sources[0].next.next.pan.value>0)
  ctx.currentTime+=.12
  audio.wave(p,1.8)
  assert.ok(sources[1].next.gain.value>sources[0].next.gain.value)
  for(let i=0;i<20;i++)audio.signal()
  ctx.currentTime+=.12
  audio.wave(p,1)
  assert.equal(sources.length,12)
  audio.reset()
  audio.wave(p,1)
  assert.equal(sources.length,13)
  audio.disable()
  ctx.currentTime+=.12
  audio.wave(p,1)
  assert.equal(sources.length,13)
  assert.ok(sources.every(s=>s.stopped))
})
