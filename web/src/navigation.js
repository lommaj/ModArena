import { stairs, stairHeight } from './stairs.js'

// The hall is 22 by 28 metres. Build a shared ground plane from the same
// collision boxes used for movement, including props supplied by the mod.
const cell=.4,width=55,depth=70,size=width*depth
const xOf=i=>(i%width+.5)*cell-11
const zOf=i=>(Math.floor(i/width)+.5)*cell-14
const index=(x,z)=>Math.floor((x+11)/cell)+width*Math.floor((z+14)/cell)

export function groundMap(obstacles) {
  return grid(obstacles.filter(b=>b.max.y>.03 && b.min.y<1.95))
}

function grid(walls) {
  // Test a swept box, including closed corners. Short moves use the same
  // clearance as long sight lines so a turn can't slip through a prop.
  function clear(x,z,u,v,radius=.36) {
    const minX=Math.min(x,u),maxX=Math.max(x,u),minZ=Math.min(z,v),maxZ=Math.max(z,v)
    if(minX< -11+radius || maxX>11-radius || minZ< -14+radius || maxZ>14-radius)return false
    for(const {min,max} of walls) {
      const left=min.x-radius,right=max.x+radius,near=min.z-radius,far=max.z+radius
      if(maxX<left || minX>right || maxZ<near || minZ>far)continue
      if(x===u || z===v)return false
      const enterX=((u>x?left:right)-x)/(u-x),exitX=((u>x?right:left)-x)/(u-x)
      const enterZ=((v>z?near:far)-z)/(v-z),exitZ=((v>z?far:near)-z)/(v-z)
      if(enterX<=exitZ && enterZ<=exitX)return false
    }
    return true
  }
  const open=new Uint8Array(size),next=new Int16Array(size),queue=new Int16Array(size)
  for(let i=0;i<size;i++)open[i]=Number(clear(xOf(i),zOf(i),xOf(i),zOf(i)))
  function nearest(x,z,fromActor=false) {
    const n=index(x,z)
    if(open[n] && (!fromActor || clear(x,z,xOf(n),zOf(n))))return n
    let best=-1,distance=Infinity
    for(let i=0;i<size;i++)if(open[i]) {
      const d=(xOf(i)-x)**2+(zOf(i)-z)**2
      if(d<distance && (!fromActor || clear(x,z,xOf(i),zOf(i)))) {
        best=i
        distance=d
      }
    }
    return best
  }
  let goal=-1
  function target(x,z) {
    const n=nearest(x,z)
    if(n===goal)return
    goal=n
    next.fill(-1)
    if(n<0)return
    // One flood, only when the destination cell changes. Border cells are
    // always blocked. Even the thinnest inflated obstacle spans a full cell.
    let end=1
    queue[0]=next[n]=n
    const offsets=[1,-1,width,-width]
    for(let j=0;j<end;j++) {
      const i=queue[j]
      for(const d of offsets)if(open[i+d] && next[i+d]<0) {
        next[i+d]=i
        queue[end++]=i+d
      }
    }
  }
  function seek(p,x,z,out) {
    // The player fits a slightly tighter gap. Use line of sight for
    // the last metre of their approach, still checking every actual move.
    if(clear(p.x,p.z,x,z) || (Math.hypot(p.x-x,p.z-z)<1.3 && clear(p.x,p.z,x,z,0))) {
      out.x=x
      out.z=z
      return true
    }
    let i=nearest(p.x,p.z,true)
    if(i<0 || goal<0 || next[i]<0)return false
    // String-pull through visible cells to avoid right-angle grid motion.
    while(i!==goal && clear(p.x,p.z,xOf(next[i]),zOf(next[i])))i=next[i]
    out.x=xOf(i)
    out.z=zOf(i)
    return true
  }
  return {target,clear,seek}
}

// A second walkable surface overlaps the floor. Its only entrance is the
// open end of the stairs. A runner changing floors steers to that entrance,
// then uses the other map. Both maps keep using the mod's solid props.
export function pursuitMap(obstacles) {
  const {x:centre,start,end,height,count}=stairs
  const entrance=start+.68
  const throat=1.23 // 1.285 m from centre to the rail, less its thickness
  const floor=groundMap(obstacles)
  const treads=new Set(obstacles.filter(({min,max})=>
    Math.abs(min.x-(centre-1.3))<.001 && Math.abs(max.x-(centre+1.3))<.001 &&
    Math.abs(max.z-min.z-stairs.run)<.001 && Math.abs(max.y-min.y-.2)<.001))
  let deck
  if(treads.size===count) {
    const walls=obstacles.filter(b=>!treads.has(b) && b.min.y<height+1.95 &&
      b.max.y>(b.max.z<=end+.001?height+.001:.03))
    // Close the exposed edges of the landing either side of the stair cutout.
    walls.push({min:{x:-11,z:-14},max:{x:7.06,z:start}},
      {min:{x:7,z:end},max:{x:centre-throat,z:start}},
      {min:{x:centre+throat,z:end},max:{x:11,z:start}})
    deck=grid(walls)
  }
  let upstairs=false
  function target(x,y,z) {
    upstairs=!!deck && y>.05 && y>=stairHeight(z)-.2 &&
      (z<=end?x>7.06:z<=start+.33 && Math.abs(x-centre)<throat)
    if(upstairs) {
      floor.target(centre,entrance)
      deck.target(x,z)
    } else {
      floor.target(x,z)
      deck?.target(centre,entrance)
    }
  }
  function seek(p,x,z,aim) {
    // The lower map blocks the first riser plus .36 m of body clearance.
    // Switch in that shared approach strip before touching the riser.
    const upper=!!deck && (p.y>0 || (p.onStairs && (p.z<start+.37 || (upstairs && Math.abs(p.x-centre)<throat-.36))))
    const map=upper?deck:floor
    aim.clear=map.clear
    aim.upper=upper
    return upper===upstairs?map.seek(p,x,z,aim):map.seek(p,centre,entrance,aim)
  }
  function place(p,upper) {
    p.y=upper?stairHeight(p.z):0
    p.onStairs=!!deck && (upper || p.z>=start) && p.z>=end-1 && p.z<=start+1 &&
      Math.abs(p.x-centre)<throat
  }
  return {target,seek,place}
}
