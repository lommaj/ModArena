import { waveProblems } from './shockwave.js'
import { regions } from './rig-map.js'
import { STEP } from './config.js'

export function studyProblems(data) {
  const errors=[]
  const issue=(field,message)=>errors.push({field,message})
  if(data?.version!==1)issue('version','Expected 1')
  if(data?.kind!=='study')issue('kind','Expected study')
  if(typeof data?.name!=='string' || !data.name.trim() || data.name.length>32)issue('name','Expected 1–32 characters')
  if(typeof data?.pace!=='boolean')issue('pace','Expected true or false')
  if(!Number.isInteger(data?.duration) || data.duration<1 || data.duration>1024)issue('duration','Expected 1–1024 simulation ticks')
  if(data?.stage!==undefined) {
    if(!['barrier','panels'].includes(data.stage))issue('stage','Expected barrier or panels')
    else if(data.pace)issue('pace','Stage fixtures require stationary starting positions')
  }
  const events=data?.events
  if(!Array.isArray(events) || !events.length || events.length>16) {
    issue('events','Expected 1–16 events')
    return errors
  }
  for(const key of Object.keys(data))if(!['version','kind','name','pace','duration','events','stage'].includes(key))
    issue(key,'Unknown study setting')
  for(const [i,e] of events.entries()) {
    const field='events['+i+'].'
    if(!Number.isInteger(e?.tick) || e.tick<1 || e.tick>data.duration || e.tick<=events[i-1]?.tick)
      issue(field+'tick','Expected increasing integer ticks within duration, starting at 1')
    if(e?.action==='wave') {
      const {tick,action,offset,...settings}=e
      if(!Array.isArray(offset) || offset.length!==3 || !offset.every(n=>Number.isFinite(n) && Math.abs(n)<=14))
        issue(field+'offset','Expected [x,y,z] relative to the inspection mark, within 14 metres per axis')
      for(const problem of waveProblems(settings))issue(field+problem.field,problem.message)
      continue
    }
    if(!['impact','split','fall'].includes(e?.action))issue(field+'action','Expected impact, split, fall or wave')
    if(e?.action==='fall') {
      if(e.region!==undefined)issue(field+'region','A fall affects the entire body')
    } else if(!regions.includes(e?.region) || (e.action==='split' && e.region==='Pelvis'))
      issue(field+'region','Expected an existing region with a parent for a split')
    const v=e?.direction
    if(v!==undefined && !(Array.isArray(v) && v.length===3 && v.every(n=>Number.isFinite(n) && Math.abs(n)<=1) && Math.hypot(...v)>.001))
      issue(field+'direction','Expected a nonzero world vector with three components between -1 and 1')
    for(const key of Object.keys(e||{}))if(!['tick','action','region','direction'].includes(key))
      issue(field+key,'Unknown event setting')
  }
  return errors
}

// A study is a small script of inputs. Seeking backwards rebuilds from the
// clean starting pose. Bound work per draw so the pointer stays responsive.
export function studyClock(script,{reset,tick}) {
  let now=0,goal=0,next=0,playing=false,speed=.5,remainder=0
  function seek(time) {
    playing=false
    remainder=0
    goal=Math.max(0,Math.min(script.duration,Math.round(time)))
  }
  function play() {
    if(goal===script.duration)seek(0)
    playing=true
  }
  function rewind() {
    reset()
    next=now=0
  }
  function update(dt) {
    if(goal<now)rewind()
    const seeking=now!==goal
    if(playing && !seeking) {
      remainder+=dt*speed
      const ticks=Math.floor(remainder/STEP)
      goal=Math.min(script.duration,goal+ticks)
      remainder-=ticks*STEP
    }
    const end=Math.min(goal,now+32)
    while(now<end) {
      const event=script.events[next]
      now++
      const due=event?.tick===now
      if(due)next++
      tick(due?event:null,seeking)
    }
    if(now===script.duration)playing=false
  }
  return {play,seek,update,pause(){playing=false},
    // Re-evaluate changed physics settings at the same tick. update()
    // still owns the bounded, silent catch-up and the play/pause state.
    resample(){remainder=0;rewind()},
    get time(){return now},get goal(){return goal},get playing(){return playing},
    get event(){return script.events[next-1]},
    get speed(){return speed},cycle(){speed=speed===1?.25:speed*2}}
}
