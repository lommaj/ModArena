import * as T from 'three/webgpu'
import { fxaa } from 'three/addons/tsl/display/FXAANode.js'
import { gaussianBlur } from 'three/addons/tsl/display/GaussianBlurNode.js'
import { pass, renderOutput, uniform, mix, smoothstep } from 'three/tsl'
import { ao } from 'three/addons/tsl/display/GTAONode.js'
import { bloom } from 'three/addons/tsl/display/BloomNode.js'

export async function display(scene,camera,canvas,exposure,fast) {
  const renderer=new T.WebGPURenderer({canvas,antialias:fast})
  await renderer.init()
  renderer.shadowMap.enabled=true
  renderer.shadowMap.type=T.PCFShadowMap
  renderer.toneMapping=T.ACESFilmicToneMapping
  renderer.toneMappingExposure=exposure
  const gpu=!!renderer.backend.isWebGPUBackend
  const resize=()=>{
    const budget=fast?1100000:2400000
    renderer.setPixelRatio(Math.min(devicePixelRatio,1.5,Math.sqrt(budget/(innerWidth*innerHeight))))
    renderer.setSize(innerWidth,innerHeight)
    camera.aspect=innerWidth/innerHeight
    camera.updateProjectionMatrix()
  }
  resize()
  addEventListener('resize',resize)
  if(fast||!gpu)return {gpu,draw:()=>renderer.render(scene,camera)}
  const post=new T.PostProcessing(renderer)
  const view=pass(scene,camera)
  const color=view.getTextureNode('output')
  const shadow=ao(view.getTextureNode('depth'),null,camera)
  shadow.samples.value=9
  shadow.radius.value=.39
  shadow.resolutionScale=.5
  const focus=uniform(0),strength=uniform(0)
  const depth=view.getViewZNode().negate()
  const defocus=smoothstep(focus.add(.27),focus.add(2.8),depth).mul(strength)
  const background=gaussianBlur(color,1,3,{resolutionScale:.33})
  // Sub-pixel contact shadows on distant peaks alias into a visible grid.
  // Let atmospheric perspective take over beyond the clearing.
  const closeAO=shadow.getTextureNode().r.mul(.72).add(.28)
  const ambient=camera.far>100?mix(closeAO,1,smoothstep(14,38,depth)):closeAO
  const shaded=mix(color.mul(ambient),background,defocus).add(bloom(color,.18,.33,1.14))
  post.outputColorTransform=false
  post.outputNode=fxaa(renderOutput(shaded,renderer.toneMapping,renderer.outputColorSpace))
  function draw(distance) {
    focus.value=distance
    strength.value=distance?1-T.MathUtils.smoothstep(distance,1.42,4.2):0
    post.render()
  }
  return {gpu,draw}
}
