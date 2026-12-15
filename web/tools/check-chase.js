import * as T from 'three/webgpu'
import { withCanvas } from '../test/canvas.js'
import { hall } from '../src/hall.js'
import { lineup } from '../src/squad.js'
import { chaseController } from '../src/chase.js'
import { STEP } from '../src/config.js'

// Use the hall's own collider callback, so prop stacks, pillars, railings
// and future layout edits have exactly the same dimensions as in play.
function collisions(cfg) {
  const obstacles=[]
  const materials=new Proxy({},{get:(o,key)=>o[key]??=new T.MeshStandardMaterial()})
  withCanvas(()=>hall(new T.Scene(),materials,cfg,(x,y,z,w,h,d)=>{
    obstacles.push(new T.Box3().setFromCenterAndSize(new T.Vector3(x,y,z),new T.Vector3(w,h,d)))
  }))
  return obstacles
}

export async function checkChase(cfg,loadProfile,errors) {
  if(!cfg.drill) {
    errors.push({field:'drill',message:'Chase needs a mod with three routes and an exit'})
    return
  }
  const roster=await lineup(cfg,true,null,loadProfile)
  const obstacles=collisions(cfg)
  const [x,,z]=cfg.spawn
  if(obstacles.some(({min,max})=>max.y>0 && min.y<1.82 &&
    x>min.x-.33 && x<max.x+.33 && z>min.z-.33 && z<max.z+.33)) {
    errors.push({field:'spawn',message:'The standing player overlaps a hall collider'})
    return
  }
  const subjects=roster.map(({soldier})=>({name:soldier.name,damage:0,rig:{hips:{},legs:[]}}))
  const sim=chaseController(cfg,subjects,obstacles)
  const seconds=t=>Number(t.toFixed(3))
  function trial(solo,limit) {
    sim.reset()
    subjects.forEach((s,i)=>s.rig.hips.body=solo!==null && solo!==i)
    const tags=[]
    for(let tick=1;tick<=limit/STEP;tick++) {
      if(!sim.step(STEP,cfg.spawn))continue
      tags.push({slot:sim.tagger,name:subjects[sim.tagger].name,seconds:seconds(tick*STEP)})
      if(solo!==null || !sim.remaining)break
    }
    return tags
  }
  const warnings=[]
  const runners=subjects.map(({name},slot)=>{
    const release=sim.rules.grace+slot*sim.rules.stagger
    const first=trial(slot,release+60)[0]
    if(!first)warnings.push({field:'drill.routes['+slot+']',message:'No solo tag within 60 seconds of release. Check spawn and prop clearance.'})
    return {slot,name,release:seconds(release),soloTag:first?.seconds??null}
  })
  const tags=trial(null,120)
  if(sim.remaining)warnings.push({field:'chase',message:'The crew did not catch the stationary player within 120 seconds.'})
  return {rules:sim.rules,runners,stationary:{tags,caught:sim.remaining?null:tags.at(-1).seconds},warnings}
}
