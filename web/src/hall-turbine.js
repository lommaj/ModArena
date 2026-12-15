import * as T from 'three/webgpu'
import { box, mesh, pipe } from './mesh.js'

const tau=2*Math.PI
const center=6.76,height=3.88,opening=2.64

// Leave a square recess behind the guard. The full wall collider stays
// at z = ±14, and the landing can run right up to the fixed grille.
export function endWall(g,m,s) {
  const sidePanels=(mat,y,z,w,h,d)=>{
    for(const edge of [-1,1]) {
      const length=w/2+edge*s*center-opening
      box(g,mat,[edge*(w-length)/2,y,s*z],[length,h,d])
    }
  }
  const lower=height-opening,upper=height+opening
  sidePanels(m.wall,4.65,14.2,23,9.3,.4)
  sidePanels(m.panel,1.27,13.94,22,2.54,.15)
  sidePanels(m.stripe,2.48,13.84,22,.072,.05)
  const x=-s*center,w=opening*2
  box(g,m.wall,[x,(9.3+upper)/2,s*14.2],[w,9.3-upper,.4])
  box(g,m.wall,[x,lower/2,s*14.2],[w,lower,.4])
  box(g,m.panel,[x,lower/2,s*13.94],[w,lower,.15])
}

// One shared rotor mesh. The sections sweep back toward the tip, losing
// pitch as the local blade speed increases. Keep the leading edge rounded.
function impeller() {
  const pos=[],uv=[],idx=[]
  const count=10, rows=9, sides=12
  for(let blade=0;blade<count;blade++) {
    const start=pos.length/3
    for(let row=0;row<=rows;row++) {
      const t=row/rows, radius=.4+1.97*t
      const sweep=blade*tau/count+.34*t*t
      const halfWidth=.18+.21*Math.sin(t*2.1)-.08*t**8
      for(let j=0;j<sides;j++) {
        const chord=Math.cos(tau*j/sides), edge=Math.sin(tau*j/sides)
        const a=sweep+chord*halfWidth/radius
        const depth=chord*(.115-.065*t)-.027*edge+.052*edge*edge
        pos.push(radius*Math.cos(a),radius*Math.sin(a),depth)
        uv.push((chord+1)/2,t)
        if(row<rows) {
          const v=start+row*sides+j,w=start+row*sides+(j+1)%sides
          idx.push(v,v+sides,w,w,v+sides,w+sides)
        }
      }
    }
    const tip=start+rows*sides
    for(let j=1;j<sides-1;j++)idx.push(tip,tip+j+1,tip+j)
  }
  const geo=new T.BufferGeometry()
  geo.setAttribute('position',new T.Float32BufferAttribute(pos,3))
  geo.setAttribute('uv',new T.Float32BufferAttribute(uv,2))
  geo.setIndex(idx)
  geo.computeVertexNormals()
  return geo
}

// Diffuse light through the duct. A radial gradient behind the actual
// moving geometry gives the edges contrast without adding scene lights.
function diffuser(night) {
  const geo=new T.RingGeometry(.02,2.56,64,16)
  const {position:p}=geo.attributes,colors=[]
  for(let i=0;i<p.count;i++) {
    const r=Math.hypot(p.getX(i),p.getY(i))
    if(night) {
      const f=.01+.95*Math.exp(-((r-2.13)**2)/.15)
      colors.push(.045*f,.51*f,f)
    } else {
      const f=.035+.62*Math.exp(-((r-1.98)**2)/.37)
      colors.push(.39*f,.71*f,f)
    }
  }
  geo.setAttribute('color',new T.Float32BufferAttribute(colors,3))
  return geo
}

export function turbines(scene,g,m,night=false) {
  const blades=impeller(),pane=diffuser(night)
  const sky=new T.MeshBasicMaterial({vertexColors:true})
  const rotors=[]
  for(const s of [-1,1]) {
    const x=-s*center,y=height
    const at=(depth,r=0,a=0)=>[x+r*Math.cos(a),y+r*Math.sin(a),s*(14.22-depth)]
    const axle=(mat,r,min,max,n=32)=>pipe(g,mat,at(min),at(max),r,n)
    const hoop=(mat,r,t,d)=>mesh(g,new T.TorusGeometry(r,t,6,64),mat,at(d))
    box(g,m.dark,at(-.325),[5.4,5.4,.15])
    const flange=new T.RingGeometry(2.47,2.8,64)
    const pos=flange.attributes.position
    for(let i=0;i<pos.count;i++) {
      const x=pos.getX(i),y=pos.getY(i)
      if(Math.hypot(x,y)<2.7)continue
      const scale=2.85/Math.max(Math.abs(x),Math.abs(y))
      pos.setXY(i,x*scale,y*scale)
    }
    mesh(g,flange,m.beam,at(.423),[0,s===1?Math.PI:0,0])
    mesh(g,pane,sky,at(-.24),[0,s===1?Math.PI:0,0])
    const rotor=mesh(scene,blades,m.steel,at(-.015))
    rotor.name='Turbine rotor'
    rotors.push(rotor)

    // A rolled steel lip, fixed wire guard and a bolted bearing cover.
    hoop(m.rust,2.61,.19,.17)
    hoop(m.old,2.61,.125,.38)
    hoop(m.beam,2.485,.056,.43)
    for(let i=0;i<6;i++)hoop(m.beam,.76+i*.29,.019,.443)
    for(let i=0;i<12;i++) {
      const a=i*tau/12
      pipe(g,m.black,at(.475,.48,a),at(.475,2.63,a),.029,8)
      box(g,m.beam,at(.448,2.61,a),[.35,.19,.116],0,[0,0,a])
      pipe(g,m.steel,at(.5,2.65,a),at(.56,2.65,a),.059,6)
      pipe(g,m.steel,at(.525,.423,a),at(.57,.423,a),.035,6)
    }
    axle(m.black,.51,-.18,.54)
    axle(m.old,.335,.54,.612)
    axle(m.dark,.199,.612,.636)
    axle(m.steel,.108,.636,.671,6)
  }
  return t=>{
    rotors[0].rotation.z=-.84*t
    rotors[1].rotation.z=.72*t
  }
}
