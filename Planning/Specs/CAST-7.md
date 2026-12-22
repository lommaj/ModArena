## Player experience

Ranger should keep the firing hand on the grip and the support hand on two-handed weapons while moving and aiming. Armor should stay attached through direction changes, and a spectator should be able to follow fire from the weapon to the target.

## Acceptance checks

- [x] Verify all nine base-arena weapons on Ranger. Check the firing hand, weapon orientation, support hand on two-handed weapons and recoil recovery.
- [x] Exercise sideways reversals with a rifle and launcher. Check shoulder deformation, foot movement and grip stability.
- [x] Check the same weapon pose selection on live bots and replicated opponents. Keep hit detection and movement rules unchanged.
- [x] Verify material detail and capture a local in-engine review of the model and weapons. Record test results and any outstanding limitations.
- [x] Obtain player approval before using Ranger as the art reference for the rest of the roster.

## Player decision

The player approved Ranger as the reference for movement, shoulder deformation and weapon handling on December 22, 2026. All five character acceptance checks are complete. The seven remaining contestants are tracked in #299. This approval covers Ranger and leaves the separate weapon and impact feedback under #291 and #68.

Related work includes #171, #275, #291 and #68. This character pass does not sign off the full weapon balance or combat feedback matrix.

## Local verification

- The editor build and six Unreal automation tests passed. Ranger reversed direction with all nine base weapons. Aim stayed within 0.5 degrees of the expected direction through the recoil and recovery test. The eight supported grips stayed within 1 cm of their targets. Flux uses one hand.
- The rendered review checked the actual attachments and foot travel for each weapon. All 540 frames passed the grip checks. The local H.264 review is 18 seconds at 1440 by 810 and 30 fps.
- Shoulder weight checks passed on all eight roster meshes, including 10,203 upper-body vertices on Ranger. The material graph uses 2048 by 2048 base color, roughness, normal, metallic and cavity maps. Cavity feeds ambient occlusion in linear space.
- In Foundry, bot animation ran before weapon selection, leaving a Pulse grip on Eclipse. Moving the pose update after selection fixed the mismatch. All four bots matched their equipped weapons in the repeat run, covering Eclipse, Vortex and Pulse. In a loopback listen room, host and guest both saw the remote Pulse grip through idle, forward jog, right strafe and stop. Movement rules and hit detection are unchanged.

The clip uses staged fire cues. Full projectile readability and balance remain under #291 and #68. Visual approval of the hands, armor and overall character quality is pending.

## Arc and Prism follow-up for #291 and #68

- Ranger's second staged review exercises Arc and Prism against arena surfaces with normal and reduced effects. The full effects use a ten-segment animated discharge with two forks and a rotating cyan and violet rail trail lasting 1.1 seconds. Prism emits one trail per shot across pierced targets. Stock firing intervals are 50 ms for Arc and 1,450 ms for Prism.
- Eight Unreal automation tests passed, including beam motion, fixed endpoints, lifetime, reuse and cleanup. A dedicated server and two clients verified all nine weapon switches, cooldown refusals, death and respawn. Both clients received all 19 visual paths with 60 ms simulated latency and 15 ms variance.
- With 5% packet loss added, the two clients verified 18 of 19 and 19 of 19 visual paths. Both rendered Arc and Prism. Each received eight of nine audio cues. The test allows dropped cosmetic events and checks the integrity and order of delivered batches.
- The staged review starts at the mounted barrel. Dedicated servers use the existing fallback origin. Exact remote barrel alignment, player feedback and the other weapon requirements remain open.

## Comet, Vortex and Eclipse follow-up for #291

- The Ranger review launches the three weapons from the staged barrel through the live 120 Hz simulation. The D3D12 check required a Comet bounce, at least three simultaneous Eclipse bolts and no remaining shots after each sequence. The 15-second slow-motion review passed at 1440 by 810 and 30 fps.
- Comet bounces use sparks. A detonation now plays once at the contact or fuse position, independent of how many players take splash damage. Vortex and Comet use translucent exhaust. Eclipse has rotating vanes and a translucent shell around a separate core. Primary Comet damage is 100 direct and 95 peak splash. Eclipse carries 40 charges.
- Client visuals and trail timers follow the replicated projectile ID. A regression test removed the first of three mixed shots and replaced another without changing the array size. It checked mesh identity and cleanup of the lights, geometry and exhaust.
- All nine targeted Unreal tests passed. With 60 ms simulated latency and 15 ms variance, both clients received all 20 paths. The dedicated server, owner and observer passed the nine-weapon switch, death and respawn checks.
- The packaging rules now include the projectile meshes. The later review below covers scorch marks and Comet self-damage. Packaged Windows verification remains open. The camera review uses scripted launches and does not establish exact remote barrel alignment.

## Vortex tracking correction for #291

- Reproduced visible stutter at 18% speed. Each 30 fps video interval advanced the simulation by 6 ms, short of the 8.33 ms physics step. The rocket model, exhaust and snapshot now account for the leftover fraction of a step on straight Vortex flights. The launch orientation is set immediately. Gameplay traces, hit timing, speed and damage still use the original simulation.
- Compared the same 1.1-second tracking segment in two 1440 by 810, 30 fps encodes. Tracking the median horizontal position of the red nose band showed a peak adjacent-sample displacement of 111 pixels before and 3 pixels after. Displacements above 20 pixels fell from 18 of 32 to zero. These figures describe that camera pass only.
- The D3D12 review also passed at normal speed from a fixed camera. Nine Unreal tests passed, including position checks at 30, 60, 144, 240 and 480 fps at both speeds. Both clients verified all 20 paths under simulated latency, including cleanup. This delivery check does not measure remote visual jitter.

## Ranger weapon impact comparison for #291

- Comet throws tumbling fragments and embers through a short fireburst, with a fading scorch on nearby arena geometry. Bounces retain their separate cue. Vortex produces a larger rolling fireball, scattered debris and drifting dust. The December 22 player review replaced geometric pressure rings on conventional explosions. Eclipse has a brief cyan splash and blue flash. Each round has two impact sound variations. Damage and flight rules are unchanged.
- Eleven Unreal tests passed, including surface and airburst checks, wall alignment, reduced effects, mixed material reuse and cleanup. Both clients passed all 20 gear delivery paths under simulated latency. That test checks event delivery and cleanup only.
- The D3D12 comparison stages approaches to the same Pump House floor and uses the game impact effects. The audio uses synchronized game samples. The player approved the revised effects on December 22, 2026. The OwnerBlast test passed on this build. In its DM, TDM and CTF fixtures a Comet fuse detonation cost the shooter 34 health and a Vortex floor impact cost 42. Packaged Windows verification remains open.
