import * as T from 'three/webgpu'
import { canvasMap, mesh, metal, rng } from './mesh.js'

const {smoothstep,lerp}=T.MathUtils
const tau=2*Math.PI

// A common, seeded height field drives both resolutions. The slopes are
// sampled once when the setting loads. Nothing here runs on the frame loop.
function lattice(x,z) {
  let h=Math.imul(x,374761393)+Math.imul(z,668265263)
  h=Math.imul(h^(h>>>13),1274126177)
  return ((h^(h>>>16))>>>0)/2147483648-1
}
function noise(x,z) {
  const i=Math.floor(x),j=Math.floor(z)
  const a=x-i,b=z-j,u=a*a*(3-2*a),v=b*b*(3-2*b)
  return lerp(lerp(lattice(i,j),lattice(i+1,j),u),lerp(lattice(i,j+1),lattice(i+1,j+1),u),v)
}

function relief(x,z) {
  const margin=Math.max(Math.abs(x)-11,Math.abs(z)-14)
  if(margin<=0)return 0
  const d=Math.sqrt(x*x+z*z)
  const folds=noise(x*.063,z*.063),fines=noise(x*.24,z*.24)
  const bank=.22+.78*folds+.22*fines+.07*noise(x*.59,z*.59)
  const apron=smoothstep(margin,1.15,8)*bank
  if(d<28)return apron
  // A weathered spur winds in front of the higher granitic divide.
  const a=Math.atan2(x,-z)
  const valley=1-smoothstep(Math.abs(a-.23),.03,.33)
  const bench=61+11*Math.sin(4*a)+folds*6
  const spur=(1-smoothstep(Math.abs(d-bench),0,31))*
    (6.2+4.8*noise(.046*x+14,.043*z)+1.26*fines)*(1-.81*valley)
  const low=apron+smoothstep(d,28,51)*(1.1+spur)
  if(d<58)return low
  const range=132+24*Math.sin(3*a+1)+10*Math.sin(8*a+2)
  const profile=1-smoothstep(Math.abs(d-range),0,73)
  const divide=24+10*Math.cos(a*7+.85)+6*Math.cos(a*18+.66)-7*valley
  const ridge=1-Math.abs(noise(.049*x+.38*folds,.038*z+.28*fines))
  const crags=13*ridge*ridge+5*folds+3.5*noise(.13*x,.11*z)+2*fines
  const high=.71*profile*Math.max(4,divide+crags)
  const far=.53*smoothstep(d,145,239)*(39+24*Math.cos(11*a-2.4)+18*noise(.032*x,.034*z)+crags)
  return low+smoothstep(d,58,93)*Math.max(far,high)
}

// Bake a repeatable gravel tile. Chips are stamped into a shared height
// map so their highlights change with the sky and sun, even up close.
function gravel(size,roughnessMap) {
  const random=rng(3463),n=size*size,mask=size-1
  const elevation=new Float32Array(n),pigment=new Float32Array(n)
  for(let i=0;i<n;i++) {
    elevation[i]=.11*random()
    pigment[i]=137+random()*42
  }
  for(let i=0;i<14000;i++) {
    const x=Math.floor(size*random()),y=Math.floor(size*random())
    const r=size*(.00125+.016*random()**5),w=Math.ceil(r),angle=random()*tau
    const c=Math.cos(angle)/r,s=Math.sin(angle)/r,ratio=1+random()*1.2
    const shade=85+random()*153
    for(let j=-w;j<=w;j++)for(let k=-w;k<=w;k++) {
      const u=c*k+s*j,v=(c*j-s*k)*ratio
      const depth=1-u*u-v*v+.24*(random()-.5)
      if(depth<-.6)continue
      const index=((x+k)&mask)+((y+j)&mask)*size
      if(depth<0) {
        pigment[index]*=.86
        continue
      }
      const height=r*(.13+.28*depth)+.15*random()
      if(height>elevation[index]) {
        elevation[index]=height
        pigment[index]=shade*(.83+depth*.23)+random()*15
      }
    }
  }
  function tile(normals) {
    const tex=canvasMap(size,size,c=>{
      const img=c.createImageData(size,size),p=img.data
      for(let y=0;y<size;y++)for(let x=0;x<size;x++) {
        const i=y*size+x,j=i*4
        if(normals) {
          const dx=elevation[y*size+((x-1)&mask)]-elevation[y*size+((x+1)&mask)]
          const dz=elevation[((y+1)&mask)*size+x]-elevation[((y-1)&mask)*size+x]
          const unit=127/Math.sqrt(dx*dx+dz*dz+4)
          p[j]=128+dx*unit;p[j+1]=128+dz*unit;p[j+2]=128+2*unit
        } else p[j]=p[j+1]=p[j+2]=pigment[i]
        p[j+3]=255
      }
      c.putImageData(img,0,0)
    },normals)
    tex.wrapS=tex.wrapT=T.RepeatWrapping
    return tex
  }
  const material=metal(0xffffff,0,.97,{vertexColors:true,map:tile(false),normalMap:tile(true),roughnessMap})
  material.userData.tile=3.6
  return material
}

function terrain(scene,material,fast) {
  const stops=[0]
  for(const [end,count] of [[23,34],[80,25],[174,43],[321,19]]) {
    const start=stops.at(-1),n=fast?Math.ceil(count*.61):count
    for(let j=1;j<=n;j++)stops.push(lerp(start,end,j/n))
  }
  const axis=[...stops.slice(1).reverse().map(t=>-t),...stops]
  const n=axis.length,p=new Float32Array(n*n*3),uv=new Float32Array(n*n*2)
  const indices=[]
  for(let j=0;j<n;j++)for(let i=0;i<n;i++) {
    const x=axis[i],z=axis[j],k=j*n+i
    p[k*3]=x;p[k*3+1]=relief(x,z);p[k*3+2]=z
    // Keep the clearing aligned to contact decals. De-correlate UVs on
    // distant slopes so gravel cannot resolve into regular grid lines.
    const scatter=smoothstep(Math.hypot(x,z),18,60)
    uv[k*2]=(x+11)/material.userData.tile+scatter*noise(x*.38,z*.43)
    uv[k*2+1]=(14-z)/material.userData.tile+scatter*noise(x*.35+71,z*.28)
    if(i && j)indices.push(k-n-1,k-1,k-n,k-1,k,k-n)
  }
  const geo=new T.BufferGeometry()
  geo.setAttribute('position',new T.BufferAttribute(p,3))
  geo.setAttribute('uv',new T.BufferAttribute(uv,2))
  geo.setIndex(indices)
  geo.computeVertexNormals()
  const normal=geo.attributes.normal
  const colors=new Float32Array(p.length)
  const trail=new T.Color(0xb5a48a),loam=new T.Color(0x826444),grass=new T.Color(0x707543)
  const rock=new T.Color(0x898181),snow=new T.Color(0xf4f9ff),tint=new T.Color()
  for(let k=0;k<n*n;k++) {
    const i=k*3,x=p[i],y=p[i+1],z=p[i+2]
    const grain=noise(x*1.3,z*1.3),marble=noise(x*.35+42,z*.35)
    const rough=marble+.33*grain+.82*noise(x*.13,z*.13+7)
    const verge=Math.abs(x+.22*z+noise(z*.12,5))+rough*2.8
    tint.copy(trail).lerp(loam,smoothstep(rough,-.97,.9))
    tint.lerp(grass,smoothstep(verge,3,9)*.85)
    const slope=1-normal.getY(k)
    tint.lerp(rock,smoothstep(y+rough+14*slope,1,12))
    tint.lerp(snow,smoothstep(y+4*rough-24*slope,13,22))
    // Local concavity darkens crevices and leaves exposed ridges bright.
    const concave=k>n && k+n<n*n && k%n && k%n<n-1?
      (p[i-2]+p[i+4]+p[i+1-3*n]+p[i+1+3*n])*.25-y:0
    tint.multiplyScalar((.94+.16*rough+.15*grain)*(1-.41*smoothstep(concave,0,2.8)))
    colors[i]=tint.r;colors[i+1]=tint.g;colors[i+2]=tint.b
  }
  geo.setAttribute('color',new T.BufferAttribute(colors,3))
  const ground=mesh(scene,geo,material)
  ground.name='Ridge terrain'
  ground.castShadow=false

  // Return the exact triangle plane, including in the sparse outer rings.
  function cell(v) {
    let lo=0,hi=n-1
    while(hi-lo>1) {
      const mid=(hi+lo)>>1
      if(v<axis[mid])hi=mid
      else lo=mid
    }
    return lo
  }
  return (x,z)=>{
    const i=cell(x),j=cell(z),k=(j*n+i)*3+1
    const u=(x-axis[i])/(axis[i+1]-axis[i]),v=(z-axis[j])/(axis[j+1]-axis[j])
    if(u+v<=1)return p[k]*(1-u-v)+p[k+3]*u+p[k+3*n]*v
    return p[k+3+3*n]*(u+v-1)+p[k+3]*(1-v)+p[k+3*n]*(1-u)
  }
}

// Angular, weathered blocks with a common bedding direction. A small number
// of broken strata define each silhouette. Soil covers the lower courses.
function scree(scene,m,height,fast) {
  const random=rng(74309),positions=[],colors=[],uv=[],indices=[]
  const granite=new T.Color(0xa69a8f),schist=new T.Color(0x625f5f),moss=new T.Color(0x777342)
  const base=new T.Color(),tint=new T.Color()
  function rock(x,z,r,tall,lit) {
    const y=height(x,z),sides=r>.4?10:r>.08?7:5
    const width=.42+.47*random(),lean=random()*.55-.26
    const azimuth=r>.5?.27+random()*.48:random()*tau
    const c=Math.cos(azimuth),s=Math.sin(azimuth)
    const rings=r>.4?[[-.54,.81],[.17,1],[.63,.96],[.87,.78],[.97,.48]]:
      [[-.38,.9],[.52,1],[.87,.65]]
    base.copy(schist).lerp(granite,random())
    const start=positions.length/3,phase=random()*tau
    for(const [row,[rise,scale]] of rings.entries()) {
      for(let j=0;j<sides;j++) {
        const a=phase+j*tau/sides,bite=1-.16*Math.sin(7*a+phase)-.13*random()
        const u=Math.sign(Math.cos(a))*Math.abs(Math.cos(a))**.64*bite*scale+rise*lean
        const v=Math.sign(Math.sin(a))*Math.abs(Math.sin(a))**.71*bite*scale*width
        const h=rise+.14*u-.12*v+.16*(random()-.5)
        const px=x+r*(c*u+s*v),pz=z+r*(-s*u+c*v)
        positions.push(px,y+tall*h,pz)
        uv.push((px+.34*tall*h)*.97,(pz+.77*tall*h)*.97)
        const lichen=smoothstep(noise(1.7*px,1.7*pz)+.28*h,.29,1)
        tint.copy(base).lerp(moss,.81*lichen).multiplyScalar(lit*(.54+.56*rise)*(.82+.42*random()))
        colors.push(tint.r,tint.g,tint.b)
        if(row) {
          const k=start+row*sides+j,l=start+row*sides+(j+1)%sides
          indices.push(k-sides,k,l-sides,l-sides,k,l)
        }
      }
    }
    const top=start+(rings.length-1)*sides
    for(let j=1;j<sides-1;j++)indices.push(top,top+j+1,top+j)
  }
  for(const [x,z,r] of [[-13,-7,2.3],[14,-9,2.8],[-7,-17,2.2],[11,16,1.8],[-9,16,2.4],[16,5,3.6]]) {
    for(let k=0;k<(fast?18:34);k++) {
      const a=random()*tau,d=random()**.72*2.2
      const size=r*(.9-.37*d)*(.31+random())
      const u=x+Math.cos(a)*d*r,v=z+Math.sin(a)*d*r
      if(Math.abs(u)<11+size && Math.abs(v)<14+size)continue
      rock(u,v,size,size*(.45+random()),1)
    }
    rock(x,z,r*.8,r*.79,1)
  }
  // Sparse clusters of stone chips in the clearing. Keep anything larger
  // than a pebble outside the flat bounds shared by both physics engines.
  for(let i=0;i<(fast?235:478);i++) {
    const x=(random()-.5)*37,z=(random()-.5)*40
    const edge=Math.abs(x)>11.6 || Math.abs(z)>14.6
    const grit=.012+random()**2*.045
    for(let j=0;j<4;j++) {
      const u=x+(random()-.5)*.62,v=z+(random()-.5)*.62
      const r=(edge?grit*3:grit)*(.4+random())
      rock(u,v,r,r*(.19+random()*.32),.78+random()*.34)
    }
  }
  const geometry=new T.BufferGeometry()
  geometry.setAttribute('position',new T.Float32BufferAttribute(positions,3))
  geometry.setAttribute('color',new T.Float32BufferAttribute(colors,3))
  geometry.setAttribute('uv',new T.Float32BufferAttribute(uv,2))
  geometry.setIndex(indices)
  geometry.computeVertexNormals()
  const mat=metal(0xffffff,0,.94,{vertexColors:true,map:m.floor.map,
    normalMap:m.floor.normalMap,normalScale:new T.Vector2(.54,.54)})
  mesh(scene,geometry,mat).name='Ridge scree'
}

export function ridgeLandscape(scene,m,fast=false) {
  m.floor=gravel(fast?512:1024,m.floor.roughnessMap??null)
  const height=terrain(scene,m.floor,fast)
  scree(scene,m,height,fast)
  return {height}
}
