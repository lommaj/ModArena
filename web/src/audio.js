import { cues, room, turbine } from './audio-samples.js'

const finite=v=>v && Number.isFinite(v.x) && Number.isFinite(v.y) && Number.isFinite(v.z)
const limit=x=>Math.max(0,Math.min(x,1))
const surfaces=new Set(['skin','cloth','plate','vest'])
const maxVoices=12

export function createAudio(outdoors=false) {
  let ctx,master,bank,impulse,fan,reverb,suspension,enabled=false
  const voices=new Set(),fans=[]
  const ear={x:0,y:0,z:0}
  let rightX=1,rightZ=0,lastStep,lastImpact,lastLand,lastWave,fallTime=0
  let lastBody,lastScrape,lastLevel,bodyVoices=0

  function place(v,smoothing=0) {
    const x=v.x-ear.x,y=v.y-ear.y,z=v.z-ear.z
    const distance=Math.hypot(x,y,z)
    const pan=.88*(x*rightX+z*rightZ)/Math.max(1,distance)
    const amplitude=v.level/(1+Math.max(0,distance-1)*(v.source.loop?.085:.31))
    if(smoothing) {
      if(v.pan!==pan)v.panner.pan.setTargetAtTime(pan,ctx.currentTime,smoothing)
      if(v.amplitude!==amplitude)v.volume.gain.setTargetAtTime(amplitude,ctx.currentTime,smoothing)
    } else {
      v.panner.pan.value=pan
      v.volume.gain.value=amplitude
    }
    v.pan=pan
    v.amplitude=amplitude
  }

  function start(position,buffer,level,pitch,loop=false,offset=0) {
    if(!loop && voices.size>=maxVoices)return
    const source=ctx.createBufferSource(),volume=ctx.createGain(),panner=ctx.createStereoPanner()
    source.buffer=buffer
    source.playbackRate.value=pitch
    source.loop=loop
    const {x,y,z}=position
    const voice={x,y,z,source,volume,panner,level}
    place(voice)
    source.connect(volume).connect(panner).connect(master)
    if(loop)fans.push(voice)
    else {
      if(!outdoors && !reverb) {
        reverb=ctx.createConvolver()
        reverb.normalize=false
        reverb.buffer=impulse
        reverb.connect(master)
      }
      if(reverb)panner.connect(reverb)
      voices.add(voice)
      source.onended=()=>release(voice)
    }
    source.start(0,offset)
    return voice
  }

  function release(v) {
    if(v.body)bodyVoices--
    voices.delete(v)
    v.source.onended=null
    v.source.disconnect()
    v.volume.disconnect()
    v.panner.disconnect()
  }

  function reset() {
    for(const v of voices) {
      v.source.stop()
      release(v)
    }
    // Drop reverb tails on a scene reset. The fixed turbine loops continue.
    reverb?.disconnect()
    reverb=null
    lastStep=lastImpact=lastLand=lastWave=lastBody=lastScrape=-Infinity
    lastLevel=0
    fallTime=0
  }

  function disable() {
    enabled=false
    reset()
    for(const v of fans) {
      v.source.stop()
      release(v)
    }
    fans.length=0
    if(!ctx)return
    master.gain.cancelScheduledValues(ctx.currentTime)
    master.gain.value=0
    suspension=ctx.suspend().catch(()=>{})
  }

  // Called by a user gesture. Keep a single context across mute toggles.
  async function enable() {
    if(enabled && (outdoors || fans.length) && ctx.state==='running')return true
    const Context=globalThis.AudioContext ?? globalThis.webkitAudioContext
    if(!Context)return false
    try {
      if(!ctx || ctx.state==='closed') {
        ctx=new Context()
        master=ctx.createGain()
        master.gain.value=0
        master.connect(ctx.destination)
        bank=cues(ctx)
        if(!outdoors){fan=turbine(ctx);impulse=room(ctx)}
        reset()
      }
      enabled=true
      // Chromium may still be suspending on a quick mute/unmute.
      if(suspension) {
        await suspension
        if(!enabled)return false
        suspension=null
      }
      await ctx.resume()
      if(!enabled || ctx.state!=='running')return false
      if(outdoors)master.gain.setTargetAtTime(.68,ctx.currentTime,.035)
      else if(!fans.length) {
        // Fan hubs at opposite shutter doors in hall.js.
        start({x:-6.76,y:3.88,z:13},fan,.18,.971,true)
        start({x:6.76,y:3.88,z:-13},fan,.18,1.023,true,2.31)
        master.gain.setTargetAtTime(.68,ctx.currentTime,.035)
      }
      return true
    } catch {
      enabled=false
      reset()
      fans.length=0
      ctx?.close?.()?.catch(()=>{})
      ctx=null
      return false
    }
  }

  function update(position,forward,dt) {
    if(!finite(position) || !finite(forward))return
    const drop=ear.y-position.y
    ear.x=position.x
    ear.y=position.y
    ear.z=position.z
    const length=Math.hypot(forward.x,forward.z)
    if(length>.0001) {
      rightX=-forward.z/length
      rightZ=forward.x/length
    }
    if(!enabled || ctx.state!=='running')return
    for(const v of fans)place(v,.055)
    for(const v of voices)place(v,.018)
    // A sustained drop gets a brief movement of fabric. Ignore camera cuts.
    const falling=dt>0 && dt<.15 && drop>3.6*dt && drop<28*dt
    if(falling && fallTime<.095 && fallTime+dt>=.095)start(ear,bank.fall,.13,1)
    fallTime=falling?fallTime+dt:0
  }

  function ready(position) {
    return enabled && ctx.state==='running' && finite(position)
  }

  function step(position,speed,material) {
    if(!ready(position) || !Number.isFinite(speed) || speed<=0 || ctx.currentTime-lastStep<.055)return
    lastStep=ctx.currentTime
    const metal=material==='metal'
    const cue=speed<1.5?(metal?'grate':'shuffle'):(metal?'metal':'concrete')
    const effort=limit(speed/8)
    start(position,bank[cue],.21+.19*effort,1.02-.11*effort+.14*(Math.random()-.5))
  }

  function impact(position,surface,split) {
    if(!ready(position) || ctx.currentTime-lastImpact<.032)return
    lastImpact=ctx.currentTime
    const pitch=.93+.14*Math.random()
    start(position,bank[surfaces.has(surface)?surface:'cloth'],.52,pitch)
    if(split)start(position,bank.split,.42,pitch)
  }

  function land(position,speed) {
    if(!ready(position) || !Number.isFinite(speed) || speed<=0 || ctx.currentTime-lastLand<.12)return
    lastLand=ctx.currentTime
    const weight=limit(speed/9)
    start(position,bank.land,.13+.48*weight,1.06-.21*weight)
  }

  function body(position,speed,mass,surface,material,sliding=false) {
    if(!ready(position) || !Number.isFinite(speed) || speed<=0 ||
      !Number.isFinite(mass) || mass<=0 || bodyVoices>=4)return
    const weight=Math.sqrt(limit(mass/24)),effort=Math.sqrt(limit(speed/6))
    const level=(.13+.7*effort*(.28+.72*weight))*(sliding?.46:1)
    const now=ctx.currentTime
    // Reserve the fourth voice for a heavy impact. A torso may interrupt
    // the short cooldown after a much lighter contact in the same frame.
    if(bodyVoices>=3 && (sliding || mass<8))return
    if(sliding?now-lastScrape<.18:now-lastBody<.067 && level<lastLevel*1.4)return
    const steel=material==='metal'
    const kit=surface==='plate' || surface==='vest'?surface:'cloth'
    const cue=sliding?(steel?'scrapeSteel':'scrape'):kit+(steel?'Steel':'Drop')
    const pitch=1.24-.37*weight+.12*(Math.random()-.5)
    const voice=start(position,bank[cue],level,pitch)
    if(!voice)return
    voice.body=true
    bodyVoices++
    if(sliding)lastScrape=now
    else {lastBody=now;lastLevel=level}
  }

  function wave(position,strength) {
    if(!ready(position) || !(strength>0) || !Number.isFinite(strength) || ctx.currentTime-lastWave<.1)return
    const weight=Math.sqrt(limit(strength*.5))
    if(start(position,bank.wave,.73*weight,1.12-.26*weight))lastWave=ctx.currentTime
  }

  function signal(cleared) {
    if(!ready(ear))return
    const finish=cleared===undefined
    start(ear,finish?bank.finish:bank.clear,.35,finish?1:1+.1*(cleared-1))
  }
  function tag(last) {
    if(ready(ear))start(ear,bank.tag,.61,last?.71:1)
  }
  return {enable,disable,update,step,impact,land,body,wave,reset,signal,tag}
}
