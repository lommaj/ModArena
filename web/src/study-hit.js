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
