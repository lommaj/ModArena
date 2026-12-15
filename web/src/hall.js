import * as T from 'three/webgpu'
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js'
import { batch, box, canvasMap, label, mesh, metal, pipe, placard, rng } from './mesh.js'
import { turbines, endWall } from './hall-turbine.js'
import { nightFixtures, nightLights } from './hall-night.js'

const pi=Math.PI
const sides=[-1,1]
export function hall(scene,m,cfg,collide) {
  const g=new T.Group()
  scene.add(g)
  const night=cfg.lighting.night===true
  const lighting=night?nightFixtures(g,m):null
  const b=(mat,pos,size,...args)=>box(g,mat,pos,size,...args)
  const solid=(mat,pos,size,r=0)=>{collide(...pos,...size);b(mat,pos,size,r)}
  const p=(mat,a,end,r,n)=>pipe(g,mat,a,end,r,n)
  const signs={bay:label(cfg.bay),name:label('TURBINE  /  '+cfg.bay),tag:label('QF    '+cfg.bay,'#232625','#c9bfa6')}
  const warning=shutterStencil()
  solid(lighting?.floor??m.floor,[0,-.2,0],[22,.4,28])
  // Longitudinal service trenches and their bolted covers.
  for(const s of sides) {
    const x=s*3.52
    for(let i=0;i<14;i++) {
      b(m.steel,[x,.001,i*2-12.99],[.49,.006,1.973])
      for(let j=0;j<12;j++)b(m.dark,[x,.005,i*2-13.91+j*.164],[.32,.003,.047])
    }
    for(const w of [2.56,2.7])b(m.stripe,[s*w,.001,0],[.06,.002,27.97])
    for(let z=-13;z<14;z+=2)b(m.chalk,[s*2.36,.002,z],[.19,.003,.042])
    solid(m.wall,[s*11.2,4.65,0],[.4,9.3,28])
    collide(0,4.65,s*14.2,23,9.3,.4)
    endWall(g,m,s)
    b(m.panel,[s*10.94,1.27,0],[.15,2.54,28])
    // The conduit saddles and access covers sit flush against the wall.
    b(m.dark,[s*10.83,.12,0],[.12,.24,28])
    for(const y of [1.94,2.09])p(m.rust,[s*10.8,y,-14],[s*10.8,y,14],.052,8)
    for(let z=-12;z<=12;z+=4) {
      b(m.beam,[s*10.84,1.25,z-1.94],[.08,2.5,.12])
      b(m.steel,[s*10.77,2.015,z-1.94],[.095,.39,.088])
      if(z%8===0)continue
      b(m.dark,[s*10.84,1,z],[.117,1.19,1.84])
      b(m.black,[s*10.77,1,z],[.055,.89,1.58])
      for(let i=0;i<7;i++)b(m.beam,[s*10.72,.63+i*.12,z],[.105,.056,1.62],0,[0,0,s*.32])
    }
    // High clerestory grid and light through frosted panes.
    for(let i=0;i<7;i++) {
      const z=i*4-12
      b(lighting?.glass??m.mist,[s*10.9,6.45,z],[.07,3.92,3.68])
      for(let j=0;j<5;j++)b(m.dark,[s*10.82,6.45,z+j*.82-1.64],[.14,4,.055])
      for(let j=0;j<4;j++)b(m.beam,[s*10.81,4.9+j,z],[.14,.057,3.9])
      b(m.beam,[s*10.75,4.43,z],[.48,.149,4])
    }
    // Rolling shutters with jamb rails, orange kick panels and warm task lights.
    const z=s*13.65
    b(m.dark,[0,2.5,z],[6.38,5,.31])
    for(let i=0;i<28;i++)b(i<2?m.old:m.beam,[0,.084+i*.171,z-s*.176],[5.75,.154,.117])
    b(m.stripes,[0,.37,z-s*.25],[5.73,.15,.08])
    placard(g,warning,[0,1.3665,z-s*.237],4.25,.684,[0,s===1?pi:0,0])
    b(m.beam,[0,4.89,z-s*.17],[6.42,.275,.41])
    for(const edge of sides) {
      b(m.black,[edge*2.79,2.39,z-s*.235],[.12,4.78,.115])
      for(let i=0;i<9;i++) {
        const x=edge*2.79,y=.24+i*.53
        p(m.steel,[x,y,z-s*.29],[x,y,z-s*.322],.035,6)
      }
    }
    // Control cabinet below the bay number, with a short run of cable.
    for(const y of [.45,.57])p(m.dark,[s*3.08,y,s*13.77],[s*5.1,y,s*13.77],.043,8)
    for(const x of [4.98,5.1])p(m.dark,[s*x,.5,s*13.77],[s*x,1,s*13.77],.043,8)
    b(m.beam,[s*5.04,1.36,s*13.73],[.83,.96,.29],.042)
    b(m.dark,[s*5.04,1.36,s*13.57],[.716,.84,.052])
    b(m.stripes,[s*5.04,1.66,s*13.54],[.62,.096,.021])
    for(const x of [4.85,5.04,5.23])p(x===4.85?m.hot:m.beam,[s*x,1.46,s*13.55],[s*x,1.46,s*13.5],.045)
    for(let i=0;i<4;i++)b(m.black,[s*5.04,1.08+i*.064,s*13.54],[.45,.027,.034])
    for(const edge of sides) {
      b(m.rust,[edge*2.96,2.46,z-s*.25],[.2,4.97,.2])
      b(lighting?.indicator??m.hot,[edge*2.95,2.6,z-s*.366],[.045,1.4,.041])
      solid(m.stripe,[edge*3.36,.45,s*12.85],[.19,.9,.19],.03)
      b(m.black,[edge*3.36,.76,s*12.85],[.195,.07,.195])
    }
    placard(g,signs.name,[0,5.58,s*13.68],4.3,.54,[0,s===1?pi:0,0])
    placard(g,signs.bay,[s*5.18,3.7,s*13.63],3.42,2.32,[0,s===1?pi:0,0])
    // The supply lines rise above the fan intake at the end of the run.
    for(let j=0;j<3;j++) {
      const x=-s*(9.36-j*.56)
      const finish=j===1?m.rust:m.old
      p(finish,[x,5.13,-s*14],[x,5.13,s*11.52],.237,20)
      p(finish,[x,5.13,s*11.36],[x,6.68,s*12.91],.237,20)
      p(finish,[x,6.68,s*12.75],[x,6.68,s*14],.237,20)
      p(m.dark,[x,6.68,s*13.78],[x,6.68,s*14],.314,20)
      for(let k=-12;k<11;k+=4)p(m.dark,[x,5.13,s*k],[x,5.13,s*(k+.13)],.281,20)
    }
    for(let i=-2;i<=2;i++){
      const x=s*6.9,z=i*5.45
      solid(m.beam,[x,4.6,z],[.31,9.2,.41])
      b(m.rust,[x,4.66,z-.24],[.49,9.32,.085])
      b(m.rust,[x,4.66,z+.24],[.49,9.32,.085])
      solid(m.wall,[x,.48,z],[.72,.96,.84],.04)
      b(m.stripes,[x,.845,z],[.737,.194,.851])
      b(m.dark,[x,.973,z],[.68,.052,.782])
      for(const dx of sides)for(const dz of sides) {
        const bx=x+.26*dx,bz=z+.315*dz
        p(m.steel,[bx,.98,bz],[bx,1.054,bz],.048,6)
      }
      b(m.beam,[x,6.75,z],[.39,4.6,.41],0,[0,0,s*.77])
      b(m.black,[x-s*.24,2.14,z],[.14,1.85,.24],.025)
      b(lighting?.indicator??m.hot,[x-s*.33,2.14,z],[.061,1.58,.09])
    }
  }
  for(let i=-2;i<=2;i++) {
    const z=i*5.45
    for(const y of [7.2,8.74])b(m.beam,[0,y,z],[22,.225,.26])
    for(let j=0;j<16;j++)b(m.beam,[-10.31+j*1.375,7.95,z],[.129,2.04,.15],0,[0,0,j%2?.72:-.72])
    for(const x of [-3,3]) {
      for(const u of [-.92,.92])p(m.black,[x+u,7.2,z],[x+u,6.51,z],.02)
      b(m.dark,[x,6.5,z],[2.35,.17,.5])
      b(lighting?.lamp??m.mist,[x,6.393,z],[2.06,.062,.34])
    }
  }
  b(m.beam,[3.88,9.21,0],[14.24,.22,28])
  b(m.beam,[-10.3,9.21,0],[1.4,.22,28])
  for(let z=-14;z<=14;z+=2.72)b(m.dark,[-6.4,9.22,z],[6.4,.16,.12])
  for(const x of [-9.36,-7.55,-5.35,-3.36])b(m.beam,[x,9.23,0],[.13,.2,28])
  collide(0,9.3,0,22,.4,28)

  // A stair tread and a landing use the very same dimensions for both simulations.
  const x=8.81, start=5.5, end=start-16*.42, h=16*.19
  for(let i=0;i<16;i++) {
    const y=(i+1)*.19,z=start-i*.42-.21
    solid(m.steel,[x,y-.1,z],[2.6,.2,.42])
    b(m.stripe,[x,y,z+.179],[2.61,.016,.053])
    for(const s of sides) {
      const sx=x+s*1.285
      if(i%3===0)p(m.stripe,[sx,y,z],[sx,y+1,z],.038)
      collide(sx,y+.5,z,.104,1,.42)
    }
  }
  solid(m.steel,[8.91,h-.116,(end-14)/2],[4.08,.232,end+14])
  for(const s of sides) {
    const sx=x+s*1.285
    for(const y of [.56,1.02])p(m.stripe,[sx,y+.135,start],[sx,y+h+.085,end],.04)
    p(m.beam,[sx,-.12,start],[sx,h-.18,end],.12)
  }
  b(m.dark,[7.05,h-.24,(end-14)/2],[.17,.24,end+14])
  for(let z=end-.55;z>-14;z-=2.95) {
    b(m.beam,[8.94,h-.3,z],[3.99,.14,.18])
    b(m.black,[7.98,h-.364,z],[1.55,.11,.26])
    b(m.mist,[7.98,h-.426,z],[1.35,.037,.17])
  }
  for(const y of [.55,1.02])p(m.stripe,[7,h+y,end],[7,h+y,-14],.041)
  for(let z=end;z>-14;z-=1.5)p(m.stripe,[7,h,z],[7,h+1,z],.037)
  collide(7,h+.5,(end-14)/2,.12,1,end+14)
  for(const [x,z,n] of cfg.crates) {
    collide(x,.57*n,z,1.18,1.14*n,1.18)
    for(let i=0;i<n;i++) {
      const y=.57+1.14*i
      b(m.panel,[x,y,z],[1.13,1.06,1.13],.055)
      for(const s of sides) {
        b(m.steel,[x,y+s*.51,z],[1.18,.116,1.18],.023)
        b(m.old,[x+s*.357,y,z],[.077,1.148,1.158],.01)
        for(const e of sides)b(m.dark,[x+s*.535,y,z+e*.535],[.102,1.112,.102],.008)
        for(let j=0;j<3;j++)b(m.beam,[x,y-.305+j*.106,z+.567*s],[.51,.048,.026])
      }
      placard(g,signs.tag,[x,y+.24,z+.57],.393,.139)
    }
  }
  for(const [x,z] of cfg.drums) {
    collide(x,.47,z,.59,.94,.59)
    p(m.rust,[x,0,z],[x,.94,z],.3,24)
    p(m.old,[x,.64,z],[x,.756,z],.302,24)
    for(const y of [0,.34,.603,.91])p(m.beam,[x,y,z],[x,y+.03,z],.312,24)
    p(m.black,[x+.17,.94,z],[x+.17,.962,z],.048)
  }
  const [cx,,cz]=cfg.subject
  for(let i=0;i<8;i++)mesh(g,new T.RingGeometry(1.445,1.485,18,1,i*pi/4,.665),m.chalk,[cx,.004,cz],[-pi/2,0,0])
  for(let i=0;i<4;i++) {
    const a=i*pi/2
    b(m.stripe,[cx+Math.sin(a)*1.48,.003,cz+Math.cos(a)*1.48],[.074,.003,.253],0,[0,a,0])
  }
  const spin=turbines(scene,g,m,night)
  batch(g)
  scene.background=new T.Color(night?0x102545:0xb8d6df)
  scene.fog=new T.FogExp2(night?0x214674:0x62899e,cfg.lighting.mist)
  if(night)scene.environmentIntensity=.155*cfg.lighting.ambient
  const sun=new T.DirectionalLight(night?0x66adff:0xffefcf,cfg.lighting.sun*(night ? .65 : 1))
  sun.position.set(-13.92,18,7.52)
  sun.castShadow=true
  Object.assign(sun.shadow.camera,{left:-16,right:16,top:16,bottom:-16,near:.3,far:48})
  sun.shadow.mapSize.set(2048,2048)
  sun.shadow.bias=-.00018
  sun.shadow.normalBias=.014
  const sky=night?new T.HemisphereLight(0x6296ff,0x484062,cfg.lighting.ambient*.57):
    new T.HemisphereLight(0xc4e0ff,0x83807a,cfg.lighting.ambient*.69)
  scene.add(sun,sky)
  const points=night?nightLights(cx,cz):[
    [cx+1.36,2.82,cz-1.68,0x91d7ff,28,6],[cx+1.92,2.42,cz+2.55,0xffdfbe,13,6],
    [6.29,2,-5.39,0xff6925,26,5.5],[-6.29,2,-5.39,0xff752d,26,5.5],[0,4,-11.63,0x89ccff,47,9]
  ]
  for(const [x,y,z,color,power,range] of points) {
    const light=new T.PointLight(color,power,range)
    light.position.set(x,y,z)
    scene.add(light)
  }
  const drift=haze(scene,cfg,night)
  return t=>{spin(t);drift(t)}
}

// The paint misses the gaps between the four shutter slats.
function shutterStencil() {
  const random=rng(104)
  const map=canvasMap(1024,144,(c,w,h)=>{
    c.fillStyle='#d9c9a8'
    c.font='900 91px Helvetica Neue,Arial,sans-serif'
    c.textAlign='center'
    c.fillText('KEEP CLEAR',w/2,104,615)
    c.fillStyle='#db9134'
    for(const s of sides)for(let i=0;i<3;i++) {
      const x=w/2+s*(362+53*i)
      c.beginPath()
      for(const [dx,y] of [[0,26],[29,26],[0,72],[29,118],[0,118],[-29,72]])c.lineTo(x+s*dx,y)
      c.fill()
    }
    c.globalCompositeOperation='destination-out'
    for(let i=1;i<4;i++)c.fillRect(0,i*36-2,w,4)
    for(let i=0;i<2400;i++)c.fillRect(w*random(),h*random(),1+random()**4*12,1+2*random())
  })
  return metal(0xadadad,.13,.86,{map,alphaTest:.44})
}

function haze(scene,cfg,night) {
  const random=rng(617)
  const shafts=[-8,-4.5,-1.2,4.4,8.2]
  const map=canvasMap(256,256,c=>{
    for(let i=0;i<256;i++) {
      const grad=c.createLinearGradient(0,0,0,256)
      const rim=Math.sin(pi*i/256)
      const intensity=(.77+random()*.2+.1*Math.sin(i*.24))*rim*rim
      grad.addColorStop(0,'rgba(255,255,255,'+intensity+')')
      grad.addColorStop(1,'rgba(255,255,255,0)')
      c.fillStyle=grad;c.fillRect(i,0,1,256)
    }
  })
  const beam=new T.MeshBasicMaterial({map,color:night?0x599fff:0xffefcf,transparent:true,opacity:.021*cfg.lighting.sun,blending:T.AdditiveBlending,depthWrite:false,side:T.DoubleSide})
  const rays=shafts.flatMap(z=>[.58,1.82].map(width=>{
    const geo=new T.PlaneGeometry(2.16*width,9)
    const pos=geo.attributes.position
    for(let i=0;i<4;i++){
      const t=pos.getY(i)/9+.5
      pos.setXYZ(i,pos.getX(i)-6.1*t,9*t,z+3.9*t)
    }
    return geo
  }))
  mesh(scene,mergeGeometries(rays),beam)
  for(const geo of rays)geo.dispose()
  const dustGeo=new T.BufferGeometry(),pos=[]
  for(let i=0;i<1600;i++)pos.push(18*random()-9,8*random(),24*random()-12)
  dustGeo.setAttribute('position',new T.Float32BufferAttribute(pos,3))
  const dust=new T.Points(dustGeo,new T.PointsMaterial({color:night?0x8ebeff:0xffefd0,transparent:true,depthWrite:false,opacity:.36,size:.009}))
  scene.add(dust)
  // Small, brighter motes drift independently inside the skylight shafts.
  const litGeo=new T.BufferGeometry(),lit=[]
  for(const z of shafts)for(let i=0;i<95;i++) {
    const t=.1+.82*random()
    lit.push(-6.1*t+random()-.5,9*t,z+3.9*t+random()-.5)
  }
  litGeo.setAttribute('position',new T.Float32BufferAttribute(lit,3))
  const motes=new T.Points(litGeo,new T.PointsMaterial({color:night?0xc2edff:0xffedd1,transparent:true,depthWrite:false,
    blending:T.AdditiveBlending,opacity:Math.min(.5,cfg.lighting.sun*.14),size:.014}))
  scene.add(motes)
  return t=>{
    dust.position.set(.15*Math.sin(t*.19),.093*Math.sin(t*.32),Math.cos(t*.077)*.45)
    motes.position.set(.24*Math.cos(t*.31),.19*Math.sin(t*.49),.28*Math.sin(t*.24))
  }
}
