import * as T from 'three/webgpu'
import { mesh } from './mesh.js'

// Coordinates in the shared section plane, in multiples of the cut radius.
// Vary the outline as well as the size of the exposed ends.
const shaft=[[-1,-.18],[-.71,-.73],[-.12,-.93],[.4,-.71],[.91,-.51],
  [.86,.17],[1,.63],[.38,.91],[-.41,.72],[-.8,.48]]
const spine=[[-1,-.38],[-.46,-.49],[-.14,-1.2],[.23,-.77],[.38,-.38],
  [1,-.24],[.67,.18],[.55,.77],[-.24,.91],[-.6,.57],[-.49,.08]]
const strut=[[-1,-.82],[.37,-1],[1,-.31],[1,.86],[-.72,1],[-1,.62]]
// x, y, lateral and forward radii, skew
const sections={
  Head:[[.01,-.23,.25,.2,.09]],
  Chest:[[-.05,-.29,.145,.151,-.08]],
  UpperArm:[[-.057,.055,.189,.168,.53]],
  Forearm:[[-.204,.057,.12,.15,-.29],[.207,-.036,.104,.112,.65]],
  Hand:[[-.186,.057,.162,.175,.27],[.206,-.073,.096,.128,-.4]],
  Thigh:[[.054,.017,.166,.191,-.47]],
  Shin:[[-.094,.079,.202,.228,.21],[.295,-.09,.087,.102,-.35]],
  Foot:[[-.119,.037,.215,.179,-.07],[.285,-.08,.088,.146,.31]]
}

export function cutDetail(group,mat,r,base,phase,surface,joint,across,side,clearance) {
  const [region,hand]=joint.split('_')
  const plate=surface==='plate',axial=region==='Head'||region==='Chest'
  const contour=plate?strut:axial?spine:shaft
  const scale=Math.min(1,clearance/.85)
  const position=[],color=[],uv=[],index=[],shade=new T.Color()
  function vertex(x,y,z,tint,light=1) {
    const u=x*scale*(hand==='R'?-1:1),v=y*scale
    position.push(r*(u*across.x-side*v*across.y),r*(u*across.y+side*v*across.x),r*(base+z))
    uv.push(.5+u*.57,.5+v*.57)
    shade.setHex(tint).multiplyScalar(light)
    color.push(shade.r,shade.g,shade.b)
    return position.length/3-1
  }
  // Begin below the deepest crease. A chipped outer edge shelves down
  // into a darker core, or a sheared metal channel on the heavy kit.
  const layers=plate?
    [[1.15,-.22,0x161c20],[1,.103,0x838f91],[.66,.12,0xc9c3af],[.62,.024,0x272223]]:
    [[1.32,-.22,0x501019],[1.07,.022,0x963b32],[.97,.146,0xd6ac86],[.58,.111,0xc39570],[.46,.063,0x7e2422]]
  for(const [x,y,w,h,angle] of sections[region]??sections.UpperArm) {
    const c=Math.cos(angle),s=Math.sin(angle),n=contour.length
    for(const [row,[f,height,tint]] of layers.entries()) {
      const start=position.length/3
      for(const [i,[dx,dy]] of contour.entries()) {
        const chip=Math.sin(i*7.9+phase+9*x)+.55*Math.cos(i*5.3+phase)
        const u=dx*w*f,v=dy*h*f
        const a=vertex(x+u*c-v*s,y+u*s+v*c,height+chip*.043,tint,.89+.18*chip)
        if(row) {
          const b=start+(i+1)%n
          index.push(a-n,b-n,a,b-n,b,a)
        }
      }
    }
    const tip=vertex(x+.015,y-.016,.037,plate?0x161319:0x431014)
    for(let i=0;i<n;i++)index.push(tip-n+i,tip-n+(i+1)%n,tip)
  }

  // Short tapered folds have buried sides and ends. Their ridgelines run
  // along the bundles or lining, leaving the central break exposed.
  function fold(x,y,dx,dy,bow,width,tint) {
    const length=Math.hypot(dx,dy),nx=-dy/length,ny=dx/length
    for(let i=0;i<=9;i++) {
      const t=i/9,k=Math.sin(t*Math.PI)
      const shift=k*(bow+.028*Math.sin(t*8+phase))
      const u=x+dx*t+nx*shift,v=y+dy*t+ny*shift
      const w=width*(.23+.77*k)
      const a=vertex(u-nx*w,v-ny*w,-.18,0x311219)
      vertex(u,v,-.09+.212*k+.022*Math.sin(phase+14*t),tint,.7+.35*k)
      vertex(u+nx*w,v+ny*w,-.18,0x23131a)
      if(i)for(let j=a;j<a+2;j++)index.push(j-3,j-2,j,j-2,j+1,j)
    }
  }
  const pale=plate?0xc87737:surface==='skin'?0xce8170:0xad7760
  fold(-.52,-.27,.114,.608,.089,.055,pale)
  fold(.56,-.262,-.32,.715,-.067,.083,plate?0x85878b:0xa44445)
  if(axial)fold(-.28,.19,.559,.152,.098,.112,plate?0x514942:0x76212a)
  else fold(-.338,-.42,.498,.068,.052,.04,plate?0x443933:0x8a3132)

  const geometry=new T.BufferGeometry()
  geometry.setAttribute('position',new T.Float32BufferAttribute(position,3))
  geometry.setAttribute('color',new T.Float32BufferAttribute(color,3))
  geometry.setAttribute('uv',new T.Float32BufferAttribute(uv,2))
  geometry.setIndex(index)
  geometry.computeVertexNormals()
  mesh(group,geometry,mat)
}
