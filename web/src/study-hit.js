import * as T from 'three/webgpu'
import { vec } from './mesh.js'

// Cast into just the requested region in its current pose. Sampling relative
// to the fitted part makes the same script usable with different proportions.
// A gear gap at the centre can expose empty space, so try nearby positions.
export function studyHit(rig,id,dir) {
  const p=rig.parts.find(part=>part.id===id)
  // During a seek several physics ticks can run without a render. The
  // joint transform is fresh, but its descendant meshes still need updating.
  p.node.updateMatrixWorld(true)
  const ray=new T.Raycaster(),start=vec()
  const q=p.node.getWorldQuaternion(new T.Quaternion())
  const span=p.size.length()
  const center=p.node.localToWorld(p.center.clone())
  for(const [x,y,z] of [[0,0,0],[0,.22,0],[0,-.22,0],[.18,0,0],[-.18,0,0],[0,0,.23],[0,0,-.23]]) {
    start.set(x,y,z).multiply(p.size).applyQuaternion(q).add(center).addScaledVector(dir,-span)
    ray.set(start,dir)
    const hit=ray.intersectObjects(p.meshes,false)[0]
    if(hit)return hit
  }
  return null
}

// Several glancing hits on one part should affect its pose and later damage
// without each counting as a new direct impact that could sever a joint.
export function glassHit({rig,fx},event) {
  const {part,hit,dir,shard}=event
  if(!part.hits)rig.motion.hit(part,hit.point,dir)
  part.hits=Math.max(part.hits,1)
  const normal=hit.face.normal.clone().transformDirection(hit.object.matrixWorld)
  const source=fx.mark(part,hit.point,normal,hit.object,false,event)
  fx.burst(hit.point,normal,false,part.surface,shard?14:7)
  return source
}
