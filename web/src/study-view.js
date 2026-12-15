import { HZ } from './config.js'
import { studyClock } from './study.js'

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
  const labels=new Map([['contact','Loss of balance'],['split','Joint separation'],['cascade','After the fall'],['shockwave','Shockwave']])
  labels.set(id,script.name)
  for(const [key,name] of labels)select.add(new Option(name,key))
  select.value=id
  select.onchange=()=>{
    const next=new URL(location.href)
    next.searchParams.set('study',select.value)
    next.searchParams.delete('tick')
    next.searchParams.delete('focus')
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
    KeyX:()=>clock.cycle(),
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
    el('labEvent').textContent=lastEvent?describe(lastEvent):'Ready'
    el('labStep').disabled=lastFrame===script.duration
    el('labBack').disabled=!lastFrame
  }
  return {clock,command,draw,syncLink}
}
