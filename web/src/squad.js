import { animationDefaults } from './config.js'

// The centre slot is always the current mod or character. Keep the roster
// ordered so replacing one of its members moves the middle reserve into place.
export async function lineup(cfg,enabled,selected,load) {
  if(!enabled)return [cfg]
  const id=selected||cfg.soldier.name.toLowerCase()
  const roster=cfg.squad??['vega','rook','sentinel']
  const [left,right]=[roster[0]===id?roster[1]:roster[0],roster[2]===id?roster[1]:roster[2]]
  const [a,b]=await Promise.all([load(left),load(right)])
  const [x,y,z]=cfg.subject
  const animation={...animationDefaults,...cfg.animation}
  // Three strides in either direction, with room for both shoulders and a brace.
  animation.stepWidth=Math.min(animation.stepWidth,.098)
  return [a.soldier,cfg.soldier,b.soldier].map((soldier,i)=>({
    ...cfg,soldier,animation,subject:[x+(i-1)*1.55,y,z-(i===1?0:.32)]
  }))
}

export function targetIndex(subjects) {
  const owners=new Map(),meshes=[]
  for(const subject of subjects)for(const part of subject.rig.parts) {
    owners.set(part,subject)
    meshes.push(...part.meshes)
  }
  return {meshes,owner:hit=>owners.get(hit.object.userData.part)}
}
