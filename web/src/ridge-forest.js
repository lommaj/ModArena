import * as T from 'three/webgpu'
import { canvasMap, metal, rng } from './mesh.js'

const tau=Math.PI*2

// Three sprays and a strip of bark. Broad strokes under the individual
// shoots keep silhouettes legible when the mip levels start to blend.
function atlas() {
  const rand=rng(7417)
  return canvasMap(1024,1024,c=>{
    function line(x,y,u,v,width,value) {
      const k=Math.floor(value)
      c.strokeStyle='rgb('+k+','+k+','+k+')'
      c.lineWidth=width
      c.beginPath()
      c.moveTo(x,y)
      c.lineTo(u,v)
      c.stroke()
    }
    for(let tile=0;tile<3;tile++) {
      const ox=512*(tile%2),oy=tile===2?768:256
      const mid=t=>oy+18*Math.sin(5*t+tile)*Math.sin(t*Math.PI)
      for(let i=0;i<24;i++)line(ox+14+i*20,mid(i/24),ox+34+i*20,mid((i+1)/24),12-i*.43,134)
      for(let j=0;j<32;j++) {
        const t=(j+.5*rand())/33,s=j%2?1:-1
        const x=ox+24+t*452,y=mid(t)
        const len=(.6+.4*rand())*(.58+.42*Math.sin(Math.PI*(.15+t*.85)))*(1-.67*t)
        const dx=len*(77+98*t),dy=s*len*(162+28*rand())
        line(x,y,x+dx,y+dy,6,132)
        for(let k=0;k<14;k++) {
          const f=(k+rand())/14,b=k%2?1:-1
          const u=x+dx*f,v=y+dy*f
          const a=(54+rand()*34)*(1-.5*f)*len
          const du=a*(.69+.75*b),dv=a*s*(.83-.52*b)
          const tint=138+rand()*66+32*f
          line(u,v,u+du,v+dv,5,tint*.83)
          for(let n=0;n<10;n++) {
            const q=rand(),w=u+du*q,h=v+dv*q
            line(w,h,w+2+rand()*16,h+s*rand()*19-7,1+rand()*2.8,tint+rand()*19)
          }
        }
      }
    }
    c.fillStyle='#a2a2a2'
    c.fillRect(521,521,503,503)
    for(let i=0;i<4800;i++) {
      const x=529+495*rand(),y=527+497*rand()
      line(x,y,x+rand()*6-3,Math.min(1023,y+rand()*83),1+rand()*9,85+rand()*163)
    }
  })
}

function surface() {
  const positions=[],colors=[],uv=[],index=[]
  function vertex(x,y,z,tint,shade,tile=3,u=0,v=0) {
    positions.push(x,y,z)
    colors.push(tint.r*shade,tint.g*shade,tint.b*shade)
    uv.push((tile%2+u)*.5,1-(Math.floor(tile/2)+v)*.5)
    return positions.length/3-1
  }
  function finish() {
    const g=new T.BufferGeometry()
    g.setAttribute('position',new T.Float32BufferAttribute(positions,3))
    g.setAttribute('color',new T.Float32BufferAttribute(colors,3))
    g.setAttribute('uv',new T.Float32BufferAttribute(uv,2))
    g.setIndex(index)
    g.computeVertexNormals()
    return g
  }
  return {vertex,index,finish}
}

// Bend the stem and fold each individual bough into a drooping fan.
// Old growth loses its lower branches and exposes bark on one side.
function fir(seed,near) {
  const rand=rng(seed*177+612),{vertex,index,finish}=surface()
  const bark=new T.Color(0x96806b)
  const dark=new T.Color(seed%2?0x345445:0x455b42)
  const tip=new T.Color(seed%2?0x9eac6d:0xb9b273)
  const lean=rand()*.79-.32
  const axis=t=>lean*t*t+.073*Math.sin(t*5)
  const sides=near?8:4,rows=near?7:3
  for(let i=0;i<=rows;i++) {
    const t=i/rows,y=t*10.6-.6
    const r=.147*(1-t)+.013+(i?0:.084)
    for(let j=0;j<=sides;j++) {
      const a=tau*j/sides
      const p=vertex(axis(y*.1)+r*Math.cos(a),y,r*Math.sin(a),bark,.37+.37*rand(),3,
        .036+.925*j/sides,.034+.927*t)
      if(i && j)index.push(p-sides-2,p-1,p,p,p-sides-1,p-sides-2)
    }
  }
  const bare=seed===1?.32:seed===3?.22:.09
  const layers=near?18:13
  const steps=near?2:1
  const wind=rand()*tau
  for(let row=0;row<layers;row++) {
    const f=row/layers
    const t=bare+(1-bare)*f
    const branches=near?5:4
    const spread=(1.68+.26*rand())*(1-.8*f**1.8)*(.81+.19*Math.sin(Math.PI*f))
    for(let j=0;j<branches;j++) {
      const a=2.4*row+(j+rand()*.63)*tau/branches
      const bias=Math.cos(a-wind)
      if(f<.62 && rand()<(seed===1?.21:.09)-bias*.07)continue
      const y=10*t+(rand()-.5)*.46
      const r=spread*(.69+.59*rand()+bias*.105)
      const slope=(.52*rand()+.39)*(f-.64)*1.34+.16*Math.sin(11*a)
      const relief=rand()*.66+.14,twist=rand()>.5?1:-1
      const tile=Math.floor(rand()*3),grain=.62+rand()*.42
      const dx=Math.cos(a),dz=Math.sin(a)
      for(let k=0;k<=steps;k++) {
        const u=k/steps
        const length=r*u
        const cy=y+length*slope-(k===1&&near?.17*r:0)
        for(let i=0;i<=steps;i++) {
          const v=i/steps,wing=2*v-1
          const side=wing*r*.54
          const h=cy+relief*side*twist-(near?Math.abs(side)*.53:0)
          const tint=dark.clone().lerp(tip,(.14+.53*f)*u)
          const shade=grain*(.32+.62*u+.17*f)
          const p=vertex(axis(t)+length*dx-side*dz,h,length*dz+side*dx,tint,shade,tile,.016+.97*u,.014+.972*v)
          if(k && i)index.push(p-steps-2,p-1,p,p,p-steps-1,p-steps-2)
        }
      }
    }
  }
  return finish()
}

// A tuft occupies a single instance. Dark curled blades shelter younger
// growth. The bent tips catch the low-angle key light.
function tuft(seed) {
  const rand=rng(631+seed),{vertex,index,finish}=surface()
  const root=new T.Color(0x393126),tip=new T.Color(seed===1?0x92a34e:0xd3b572)
  for(let i=0;i<13;i++) {
    const a=rand()*tau,dx=Math.cos(a),dz=Math.sin(a),r=rand()*.19
    const x=r*dx,z=r*dz,lean=.022+rand()*.19
    const h=.1+.36*rand()**2,w=.007+.013*rand()
    const bend=rand()*.7
    const tint=tip.clone().lerp(root,rand()*.48)
    const p=vertex(x-dz*w,-.042,z+dx*w,root,.75)
    vertex(x+dz*w,-.042,z-dx*w,root,.85)
    const u=x+dx*lean*.26,v=z+dz*lean*.26
    vertex(u-dz*w,h*.61,v+dx*w,tint,.48)
    vertex(u+dz*w,h*.61,v-dx*w,tint,.58)
    vertex(x+dx*lean+.044,h*(1-bend*.21),z+dz*lean,tint,1)
    index.push(p,p+1,p+2,p+1,p+3,p+2,p+2,p+3,p+4)
  }
  return finish()
}

function instances(scene,name,geometry,mat,sites,shadow) {
  const mesh=new T.InstancedMesh(geometry,mat,sites.length)
  const pose=new T.Object3D()
  mesh.name=name
  mesh.castShadow=shadow
  mesh.receiveShadow=shadow
  for(const [i,{x,y,z,yaw,w,h}] of sites.entries()) {
    pose.position.set(x,y,z)
    pose.rotation.y=yaw
    pose.scale.set(w,h,w)
    pose.updateMatrix()
    mesh.setMatrixAt(i,pose.matrix)
  }
  scene.add(mesh)
}

export function ridgeForest(scene,height,fast=false,webgpu=true) {
  // A transform is 64 bytes. WebGL on this Mac allows only 16 KiB per
  // uniform block. Share the geometry so wind still updates once per tuft.
  const batchSize=webgpu?1024:256
  function scatter(name,geometry,material,sites,shadow) {
    for(let i=0;i<sites.length;i+=batchSize)
      instances(scene,name,geometry,material,sites.slice(i,i+batchSize),shadow)
  }
  const rand=rng(2711)
  const needles=metal(0xffffff,0,.97,{map:atlas(),alphaTest:.335,vertexColors:true,side:T.DoubleSide})
  const blades=metal(0xffffff,0,.9,{vertexColors:true,side:T.DoubleSide})
  const stands=Array.from({length:6},()=>[])
  const grass=[[],[],[]],trees=[]
  const outcrops=[[-13,-7],[14,-9],[-7,-17],[11,16],[-9,16],[16,5]]
  for(let i=0;i<1350;i++) {
    const a=rand()*tau,d=12+rand()*95
    const x=Math.sin(a)*d,z=Math.cos(a)*d
    if(Math.abs(x)<12 && Math.abs(z)<15)continue
    const near=d<27
    const view=z<0 && Math.abs(x+z*.24)<-z*.28+2.2
    const opening=Math.cos(x*.32)+Math.sin(z*.22)
    if(view && d<52 || opening>1.22 || rand()<.28)continue
    if(near && outcrops.some(([u,v])=>Math.hypot(u-x,v-z)<2.3))continue
    const y=height(x,z)
    if(y>36 || Math.abs(y-height(x+1,z+1))>1.26)continue
    const h=(.33+rand()**.8*1.27)*(view?.53:1)
    const w=h*(.72+.57*rand()),yaw=rand()*tau
    const k=Math.floor(3*rand())+(near?0:3)
    if(fast && i%2)continue
    if(d<40 && trees.some(t=>(t.x-x)**2+(t.z-z)**2<(1.3+.4*w)**2))continue
    stands[k].push({x,y,z,yaw,h,w})
    if(d<40)trees.push({x,y,z,height:h*10,radius:w*1.6})
  }
  stands.forEach((sites,i)=>{
    const near=i<3
    scatter(near?'Clearing firs':'Distant firs',fir(i,near),needles,sites,near)
  })

  // Broken patches rather than an even carpet. Keep the inspection area bare.
  for(let i=0;i<142;i++) {
    const a=rand()*tau,d=4+rand()*19
    const cx=Math.sin(a)*d,cz=Math.cos(a)*d
    for(let j=0;j<12;j++) {
      const x=cx+2*rand()-1,z=cz+2*rand()-1
      if(Math.hypot(x,z)<4.4 || (Math.abs(x)<2 && Math.abs(z)<9))continue
      const h=(.24+rand()*.89)*(d<8?.55:1)
      const k=Math.floor(3*rand())
      const w=.65+.79*rand(),yaw=rand()*tau
      if(!fast || j%3===0)grass[k].push({x,y:height(x,z),z,h,w,yaw})
    }
  }
  const gusts=grass.map((sites,i)=>{
    const g=tuft(i)
    scatter('Meadow grass',g,blades,sites,false)
    const p=g.attributes.position,rest=p.array.slice()
    return time=>{
      const gust=.32*Math.sin(time*1.6+2*i)+.11*Math.cos(time*3.1+i)
      for(let j=0;j<p.count;j++)p.setX(j,rest[j*3]+gust*Math.max(0,p.getY(j))**2)
      p.needsUpdate=true
    }
  })
  function update(time) {
    if(!fast)for(const move of gusts)move(time)
  }
  update.trees=trees
  return update
}
