## Priority

P0 — Current 1.5.0 reactions can glue the rifle hand onto the victim's knee, sample other players' capsules as floor geometry, desync live vs replay `bRunning`, and lack subtle organic physical jolt.

## Player experience

A wounded player's gun hand stays naturally on their weapon (only the off-hand braces if appropriate), ground contact probes only actual world geometry, slopes/stairs accurately classify planted vs swinging legs, multiplayer replays match live poses identically, and hits feel physically weighty without compromising lag-free hit registration.

## Scope & technical notes

- `Source/ModArena/ArenaReaction.cpp:667` — `Rest` ignores `bArmed` (unlike `Counter` on `:668`), so left-leg hits (`Down = 0`) with `UpperStyle == 0` rip `hand_r` (and the rifle) flat onto the right knee while `hand_l` floats up at the foregrip.
- `Source/ModArena/ArenaReaction.cpp:268` — `FArenaReaction::SampleGround` traces `ECC_Visibility` (blocked by other players' capsules) instead of `ECC_WorldStatic | ECC_WorldDynamic` like `ArenaGroundPose::Sample`.
- `Source/ModArena/ArenaFall.cpp:394-396` — raw component-space `Z < 14 cm` breaks on slopes and stairs where `ArenaGroundPose` shifts feet by `-16..+20 cm`.
- `Source/ModArena/ArenaAnimInstance.cpp:888` vs `ArenaFall.cpp:396-397` — `Support == 1` ambiguously encodes both "running unloaded" and "standing/walking with `Plant == false`", causing replay to cancel `Hold` on arm/torso follow-up hits at `65–175 cm/s`.

## Definition of Done

- [ ] `Rest` checks `bArmed` (or restricts knee bracing strictly to an empty off-hand) so no left- or right-leg hit ever tears the weapon hand onto a knee or detaches the rifle grip awkwardly.
- [ ] `FArenaReaction::SampleGround` traces world static/dynamic floor geometry only (ignoring all runner capsules and debris).
- [ ] `Plant` classification uses ground-relative foot clearance (slope- and stair-aware) so uphill planted feet and downhill swinging feet classify accurately.
- [ ] `Support` encoding distinguishes `Running` from `UnplantedWalk` so live updates and delayed `PlayCombatImpact` replays agree 100% on mixed-limb bursts.
- [ ] Any optional client-only physical secondary micro-jolt (`UPhysicsControlComponent` or spring impulse) is strictly bounded (`<= 3 cm`, zero drift in head/torso hitbox alignment) and cleanly disabled on dedicated servers.
- [ ] `ModArena.Reaction.Pose`, `TestReactionNet` (listen + dedicated with 60 ms lag / 15 ms jitter / 2% loss), and `TestFirefight` pass on all 8 roster meshes; side-by-side MP4 review approved by the player (unblocking `1.5.0` reaction sign-off).
