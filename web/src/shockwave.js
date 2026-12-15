import * as T from 'three/webgpu'
import { vec } from './mesh.js'

// Artistic response curves for the physics sandbox. Strength is a unitless
// multiplier, independent of the direct-hit count used by regular impacts.
export const waveDefaults={radius:3.6,strength:1,maxCuts:3}

export const waveSizes={
  small:{radius:1.95,strength:.83,maxCuts:1},
  medium:{radius:3.6,strength:1.17,maxCuts:2},
  large:{radius:5.8,strength:1.58,maxCuts:5}
}
export function waveProblems(settings) {
  const limits={radius:[.4,10],strength:[.05,2],maxCuts:[0,8]}
  if(!settings || typeof settings!=='object' || Array.isArray(settings))
    return [{field:'',message:'Expected shockwave settings'}]
  const errors=[]
  for(const [field,v] of Object.entries(settings)) {
    if(!Object.hasOwn(limits,field)) {
      errors.push({field,message:'Unknown shockwave setting'})
      continue
    }
    const [lo,hi]=limits[field]
    if(!Number.isFinite(v) || v<lo || v>hi || (field==='maxCuts' && !Number.isInteger(v)))
      errors.push({field,message:'Expected '+(field==='maxCuts'?'an integer':'a number')+' in ['+lo+', '+hi+']'})
  }
  return errors
}

// Sample every piece before changing the tree. New colliders and detached
// siblings cannot affect which other joints were reached by this event.
export function waveField(origin,obstacles,options) {
  const {radius,strength}={...waveDefaults,...options}
  const ray=new T.Ray(origin.clone()),hit=vec()
  return point=>{
    const d=ray.direction.subVectors(point,origin).length()
    if(d>=radius)return 0
    if(d<.00001)return strength
    ray.direction.divideScalar(d)
    for(const box of obstacles) {
      if(!ray.intersectBox(box,hit))continue
      const reach=hit.distanceTo(origin)
      if(reach>.00001 && reach<d-.00001)return 0
    }
    return strength*(1-d/radius)**1.35
  }
}

function response(p,load) {
  // A support or core connection needs more stress than a distal joint.
  // Existing damage lowers resistance. Kit surfaces retain more structure.
  const hold=p.id==='Chest'?1.16:p.id.startsWith('Thigh')?.81:
    p.id==='Head'?.76:p.mass>2.5?.68:.61
  return load*(p.surface==='plate'?.79:1)*(1+.14*Math.min(2,p.hits))/hold
}

function kick({p,center,pivot,load},origin) {
  if(!load || !p.body)return
  const push=center.clone().sub(origin)
  if(push.lengthSq()<.000001)push.set(0,1,0)
  push.normalize()
  push.y+=.32
  if(push.lengthSq()<.000001)return
  // Apply off-centre towards the joint so that asymmetric poses tumble.
  // A short lever and a bounded speed change keep small hands stable.
  const offset=pivot.clone().sub(center).multiplyScalar(.32)
  offset.clampLength(0,Math.min(.043,p.size.length()*.087))
  const speed=Math.min(11,load*6.8*(4/p.mass)**.24)
  push.setLength(speed*p.mass)
  p.body.applyImpulseAtPoint(push,offset.add(p.body.worldCom()),true)
}

export function shockwave(subjects,obstacles,origin,options={},onCut=()=>{}) {
  const field=waveField(origin,obstacles,options)
  const limit=options.maxCuts??waveDefaults.maxCuts
  const results=[]
  for(const subject of subjects) {
    const {rig,doll}=subject
    const samples=rig.parts.map(p=>{
      const pivot=p.node.getWorldPosition(vec())
      const center=p.center.clone().applyMatrix4(p.node.matrixWorld)
      const load=field(center)
      const score=p.parent && !p.cut && load>0?response(p,field(pivot)):0
      return {p,center,pivot,load,score}
    })
    const peak=samples.reduce((best,s)=>!s.p.body && s.load>(best?.load??0)?s:best,null)
    const cuts=samples.filter(s=>s.score>=1).sort((a,b)=>b.score-a.score).slice(0,limit)
    const collapse=!!peak && (peak.load>=.27 || cuts.some(s=>!s.p.body))
    if(collapse)doll.mobilize()
    else if(peak && peak.load>.06)
      rig.motion?.hit(peak.p,peak.center,peak.center.clone().sub(origin).normalize())
    for(const {p} of cuts)if(doll.detach(p))p.hits++
    for(const sample of samples)kick(sample,origin)
    // The particle emitter inherits *post*-impulse velocity at the cut.
    for(const {p,pivot} of cuts)onCut(subject,p,pivot,pivot.clone().sub(origin).normalize())
    results.push({subject,collapse,cuts:cuts.map(s=>s.p),affected:samples.filter(s=>s.load>0 && s.p.body).length})
  }
  return results
}
