import { vec } from './mesh.js'

// Right boot, toe up. The left boot mirrors this in stamp space. The blue
// channel sets the minimum load for each lug, so the thinner edges, dust and
// smears break away before the high-pressure heel and ball of the foot.
export function tread(c,x,y,random) {
  const pigment=(depth,load)=>'rgb('+Math.round(255*depth)+',0,'+Math.round(255*load)+')'
  function lug(cx,cy,w,h,slope,load) {
    c.beginPath()
    for(let i=0;i<36;i++) {
      const angle=i*Math.PI/18
      const edge=v=>Math.sign(v)*Math.abs(v)**.48*(.91+random()*.16)
      const dx=edge(Math.cos(angle))*w
      c.lineTo(x+cx+dx,y+cy+edge(Math.sin(angle))*h+dx*slope)
    }
    c.fillStyle=pigment(.63+random()*.28,load)
    c.fill()
  }
  // Curved toe cap, split chevrons, a recessed instep and narrower heel.
  lug(-13,-99,58,10,.028,.19)
  for(let row=0;row<10;row++) {
    const heel=row>=7
    const cy=-84+row*20+(heel?7:0)
    const span=[82,99,104,105,102,94,83,83,85,73][row]
    const cx=[-8,-5,-1,1,3,9,18,7,6,6][row]
    for(const side of [-1,1]) {
      const slope=side*(heel?-.105:.105)
      if(row!==6 || side===1) {
        lug(cx+side*span*.79,cy,span*.19,7,-slope,.08+random()*.52)
        lug(cx+side*span*.31,cy,span*.25,6,slope,.04+random()*.35)
      }
    }
  }
  // Droplets trail the tread. The second pass scuffs only the raised lugs.
  for(let i=0;i<780;i++) {
    if(i===340)c.globalCompositeOperation='source-atop'
    const dy=random()*224-112
    const dx=(random()-.5)*(dy<16?212:157)+(dy>16?9:0)
    if(dy>22 && dy<51 && dx<42)continue
    const r=.6+random()**3*3
    c.beginPath()
    c.ellipse(x+dx,y+dy,1.5*r,r*(i<340?1.7:.76),0,0,2*Math.PI)
    c.fillStyle=pigment(.28+random()*.54,i<340?.07+random()*.84:.48+random()*.52)
    c.fill()
  }
  c.globalCompositeOperation='source-over'
}

// Only live top-face pools enter this lookup. Use the expanding ellipse at
// the core of the painted contour, ignoring its irregular fringe and flecks.
function wetness(pool,x,z,age) {
  const {box,c,s,width,height,spread,dry}=pool
  if(x<box.min.x || x>box.max.x || z<box.min.z || z>box.max.z)return 0
  const dx=x-pool.x,dz=z-pool.z
  const u=(dx*c-dz*s)*256/(84*width),v=(-dz*c-dx*s)*256/(80*height)
  const r2=u*u+v*v
  const elapsed=age-.94*r2*spread
  if(r2>1 || elapsed<0)return 0
  const depth=.98-.69*r2*r2
  return 1-Math.min(1,elapsed/(dry*(.3+.7*depth)))
}

export function footprints(clock,obstacles,add) {
  const pools=new Map(),soles=new Map()
  const hit={point:vec(),normal:vec(0,1,0),box:null}
  const pickup=[0,0,0,0]
  function footprint(boot,point,yaw,pickupOnly=false) {
    let sole=soles.get(boot)
    if(!sole && !pools.size)return
    const {x,y,z}=point
    const box=obstacles.find(({min,max})=>Math.abs(max.y-y)<.01 &&
      x>=min.x && x<=max.x && z>=min.z && z<=max.z)
    if(!box)return
    const width=(boot.size?.x??.136)*1.18,height=(boot.size?.z??.306)*1.13
    const c=Math.cos(yaw),s=Math.sin(yaw),mirror=-boot.side
    pickup.fill(0)
    let wet=0
    for(const pool of pools.values()) {
      const age=clock.value-pool.born
      if(pool.box!==box || age>pool.dry+pool.spread)continue
      const reach=.33*Math.max(pool.width,pool.height)+.32*height+.21*width
      if(Math.abs(x-pool.x)>reach || Math.abs(z-pool.z)>reach)continue
      // Two samples per quadrant distinguish a clipped toe from a soaked heel.
      for(let i=0;i<4;i++) {
        const dx=(i%2?1:-1)*width*.21*mirror,dz=(i<2?-1:1)*height
        const px=x+dx*c,pz=z-dx*s
        pickup[i]=Math.max(pickup[i],
          wetness(pool,px-dz*.14*s,pz-dz*.14*c,age),
          wetness(pool,px-dz*.32*s,pz-dz*.32*c,age))
        wet=Math.max(wet,pickup[i])
      }
    }
    if(!sole && wet<.12)return
    if(!sole) {
      sole={load:[0,0,0,0],time:clock.value}
      soles.set(boot,sole)
    }
    // A stationary boot dries too. Never lay another decal over a wet pool.
    const loss=(clock.value-sole.time)/8
    sole.time=clock.value
    const {load}=sole
    for(let i=0;i<4;i++)load[i]=Math.max(pickup[i],load[i]-loss)
    if(Math.max(...load)<.12) {
      soles.delete(boot)
      return
    }
    if(pickupOnly || wet>=.12)return
    hit.point.set(x,box.max.y,z)
    hit.box=box
    add(hit,height,null,false,false,{width,yaw,mirror,load})
    for(let i=0;i<4;i++)load[i]*=.58
  }
  function clear() {
    pools.clear()
    soles.clear()
  }
  return {pools,footprint,clear}
}
