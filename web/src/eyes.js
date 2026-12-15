import * as T from 'three/webgpu'
import { canvasMap, mesh, rng, vec } from './mesh.js'
import { patchGeometry } from './projection.js'

// One small iris overlay on each socket. Its triangles follow the eyelid
// deformation exactly, including when the face is turned away from the viewer.
function iris(keepSclera) {
  const random=rng(975)
  return canvasMap(256,256,c=>{
    c.translate(128,103)
    c.beginPath()
    c.moveTo(-103,10)
    c.bezierCurveTo(-62,-35,49,-35,104,6)
    c.bezierCurveTo(64,28,-31,41,-103,10)
    c.clip()
    const sclera=c.createLinearGradient(0,-29,0,31)
    sclera.addColorStop(0,'#261e20b3')
    sclera.addColorStop(.61,'#9e908646')
    sclera.addColorStop(1,'#4c3a3333')
    c.fillStyle=sclera
    if(!keepSclera)c.fillRect(-114,-39,228,80)
    function spot(x,y,r,color){
      c.beginPath();c.arc(x,y,r,0,2*Math.PI);c.fillStyle=color;c.fill()
    }
    spot(0,0,38,'#130f10')
    spot(0,0,32,'#442e1f')
    for(let i=0;i<320;i++) {
      const angle=random()*Math.PI*2,r=23+random()*9
      c.beginPath();c.moveTo(Math.cos(angle)*11,Math.sin(angle)*11)
      c.lineTo(Math.cos(angle)*r,Math.sin(angle)*r)
      c.lineWidth=1.2
      c.strokeStyle=random()>.4?'#967c5255':'#151e2199'
      c.stroke()
    }
    spot(0,0,19,'#090709')
    spot(-11,-8,keepSclera?3:4,'#e8f8ff')
    spot(-3,-12,2,'#b9d5dc')
    spot(16,7,2.3,'#b8b4a3')
  })
}

export function eyes(head,source,scale,landmarks) {
  const material=new T.MeshBasicMaterial({map:iris(!!landmarks),transparent:true,opacity:.84,
    depthWrite:false,polygonOffset:true,polygonOffsetFactor:-1,polygonOffsetUnits:-1})
  const {eyeX,eyeY,eyeZ}=landmarks??{eyeX:.033*scale,eyeY:.168*scale,eyeZ:.108*scale}
  const eyes=[-eyeX,eyeX].map(x=>{
    const patch=patchGeometry(source,vec(x,eyeY,eyeZ),vec(0,0,1),vec(0,-1,0),eyeX*1.15)
    if(!patch)return
    const obj=mesh(head,patch.geometry,material)
    obj.frustumCulled=false
    obj.renderOrder=-1
    return patch
  })
  return f=>{
    material.opacity=(landmarks?.59:.76)*(1-f.blink)
    if(landmarks)material.map.offset.x=f.gaze??0
    for(const p of eyes)p?.update(0)
  }
}
