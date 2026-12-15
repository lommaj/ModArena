import { vec } from './mesh.js'

// All lengths are relative to the kit's authored shape. A joint offset is
// expressed in the parent's space, while a collider lives in its own space.
export function proportions({kit,proportions={}}) {
  const {stature=1,shoulders=1,build=1,armLength=1,legLength=1}=proportions
  const recon=kit==='recon'
  const thickness=build*stature
  const waist=stature*(1+(build-1)*.52)
  const reach=armLength*stature
  const leg=legLength*stature
  const arm=thickness*(recon?.87:1)
  const head=stature*(recon?.93:1)
  const hand=stature*(1+(build-1)*.35)*(recon?.92:1)
  return {
    pelvis:vec(waist,stature,thickness),
    torso:vec(stature*shoulders,stature,thickness*(recon?.89:1)),
    head:vec(head,head,head),
    upper:vec(arm,reach,arm),
    forearm:vec(arm,reach*(recon?.955:1),arm),
    hand:vec(hand,stature,hand),
    leg:vec(thickness,leg,thickness),
    foot:vec(waist,stature,stature)
  }
}
