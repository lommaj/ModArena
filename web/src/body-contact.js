// Horizontal player radius in move.c plus the runner clearance in navigation.js.
// Runners occupy the space above their feet and never serve as platforms.
const player=.33, separation=player+.36, epsilon=.00001

export function bodyContact({state},subjects,poses,obstacles) {
  let startX,startZ
  function before() {
    startX=state[0]
    startZ=state[2]
  }

  // The WASM step has already resolved the hall. Only allow a correction
  // whose entire bounding box is clear at the player's current height.
  function clear(x,z) {
    const y=state[1],head=y+(state[7]?1.18:1.82)
    const left=Math.min(x,state[0])-player,right=Math.max(x,state[0])+player
    const near=Math.min(z,state[2])-player,far=Math.max(z,state[2])+player
    for(const {min,max} of obstacles) {
      if(y<max.y-epsilon && head>min.y+epsilon &&
         left<max.x-epsilon && right>min.x+epsilon &&
         near<max.z-epsilon && far>min.z+epsilon)return false
    }
    return true
  }

  function resolve(p) {
    const x=state[0],z=state[2],dx=x-startX,dz=z-startZ
    let nx=startX-p.x,nz=startZ-p.z
    const gap=nx*nx+nz*nz-separation*separation
    if(gap>0) {
      // Sweep to the first touch, even if a fast glancing pass ends clear.
      const approach=-(nx*dx+nz*dz),speed2=dx*dx+dz*dz
      if(approach<=0)return false
      const disc=approach*approach-speed2*gap
      if(disc<=0)return false
      const t=gap/(approach+Math.sqrt(disc))
      if(t>1)return false
      nx+=dx*t
      nz+=dz*t
    }
    // Steering on the preceding tick, a landing or a custom spawn can leave
    // the player already inside a runner. Preserve the original side.
    let length=Math.hypot(nx,nz)
    if(length<epsilon) {
      nx=dx
      nz=dz
      length=Math.hypot(nx,nz)
      if(!length){nx=Math.sin(p.yaw??0);nz=Math.cos(p.yaw??0);length=1}
    }
    nx/=length
    nz/=length
    const depth=separation-((x-p.x)*nx+(z-p.z)*nz)
    if(depth<=epsilon)return false
    const inward=Math.min(0,state[3]*nx+state[5]*nz)
    state[3]-=inward*nx
    state[5]-=inward*nz

    // Project the remaining displacement onto the tangent. Against a wall,
    // solve the same contact along just the free axis, avoiding long jumps
    // when the wall and tangent are nearly parallel.
    let u=x+nx*depth,v=z+nz*depth
    if(!clear(u,v)) {
      if(Math.abs(nz)*separation>=depth && clear(x,z+depth/nz)) {
        u=x
        v=z+depth/nz
        state[3]=0
        if(state[5]*nz<0)state[5]=0
      } else if(Math.abs(nx)*separation>=depth && clear(x+depth/nx,z)) {
        u=x+depth/nx
        v=z
        state[5]=0
        if(state[3]*nx<0)state[3]=0
      } else {
        state[3]=state[5]=0
        if(!clear(startX,startZ))return false
        u=startX
        v=startZ
      }
    }
    state[0]=u
    state[2]=v
    return true
  }

  function upright(i) {
    const rig=subjects[i].rig
    const feet=poses[i].y??0,head=state[1]+(state[7]?1.18:1.82)
    return !rig.hips.body && head>feet && state[1]<feet+1.82*(rig.heightScale??1)
  }

  function after() {
    // A slide off one runner may reach a second. Bound work in a crowd.
    for(let pass=0;pass<4;pass++) {
      let changed=false
      for(let i=0;i<poses.length;i++) {
        if(upright(i) && resolve(poses[i]))changed=true
      }
      if(!changed)return
    }
    // Opposing contacts in a narrow gap may not converge. Keep the last
    // safe position instead of letting small penetrations build each tick.
    for(let i=0;i<poses.length;i++) {
      const p=poses[i]
      if(upright(i) && Math.hypot(startX-p.x,startZ-p.z)<separation-epsilon)return
    }
    if(clear(startX,startZ)) {
      state[0]=startX
      state[2]=startZ
      state[3]=state[5]=0
    }
  }
  return {before,after}
}
