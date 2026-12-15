// Plain simulation state so drills can be run and tested without a renderer.
export function drillProblems(course,config) {
  const errors=[]
  const fail=(field,message)=>errors.push({field:'drill.'+field,message})
  const range=(n,min,max)=>Number.isFinite(n) && n>=min && n<=max
  const pair=v=>Array.isArray(v) && v.length===2 && v.every(Number.isFinite)
  const paths=course?.routes
  if(!Array.isArray(paths) || paths.length!==3) {
    fail('routes','Expected three walking routes')
    return errors
  }
  const bounds=[]
  function place(field,x,z,w,h) {
    if(Math.abs(x)+w>6.35 || Math.abs(z)+h>12.3)fail(field,'Outside the open hall floor')
    for(const o of bounds)if(Math.abs(x-o.x)<w+o.w && Math.abs(z-o.z)<h+o.h)
      fail(field,'Overlaps drill.'+o.field)
    for(const [kind,r] of [['crates',.59],['drums',.295]]) {
      const props=config[kind]
      if(Array.isArray(props))props.forEach((pos,i)=>{
        if(Array.isArray(pos) && Math.abs(x-pos[0])<w+r && Math.abs(z-pos[1])<h+r)
          fail(field,'Overlaps '+kind+'['+i+']')
      })
    }
    bounds.push({field,x,z,w,h})
  }
  if(!pair(course.exit))fail('exit','Expected [x,z] in metres')
  else place('exit',...course.exit,1.65,.75)
  paths.forEach((r,i)=>{
    const field='routes['+i+']'
    if(!pair(r?.center))fail(field+'.center','Expected [x,z] in metres')
    for(const [key,min,max] of [['straight',0,9],['radius',.8,3],['speed',.6,1.9],['phase',0,1]]) {
      if(!range(r?.[key],min,max))fail(field+'.'+key,'Expected a number in ['+min+', '+max+']')
    }
    if(typeof r?.reverse!=='boolean')fail(field+'.reverse','Expected a boolean')
    if(pair(r?.center) && Number.isFinite(r.radius) && Number.isFinite(r.straight))
      place(field,...r.center,r.straight/2+r.radius+.57,r.radius+.57)
  })
  return errors
}

export const seconds=t=>Math.floor(t/60).toString().padStart(2,'0')+':'+
  (Math.floor(t)%60).toString().padStart(2,'0')+'.'+(Math.floor(t*100)%100).toString().padStart(2,'0')

export function drillRun(course,count) {
  const down=new Map()
  let state,elapsed,attempts,hits
  function reset() {
    state='ready'
    elapsed=attempts=hits=0
    down.clear()
  }
  reset()
  function start() {
    if(state==='ready'||state==='paused')state='running'
  }
  function pause() {
    if(state==='running')state='paused'
  }
  function fail() {
    if(state==='running')state='failed'
  }
  function impact(index,standing,collapsed) {
    if(state!=='running')return
    attempts++
    if(!standing || !Number.isInteger(index) || index<0 || index>=count || down.has(index))return
    hits++
    if(collapsed)down.set(index,elapsed)
  }
  function tick(dt,x,z) {
    if(state!=='running')return
    elapsed+=dt
    if(down.size===count && Math.abs(x-course.exit[0])<=1.42 && Math.abs(z-course.exit[1])<=.68)state='complete'
  }
  return {start,pause,fail,reset,impact,tick,split:index=>down.get(index),
    get state(){return state},get elapsed(){return elapsed},
    get cleared(){return down.size},get open(){return down.size===count},
    get hits(){return hits},get attempts(){return attempts},
    get accuracy(){return attempts?Math.round(100*hits/attempts):0}}
}
