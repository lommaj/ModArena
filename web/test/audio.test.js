import { test } from 'node:test'
import assert from 'node:assert/strict'
import { createAudio } from '../src/audio.js'
import { cues, room, turbine } from '../src/audio-samples.js'

const origin={x:0,y:0,z:0},forward={x:0,y:0,z:-1}
const parameter=()=>({value:1,setTargetAtTime(value){ this.value=value },cancelScheduledValues(){}})
const node=()=>({
  connections:new Set(),
  connect(target){ this.connections.add(target);return target },
  disconnect(){ this.connections.clear() }
})

// Record the graph and advances of the audio clock without a sound device.
class Context {
  static instances=[]
  state='suspended'
  sampleRate=48000
  currentTime=0
  sources=[]
  destination=node()
  constructor() { Context.instances.push(this) }
  async resume(){ this.state='running' }
  async suspend(){ this.state='suspended' }
  async close(){ this.state='closed' }
  createBuffer(channels,length,sampleRate) {
    const data=Array.from({length:channels},()=>new Float32Array(length))
    return {getChannelData:i=>data[i],sampleRate}
  }
  createBufferSource() {
    const source={...node(),playbackRate:parameter(),start(){},stop(){ this.stopped=true }}
    this.sources.push(source)
    return source
  }
  createGain(){ return {...node(),gain:parameter()} }
  createStereoPanner(){ return {...node(),pan:parameter()} }
  createConvolver(){ return node() }
}

function fixture(t,Fake=Context) {
  const old=globalThis.AudioContext
  globalThis.AudioContext=Fake
  Context.instances.length=0
  const audio=createAudio()
  t.after(()=>{
    audio.disable()
    if(old===undefined)delete globalThis.AudioContext
    else globalThis.AudioContext=old
  })
  return audio
}

test('audio starts silent, survives unavailable or blocked devices, and can retry',async t=>{
  const audio=fixture(t,null)
  audio.update(origin,forward,.016)
  audio.impact(origin,'vest',true)
  assert.equal(await audio.enable(),false)
  globalThis.AudioContext=class extends Context { async resume(){ throw Error('blocked') } }
  assert.equal(await audio.enable(),false)
  assert.equal(Context.instances[0].state,'closed')
  globalThis.AudioContext=Context
  assert.equal(await audio.enable(),true)
})

test('turbines track head turns and mute clears even an in-flight enable',async t=>{
  const audio=fixture(t)
  audio.step(origin,2,'concrete')
  assert.equal(Context.instances.length,0)
  const pending=audio.enable()
  audio.disable()
  assert.equal(await pending,false)
  assert.equal(await audio.enable(),true)
  assert.equal(await audio.enable(),true)
  assert.equal(Context.instances.length,1)
  const ctx=Context.instances[0]
  const [left,right]=ctx.sources.filter(v=>v.loop && !v.stopped)
  const output=node=>Array.from(node.connections)[0]
  const pan=v=>output(output(v)).pan.value
  audio.update(origin,forward,.016)
  assert.ok(pan(left)<0 && pan(right)>0)
  const volume=output(right).gain.value
  audio.update({x:5,y:2,z:-10},{x:0,y:0,z:1},.016)
  assert.ok(pan(right)<0 && output(right).gain.value>volume)
  audio.disable()
  audio.land(origin,5)
  assert.ok(ctx.sources.every(v=>v.stopped && !v.connections.size))
  assert.equal(ctx.state,'suspended')
})

test('surface, stride, detachment and hard falls select distinct cues',async t=>{
  const audio=fixture(t)
  await audio.enable()
  const ctx=Context.instances[0]
  for(const material of ['concrete','metal'])for(const speed of [1,6]) {
    ctx.currentTime+=.3
    audio.step(origin,speed,material)
  }
  for(const surface of ['cloth','skin','vest','plate']) {
    ctx.currentTime+=.2
    audio.impact(origin,surface,surface==='plate')
  }
  for(let i=0;i<15;i++)audio.update({x:0,y:-.08*i,z:0},forward,.016)
  audio.land(origin,6)
  const cues=ctx.sources.filter(v=>!v.loop)
  assert.equal(cues.length,11)
  assert.equal(new Set(cues.map(v=>v.buffer)).size,11)
  cues[0].onended()
  assert.equal(cues[0].connections.size,0)
  audio.reset()
  assert.ok(cues.slice(1).every(v=>v.stopped && !v.connections.size))
  assert.ok(ctx.sources.filter(v=>v.loop).every(v=>!v.stopped))
})

test('bounded bursts, invalid positions and reset cannot build up voices',async t=>{
  const audio=fixture(t)
  await audio.enable()
  const ctx=Context.instances[0]
  audio.impact({x:NaN,y:0,z:0},'plate',true)
  audio.step(origin,Infinity,'metal')
  audio.land(origin,0)
  assert.equal(ctx.sources.length,2)
  for(let i=0;i<200;i++)audio.impact(origin,'plate',true)
  assert.equal(ctx.sources.length,4)
  for(let i=0;i<100;i++) {
    ctx.currentTime+=.05
    audio.impact(origin,'skin',true)
  }
  assert.equal(ctx.sources.length,14)
  audio.reset()
  audio.impact(origin,'skin',false)
  assert.equal(ctx.sources.length,15)
})

test('synthesized buffers have finite signal, distinct room channels and tapered transients',()=>{
  const ctx=new Context(),ir=room(ctx)
  assert.equal(ir.sampleRate,ctx.sampleRate)
  assert.notDeepEqual(ir.getChannelData(0),ir.getChannelData(1))
  for(const [name,sound] of Object.entries({...cues(ctx),fan:turbine(ctx),ir})) {
    const data=sound.getChannelData(0)
    const rms=Math.sqrt(data.reduce((s,v)=>s+v*v,0)/data.length)
    assert.ok(rms>.0001 && rms<.2,name)
    if(name!=='fan')assert.ok(data[0]===0 && Math.abs(data.at(-1))<.001,name)
  }
})

test('the hall signals progress in rising pitches and uses a separate finish cue',async t=>{
  const audio=fixture(t)
  audio.signal()
  assert.equal(Context.instances.length,0)
  await audio.enable()
  for(const n of [1,2,3])audio.signal(n)
  audio.signal()
  const [a,b,c,d]=Context.instances[0].sources.filter(v=>!v.loop)
  assert.ok(a.playbackRate.value<b.playbackRate.value && b.playbackRate.value<c.playbackRate.value)
  assert.equal(a.buffer,b.buffer)
  assert.notEqual(c.buffer,d.buffer)
})
