# Weapon surfaces · 1.5.8

## PT117 · Character glove textures (#375)

Local development revision 9f25e2a. This pass keeps the PT92 Vortex design, the PT116 Swift pose and the roster's separate first-person hands. Each grip uses its own character's outfit material. The fitted finger rig and hardware are still shared. No weapon gained an arm. Local testing included concurrent Skyline work outside this commit.

- BuildRosterGrip.py with --native uses each actor's 2K bottom-up base color TGA. Override the source directory with --actor-textures. NativeConnected.py connects digit corners within the source island and facing, preserving palm and cropped glove hems. It restores both incident faces if a new break exceeds four texels or 30 mean RGB levels at any of seven samples. TestNativeConnected.py covers boundary contact, isolated edits, cascading repairs and malformed edges.
- The independent FBX comparison found 14,147 changed texture triangles among 56,832 contact faces across all sixteen hands. Skin weights, geometry, materials and unrelated UVs matched PT114. Signed orientation and native coverage survived. Areas stayed within 0.25 to 4 times their originals. Thirty-two face centers still miss their source landmark by over a centimeter. Unreal reloaded and verified all 32 packages. Joining texture seams reduced split vertices from 147,364 to 141,268.
- Across 71,056 same-facing digit edges, the seven-point check found 823 high-contrast edges, down from 1,390. The first attempt increased breaks across texture islands from 397 to 451. The revised pass brought those down to 298. A separate 25-point check found 911 instead of 1,472 with 33 new threshold crossings. Sharp finger patches and soft source detail remain visible in close Blender views.
- Swift on Sunlock and Cableworks matched PT116 in five poses per map with --hand-uv-only --check. Both grips retained their oriented triangles, skinning and motion. All 18 nail exits matched their ports. This recording preceded the M4A1S-only adjustment. The grip projection test counted 95 visible primary glove vertices at the peak of a 4:3 rising turn. The M4A1S lift adds 0.03 cm before scaling at full tuck and tapers out by 16:9. The repeat reached 103 or more across all 28,224 cases.
- Vortex on Spillway recorded three exits and 299 clear grip samples. The right hand starts out of view during equip. Anchor on Sunlock recorded two exits with zero measured pixel gap. Pulse on Spillway and Glacier on PumpHouse passed their grip and muzzle checks. The 111 automation tests, 49 assembly checks under three lighting setups, 1,785-package inventory and 70-row catalog check passed.
- The PT114 offline Vortex comparison script loaded an obsolete launcher. Use the corrected PT117 Blender study with Rotary.blend (78,152 body and 37,704 rotor triangles). Gameplay and launch measurements used the live rotary model. Pulse, Vortex, Anchor and Swift passed 384 movement cases on two maps at four widths. Minimum clearance was 2.01 cm at the near plane and 3.85 cm at walls.
- Full-cast live coverage, remote views, performance and renewed player approval remain open. Earlier weapon-specific approvals retain their original scope.

## PT116 · Swift grip and panel (#375)

Local development revision 4a715c3. This repair continues r03 and keeps the PT95 launch approval limited to that view. The local checkout includes concurrent Skyline work outside this checkpoint.

- SwiftMaterials116 keeps all four 2K maps, both moving fins, sockets and the character's own hands. Use Swift158.py with --space-cells and the PT115 B bake. Twelve existing lamps sit farther apart in their original recesses. Only the receiver package changed. Of 15,716 Blender vertices, 672 moved. Both status dots stayed fixed. The exporter flipped four lamp bevel diagonals with less than 0.054 degrees of normal drift. All six cells and the dot separate in the three 720p studio poses. The packed source reload verified the slides and maps.
- The Swift support pose turns the thumb along the near edge, cups the last three fingers and lowers the sleeve from the existing wrist joint. The five Sunlock pose exports matched the trial, with three reconstructed in Blender for independent review. The same distal thumb vertex went from leaning back to leaning 8.9–9.6 degrees forward in the camera. The pad center leans 6.4–7.1 degrees. In trials, increasing the screen lean toward 30–40 degrees lifted the thumb off the pad. The measured distal clearance is 0.257–0.296 cm. The ring and little fingers now sit within 0.19 cm. The ring finger moves very little relative to the palm. The patchy finger texture in close views follows shared outfit UV seams.
- SwiftSunlock116 and SwiftCableworks116 captured both triggers, haste and strafe. On each map all nine nails aligned with the selected port on the shot frame at zero measured pixel gap. Both hands cleared the body and both moving fins in all 270 samples per map. The controls were identical. Recorded poses cover one Trooper. Remote views, utility interactions, roster swaps on Swift, performance and player sign-off remain open.
- The stationary motion test used a frozen peak and recovery pair. The original whole-gauge requirement of 100 changing pixels exceeds the pixel area of this small segmented display at 540p. Swift now requires at least four changing amber pixels and at least half of each of six exposed lamp faces. Other guns retain their previous thresholds. The test clips out the buried sides and accounts for the field lens red shift. The first wide-view drop failure prompted the correction. The 720-wide direct-sun drop at 80 FOV still failed twice, and waiting longer alone did not fully correct it. Measured colors then showed the lit amber could match the bare sunlit background even while the resting lamp was clearly visible. The foreground check now accepts contrast against that background at either endpoint inside Swift's projected cells. It still requires an amber increase and a change of at least 16 levels between the two samples. Each of the six faces is checked separately. This measures response in the fixture. It does not prove optical separation during a live firefight.
- The gameplay build passed 111 automated tests, 28,224 projections and 49 assembly checks. Spillway sun and shade each passed 49 additional assembly checks and the treatment detail. The last changes after the filmed runs were confined to the editor clearance test. All 1,785 inventory packages passed. The final motion run passed 96 cases on Pump House and Spillway across four widths, three fields of view and both lighting profiles. The 576 individual lamp measurements recorded at least six responsive pixels per lamp. Minimum near-plane clearance was 2.01 cm and minimum wall clearance was 5.05 cm.

## PT115 · Swift in Relay (#375)

Local development revision a7f3d37. The desktop playtest also includes concurrent Skyline work outside this checkpoint. Swift keeps its r03 design, character grip system and prior PT95 launch-view approval. Renewed visual approval is open.

- SwiftMaterials115 uses the original source and three unchanged FBXs. The refit checks all four hashes before baking. A changed steel normal made the receiver look mottled at grazing angles. B halves the steel bump distance and keeps the directional wear, ivory enamel, teal paint and rubber ribs. Three 2K texture packages changed. The original meshes, materials and emissive map stayed installed. Staging and reload verified 32,108 LOD0 triangles. All nine live hashes matched their respective receipts.
- All nine pilot nails appeared one frame after fire. Courier now seats the visual at its selected port on the accepted tick without stepping the solver. SwiftFeedCue checks side, velocity and lifetime, including interleaved shooters. This retains the possibility of repeated ports during a firefight. The first person amber signal peaks at 2.45 red. It indicates discharge, with no claim about utility feedback.
- SwiftSunlock115 and SwiftCableworks115 used Relay key 1, both triggers, the haste key and a short strafe. The first run left the lit area. A shorter tap kept all 270 measured Sunlock samples in direct light and all 270 Cableworks samples out of it. Each final run recorded eight primary launches and one alternate, eight port changes, both visible nail sections and zero logged muzzle gap on the firing frame. Each ended at 27 loaded and 144 reserve. Both fins and both hands passed clearance. Maximum nearest hand-to-body gap was 0.237 cm. The two maps used the same fixed inputs.
- QA01 passed 111 tests, 49 assembly grip and texture checks and a separate run of 28,224 projection cases. The ten saved poses used the Trooper's hands. Studio studies use recorded poses and signal levels. They do not measure Unreal lighting. The amber cells can still merge at 720p. Check the support thumb and trigger pose with the player. Remote views, utility interactions, reduced effects and other characters need separate coverage.

## PT114 · Character grip surfaces (#375)

Local development e98c1e3. The Vortex rocket launcher stays on its approved PT92 rotary design. This repair uses the original dressed cast and each side's existing artwork. The owner grip stays independent of the weapon. Fingers and palms now follow the live character material, including the two cropped gloves. The contact rig, proximal finger guards, palm ribs, seal and team meter are shared. Lance still takes the separate forearm. This is a fitted first-person mesh and does not reproduce all the original character topology.

1. BuildRosterGrip.py with --native transferred both hands of all eight dressed actors. The first trial picked up gold on Xan's thumb and uneven glove hems. C corrected both. D still had UV samples in chart padding. E checks projected faces against the atlas boundaries. A second implementation clipped each of the 56,832 exported contact triangles against the original UVs. No uncovered area above one millionth of a squared texel per triangle and no misses in 909,312 samples. Fifty face centers landed over 1 cm from their intended source landmarks, including three over 2 cm on the left CT glove. Coverage establishes the source hand region only.
2. StageRosterGrip.ps1 rebuilt and reloaded 16 hands with independent skeletons, nine sections and full precision UVs. All 32 installed packages matched. The new section shares the character's outfit material and adds one draw section per hand. Removing the outer finger pieces saved 8,300 triangles per mesh. Recheck performance separately. Team changes, grenade hold, spectator transitions and switching from Xan to Trooper with paired Duets passed. QA02 passed 111 tests. The 1,785-package inventory and 49 assembly material and binding checks passed.
3. TestGearProjection.ps1 -AllRates initially failed when fewer reference grip vertices stayed on screen in rising poses. The worst cases needed 0.118 cm of lift on narrow M4A1S and 0.059, 0.226 and 0.412 cm on wide Reach, Pulse and Swift. The four framing adjustments interpolate by aspect. The repeat passed all 28,224 cases with at least 107 vertices in view on the reference grip. Roster swaps and skinned motion have separate checks. On PumpHouse and Spillway, 384 motion cases across four widths passed for Pulse, Glacier, Anchor and Vortex. Minimum clearance was 3.04 cm at the near plane and 1.16 cm at walls.
4. FilmReactions.ps1 recorded Pulse and Glacier on Spillway and PumpHouse, Vortex on Spillway and Anchor on Sunlock. Vortex had three launches, a 180 degree total advance and 299 clear grip samples. Both Anchor launches matched the muzzle at zero measured pixel gap. Across the two maps, Pulse had 40 projected paths and eight close suppressions, and Glacier fired twice. After the framing change both Pulse tests were repeated. The other filmed weapons were unchanged.
5. MeasureGripVisibility.py --require-contact checked 30 poses at 1280 by 720 using the posed hands, collector, action and first-person camera. After the initial reveal the character material occupied 82.84–83.57% of visible grip pixels on Vortex, 85.42–86.38% on Pulse, 80.36–81.62% on Glacier and 79.21–80.49% on Anchor. Vortex's first reveal showed only part of the supporting hand. These are depth measurements before shading, effects and HUD.

Independent review passed for a local trial. The support fingers still show some angular texture transitions in close studies. A sliver of the inner knit can show at a tight wrist bend. Original hand detail is limited by the dressed actor's atlas. The wrist and finger hardware, additional cast members in matches and player review remain open. No new surface approval, performance sign-off or release.

## PT113 · Character hand panels and follow-up hits (#375)

Local development 28ba525 and e9cd9d7. This is a rig repair using the existing dressed artwork for eight actors, with no weapon geometry or outfit redesign. Left and right panels come from each character's own hand. The earlier glove shared four generic raised strips across the back. The new surface follows the grip, uses the character's original texture and material instance, and has a leather edge over the contact mesh. The palm, thumbs and finger guards are still shared. They account for most of the visible hand in ordinary play.

1. Build with Tools/HandForge/BuildRosterGrip.py using --native, the dressed workfiles, original PT104 sleeves and Field tiles. The original body hands have joined fingers and incomplete digit weights. Keep the working grip and finger rig. Per-side landmarks select the back of the hand. Resolve overlapping surfaces in projection and keep each triangle on one source UV island. Revision G passed the coverage check but extrapolated outside the UV atlas on eleven hands. Revision I fixed the large streaks but left 30 tiny UV triangles collapsed or nearly collapsed. N passed independent FBX checks across all 19,538 panel triangles. The longest UV edge was 0.0158. No holes or double layers were detected in 565,632 sampled interior points. This sampling excludes the welt.
2. StageRosterGrip.ps1 reimported all sixteen meshes and reloaded the 32 packages. Both reports matched, including the 19 bones, eight material slots, rigid hand and cuff regions within the same Outfit section and full-precision UVs on LOD0. The installed roster folder went from 50,927,250 to 49,466,316 bytes. This measures package size only. The earlier poses, team material swaps, Lance entry, follow and return, grenade hold through a character change, release and Duet camera checks are covered in the 111 passing tests. The 49 assembly records, 1,785 package inventory and 28,224 projection checks passed. The 384 moving clearance cases on PumpHouse and Spillway covered four widths with Pulse, Glacier, Vortex and Anchor. Minimum wall clearance was 1.16 cm and minimum near-plane clearance was 3.04 cm.
3. Run FilmReactions.ps1 with -OwnerOptics -OwnerGripStudy -WeaponKey 1 -Sustain on Spillway and PumpHouse. Use ArenaDM with -Seconds 5 for Ranger, InstaFreeze with -RailCycle for Cryo. The 800 poses cleared the fixed and moving parts. Pulse logged 40 projected paths and eight close suppressions. Both Glacier launches registered. On Spillway the Vortex test recorded 299 clear samples, three exits and a 180 degree turn. On Sunlock the Trooper's Anchor recorded 270 clear samples, two same-frame releases at zero measured offset and a 40 point shield.
4. MeasureGripVisibility.py on 25 exported poses separates the sleeve and back of the hand at 1280 by 720. The left panel covered 92–100 pixels on Pulse, 81–101 on Glacier and 2–4 on Anchor. The right panel was hidden in every sampled pose. At frame 35 the right thumb alone covered 5,420 pixels on Anchor. These are depth-tested geometry counts. Vortex exports lack the section data for this comparison. Prioritize the thumb and palm next, especially the fingerless outfits. Keep the first-person grip and muzzle alignment intact.
5. The PT106 missing parent diagnostic occurred on a torso hit after limb loss. ModArena.Reaction.Finisher reproduced it on Manny. A torso has no detachment joint, so test the removed branches only if a new cut is possible. The same shot now records recoil without the diagnostic or further loss of pieces or bracing. The test passed both before and after, so check the log for execBoneIsChildOf too. The original Commando sequence has yet to be replayed.

Independent review covers the original Blender studies, exported geometry and measured movements. The wrist seam, finger designs, other poses, remote transitions, performance, actual gameplay appearance and player sign-off remain open. No new surface approval.

## PT112 · Squad Fortress Anchor (#375)

Local development 56e6a9b. This is the existing Soldier launcher. Its r01 cage, carry handle and sliding collar stay distinct from the rotary Vortex and six-load Wisp. The revised finish separates worn yellow paint, dark green panels, the brushed journal, rubber insert and amber readiness lamp. The first unbaked study showed mottling on the cap and streaks on the sleeve. Reimport preserved the 29,960 fixed and 4,320 moving triangles, UVs, normals and material assignments. The four 2048 maps have 18.958 px of minimum separation between the body and sleeve UVs. Two cameras cover 203 poses. The sleeve cleared the sampled geometry by at least 0.211 cm in the offline study.

- Run Tools/FilmReactions.ps1 -Modes Relay -WeaponKey 4 -Seconds 5 -SurfaceArena Sunlock and repeat on Cableworks. The first trial showed the rocket one frame late. The owner visual now starts on the trigger without advancing the simulation. Primary on frame 60 and moving secondary on frame 144 both left the posed tip at 0 px measured offset in both takes. The minimum projected jet span at launch was 7.765 px across the four shots. The shield gave 40 points on frame 120. The rear signal fell from 2.45 to 0.36 on frame 121. Both mesh parts reported all four 2048 maps throughout the 270 direct and 270 indirect samples. All four shots struck terrain.
- The weapon contains no arm or hand. The Trooper outfit supplies the sleeves. The animated glove fingers are still shared. The little finger crossed the heel on recoil, and the first correction drove the support thumb into the guard. The final pose cleared all 540 measurements. Ten exported poses had zero detected finger crossings. Priming a grenade skips the new support wrap.
- Run Tools/FilmRemoteGear.ps1 -Mode ANCHOR with and without -Reduced. The initial side view lost the second sample on both primary shots. Moving the test camera back and framing farther along the lane gave 3 and 4 projected frames at full effects and 5 and 5 at reduced effects. All four starts were within 0.000008 cm of the weapon and at least 271 px from the head. Each stationary two-client run ended with the target at 10 health and zero armor after two direct hits and a shield between shots. The collar moved 2.4 cm at full effects and stayed still at reduced effects. Only one full-effects flash registered. The jet check now requires visible growth and forward movement.
- The owner runs, 111 passing automated tests and 49 assembly records preceded the change to the observer camera. The wide observer runs used the revised module. The revised module passed 28,224 first-person projection checks and 96 motion cases on PumpHouse and Spillway across four widths. The minimum clearance was 3.04 cm at the near plane and 6.95 cm at walls.
- Independent Blender and measurement review found the thumb upright from the player view, soft cap scoring at 2K and a dark lower grip. Other outfits, character-specific fingers, remote strafing, flash consistency, performance, in-game appearance and player approval remain open.

## PT111 · Circuit Translocator (#375)

Local development f0eb6c3 plus c3e6502 for client floor contact and diagnostics. Finish A retains the reviewed r01 shape. The blue-green shell has wear along the fork, heel and screw seats. The interrupted cyan rim and orange compass stay with the disc when the cradle empties. The separate bake keeps the disc shadow off the empty fork. The reimport retained 21,724 fixed and 15,548 moving triangles, four 2048 maps and 18.328 px minimum chart spacing. The motion study covers 217 poses. The disc cleared 72 angles with a conservative 0.1205 cm gap.

- Run Tools/FilmReactions.ps1 -Modes Circuit -WeaponKey 12 -Seconds 5 -SurfaceArena Spillway and repeat on PumpHouse. First there was an empty frame, then a jump from 68.696 to 116.680 px in projected height. The disc now leaves the cradle on frame 60. The center gap measured 0 cm and 0 px on both maps. The span changes from 138.267 by 68.696 to 142.213 by 69.685 px. It spins 9 degrees per tick at 60 Hz, levels by frame 65, settles on frame 73 with a 0.043 cm floor gap and returns at teleport on frame 144. Camera travel was 309 and 279 cm respectively. Immediate contact also cancels the pending camera correction.
- The controller contains no anatomy. The Commando sleeve and shared animated fingers cleared the receiver and moving envelope in 540 owner samples. In ten exported poses the thumb wraps below the rear lamp without finger crossings. The index sits below the switch. Physical button depression remains unverified.
- Run Tools/FilmRemoteGear.ps1 -Mode TRANSLOCATOR with and without -Reduced. Both stationary observer runs measured the first disc within 0.000012 px of the current hub and about 156 px from the head. Previous hub displacement was at most 1.582 cm. Both measured 239.36 cm of teleport travel and 42 recovery frames. The minimum resident texture width was 256 px on both parts in the wide observer view. Neither final run required predictive floor correction. A prior run moved 4.204 cm from the previous cradle during recoil, exceeding the 4 cm limit despite alignment at release. That intermittent step remains open. A separate reduced run exposed a verifier error when prediction advanced 3.55 cm before the first draw. The check now reads the initial replication position by object and frame.
- On c3e6502 both peer presets, 111 automation tests and 49 assembly records passed. Revision f0eb6c3 covered the two owner takes, 28,224 projections, 96 moving cases at four widths and a seven-stage Circuit network check covering flight, planting, swapping away and back and teleport. Automation covered interception, blocked travel, replacement, expiry, new life and same-frame placement. A full-effects observer saw the disc center fall 1.037 cm below the floor before the landing packet. A client-only check now seats a level disc 1.5 cm above a flat floor while waiting for the server. It preserves the replicated coordinates. The regression test replays the measured crossing, puts a pawn collider in front of it, checks that a ledge skim can clear, and verifies recovery when the server corrects the height.
- Independent Blender review against r01 and Vortex PT92 found heavier wear near the screws and heel. Direct sun can wash out the far rim and the bake softens fine scratches. Telefrag, other outfits, moving shooters on remote clients, performance, in-game appearance and player approval remain open.

## PT110 · Circuit Impact Hammer (#375)

Local development revision 2ec820c. Finish C keeps the r01 piston and frame. The first bake scattered bright speckles across the impact plate. The revised normals separate shallow pitting from the polished strike marks. Compare the scoring along the shaft with the chipped yellow paint, dark rubber and heat tint. The editable study samples 73 poses. The clean reimport has 21,124 fixed and 10,408 moving triangles with four 2048 maps. Across 157 stroke positions the smallest sampled clearance was 0.145 cm.

- The selected character supplies the sleeves. The weapon has two grips and no anatomy. The initial support thumb clipped the guard and closing the grip further pushed two fingers through the post. Both hands now stay on the stationary frame while the piston cycles. The rear cuff crossed the right edge during a 4:3 fall. The corrected offset tapers out by 16:9 to retain room around the reticle.
- Run Tools/FilmReactions.ps1 -Modes Circuit -WeaponKey 10 -Seconds 5 -SurfaceArena Spillway with -Sustain or -AlternateHold. Repeat on PumpHouse. The four five-second runs completed ten primary and fourteen secondary cycles, with two primary and six secondary hits. Each of the eight marks matched its damage event. All 1,080 Commando samples cleared the grips and piston. The left sleeve opening stayed at least 185 px below the frame in 20 exported poses at 1280 by 720.
- Run Tools/FilmRemoteGear.ps1 -Mode HAMMER and repeat with -Reduced. Each stationary observer test registered one 110 and one 35 damage hit without a projectile or muzzle flash. Full effects moved the piston 7.8 cm twice. Reduced kept it still. The receiving client located the impacts within 0.07 cm of the server coordinates. The test repositioned the guest before each attack. The pressure sweep reached beyond the physical head. At the two full-effects hits the center of the face was 115.7 and 116.7 cm from the impact point. Check that extra reach in play.
- A guided Crown retained steering after a Hammer parry. The authority test reproduced this before the fix. Facing away now preserves guidance. A valid parry releases the pilot, keeps the same missile and lets it strike the original shooter even as the defender turns. This checks server state. A remote pilot's camera after a live parry still needs review.
- The 111 automation tests, 49 reference assemblies, 28,224 projections and 96 moving cases passed. Right-edge clearance reached a minimum of 40.6 px. A separate Circuit late-join and audio run covered nine starter equipment slots.
- Independent review compared the Blender studies, including a fitted pose from the owner mesh data, with r01 and the PT92 Vortex finish. One little finger still sits slightly loose. Other outfits, character-specific fingers, moving observers, performance, gameplay appearance and player sign-off remain open.

## PT109 · Circuit Minigun (#375)

Development revision d9f6288. The r01 B upper brace passes behind the motor. Reflecting the whole frame had put its lower return through the wrist. The new arch preserves the return, exposes the amber ring and clears the SC-27X stencil. Four 2048 textures separate heat-tinted tubes, graphite, chipped ochre paint and brushed steel. The fixed mount still covers three lower segments and close light reveals stipple on the shell. The clean FBX reimport has 27,264 fixed and 17,140 spinning triangles. The baked assembly cleared 72 angles with a conservative 0.111 cm radial gap. The editable motion study has 133 keys.

- Run Tools/FilmReactions.ps1 -Modes Circuit -WeaponKey 11 -Seconds 5 -SurfaceArena Spillway with -Sustain or -AlternateHold and repeat on PumpHouse. The Commando support palm originally hovered roughly 3 cm below the saddle. A closer pose penetrated it. The corrected seat cleared the hardware but showed the sleeve opening. Lowering the elbow while keeping the wrist fixed put the opening outside the frame. The weapon contains no arm geometry. Minigun now refreshes both grips on equip.
- Four five-second owner takes recorded 144 shots, 119 moving glints and 25 close suppressions. Flash gap measured 0 px at the centered six-barrel socket and glint origin error reached 0.00002 px. The minimum reticle clearance was 85.07 px. All 1,080 dressed grip samples cleared the metal and 20 left sleeve boundary samples cleared the 720p frame by at least 77.55 px.
- Tools/FilmRemoteGear.ps1 -Mode MINIGUN, repeated with -Reduced, exercises six normal and ten overdrive shots each on a stationary second client. The initial side crop missed all 16 first glints. The revised oblique camera kept all 16 centers in view in each mode. Muzzle error stayed under 0.00008 cm. Full effects showed 16 flashes and peak rotation of 294.12 and 454.55 degrees per second. Reduced suppressed flash and rotation. A separate full run reduced the peak interval from 82 to 42 ms for the preview.
- 111 automation tests, 49 assembly records, 28,224 projections and 96 moving cases passed. All 288 support hem measurements cleared the frame by at least 57 px. The Circuit late join and audio check covered the nine starter equipment slots separately. A small pre-existing cloth overlap is hidden in the calibrated view.
- Independent review compared the calibrated Blender study with r01, Vortex PT92, fitted arm geometry and measured motion. The owner tests use the shared animated fingers and the selected outfit sleeves. The trigger uses a squeeze grip. Other outfits, moving observer coverage, same-PC performance, gameplay appearance and player sign-off remain open.

## PT108 · Circuit Chorus materials, launch and grip (#375)

Local development revision 0997f31. Finish B keeps the r01 geometry and UVs. The copper collar, brushed steel fins, chipped enamel and graphite surrounds use four 2048 maps. The 4096 study sharpened macro scratches with little difference at play distance. The motion scene has 55 samples. The clean 45,752 triangle reimport cleared 72 collar angles. The right index rests behind the guard. The mint faces still lack fine interior ribbing, and the single ivory mark rotates out of view.

- Run Tools/FilmReactions.ps1 -Modes Circuit -WeaponKey 4 -Seconds 5 -SurfaceArena Spillway with -Sustain for primary or -AlternateHold for the link. Repeat on PumpHouse. Both emitters share the central muzzle. Each primary take recorded 22 alternating launches with zero measured screen gap. The two link takes recorded 74 ticks and 592 connected segments with maximum origin error 0.00003 px. Contact events include walls. Impacts consume available launches without a unique projectile ID. These staged owner tests use Commando and the director's health support.
- A death in PumpHouse exposed an early visual update during setup for body collision traces. Separating mesh allocation from presentation keeps the swept collision path and fixes the first visible step after the muzzle. At frame 96, travel fell from 72.0505 to 40.6884 cm. The next two samples measured 82.4179 and 124.6740 cm. The original 60 cm first-step limit still applies. FlightRemains passed.
- Both character gloves now wrap the fixed grips. The first fit penetrated the pad for nine frames after each release. Reduced recovery pressure cleared all 1,080 samples, including frames 200 and 213. The narrow view now keeps the receiver inside the right edge while preserving both bank signals. All 96 motion cases passed over four widths with minimum 30.01 px right margin. Also passed 111 automation tests, 49 reference assemblies and 28,224 projection cases.
- Tools/FilmRemoteGear.ps1 -Mode CHORUS with and without -Reduced measured four visible bolts and eight link ticks per preset on a stationary second-client view. Both had less than 0.00001 cm measured origin error. Full effects had four flashes and reduced had zero. Repeated full capture under lighter load to lower the peak frame interval from 54 to 28 ms. Tools/TestGear.ps1 -Circuit -LateJoin -ActionAudio passed all nine equipment slots, cleanup and starter restoration on local peers.
- Independent review covered close and play-distance Blender studies, automated evidence and the preview edit. Other outfits, moving observer coverage, comparative frame cost, final fidelity and player approval remain open.

## PT107 · Arena Flux grip and contact (#375)

Local development revision 647a32f. The second finish pass retains the r02 shape and separates the teal enamel, ivory cover, worn rim and grip ribs. The 32,076 triangle assembly has four 2048 maps. A clean reimport cleared 145 sampled bearing poses. The editable action turns through 120 degrees in 340 ms. The studio full turn illustrates an override. Stock secondary still zooms.

- Run Tools/FilmReactions.ps1 -Modes ArenaDM -WeaponKey 4 -Seconds 5 -Sustain -SurfaceArena Spillway and repeat on PumpHouse. Each 60 Hz owner take recorded seven swings, seven matching arcs and two confirmed 55 base damage contacts taking the watched player from 100 to 45 to zero. No teleport or weapon flash. The hit check now requires affirmative local contact flags at each watched hit. Independent replay rejected six corrupted cases.
- The Ranger hand belongs to the character. A calibrated side study exposed a raised thumb. After rotating the three thumb joints, all 540 rendered grip samples cleared the fixed guard and rotating wheel. The nearest hand surface stayed within 0.65 mm of the stem. Ten detailed snapshots measured 2.08 to 2.21 mm between sampled thumb tip vertices and the stem, with no detected thumb to finger crossings. These measurements show proximity. The Blender study uses studio lighting.
- Passed 111 automation checks, 49 reference assemblies, 28,224 projection cases and 96 Flux motion cases across two maps and four widths. Minimum wall clearance was 6.13 cm. Independent review covered Blender studies, code, numeric evidence and clip metadata. The eight second owner clip awaits player review. Current peer rendering, additional outfits, reduced effects, performance comparison and final fidelity remain open.

## PT106 · Circuit Duet materials and paired fire (#375)

Local 1.5.8 Development e1ca0c2, module 3DFF7547. The rotary Arena Vortex remains the PT92 benchmark. Keep the reviewed Duet r01 silhouette and one central aperture per pistol. The second finish study removed branching scratches across dark metal and reduced metal grain on the rubber. The C bake retained the worn sea-green enamel, black ribbed grip and brushed shuttle at player distance. Same 21,564 and 2,472 triangles after Blender reimport. The slide cleared 121 sampled poses with 0.1189 cm minimum clearance. The editable Blender study samples 3 cm travel in 180 ms. The trigger guard floor is still thinner than the concept.

- Run Tools/FilmReactions.ps1 -Modes Circuit -WeaponKey 1 -Seconds 5 -SurfaceArena Spillway with -Sustain for solo or -AlternateHold for paired. Give each its own tag. Repeat on PumpHouse. Each run sampled 270 lit or shaded poses with full 2K maps. The pair runs included 240 two-pistol samples each. Commando's left and right arms remain separate from the hardware. Both solo runs fired 11 primary shots with ten matching paths each. The first contacts at 40.7 and 44.3 cm fell inside the 72 cm glint exclusion. Both paired runs measured 13 paths per hand across four primary and 22 alternate shots. Maximum projected path error 0.00002 px. Flash pivot error 0 px. Minimum reticle clearance 134.58 px.
- Run Tools/FilmRemoteGear.ps1 -Mode DUET with and without -Reduced. Four taps each on a stationary listen host after a death drop. All eight registered observer paths matched the firing mount within 0.00007 cm. Four active flashes with full effects and none with reduced effects. One earlier low-effects take failed the separate-tick check when two actions arrived in frame 45. The two trace origins in that frame matched distinct right and left lips. Keep this evidence separate from the passing retest. This camera measures the mounted flash and path alignment. It can miss the traveling glint.
- The server now records a side for each accepted paired cast and sends it independently with the action and trace. The owner keeps prediction through F7 and uses an owner-only correction after rejected requests. Inputs ahead of the correction can still disagree. Use matching peers. All 111 automation tests, 49 reference assemblies, 28,224 projection cases and the two-client Tools/TestGear.ps1 -Circuit -Duet sequence passed. Rejection and lost cues were simulated in automation. The network run used loopback without imposed packet loss.
- Restored inventory coverage of 32 PT104 skinned grip and skeleton packages using their original verified stage receipt. All 1,771 packages pass. The original roster hand differences remain open. Pump House logged six missing parent bone warnings on Commando. The cause remains unverified.

Review the single and paired pistols in motion and the second client's firing view. Player approval, new surface fidelity decisions and moving peer coverage remain open. Registered path and flash geometry cannot prove rendered visibility.

## PT105 · Circuit Duet left sleeve (#375)

Development e7b515a, module 7CF59FF8. The second pistol previously mirrored the complete right rig. The mirrored weapon still points and cycles as before. Its owner now supplies a left grip and left sleeve with the correct outfit material. Apply the mirror to weapon motion, reflect grip animation relative to the left bind pose and cancel the mount reflection on the hand. Stock right fallback for a partial install was reviewed in code only.

- The 111-test run passed. DuetCamera checked Xan at 17 joints with three offset probes per joint, active and idle fingers, regrip, alternate timing, Haste, a material change and holster. CharacterGrip and the 49 single-assembly checks passed again.
- Run Tools/FilmReactions.ps1 -Modes Circuit -WeaponKey 1 -AlternateHold -Seconds 5 with an isolated stage. The Pump House owner recording checked Commando twice solo and 28 times with both pistols. All 26 paired shots alternated, four primary and 22 alternate. Each check verified the correct mesh and body material on the corresponding side. This does not measure how many sleeve pixels are visible.
- Run Tools/TestGear.ps1 -Circuit -Duet. In the separate two-client test all 13 phases passed, including the death drop, pickup, two solo and four paired shots, holster, re-equip and solo respawn. Mesh identity and material checks supplement the existing slide and cue tests. The network checks alone cannot establish final rendered visibility.

The local review combines PT104 Ranger and Cryo with PT105 Commando. No new weapon surface, muzzle or remote visual approval. The PT104 hand-design, color, performance and follow-view gaps remain open.

## PT104 · Character sleeves on conventional weapons (#375)

Development d9d77a8, module 35711652. Keep the PT103 calibrated C3 Pulse and r02 Glacier grips, the PT92 Vortex rotary launcher and the PT99 straight Lance. No new weapon or clothing design. Both forearms now come from the subject’s dressed character, retain that side’s UVs, and share the current body material instance. The stock articulated fingers and palm stay in use. The shooter’s visible support sleeve differs between Ranger and Cryo. There are no arms in these weapon assets.

1. Use Tools/HandForge/RosterSleeves.py on the eight existing dressed workfiles. Crop left and right independently. Run BuildRosterGrip.py with the Field tiles from StageGripSurfaces and the extracted sleeves. Keep the cuff seal and a compact team meter. Use finer woven UVs on the gloves. The original fingers on some body models lack independent weights, so a direct crop cannot articulate the grip. Check the sleeve boundaries, cuff weights, tangents and separate finger flex. The distal edges sit at least 0.104 cm inside the rigid wrist seal at bind. Both pieces follow the same bone.
2. Reopen the FBX files and run StageRosterGrip.ps1 in a fresh scratch project. The 16 models all reloaded with eight slots, a matching bind pose, 19 bones and the correct Outfit section. The 32 installed package hashes matched staging. The original gloves remain available during late or unsupported outfit loads.
3. ModArena.Gear.CharacterGrip checks all eight swaps, both hands’ carbine bone poses, replacement of the material instance, tactical and Field changes and loss of the outfit. The 111-test run passed. All 49 reference records passed texture and grip checks. The 602 counted bindings are the seven kit slots on 86 visible hands. The character slot is checked separately. Projection passed 28,224 cases. All 192 moving clearance cases passed across two maps and four widths. All 1,152 hem samples cleared the bottom by at least 18.17 px at a 540 px image height.
4. Repeat PT103’s four owner runs. The 800 paired samples had no weapon intersections. The 48 Pulse shots produced 40 projected paths and eight near suppressions. Both Glacier beams passed. Vortex also passed 299 grip samples and three exits in Spillway. The 20 exported poses show 8,552 to 9,879 pixels of Ranger’s left sleeve on Pulse and 3,883 to 4,283 pixels of Cryo’s on Glacier. Pulse’s right garment is below the viewport, Glacier’s has 12 to 442 visible pixels. The count uses geometric depth at 1280 × 720 and excludes HUD, shading and transparency.

Independent review passed both calibrated Blender studies for local sleeve feedback. Keep the PT103 thumb and fingertip limitations open. The hand design still differs from the roster gloves, especially fingerless and armored outfits. Duet currently mirrors right-side markings on the second pistol. Test actual team colors, follow transitions, other characters in play, network paths and performance. No new player or shipping approval.

## PT103 · Carbine and freeze rifle hand placement (#375)

Development 0c4151f, final module ED3D2BF0. The existing C3 and r02 designs and weapon packages are unchanged. PT102’s glove checks did not test hardware intersections. In the first instrumented Pump House run both hands intersected fixed hardware in all 300 Pulse and 100 Glacier samples. The moving slides were clear. Use the PT92 Vortex as the quality benchmark and its PT101 triangle checks as the basis for the new grip test.

The new right hand wraps around Pulse’s rear post inside the open D loop. Both hands follow each weapon during recoil instead of counter-rotating to face the camera. Glacier’s shallow grip allows less finger squeeze. The wrists pivot around seated palms so the ends stay outside the view. The diagnostic caught short penetrations that were absent in the five exported poses. The 4:3 drop test then exposed the right end of Glacier’s sleeve by 0.66 px. Recheck both after changes to the rig, finger pressure, camera or grip mesh.

1. Repeat the four PT102 owner runs with -OwnerGripStudy in addition to -OwnerOptics. Require a skin sample for every bore sample, a minimum 0.02 cm clearance from the fixed mesh and the moving part, plus a nearest point under 1 cm from the fixed mesh for each hand. Distance reporting saturates at 1 cm. Check the five exported poses against the camera, clock, geometry, glove UVs and glove material slots. The weapon geometry exports contain positions and faces only. Verify texture assignments separately. The final runs had 600 Pulse and 200 Glacier hand-pair samples with zero hand-to-weapon crossings. These tests do not prove that every fingertip touches its intended surface.
2. Run Tools/HandForge/MeasureGripVisibility.py on the OwnerGrip JSONs from each take. At 1280 × 720 it depth-tests two opaque hands, body and slide using triangle coverage and skin weights. The result excludes HUD and lighting. Rebuild the inspection views in Blender using the camera basis and Field material tiles. Include the opposite side and underside. Keep the unmodified dressed character as the source for outfit work.
3. Run the PT102 moving clearance matrix. All 192 cases and 768 renders passed. The 1,152 terminal ring checks across the visible poses put both cuffs at least 18.125 px below the image at 540 px height. The minimum right margin was 8.93 px. The two-client tests in PT102 remain historical. PT103 changes the owner presentation only.

The owner recording, clearance matrix and Vortex regression used E3D95F6C. Vortex passed 299 grip samples and three launches. Projection initially rejected Glacier’s support contact. We consolidated the shift into the shared palm target and checked both mirrored glove anchors within 0.05 cm. Final module ED3D2BF0 passed 110 Unreal tests, 28,224 projection checks and the 400-sample indoor rerun. All ten repeated pose exports had matching triangle indices and vertex positions at recorded precision.

Independent review passed the calibrated studies for local playtesting. Both support thumbs still point down compared with the concepts. In Glacier’s close studies the support index and little finger sit about 1 cm away, and one internal cuff seam overlaps a mixed thumb-base triangle outside the visible surface. Both use the existing Field kit. Character-specific hands, outfit UVs and materials, follow-camera and team changes, motion at additional rates, performance and final player approval remain open.

## PT102 · Pulse and Glacier (#375)

Development 70b0bc0 retains the C3 carbine and r02 freeze rifle. Pulse has worn cream bands, red enamel, an abraded loop, a darker grip and brushed grille. Glacier has a dark glass inspection window, a restrained static frost edge and a second layer that lights up and clears during discharge. The cyan slit reports recharge independently. The initial ice study had a cracked heel and repetitive branches. The revision keeps the heel clean and the bright crystals confined to the window. Both Blender rigs reopen with four packed 2048 maps. Review the unchanged mechanism travel, moving surfaces and contacts against the approved concepts and the PT92 Vortex material standard.

Run Tools/FilmReactions.ps1 with -OwnerOptics -WeaponKey 1 -Sustain -SurfaceArena Spillway, then PumpHouse. Use -Modes ArenaDM -Seconds 5 for Pulse and -Modes InstaFreeze -RailCycle for Glacier. These 1280 × 720 owner takes at 60 Hz cover sustained input, idle and recovered signals, slide travel, charge and muzzle position. In these four takes frame zero is the first frame with both texture sets resident. The probes measure vertices and signals. Check final glare, material definition, grip quality and reticle readability in motion separately.

- Pulse moved 2.198 cm. Of 48 discharges, 40 visible glints tracked the muzzle line. Six events were too short to draw and two more became too short after correction to the visible barrel. Verify the actual event and first posed range. A blanket distance exemption missed bad paths.
- Glacier moved 6 cm. Both beams started on the visible muzzle on frame 58. Require the first valid draw and correct length. The next tick can otherwise hide a bad origin. Verify that reducing effects mid-shot cancels motion and frost without resetting charge. Hide the model in a menu or with F7, fire during clean view, then reveal. A fading flash must never replay a shot.
- At 720 × 540, Pulse initially clipped the right edge by 63.59 px in a sprint. The revised pose leaves 6.42 px or more in the two maps and keeps the original placement at 16:9 and wider. Run Tools/TestGearClearance.ps1 -Maps PumpHouse,Spillway -Items Pulse,Glacier -Widths 720,960,1280,1920 -Motion. These 192 motion cases use the same poses and settings across both sites. Glacier uses a review mount here. Verify actual fire in InstaFreeze separately.

The final development module (4D28D1E6) passed 110 Unreal tests and 28,224 projection cases. A moving shooter observed from a second client produced three Pulse shots and one Glacier beam per setting. Full motion showed the 2.2 cm and 6 cm cycles. Reduced motion suppressed the cycles. This peer test checks shot origin and movement. The separate RailCharge test checks frost intensity on the remote presentation. The owner video and 768 clearance frames used the earlier module (2BC381AC), before the final hidden-view fix. Controlled sun and shade runs predate the 4:3 adjustment.

Keep player decisions open. The two conventional weapons still use separate shared glove rigs. Per-outfit matching, wider live multiplayer coverage, final fidelity, performance comparison and release approval remain outstanding. Neither weapon contains an arm or a hand.

## PT97 · Relay Frag and Detpack (#375)

Development revision 94037ce (module 17B99D23) passed 109 selected Unreal checks. All 49 assemblies passed the texture and grip collectors in Pump House, Spillway sun and Spillway shade. The 48 × 45 px region at (994,655) in the shaded 1280 × 720 views retained PT76 median luma on Veil (47), Injector (35) and Duet (45). These numbers detect the earlier black-grip problem. Vault and Vortex changed geometry. The same coordinates can cover other materials, so do not use them to approve either glove or weapon.

All 70 entries now have some gameplay evidence. Individual gaps remain, including matched concepts for legacy models, live observer views, material comparisons and player decisions. Hardware inventory and isolated checks do not replace the sign-off requirements in Weapons158.md.

The existing Frag now appears in the owner’s left glove for Anchor, Kite and Spy. Both amber slots match the flying shell. The first overlap check exposed two visible copies during one tick. Retire the local prop as soon as its pose is sampled. Ignore older same-kind releases when a newer prime is active. This changes presentation only. The server still controls the trajectory and fuse.

1. Run Tools/TestRelayOrdnance.ps1 -Grip -Capture on the Development Editor build. The staged Well match exercises G on all three roles and the held expiry on Anchor. Check the first shell against the last hand pose, orientation, FOV-corrected scale, both signals, cleared prop, return to flight, bounce, health and cleanup. The Warden uses V and X. Confirm two Courier disarms and one damaged target alongside the 5-second grate breach. The optional 150-image sequence covers the Anchor release only.
2. Run Blender in background with Tools/ArmoryForge/Atelier/CheckRelayGrip.py followed by `-- <take>/Saved/FragGrip.json --expect-faces 23168 17216 --report <take>/Fit.json`. Use the actual result. A suggested curl is not a measurement of the new pose. Anchor's first LOD0 export produced 57 intersecting triangle pairs. Reducing ring and little-finger curl to 3.5° and 7° cleared all crossings on re-export. Closest sampled clearance was 0.159 cm. The hand and finger minima ranged from 0.181 to 0.255 cm.
3. Rerun the Gear.RelayPrime and Fortress.OrdnanceEffects tests with the collector. Keep live peer timing, immediate wall strikes, other camera settings, visual motion and finish approvals open. The measurement covers one stable Anchor grip. Separate legacy art reviews still apply to Frag and Detpack.

## PT96 · Modern Strike equipment (#375)

Local a4b5ee2. In Saltworks a defender who owns the kit can see its pouch while defusing. The owner run bought through the game purchase function and used the E key to interrupt and restart. The pouch projected to the same position at four checks across both holds. Completion took five seconds and removed the pouch. The test checks visibility changes, ownership, the balance and cleanup. Other surfaces, live peer privacy, first-use loading and the player's verdict remain open.

- Run Tools/TestSaltDefuseKit.ps1 for the staged 7.2 second owner sequence. The executable module starts with 2BE94ED5. PT96's earlier automation pass recorded 109 successes and 49 collector checks. Subsequent edits corrected test timing and aim and tightened log checks.
- Run Tools/TestLobby.ps1 -Case SaltInventory and verify the final Tools/ConfirmSaltInventory.ps1 result. The permanent slots require Live. Aim along the sheds so the traces clear the short-range cutoff. The corrected run covered nine kits, 18 actions, 29 contacts, 25 glints, eight ribbons and the return to Pulse.
- Run Tools/TestLocalSession.ps1 -Mode SALTRUN -Arena Saltworks -SaltThrows -RenderSalt twice, adding -SaltMolotov on the second run. The first exercised 18 throws across open, bouncing and covered lanes. The second confirmed two fire patches and two smoke clears, with target health dropping from 100 to 76 to 28 in each round. Natural burn expiry remains separate. Both runs had one server and two distinct clients. Repeated logs and mismatched player IDs are rejected.
- Tools/TestArmoryMaterials158.ps1 matched 196 of 220 static texture references to local sources. The catalog contains 38 Rig158 sets, nine older shared tile sets and two Hero157 sets. The 24 missing sources comprise eight Hero157, 12 Salt and four Relay references. Source hashes cannot establish runtime fidelity. Three shared uses and 18 non-catalog rows still require their own checks.

John approved the PT95 muzzle views as shown for Vortex and Vault (owner and observer) and Swift (owner). The original PT92 Vortex approval remains in force. These decisions exclude other surface and family approvals.

### Same-PC comparison

The 1080p Quality raster runs on the same PC used three repeats per map. Compare median warm P95 frame times against v1.5.7. Pump House went from 9.470 to 9.769 ms (+3.2%) and Spillway from 8.953 to 8.719 ms (−2.6%). Both stayed within the 10% investigation threshold. This PT95 camera pass does not establish combat cost or packaged performance. The private Muzzles95 pack holds the two run summaries, the BFG10K owner log and the PT65 reload logs.

Eleven legacy designs still need concept work. Bloom r01 remains on hold and ten lack matching boards. The Tide retry yielded no concept. The Relay Dispenser study is a candidate pending selection. Keep existing art until the relevant concept, Blender, PBR, motion and gameplay checks pass.

## PT95 · Firing points across the roster (#375)

Local 1a6574b (editor module E4B82F4B, including the prior local Vortex changes) is the recorded gameplay pass. 6f82874 (61A5F779) changed only the Detpipe and Salt test fixtures. Both passed 108 selected Unreal tests and 49 assembly, texture and grip checks. The launcher follows the latter. No new art approvals.

- Pump House, 1280×720 at 30 Hz. Run Tools/TestLoadout.ps1 -RenderedLaunch -Arenas PumpHouse -SimulationHz 30 -WallSeconds 300 for each pack. Base passed 272 uses, Circuit 166 and CircuitAlt 111. Of those, 62, 254 and 63 projectile components respectively were paired with the firing tick and final camera. Those 379 include nine shards per Bloom primary and three rounds per Wisp grenade salvo. The 103 applicable first puffs were forward of the muzzle. Guided Crown replaces the owner camera and is excluded. Legacy receivers without a muzzle socket use the calibrated flash point.
- Tools/FilmRelayCrew.ps1 batches Precision, Launch and Fire paired Swift 5, Mender 4, Bastion 1, Anchor 1 and Incendiary 1. Across the 391 owner launches, worst measured displacement was 0.000 px at log precision and minimum estimated width 6.89 px. This measures projected component positions and size. It cannot establish visual quality.
- Tools/FilmRemoteGear.ps1 passed VORTEX, VAULT and WISP with full and reduced effects. Each setting checked three rockets, two gel rounds and nine Wisp projectiles on another client. The DM trace bases and INSTAGIB and INSTAFREEZE beam starts measured within 0.001 cm of the animated lip. A glint advances along the trace. The rail endpoints remained unchanged.
- Warden RMB converged to the mine, seated, detonated and cleaned up. Relay captured three primed hand releases. Two Salt clients passed 18 throws across open, bounce and cover lanes with 8.9 ms maximum fuse error. Only one Salt hand sample was logged. Missing hand poses, early impacts and stale arrivals retain ordinary flight.

Pending player review and additional views include other remote barrels and alternate triggers, Swift flash geometry, tight Wisp, guided Crown, independent Detpipe first-frame position, sentry pods, bots, hand releases and close cover. Keep this technical pass separate from material, animation and surface approvals.

## PT94 · Wisp launch alignment

Local trial 780012c includes the existing PT92 rotary Vortex work. Wisp retains the PT93 geometry. Use the installed ModArena 3D Studio weapon firing checks for each new weapon or firing change. Compare the first visible shell, muzzle flash and trail separately against the final animated socket from the player's camera and a second client. Record untested triggers and views separately. Preserve the authoritative aim and collision path.

The first observer test caught an old pose 5.93 cm behind recoil. The first independent camera comparison caught 26.95 px of drift on Spillway and 42.07 px on Pump House. Both corrected 300-frame owner runs passed six loose rockets, two tight rockets and three grenades with 0 px measured gap at 1280×720. Minimum projected width was 7.176 px. Full and reduced observer runs each checked six loose rockets and three grenades, all within 0.01 cm. Full effects showed a mounted primary flash and forward puff origins. The world grenade flash stayed off. Reduced effects retained the shells without smoke or flash. All 108 selected automation tests and 49 assembly checks passed. Player review, smoke readability, overlapping rounds and the remote tight pair remain open.

Use Tools/FilmReactions.ps1 with Circuit key 8, AlternateHold and SurfaceArena on both maps. It calls Tools/ConfirmWispExit.ps1. Run Tools/FilmRemoteGear.ps1 with -Mode WISP, then repeat with -Reduced. Recheck one build at a time.

## PT93 · Wisp owner and pickup

**Ready for feedback on the local owner and pickup views.** Full independent fidelity and player approval remain open. This checkout includes the separately approved PT92 Vortex work alongside a1ab358. Use the rotary launcher as a benchmark for detail and motion while preserving Wisp r01's identity.

The revised Wisp retains both grip sockets, the fixed six-sector tail and the moving knurled drum. Recessed socket liners, a machined rear lip, dark tracks and small fittings distinguish the assemblies. Localize exposed metal to the arch feet, fasteners and folds. The new support pad closes the measured palm gap from 2.9 to 0.38 cm at rest. The first attempt cut through the thumb. The revised thumb channel and finger ribs cleared all 14 posed glove checks. The support little finger still opens and the rear fingers look straight.

The packed Blender studio reopened with all six steps verified over 210 frames. The body increased from 31,080 to 45,128 triangles and the moving part remains at 15,984. The round trip cleared 360 angles. Four 2048 px maps share UV0 with a minimum 14.53 px gap and no overlapping sampled pixel centers. UV1 has six separate addresses. All nine installed packages passed recheck.

The two live 60 Hz owner takes show a six-cell spread release, a two-cell tight release and a three-cell alternate cue. The barrel and drum held all maps at 2048 through frames 30–299 on each map. The meter clears before the last index finishes. Both observers received the alternate cue. Check the actual rendered third-person drum, final settling, support fingers and narrow clipped highlight in sun next. The lamps read slightly peach in gameplay. The tests verify the accepted actions and meter. They do not independently count projectiles or attribute damage.

```powershell
./Tools/FilmReactions.ps1 -Modes Circuit -Seconds 5 -WeaponKey 8 -AlternateHold -SurfaceArena PumpHouse -Tag WispIndoor
./Tools/FilmReactions.ps1 -Modes Circuit -Seconds 5 -WeaponKey 8 -AlternateHold -SurfaceArena Spillway -Tag WispSun
./Tools/FilmCollectorGear.ps1 -Weapon Wisp
./Tools/FilmCollectorGear.ps1 -Weapon Chorus
./Tools/TestGearClearance.ps1 -Items Wisp -Maps PumpHouse,Spillway -Widths 720,960,1280,1920 -Motion
```

All 107 tests passed in each lighting setup with 49 reference views each. Wisp passed 96 motion cases across 384 frames. The isolated Pump House Quality control at 1280 × 720 recorded warm p95 of 6.287 and 6.165 ms versus 6.285 and 6.278 before installation. A cold p99 increase from 9.472 to 12.192 ms reversed on repeat. A concurrent recording skewed an earlier run. Keep capture off for benchmarking. The Arena camera route leaves Circuit combat cost open.

## PT92–93 · Circuit pickups

Independent review caught Wisp and Chorus orbiting their grips by about 39 and 43 cm. The corrected bodies and actions stay centered. Circuit separates the two flank powers from Wisp and Crown and moves Minigun clear of the central medkit on Foundry, Pump House and Spillway. The resumed PT92 exhaustion test passed 301 checks per peer, including the relocated Minigun. On PT93 each staged pickup passed 300 visible and 60 empty samples. Health and powers stayed unchanged. Death dropped Duet. Both pads refilled after 12.02 s. Cold staged approaches still show brief low resolution. Check normal movement separately.

## PT91 · Vault pickup and observer review

**Independent surface pass for Vault r01. Player review pending.** The same PT90 sculpt and four texture maps are installed. The rotating pickup now centers on the body instead of orbiting around the firing grip. The authority still grants the weapon at the same point. A new charge can begin immediately after cancellation while increases remain rate limited. The remote nozzle flashes on both accepted triggers. Reduced effects keep the charge display with no flash or collar motion.

```powershell
./Tools/FilmCollectorGear.ps1
./Tools/FilmRemoteGear.ps1 -Mode VAULT
./Tools/FilmRemoteGear.ps1 -Mode VAULT -Reduced
```

The first test places the player 1.91 m from the pad, facing Vault at 106° FOV. The first-person camera runs alone for 120 ticks. From that cold start, the body and collar held 64 px maps for 18 ticks, 512 for 21 and 1,024 for 81. Ordinary running approaches still need separate timing. The initial external capture stayed at 64 px because its lens had no streaming view. The 48° cameras now submit their own view using the same distance and FOV rules as the viewport. All 300 visible close-up samples reached 2,048 px, with 60 further samples showing removal. No forced residency was added.

The staged player picked up 24 ammo, selected Vault, died and respawned. Circuit dropped Duet, as it does for every death. Collecting it enabled dual wield. Vault returned on the original pad after 12.02 s. The edit omits the wait. The test moves the player between contact points and does not demonstrate a reach animation.

In a separate live session with one joining client, the listen host collected Vault, aimed at a wall and fired a primary followed by a five-cell alternate. The observer recorded 164 consecutive frames in full effects and 171 in reduced effects, with 1,024 px body and collar textures throughout. Both received the count and release states. Full effects showed two bore flashes and two 60° turns. Replay the PT89 owner tests for direct hits, partial release and both lighting environments.

The independent reviewer compared the PT90 Blender detail and grip, r01, the PT91 owner captures, player camera, pickup close-ups and remote motion. The worn cheek and gel read at play size. The brass remains cooler indoors and the rubber relief is lighter than the reference. Track the brief cold-start blur separately. This pass covers Vault only. Duet has its own finish review.

## PT90 · Vault casing and light

The revised grip has a sloping thumb support. A thin gasket separates the worn side panel from the graphite housing. The clean Blender reimport measured 19,340 body and 5,712 action triangles. Both UV channels survived, with a 19.16 px atlas gap and five meter sectors. Across eight simulated hand poses the right thumb sat 0.084–0.106 cm from the support. The collar cleared by at least 0.253 cm through a complete turn.

Repeat the three PT89 owner captures and motion sweep below. At the second primary launch the smaller lamp (9 cd, 125 cm radius) reduced clipping in the central 120 × 120 pixels from 2,775 to 1,107. The inner 40 × 40 count fell from 1,028 to 437. The nearest impact stayed close to 10% in the wider region and three direct hits still dealt 96 HP. All clipping counts here and for PT89 use the original 60 Hz first-person MP4. Compression changes counts in the phone copies.

Run `./Tools/TestGear.ps1 -Circuit -LateJoin -ActionAudio` on clean loopback. The late observer joined on Wisp. Both observers saw the equipped Vault component after the owner respawned and picked it up again. Across the nine starting slots, nine accepted actions and nine cooldown refusals produced nine owner and nine observer cues.

The owner view shows a clearer cheek edge in Pump House, with a cooler brass tint than r01. Check sun reflections over the bead layer and the nearly plain rubber at the rear. Review dropped, pickup and third-person motion in the renderer before full surface approval.

## PT85–89 · Vault in a live Circuit match

Use Vault r01 as the target. Check the grip silhouette and worn brass against the reservoir at normal first-person distance. The metal now has directional brushing, local tarnish and polished fasteners. The glass has softer highlights over the beads. The brass still reads cooler under Pump House lighting. The flat cheek and the shelf over the firing hand need another pass.

Run these owner tests with normal HUD, effects preset 1, stable view off and reduced effects off. The comparison used D3D12 SM6 at 1280 × 720 with world FOV 106 and first-person FOV 74.

```powershell
./Tools/FilmReactions.ps1 -Modes Circuit -WeaponKey 3 -AlternateHold -Seconds 5 -SurfaceArena Spillway -Tag day
./Tools/FilmReactions.ps1 -Modes Circuit -WeaponKey 3 -AlternateHold -Seconds 5 -SurfaceArena PumpHouse -Tag indoor
./Tools/FilmReactions.ps1 -Modes Circuit -WeaponKey 3 -Sustain -Seconds 5 -Tag primary
./Tools/TestGearClearance.ps1 -Maps PumpHouse -Widths 720,960,1280,1920 -Items Vault -Motion
```

PT89 recorded 255 settled samples in direct light and 255 indoors with all four maps resident. Each take fired five cells at frame 114 and three at 230. Ammo went from 24 to 21 to 19 and the collar advanced 60° per release. The phone edit starts after equip. Check the full take for streaming on the initial switch.

Track damage by firing life, cast and child. Spillway recorded one delayed 14 HP field hit on the watched player. Exclude a separate 29 HP wound. Two delayed field hits indoors dealt 14 and 17 HP to a different player. Three of eight primary shots hit the watched player directly for 32 HP each.

Using the PT84 clipping metric, the nearest direct hit peaked at 11,376 of 14,400 pixels in PT87. Compact gel arcs brought that down to 1,460 in PT89. One sample at the second launch reached 2,775 before impact. Check muzzle lighting separately. The initial retirement test advanced past the guaranteed first draw. The revised test simulated 16 ticks at 60 Hz and passed with the other 104 tests.

PT89 passed all 48 motion cases with a minimum 13.36 px right margin after correcting the 4∶3 and 16∶9 sprint failures. The independent review covered the owner view and compact edit. Check the updated pickup, drop and observer equipment before requesting full surface approval.

## PT82–84 · Remote fire and Circuit Vault

### What another player sees

Run `./Tools/FilmRemoteGear.ps1 -Mode INSTAGIB` and repeat with `-Reduced`. Also run both settings for `INSTAFREEZE` and `DM`. In each case a listen host fires into a wall while a joined client records the mounted weapon and receives the actual firing event. Compare the first drawn beam with the received endpoint and the matching shooter's current hand, life and muzzle. The PT81 owner captures cannot make that comparison.

PT82 exposed a 65 cm difference between the transmitted fallback and the visible Lance jaw. Starting the cosmetic beam on the jaw put it within 0.042 cm but left a one-tick error under recoil. PT83 moved the observer's update after the mounted parts. All four rail runs measured less than 0.001 cm at the muzzle and against the transmitted endpoint. This changes the cosmetic start only. The reduced beam still tapers to a small tip that can look disconnected from some angles.

PT83 recorded 120 consecutive observer frames per run across six stationary loopback trials. In full effects the Lance jaw moved 1.4 cm and Glacier retracted 6 cm. Both returned to rest. The indicators still cycled with mechanical travel suppressed in reduced effects. Pulse showed three short flashes for three shots in full effects and none for three shots with reduced effects. Check moving shooters, late joins, uninterrupted fire and dedicated clients separately. These clips do not establish a performance budget or settle the material comparison.

### Vault under fire

Repeat `./Tools/FilmReactions.ps1 -Modes Circuit -WeaponKey 3 -AlternateHold -Seconds 5`. Compare the automatic five-cell volley with a three-cell manual release. Look at the reservoir before firing, target visibility as each round leaves, the charge meter during pickups and the trigger label.

PT83 kept the r01 silhouette and 25,300 triangles. The reservoir now has a meniscus, suspended beads and worn borders. Nine installed packages matched their bake record. The clean reimport retained both UV channels and the five charge sectors. In play the projectile filled the aim area with a bright angular shape. The pickup message also crossed the meter and a partial alternate release showed the primary trigger.

PT84 uses rounded gel lobes, scales their appearance with distance from the camera and suppresses light and drips close to the viewer. Pickup notices share the weapon panel. Charged releases show ALT for all five levels. Projectile simulation, damage and ammo rules are unchanged.

The PT84 Pump House take (Circuit, Foundry profile) accepted exactly two shots at frames 114 and 230. Ammo went from 24 to 21 to 19. Independent measurements found the notice inside the panel and both ALT labels visible. In the central 120 × 120 pixels of each edited release, count near-white pixels (R > 238, G > 238, B > 224). The peaks dropped from 11,409 and 11,290 pixels to 1,110 and 74 respectively. The take recorded zero hits. Repeat against a player for impact and shard feedback.

Sun and shade reference captures verified the material bindings. Live bright and dim motion comparisons remain open. Check the loose fingers around the grips, brass surface detail, sun glint over the beads and initial texture streaming. The short edit starts after the initial switch. Use the full take to inspect that transition.

## PT81 · 325234a · Glacier in InstaFreeze

**Owner review passed for the slide, indicator and enamel changes. Full fidelity and player review remain open.** Use the PT79 commands below with new tags. Compare the two 100-frame cycles at normal speed. For contact feedback, the separate five-second Foundry run contains two owner freezes in successive rounds.

| Finding | Change and repeatable check | Remaining work |
| --- | --- | --- |
| The rear deck hid the slide, and the indicator looked like a short diamond. | PT80 raised the leading cap and centered a 7.7 × 0.6 cm slit. The tongue still retracts under the roof. A clean Blender reload checked the two swept volumes and sampled all 61 positions over 6 cm. The 12,212 body and 860 action triangles retain 11.82 px between mesh islands at 2048. | Check the lower edge of the wrist and the small opening under the heel of the palm during interruptions. Both hands stayed on the weapon through the tested cycle. |
| The sunlit enamel looked uniform even with all maps resident. | PT81 kept the mesh and UVs, darkened the ivory, exposed primer and placed grime around the three vent contours. Compare the cheek at frame 45 of each live take at 1280 × 720. In Spillway mean luma fell from 234 to 221 and its standard deviation rose from 0.5 to 4.4. In Pump House the same readings changed from 211 to 186 and 2.4 to 7.9. | The silver rim and cool gray gloves still read lighter than the r02 gunmetal and charcoal leather. Small chips are subtle on a phone. Compare the glove and steel independently before changing the exposure. |
| A second local camera showed a floating Lance trail and a Glacier beam above its bore. | The test saw the owner's first-person trail alongside the world mesh. The Pulse trial also stopped before its first shot. Removed the experimental camera and its extra local cue before PT81. | A second client must view the remote hand and muzzle on the first visible shot. Match that client's received event, shooter and life. Check normal and reduced effects, Pulse flash and tracer separately, Lance moving jaws and Glacier fixed lip. Do not infer remote alignment from local images or network counters. |

The PT81 owner tests verified 68 consecutive rail samples in direct sunlight and 68 indoors for each weapon. Each primary shot at frame 58 missed and recovered. Lance traveled 1.4 cm and Glacier traveled 6 cm. The two longer Pulse takes logged one accepted shot outdoors and three indoors. Sustained input alone does not establish a clean uninterrupted burst. In Foundry the two owner freezes occurred at frames 131 and 273. The earlier freeze at 101 belonged to a bot. The separate Instagib run recorded a Lance shatter at frame 257.

Keep the shared Knot r01 board and Blender reimport linked to the Relay Spy. Verify Spy materials independently during disguise and reveal. The next Circuit material comparisons prioritize Vault liquid depth, both Duet grips, Chorus fins and Wisp loaded sectors. Preserve the charge UVs and review unloaded and loaded states separately.

### PT81 regression checks

Pump House and both Spillway light fixtures passed texture and grip checks for all 49 assemblies. A pickup in the distance lines up with the front of Pulse and Lance in the sun fixture. Use the other two angles to distinguish the shapes. Across 72 moving cases and 28,224 projection checks the lowest Glacier slit point reached 617.74 on a 720 px reference frame. The HUD limit is 624.

Run `./Tools/TestFreezeGear.ps1 -Modes INSTAFREEZE -Render -Motion` to repeat the dedicated server check. All three local D3D12 clients kept Glacier through freeze and rescue, cleared it for results and restored it after travel. Each reported zero attachment error over 273 moving frames. This measures equipment transforms. It leaves the beam comparison open.

## PT79 · 97b12cc · rail charge, panel wear and close impacts

The paired tests now check both rail modes in live play. Their primary input commits as a heavy shot. A second player view or a detached pickup needs its own evidence. Keep the independent fidelity and surface approvals open.

| Weapon | Verified in the owner view | Next visual check |
| --- | --- | --- |
| Lance | A single private straight arm, four resident 4096 px body maps and a 53° weapon FOV. The jaws travel 1.4 cm. The two charge indicators darken on discharge as both their glow and reflective backing change. | The small front segments still merge on a phone. Check the cuff at wider aspect ratios and compare the observer and owner timing. |
| Glacier | Four resident 2048 px body maps, two hands and a 76° weapon FOV. The 6 cm slide returns as the rear indicator brightens. Three ivory top panels have directional wear and deposits at their actual joints. The 12,616 triangles, UV layout and 11.72 px spacing between meshes are unchanged. | The rear light looks diamond-shaped. Bring it closer to the narrow slit in r02. Deepen the contact shadow where the moving plate meets its rails, especially in direct sunlight. |
| Pulse | The amber meter and the slide respond together. Inspect the rear grip and cream band through the whole burst. | Check contact wear against C3, plus the muzzle and remote cue in reduced effects. |
| Vortex | A local camera excludes debris that would cut through the first-person model. The physics body continues to move and the target camera can still see fragments. | Look for popping at the boundary during fast strafes. Check incidental spray without a severed part and other rigs. |
| Eclipse | Shorten the bright light's reach at close range. Keep the flare ahead of a wall and outside the projected grip where space allows. | The 34 cm head-on case has little clearance. Inspect oblique impacts and movement against a wall. |

### Reproduce the PT79 pilot checks

Run each rail mode on Spillway and PumpHouse. Substitute a unique tag per run. The single-cycle fixture records 100 frames at 60 Hz and samples frames 32–99 in one life and one round. It uses the mode's own weapon. It never grants inventory or selects a different slot in the rail tests. Instagib retains the health boost from the reaction fixture. InstaFreeze uses normal health. The normal five-second ArenaDM comparison below still applies to Pulse, Vortex and Eclipse.

```powershell
./Tools/FilmReactions.ps1 -Modes Instagib -WeaponKey 1 -RailCycle -Sustain -SurfaceArena Spillway -Tag lanceDay
./Tools/FilmReactions.ps1 -Modes InstaFreeze -WeaponKey 1 -RailCycle -Sustain -SurfaceArena PumpHouse -Tag glacierIndoor
./Tools/FilmReactions.ps1 -Modes InstaFreeze,Instagib -Seconds 5 -Tag foundryContact
```

The same-round clips show the draw, one accepted shot at frame 58 and the full recovery. The shots missed. Separate Foundry matches showed two owner freezes and a Lance kill after respawn. Keep the contact evidence separate from the two lighting samples. The standard Foundry fixture can grant inventory and reposition the shooter. Its side camera follows the opponent.

## PT78 · d593345 · close shots in Arena deathmatch

PT77 exposed three problems once the player fired at a target within arm's reach. Recheck at gameplay speed and against the bright and dim owner captures. The first PT78 round used QA01. QA02 added the stationary grenade exception and its regression test. Use the final QA02 recordings for the checklist.

| Weapon | Correction | What remains |
| --- | --- | --- |
| Vortex | A rising flame could slice the fingers off the rendered hand. Move the flame along its camera ray when it approaches the eye, preserving angular size within a 3× cap. Limit the move at a close wall. | Very close enemy debris can cross the receiver for a few frames. Inspect the first hit in each arena. This is separate from the fire surface. |
| Comet | Scale the projectile and its light into view as they leave the eye. The stationary fallback for a missing Salt grenade prop stays visible before its first tick. | Verify observer launches and wall bounces. Check the bore liner when the drum indexes. |
| Eclipse | Scale nearby ion flares with distance while leaving the hit at the collision point. The effect reaches full size at 2.4 m. | A blue highlight can briefly obscure glove detail. Watch the aim point during the first hit and compare the later burst at range. |

QA02 passed 103 tests with no test warnings and checked 49 reference captures, including 602 glove bindings. These presentation changes leave projectile simulation, damage and impulse unchanged. Keep all surface approvals open.

## PT77 · 80358c1 · six Arena finishes

Each assembly has four 2048 px maps for base color, occlusion/roughness/metalness, tangent normal and emission. Inspect the installed action as well as the body. Arc and Prism also carry a second set of UVs for the glass. This keeps the moving needle and changing charge signal independent of the surface bake.

| Weapon | Minimum UV spacing between meshes at 2048 px | What to look for during play |
| --- | ---: | --- |
| Prism | 18.65 px | Check the transmission gradient across the four cyan panes, the separate bright rails, indigo shoulders and yellow enamel in direct sunlight. |
| Arc | 18.98 px | Look for the dark seat around the curved meter glass. The brass, cobalt enamel and nickel terminals should catch light differently as the gauge moves. |
| Flux | 18.72 px | Inspect the polished wheel tread and dark bearing recess against the ivory case. Foundry registered three contacts at frames 70, 100 and 290. This melee fixture repositions the player. Both lighting checks remain open. |
| Comet | 19.11 px | Follow the enamel around the rotating lobes. The offset grain should keep scratches from repeating at each step. Check the steel at the joints. |
| Vortex | 19.21 px | Use the second bake. Compare the worn orange shell with dark blued hardware, pale bands and the titanium return. Inspect the rear hoop against a bright sky. |
| Eclipse | 18.78 px | Follow the curved shell from shadow into direct light. Check for repeating scratches across the bands and loss of detail under the ion flare. |

The installed set passed the 1,733-package source inventory. QA02 passed 103 automation tests. QA02, SunB and ShadeB each validated 49 assemblies, 86 visible gloves and 602 hand bindings. The 72 Pump House motion cases covered 288 frames at 1280×540. Minimum clearance measured 1.28 cm at the near plane and 0.33 cm at walls. Projection checks passed 28,224 cases before the final Vortex finish revision. Its geometry stayed unchanged.

### Reproduce the lighting comparison

Use the Development Editor in game mode. Run the following twice per ranged weapon, replacing Spillway with PumpHouse on the second run and using a unique tag. Keys 5–9 select Comet, Vortex, Arc, Prism and Eclipse respectively.

```powershell
./Tools/FilmReactions.ps1 -Modes ArenaDM -WeaponKey 8 -Sustain -Seconds 5 -SurfaceArena Spillway -Tag daylight8
```

These are scripted Arena deathmatches with inventory granted and health replenished. They use normal field exposure and HUD, standard effects, D3D12, 1280×720, 60 Hz and 106° world / 76° weapon FOV. Check the actual shots in the log. In frames 45–299 inclusive require the correct mesh, four complete body maps, both hands and 255 direct-sun samples outdoors or zero indoors. Reject a scripted teleport, extra shot or wrong life. Keep the log with the full owner view and detail crops. The side camera follows the target with separate exposure and cannot establish the shooter's observer view.

Arc and Prism have PT77 owner records for both lighting conditions. The other three ranged weapons returned for close-impact fixes. All five still need third-person and applicable pickup, drop and deployed views, reduced effects, performance checks, independent fidelity review and player approval. Treat the lighting records as owner evidence only.

## PT74–76 history

## PT76 · ab21676 · material and lighting pass

Pulse C3 and Glacier r02 retain their approved design directions. This revision changes the baked surface response, the shared hands and the first-person light. It does not approve either weapon or the 47 others. Use QA02, SunB and ShadeB for the revised captures. The earlier PT76 captures document the failures that prompted the second pass.

| Part | What changed | What to inspect next |
| --- | --- | --- |
| Pulse C3 | Worn enamel and cream bands, exposed primer and brushed grip loop. The enamel repeats over 16 cm and steel over 18 cm. Body and action charts measured 18.68 px apart. | Check highlights across the rear shoulder, the meter and the loop in motion during charge and recovery. |
| Glacier r02 | Warm ivory plates, darker rear face and brushed rim. The roof uses a 23 cm pattern with edge wear. A separate 34 cm pattern keeps the solid cheek free of a false joint and repeated chips. Body and slide measured 11.72 px apart. | Direct sun still flattens the upper plates. Verify frost detail and the heel signal through a whole cycle from the player's view. |
| Field and Tactical | Replaced seven component materials per hand using six 256 px grain and normal tiles from the weave and leather plates. Reduced the twill contrast and height after the first review. Relay Spy keeps Field gloves with the shared knife. | Look for diagonal stretching at the thumb, finger contact and cuff compression. Include priming, dual wield and reloads. |

Both Blender bakes use four 2048 px maps for color, packed occlusion/roughness/metalness, normal and emission. See [surface sources](../Tools/ArmoryForge/Atelier/SurfaceDetail158.py), [glove staging](../Tools/HandForge/README.md), [weapon inventory](../Docs/Art/Armory.csv) and [hand inventory](../Docs/Art/Tactical158.csv). The independent studio review found a false line across Glacier's cheek. After the second bake the reviewer confirmed it was gone.

**Lighting discovery.** The first Spillway comparison showed fully resident textures on black grips. Some weapon lights still used world offsets while the camera scaled and projected the meshes. All local fills now use the first-person transform. In the same shaded 48 × 45 px hand region at (994,655), median eight-bit luma rose from 0 to 47 on Veil and 0 to 35 on Injector. Duet, already projected, changed from 43 to 45. These measurements test lost shadow detail only.

Each controlled 1280 × 720 run checked 49 weapon images, resident texture counts and widths, 86 visible hands and 602 slot bindings. Lance has a dedicated arm. Both Spillway runs also checked 50 camera and sunlight records, including treatment. The practice fixture uses a cosmetic shot cue. These results leave both live lighting fields, independent fidelity and player approval open.

**All 48 catalog weapons below remain open.** Lance has a separate review. The historical audit compares the other 48 of 49 PT74 Pump House QA01 first-person stills at 1280×720 with the original industrial and desert references and the candidate views identified in [Weapons158.csv](Weapons158.csv). Each name maps to its `CurrentMesh` PNG. See [the review requirements](Weapons158.md) for the evidence still needed.

## PT75 QA02 change since PT74

Compared all 48 matching 1280×720 views. Before capture, [the rig](../Source/ModArena/ArenaArmoryFilm.cpp) logged `incomplete=0` for every weapon’s sampled Atelier textures. Minimum resident width was 2048 px for the 37 revised weapons plus BFG10K and Bloom, and 512 px for the nine using shared surfaces. The check caps its requirement at each map’s native width.

**Vault’s bubble rings and shell chips are visible again.** Its four maps reached 2048 px before capture. Glacier’s frost edge, Knot’s grip weave, Wrench’s knurling and Tide’s butt pad grain also read more clearly. Pulse changed little. Its black rear bend, Prism’s nearly white panes and Reach’s flat violet lens still need work. Eclipse now shows conspicuous branching scratches across the curved shell.

The PT74 tables below remain the historical baseline. Recheck Vault during real equip and charging before changing the gel bake. **All 48 texture targets remain open** for comparison with the references in bright and dim gameplay.

## PT74 priorities

1. **Pulse and Glacier after Lance.** Recover the material transitions in C3 and r02 at normal play size. Match the gloved hands too. Across these views, smooth blue-gray fingers and wrist panels have little of the references’ fabric weave, seam relief and compressed folds. Check those surfaces separately under the same light as the receivers.
2. **Trace one known loss before rebaking a batch.** Vault’s baked studio view shows bubble rings and chips. The QA tank looks almost solid green. The PT74 log records equip at 15:59:25.940 and capture at 15:59:26.083, only 143 ms later. Repeat immediately and after texture streaming settles at identical pose and exposure. Check resident mip levels, material overrides, UVs and the base color, roughness and emissive channels separately. The cause is unresolved.
3. **Use Fold and Arc as contrasting checks.** Can the player distinguish worn ceramic from graphite, and tarnished metal from a painted dial? Compare the same parts with motion stopped and during play. Avoid spreading the same speckle mask across unrelated surfaces.

The 37 revised weapons below have four 2048² source maps each. SHA-256 checks matched the source PNGs and current packages to the corresponding staging receipts, including Glacier R3 and the later Chorus polish. Their Hero material packages name the maps. [The bake](../Tools/ArmoryForge/Atelier/HeroWeapons157.py) provides color, packed occlusion/roughness/metallic, normals and emission. [The importer](../Tools/ArmoryForge/Atelier/ImportRig158.py) also assigns separate signal materials. This checks provenance. Judge fidelity by the visible finish after import and in both lighting conditions.

## Revised weapons

Each row states what is visible in PT74 and the next texture change or check. Compare with r01 unless another revision is given. Preserve functional markings and test them under real game input.

### Arena and beam modes

| Weapon | Visible gap | Next work |
|---|---|---|
| Pulse C3 | Red shoulders shine broadly. Sparse flecks leave the rear bend nearly black. | Break up enamel gloss along the cream bands. Expose brushed steel on the bend and grime around cassette screws. |
| Glacier r02 | Pale scales blend together. Little frost reads along the blue window. Heel light appears diamond-shaped. | Restore scale seam shadows, scuffed dark bevels and a bright irregular frost edge. Check slit shape separately against the corridor view. |
| Flux r02 | Name and wheel read. The pale spine looks uniformly clean. | Abrade exposed corners, darken the hub recess and polish the rotating rim selectively. |
| Comet | Broad red lobes and spine have soft, similar highlights. | Add rubbed tracks around drum seats, steel ring grain and paint chips beside the index stripe. |
| Arc | The yellow bezel and white gauge face look flat beside a readable needle. | Patinate the screw wells, brush the bezel, shade the glass rim and keep tick marks sharp. |
| Eclipse | Broad blue gloss obscures the scalloped drum against the violet shell. | Separate ceramic sheen, dark insulation and polished scallop lips. Weather the amber collar at the joint. |
| Prism r02 | Four panes read nearly white. White flecks cover the blue flank. | Recover cyan facet depth and concentrate abrasion at rail edges and the yellow saddle. |
| Vortex r02 | Orange plate, silver collar and dark pads read as smooth bands. | Score the sliding tracks, abrade vent lips and give the rear buffers a matte grain. |
| Rime | Blue fins blend with the chamber. Rear bars dominate. | Build layered condensation along the chamber, brushed fin edges and a darker moving seam. |
| Surge | Chevrons stand out while the purple case and drum look nearly black. | Recover plum highlights and separate the four winding bands with dark grooves and a worn index mark. |

### Circuit

| Weapon | Visible gap | Next work |
|---|---|---|
| Wisp | White flecks scatter across the red shell. Drum rings merge in shade. | Localize chips to handle mounts and give the brass indexing blocks worn contact faces. |
| Duet | Rounded teal slide reads as glossy plastic around two bright dots. | Break the gloss at the shoulders, expose the slide track and separate grip grain from steel. |
| Vault | The smooth lime tank loses the reference’s suspended bubbles. | Trace the [gel pattern](../Tools/ArmoryForge/Atelier/Vault158.py) through the live material. Restore liquid depth, glass highlights and tarnished bands. |
| ImpactHammer | Yellow bolt panel and strike ring look freshly finished. | Score the piston lengthwise, pit the hammer rim and chip the cover around fasteners. |
| Minigun | Dark frame dominates. Shroud vents have little relief. | Separate stationary rail, worn yellow shroud and heat-tinted rotating barrel steel by roughness. |
| Chorus | Maroon shell and rear black cap carry smooth highlights. | Add brushed fin faces, rubbed copper ring edges and recess shading at the paired emitters. |
| Translocator | Disc face looks almost blank beyond the arrow. | Reinforce recessed indexing marks and the worn metal lip against the teal cradle. Check the same disc deployed. |

### Modern Strike

| Weapon | Visible gap | Next work |
|---|---|---|
| Deagle | Silver slide reads as one gray plane. Brass insert is subdued. | Add directional machining, worn slide corners and a brighter brushed insert. |
| Knot | Blade appears dark except for a thin highlight. Cord reads as bands. | Separate the sharpened grind from the flats. Give cord turns a twisted fiber normal. |
| M4A1S | Magazine, receiver and stock merge in deep shadow. | Separate phosphate metal, rubbed magazine ribs and olive polymer. Keep the selector visible. |
| Reach | Scope face is solid violet. Cheek rest blends into the stock. | Add a coated-glass gradient and a soft, grained cheek pad with a compressed edge. |
| Chime | Bright cross dominates a dark side with faint orange marks. | Restore orange inlay contrast and wear on the hinge, cover seam and magazine mouth. |
| Veil | Recall symbol stands out against a nearly featureless black slide. | Brush slide flats, deepen serrations and stipple the backplate around the signal. |
| Fold | Smooth brown stock lacks the worn sienna ceramic finish. | Expose graphite along cheek edges, scuff the brass fittings and rub ochre pump ridges. |
| Skip | Narrow top glare and a black side obscure receiver divisions. | Give the cover satin grain, polish the feed opening and separate the stock heel from rubber. |

### Relay

| Weapon | Visible gap | Next work |
|---|---|---|
| Weaver | Gauge plate reads, while rear housing and rotor ribs merge. | Brush vane faces, wear the handle mounts and separate faceplate enamel from dark cast metal. |
| Wrench | Red handle and gray jaws look clean and smooth. | Polish tooth tips, darken screw grooves and chip enamel where the grip meets the shank. |
| Flamethrower | Cream casing and black upper cover lack pronounced heat wear. | Graduate heat tint from the nozzle collar and streak vent edges while keeping the pilot clear. |
| Incendiary | Upper tank stripes read. Lower tank and frame are hard to separate. | Give both cylinders distinct rubbed bands, dark seals and worn vent lips. Check lower exposure from the side. |
| Injector | Bright tube sections flatten into pale blocks above plain ivory. | Recover fluid depth, steel plunger scoring and a dark seal around each band. Compare with the Medic tool board. |
| Mender | Mint tubes and luminous ring dominate the pale flank. | Shade glass edges and both slide seats. Weather the orange stripe and central throat rim. |
| Bastion | Orange shell looks uniformly brown beside the segmented gauge. | Recover safety orange at the crown, darken recesses and polish drum contact strips. |
| RailPistol | Red cover reads smoothly. Copper turns lose separation. | Abrade vent lips and alternate bright copper crowns with dark insulation in the troughs. |
| Kite | Amber window reads as a flat panel. The side triangle is dark. | Layer a coated reflection over the scale, retain legible ticks and restore the red inlay. |
| Swift r03 | Pale forebody and mint trim have similar values. Rear housing reads black. | Reinstate the diagonal color break and scuff the sliding tab rails and indicator surround. |
| Anchor | Dark tube and collar have little surface separation. | Brush the collar circumferentially, score the sliding sleeve and wear the yellow handle edges. |
| Tranquilizer | Teal shutters read as one glossy cylinder behind a bright mask. | Alternate satin teal slats and dark guide rails. Wear the ivory edges without brightening the mask. |

## Earlier builds awaiting matched designs

Bloom r01 is on hold. The other ten lack matched boards in the tracker. These are observations and proposed texture targets for the existing models. Resolve the design first. BFG10K and Bloom reference earlier Hero instances. The other nine reference shared surface materials.

| Weapon | PT74 observation and proposed work |
|---|---|
| BFG10K | Green spill and a large blank rear plate dominate. Separate the shutter tracks, heat-darkened rim and fastener wear. |
| Nova | Bronze shoulders and black collar share a glossy finish. Separate oxidized covers from directional barrel wear. |
| Tide | Broad gray butt and glossy red receiver have little contact wear. Add a rubber grain and rubbed cycling tracks. |
| Bloom | Smooth yellow box and blank plate overwhelm the breech. Chip panel corners and expose brushed steel at the opening. |
| Crown | Brown shell and dark textured stock obscure the cradle. Use distinct casing and seat finishes. |
| Loop | Magenta shine bridges disc and frame. Isolate the polished rim from a rough, dark cradle. |
| Nexus | Flat blue optic and bright shell compete. Give the lens depth and break up the receiver gloss. |
| Needle | Optic reads as a blue disc above dark components. Add lens coating, worn bolt faces and matte barrel grain. |
| Wave | Broad stock inset reads nearly black. Recover lengthwise wood grain and distinguish steel from the textured pad. |
| Spark | Two dots and a thin highlight define most of the dark slide. Restore machining and chamber edge wear. |
| SaltPrism | Uniform blue optic and dark stock resemble Needle. Differentiate scope coating, barrel finish and stock grain. |

**Separate views still required.** The single Duet view cannot establish paired finish or handedness. Tide and Knot need their own Relay checks alongside Arena and Modern Strike. Equipment, interactions and the offhand grapple are outside this catalog capture set.

## Lance PT98 and PT99 · 26 December 2026

PT98 fa733c4 replaced flat coil lights with separated curved copper windings. The emission test rejected the earlier double conversion. The final 4K color and emission maps preserve the expected values after decoding. The PT98 standalone cloth piece is now a private fit reference.

PT99 c9d4b91 removes that mesh and its material from Content. The pickup and third-person weapon carry hardware only. The first-person arm is an extract of the character currently wearing the gun. It follows the same live outfit material, including team changes. The eight roster models use individual UVs and geometry. The right forearm stays seated from first reveal through firing, menus and respawn. The separate hand and insertion gesture were rejected.

- All eight FBX reloads matched. The receiver concealed the wrist edge in 1,748 stable camera checks and 8,740 additional sight lines. No self or receiver intersections were detected.
- Inventory checked 1,739 packages. Unreal reported 109 successful entries including eight outfit and material changes. PerspectiveFilm, StableFrames and Fortress.Workshop have separate runners. Projection passed 28,224 cases. Pump House and Spillway clearance passed 96 cases over 384 frames, with minima of 1.76 cm at the near plane and 1.12 cm at walls.
- Both controlled light runs recorded Ranger with five resident 2K maps. Live Instagib used Cryo on both maps. The stationary owner fired on frame 58 of each 100-frame take. Spillway had 68 scored frames in direct light and Pump House had 68 without it. The moving shooter check used a real second client with full and reduced effects. First-beam separation from the muzzle was under 0.000028 px. Foundry confirmed two authoritative events across the two views.
- The character atlases look softer than the bespoke cloth study. Xan has the widest cuff clearance. First-person spectator follow, non-roster fallback rigs and full player finish approval are open. Arm extracts are specific to this seated pose. Keep the third-person animation on the actual character rig. This work does not replace conventional weapon gloves.

The private approval pack is CharacterArms99-PT99. LanceMaterials99 records the eight hardware and surface packages. The separate arm receipt is arms_verified.json. Preserve the PT81 comparisons as historical evidence.

## PT101 · Vortex grip and first equip · 602abe5

Retain the PT92 rotary launcher and the PT95 launch presentation. The source and package hashes match all seven inputs and eight installed assets. The supplemental concept was returned in review. The two hands use the standard first-person `SK_Glove_R` and `SK_Glove_L` components. They do not use Lance’s roster-specific forearms. No body part was added to the hardware.

- PT100 exposed a problem with the earlier grip. The right glove touched the drum on all 299 samples. A tighter left pose cleared it at rest but touched the post under pressure. PT101 repositions both wrists and curls each finger around the pad or post. A texture request during the first local equip targets only the four shared Vortex maps.
- In 300-frame ArenaDM tests at 60 Hz, the owner equipped Vortex at frame 1 and all eight reported map widths reached 4096 at frame 11 on both maps. The first ten equipped frames can still look soft. Spillway had 255 direct samples and Pump House had 255 indirect samples. All 598 equipped samples cleared the drum by at least 0.1658 cm and the fixed shell by at least 0.0256 cm. Each run completed three 60-degree steps. Six visible rockets matched the final socket positions after recoil. A second local client saw three full and three reduced launches. The measured first-visible separation was below 0.000006 cm. Reduced motion suppressed the rotor as intended.
- Independent Blender checks matched five poses and tested the entire rotation at three poses. The close studies use neutral glove shading. Some space remains inside the support hand and the little finger extends below the short rear pad. The inner cuff folds against the glove out of sight in the tested view. These tests do not establish exact fingertip contact, moving peer launches, a family finish or new player approval.
- The phone reel and peer checks use the 16:9 PT101 build before the narrow framing correction. Its final placement is unchanged at 16:9 and wider. The initial 4:3 test clipped the stock during sprint. PT101 moves the stock inward as the screen narrows. At 4:3 the worst right margin improved from −27.36 px to +8.74 px. Keep the two test runs distinct in the private evidence.
