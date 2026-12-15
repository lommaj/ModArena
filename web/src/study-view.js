import { HZ } from './config.js'
import { studyClock } from './study.js'
import { studyStats } from './study-stats.js'

const el=id=>document.getElementById(id)
function describe(e) {
  if(e.action==='wave')return 'Shockwave'
  if(e.action==='fall')return 'Fall'
  const [region,side]=e.region.split('_')
  const label=(side==='L'?'Left ':side==='R'?'Right ':'')+region.replace('UpperArm','Upper arm')
  return (e.action==='impact'?'Impact':'Detach')+'  /  '+label
}

export function studyView(script,id,callbacks) {
  const clock=studyClock(script,callbacks)
  const params=new URLSearchParams(location.search)
  const stats=studyStats(),panel=el('labStats'),meter=el('labMeter')
  let refresh=0,lastTick=-1
  function invalidate(){lastTick=-1;refresh=0}
  function resetFrames(){stats.resetFrames();invalidate()}
  addEventListener('resize',resetFrames)
  el('indirect').addEventListener('click',resetFrames)
  meter.hidden=false
  function showStats(visible) {
    panel.hidden=!visible
    meter.setAttribute('aria-pressed',String(visible))
    invalidate()
  }
  showStats(params.has('stats'))
  meter.onclick=()=>{
    showStats(panel.hidden)
    callbacks.remember('stats',!panel.hidden)
    callbacks.focus()
  }
  const barrier=el('labBarrier'),stage=callbacks.stage
  if(stage) {
    function describeBarrier() {
      barrier.setAttribute('aria-pressed',String(stage.enabled))
      barrier.querySelector('span').textContent=stage.enabled?(stage.material?'Intact':'On'):'Off'
    }
    const options=el('materialOptions')
    if(stage.material) {
      options.hidden=false
      function highlight() {
        for(const b of options.children)b.setAttribute('aria-pressed',String(b.dataset.material===stage.material))
      }
      for(const button of options.children)button.onclick=()=>{
        stage.setMaterial(button.dataset.material)
        stage.setBarrier(true)
        callbacks.remember('material',stage.material)
        callbacks.remember('open',false)
        highlight()
        describeBarrier()
        clock.resample()
        callbacks.focus()
      }
      highlight()
    }
    barrier.hidden=false
    describeBarrier()
    barrier.onclick=()=>{
      stage.setBarrier(!stage.enabled)
      describeBarrier()
      callbacks.remember('open',!stage.enabled)
      clock.resample()
      callbacks.focus()
    }
  }
  el('saveStats').onclick=()=>{
    const {frames,p50,p95,...physics}=stats.snapshot()
    const report={version:1,kind:'study-result',study:id,tick:clock.time,hz:HZ,speed:clock.speed,
      ...callbacks.settings(),barrier:stage?.enabled,material:stage?.material,broken:stage?.broken,
      glassCuts:stage?.glass?.cuts,lodgedShards:stage?.glass?.embedded,physics,frames,p50Ms:p50,p95Ms:p95,
      frameIntervalsMs:stats.intervals()}
    const link=document.createElement('a')
    link.href=URL.createObjectURL(new Blob([JSON.stringify(report,null,2)],{type:'application/json'}))
    link.download='quankfree-'+id+'-'+clock.time+'.json'
    link.click()
    setTimeout(()=>URL.revokeObjectURL(link.href),1000)
    callbacks.focus()
  }
  function showMeasurements() {
    if(panel.hidden || (clock.playing?performance.now()<refresh:lastTick===clock.time))return
    lastTick=clock.playing?-1:clock.time
    refresh=performance.now()+250
    const s=stats.snapshot()
    const ms=v=>v===null?'—':v.toFixed(1)+' ms'
    el('sampleCount').textContent=s.frames+' frames'
    el('medianFrame').textContent=ms(s.p50)
    el('slowFrame').textContent=ms(s.p95)
    el('bodyCount').textContent=s.bodies+' / '+s.peakBodies
    el('fragmentCount').textContent=s.fragments+' / '+s.peakFragments
  }
  const initial=Number(params.get('tick'))
  if(Number.isInteger(initial))clock.seek(initial)
  let frameLink
  const stepping=new Set()
  addEventListener('keyup',event=>stepping.delete(event.code))
  addEventListener('blur',()=>stepping.clear())
  // Save only settled frames. Dragging a slider or watching playback should
  // never add browser history entries or update the URL at simulation rate.
  function syncLink(focused) {
    if(clock.playing || clock.goal!==clock.time || stepping.size || range.matches(':active'))return
    const key=clock.time+':'+focused
    if(frameLink===key)return
    frameLink=key
    const url=new URL(location.href)
    if(clock.time)url.searchParams.set('tick',clock.time)
    else url.searchParams.delete('tick')
    if(focused)url.searchParams.set('focus','1')
    else url.searchParams.delete('focus')
    history.replaceState(history.state,'',url)
  }
  const select=el('labScript'),play=el('labPlay'),range=el('labRange'),rate=el('labRate')
  const labels=new Map([['contact','Loss of balance'],['split','Joint separation'],['cascade','After the fall'],['shockwave','Shockwave'],['barrier','Barrier test'],['materials','Breakable panels']])
  labels.set(id,script.name)
  for(const [key,name] of labels)select.add(new Option(name,key))
  select.value=id
  select.onchange=()=>{
    const next=new URL(location.href)
    next.searchParams.set('study',select.value)
    next.searchParams.delete('tick')
    next.searchParams.delete('focus')
    next.searchParams.delete('open')
    next.searchParams.delete('material')
    location.assign(next)
  }
  range.max=script.duration
  range.oninput=()=>clock.seek(Number(range.value))
  for(const e of script.events) {
    const mark=document.createElement('button')
    mark.style.left=e.tick/script.duration*100+'%'
    mark.title=describe(e)+' · Tick '+e.tick
    mark.setAttribute('aria-label',mark.title)
    mark.onclick=()=>{clock.seek(e.tick);callbacks.focus()}
    el('labMarks').append(mark)
  }
  el('lab').hidden=false
  el('hud').dataset.lab='on'
  const commands={
    Space:()=>clock.playing?clock.pause():clock.play(),
    Period:()=>clock.seek(clock.goal+1),
    Comma:()=>clock.seek(clock.goal-1),
    KeyR:()=>{clock.seek(0);clock.play()},
    KeyX:()=>{clock.cycle();resetFrames()},
    KeyD:()=>meter.click(),
    KeyC:()=>{if(stage)barrier.click()},
    KeyY:()=>{if(stage?.material)el('materialOptions').querySelector('[aria-pressed=false]').click()},
    Escape:callbacks.exit,
    KeyL:callbacks.exit
  }
  function command(code,repeat=false) {
    if(!Object.hasOwn(commands,code))return false
    if(repeat && (code==='Comma' || code==='Period'))stepping.add(code)
    commands[code]()
    return true
  }
  const actions={labPlay:'Space',labStep:'Period',labBack:'Comma',labRate:'KeyX',labExit:'Escape'}
  for(const [button,code] of Object.entries(actions))el(button).onclick=()=>{
    command(code)
    callbacks.focus()
  }
  let lastFrame=-1,lastEvent,lastPlaying,lastRate
  function draw() {
    showMeasurements()
    if(lastPlaying!==clock.playing) {
      lastPlaying=clock.playing
      play.dataset.playing=String(lastPlaying)
      play.setAttribute('aria-label',lastPlaying?'Pause study':'Play study')
    }
    if(lastRate!==clock.speed) {
      lastRate=clock.speed
      rate.textContent=lastRate+'×'
    }
    if(lastFrame===clock.time && lastEvent===clock.event)return
    lastFrame=clock.time
    lastEvent=clock.event
    range.value=clock.goal
    range.style.setProperty('--played',lastFrame/script.duration*100+'%')
    el('labTime').textContent=(lastFrame/HZ).toFixed(3)+' s  /  '+lastFrame
    if(stage?.material) {
      const label=barrier.querySelector('span')
      const status=!stage.enabled?'Off':stage.broken?'Broken':stage.cracked?'Cracked':'Intact'
      if(label.textContent!==status)label.textContent=status
    }
    el('labEvent').textContent=lastEvent?describe(lastEvent):'Ready'
    el('labStep').disabled=lastFrame===script.duration
    el('labBack').disabled=!lastFrame
  }
  return {clock,command,draw,syncLink,stats,invalidate,resetFrames}
}
