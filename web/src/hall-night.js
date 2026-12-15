import * as T from 'three/webgpu'
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js'
import { box, canvasMap, glow, mesh, rng } from './mesh.js'

// Use the day rig's five local lights. The key and rim follow a mod's
// inspection mark. The two work lights and shutter lamp stay in the hall.
export function nightLights(cx,cz) {
  return [
    [cx+1.92,2.62,cz-1.92,0x61c5ff,46,7],
    [cx+1.92,2.67,cz+3.2,0xffc08a,32,7],
    [4.52,3.13,-5.12,0xff762b,58,8.5],
    [-4.25,2.45,4.85,0xff8947,46,8],
    [0,4.29,-12.44,0xff912f,48,8]
  ]
}

function frostedGlass() {
  const rand=rng(1381)
  const map=canvasMap(256,256,(c,w,h)=>{
    const sky=c.createLinearGradient(0,0,0,h)
    sky.addColorStop(0,'#10284e')
    sky.addColorStop(.66,'#347cb2')
    sky.addColorStop(1,'#183753')
    c.fillStyle=sky
    c.fillRect(0,0,w,h)
    for(let i=0;i<1300;i++) {
      c.fillStyle=rand()<.6?'#06132314':'#adcfff0b'
      c.fillRect(w*rand(),h*rand(),1+rand()**4*4,1+rand()**3*42)
    }
  })
  return new T.MeshBasicMaterial({map})
}

export function nightFixtures(g,m) {
  const floor=m.floor.clone()
  floor.roughness=.38
  const lamp=glow(0xffbb6c,4.2)
  const indicator=glow(0xff4213,3.2)
  // Bake stationary light spill into a single additive mesh. Fog would add
  // blue at the edges, where the gradient must fade completely to black.
  const spill=new T.MeshBasicMaterial({vertexColors:true,transparent:true,fog:false,
    blending:T.AdditiveBlending,depthWrite:false,side:T.DoubleSide})
  const pools=[]
  function pool([x,y,z],[rx,ry,rz],[r,g,b]) {
    const geo=new T.RingGeometry(0,1,24,10)
    const pos=geo.attributes.position,colors=[]
    for(let i=0;i<pos.count;i++) {
      const u=pos.getX(i),v=pos.getY(i),falloff=(1-u*u-v*v)**4
      pos.setXYZ(i,x+rx*u,y+ry*v,z+rz*(rx?v:u))
      colors.push(r*falloff,g*falloff,b*falloff)
    }
    geo.setAttribute('color',new T.Float32BufferAttribute(colors,3))
    pools.push(geo)
  }
  for(const s of [-1,1]) {
    // Hood on the rolling shutter and a pair of protective straps.
    box(g,m.dark,[0,4.65,s*13.1],[2.15,.22,.51])
    box(g,lamp,[0,4.54,s*13.04],[1.95,.071,.33])
    pool([0,3.75,s*13.24],[3.72,4.45,0],[.098,.035,.004])
    pool([0,.0006,s*12.6],[4.31,0,5.7],[.046,.014,.002])
    for(const e of [-1,1]) {
      box(g,m.beam,[e*.71,4.61,s*13.04],[.046,.27,.42])
      pool([e*2.95,2.6,s*13.248],[.7,1.94,0],[.21,.015,.002])
      pool([e*2.95,.0006,s*12.85],[1.34,0,2.89],[.081,.008,.001])
    }
    for(let i=-2;i<=2;i++) {
      const z=i*5.45
      pool([s*6.56,2.14,z],[0,2.14,.84],[.17,.012,.001])
      pool([s*6.45,.0006,z],[2.18,0,2.49],[.1,.009,.001])
      pool([s*3,6.34,z],[3.22,1.06,0],[.109,.052,.018])
    }
  }
  mesh(g,mergeGeometries(pools),spill)
  for(const geo of pools)geo.dispose()
  return {floor,glass:frostedGlass(),indicator,lamp}
}
