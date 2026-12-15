import { vec } from './mesh.js'
import { STEP } from './config.js'

// The drain channels are flush with the concrete. The stair treads and
// landing are the only raised steel surfaces players can stand on.
export function floorType({x,y,z}) {
  const grate=y<.05 && Math.abs(Math.abs(x)-3.52)<.245
  const stair=y>.1 && x>6.87 && z<5.5
  return grate || stair?'metal':'concrete'
}

// Compare point velocities across a physics tick. A rotating section can hit
// hard at one end even if its centre barely moves. Ignore joint corrections
// in midair and contacts with other pieces of the ragdoll.
function bodyContacts(world,sound) {
  const history=new Map()
  const arm=vec(),incoming=vec(),outgoing=vec(),normal=vec(),spot=vec(),rub=vec()
  let time=0
  function step(groups,silent) {
    time+=STEP
    let hit=null,slide=null,peak=0,friction=0
    for(const parts of groups)for(const part of parts) {
      const {body,mass}=part
      if(!body)continue
      // Callers without a physics world retain the original landing cue.
      if(!world) {
        const y=body.linvel().y,last=history.get(part)??0
        if(!silent && mass>=4 && last< -1.8 && y-last>1.4)sound.land(part.node.position,-last)
        history.set(part,y)
        continue
      }
      if(body.isSleeping()) {
        history.delete(part)
        continue
      }
      const linear=body.linvel(),angular=body.angvel()
      let prev=history.get(part)
      if(!prev || prev.body!==body) {
        prev={body,v:vec(),spin:vec(),next:0,distance:0,scrape:0}
        history.set(part,prev)
      }
      let stop=0,slip=0
      if(prev.v.lengthSq()>.25 || prev.spin.lengthSq()>4) {
        const collider=body.collider(0),center=body.worldCom()
        world.contactPairsWith(collider,other=>{
          if(other.parent())return
          world.contactPair(collider,other,(manifold,flipped)=>{
            normal.copy(manifold.normal())
            if(!flipped)normal.negate()
            for(let i=0;i<manifold.numSolverContacts();i++) {
              const p=manifold.solverContactPoint(i)
              arm.subVectors(p,center)
              incoming.crossVectors(prev.spin,arm).add(prev.v)
              outgoing.crossVectors(angular,arm).add(linear)
              const approach=-incoming.dot(normal),exit=outgoing.dot(normal)
              const loss=Math.min(approach,approach+exit)
              if(loss>stop){stop=loss;spot.copy(p)}
              const speed=outgoing.addScaledVector(normal,-exit).length()
              if(speed>slip){slip=speed;rub.copy(p)}
            }
          })
        })
      }
      prev.v.copy(linear)
      prev.spin.copy(angular)
      // Keep the strongest impact and scuff in a tick, ranked by energy.
      // Small detached pieces still sound independently as they tumble.
      if(stop>1.05 && time>=prev.next) {
        prev.next=time+.095
        if(stop*stop*mass>peak) {
          peak=stop*stop*mass
          hit={part,speed:stop,point:spot.clone()}
        }
      }
      prev.distance=slip>.65?prev.distance+slip*STEP:0
      if(prev.distance>.095 && time>=prev.scrape) {
        prev.scrape=time+.18
        prev.distance=0
        if(slip*slip*mass>friction) {
          friction=slip*slip*mass
          slide={part,speed:slip,point:rub.clone()}
        }
      }
    }
    if(silent)return
    const cue=hit??slide
    if(cue) {
      const {point,speed,part}=cue
      sound.body(point,speed,part.mass,part.surface,floorType(point),!hit)
    }
  }
  return {step,reset:()=>history.clear()}
}

export function contacts(sound,subjects,patches=null,world=null,props=[]) {
  const groups=subjects.map(s=>s.rig.parts)
  if(props.length)groups.push(props)
  const point=vec(),sole=vec(),shoes=[{side:-1},{side:1}]
  let travelled=0,down=0,next=0,distance=0,rest=0
  const boots=new Set(),bodies=bodyContacts(world,sound)
  function reset() {
    travelled=down=next=distance=rest=0
    boots.clear()
    bodies.reset()
    sound.reset()
  }
  function playerBoot(boot,yaw,pickupOnly) {
    const offset=-boot.side*.092
    sole.set(point.x+offset*Math.cos(yaw),point.y,point.z-offset*Math.sin(yaw))
    patches.footprint(boot,sole,yaw+boot.side*.088,pickupOnly)
  }
  function player(state,yaw=0) {
    const [x,y,z,vx,vy,vz,grounded,crouch]=state
    if(!grounded) {
      down=Math.max(down,-vy)
      travelled=distance=rest=0
      return
    }
    point.set(x,y,z)
    const landing=down>1.6
    if(landing)sound.land(point,down)
    down=0
    const speed=Math.hypot(vx,vz)
    // The player has a collision capsule but no animated feet. Probe the two
    // contact lanes between long running strides and while a pool spreads
    // underfoot. Only a footfall (both boots on landing) can deposit ink.
    if(patches) {
      distance+=speed*STEP
      rest+=STEP
      if(landing || distance>=.08 || rest>=.15) {
        for(const boot of shoes)playerBoot(boot,yaw,!landing)
        distance=rest=0
      }
    }
    if(speed<.25){travelled=0;return}
    travelled+=speed*STEP
    const stride=Math.min(2.4,(crouch?.47:.66)+speed*.16)
    if(travelled>=stride) {
      travelled-=stride
      sound.step(point,speed,floorType(point))
      if(patches)playerBoot(shoes[next],yaw,false)
      next=1-next
    }
  }
  function characters(silent=false) {
    for(const {rig} of subjects) {
      if(!rig.hips.body)rig.limbs.forEach(({ankle},i)=>{
        if(ankle.body || ankle.cut)return
        point.setFromMatrixPosition(ankle.node.matrixWorld)
        point.y-=rig.soles[i]
        const floor=(rig.hips.offset?.y??0)+(rig.motion?.supportHeights?.[i]??0)
        const lifting=point.y-floor>.012 && !boots.has(ankle)
        const landing=point.y-floor<.004 && boots.delete(ankle)
        if(lifting)boots.add(ankle)
        if(landing && !silent)sound.step(point,rig.motion?.speed?Math.max(1.5,rig.motion.speed):1,floorType(point))
        if(patches && (landing || lifting)) {
          // Kit and imported feet face local +Z. Sample once more at lift
          // in case the pool spread under a planted foot during the stance.
          const m=ankle.node.matrixWorld
          sole.copy(ankle.center).setY(-rig.soles[i]).applyMatrix4(m)
          sole.y=floor
          patches.footprint(ankle,sole,Math.atan2(-m.elements[8],-m.elements[10]),lifting)
        }
      })
    }
    bodies.step(groups,silent)
  }
  return {reset,player,characters}
}
