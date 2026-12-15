import { ridgeLandscape } from './ridge-landscape.js'
import { ridgeForest } from './ridge-forest.js'
import { lightRidge } from './ridge-light.js'

// Only the flat inspection clearing is walkable. Scenery beyond the edge
// is decorative. Both simulations use the same floor and boundary boxes.
export function ridgeScene(scene,m,cfg,collide,fast,indirect,webgpu) {
  collide(0,-.2,0,22,.4,28)
  for(const sign of [-1,1]) {
    collide(11.2*sign,4,0,.4,8,28)
    collide(0,4,14.2*sign,23,8,.4)
  }
  const {height}=ridgeLandscape(scene,m,fast)
  const update=ridgeForest(scene,height,fast,webgpu)
  const probe=lightRidge(scene,cfg,height,update.trees,fast,indirect)
  return {update,probe}
}
