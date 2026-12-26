# Mod Arena - Weapons 1.5.8

**Weapons 1.5.8** · Production in progress · Shipping requires John's explicit sign-off

## Handoff

The 1.5.8 work branch starts from pushed `main` at `8c9a48e`, one documentation commit after the v1.5.7 release commit `42d11ed`. Comparing the original planning baseline `0d0a358` with `8c9a48e` shows no changes under `Source`, `Content` or `Mods`. Keep new weapon work in 1.5.8. Verify the actual editor version and playtest label before each review. Use **v1.5.8 / Playtest 01** for the first new editor pass, then advance the playtest number whenever the reviewed build changes.

John selected Lance A from three directions. The A2 schematic, travel diagram and matched daylight and corridor views passed independent concept review. The pilot reached a live Instagib match in PT07. Continue validating the first three weapons together. Assign one owner per asset and serialize Unreal imports. Keep release builds, public uploads, tags and distribution on hold until explicitly authorized.

## Scope and sequence

[Weapon and equipment checklist](Weapons158.csv) · [Backlog](BACKLOG.md) · [Roadmap](ROADMAP.md)

Review **70 rows**. The [catalog](../Source/ModArena/ArenaCatalog.cpp) now targets 49 distinct body and action pairs across 48 forms. Mender and Injector share a form. Instagib Lance uses `Sleeve` and `SM_LanceSleeve`. Glacier retains `Beam` and targets `SM_Glacier158` with `Actions/SM_Glacier158_Action`. The separate `Actions/SM_LanceSleeve_Arm` belongs only to the first-person view. The remaining 21 rows cover two shared Relay weapons, dual Enforcers, the offhand grapple, twelve pieces of ordnance and five interaction checks. These counts describe source coverage. Every visual and playtest stage requires its own evidence.

### Local development checkpoints

These checkpoints distinguish measured results from player acceptance. No version in this table is approved for distribution.

| Playtest | Local revision | Observed result and remaining work |
| --- | --- | --- |
| 03 | `7ac87a0` | Removed the default Pulse muzzle and tracer sprays, retained the short attached flash, impacts and server shot. First comparison used the old model. Use matched clients for the updated visual event. |
| 07 | `59c8bc5` | A2 Lance with owner-only arm and open pickup. First-visible recoil gap corrected from 11.56 to 0.00 px. Scripted Foundry Instagib registered a hit at frame 257. The player chose the direction only. |
| 10 | `52f473d` | Both rails passed 48 rendered clearance samples before the Glacier replacement. Three runs on the same PC at 1920×1080 Quality compared to 1.5.7. Median warm p95 frame time went from 9.47 to 9.28 ms in Pump House and 8.95 to 9.45 ms in Spillway. Repeat on the final candidate. |
| 11 | `c83abe5` | Glacier r02. All 51 selected automation cases passed. Separate projection passed 28,224 cases. Three rendered clients retained the model through freeze and thaw, then travel and movement. InstaFreeze CTF verified flag pickup, freeze, drop, rescue and capture. Low-light contrast failed. |
| 12 | `550c1f1` | 52 selected tests passed. Reduced-effects recoil gap went from 9.88 to 0.00 px for Glacier and 6.50 to 0.00 px for Lance. The private arm now enters and twists into the fixed cuff on spawn. The fingers remain pre-curled. Projection samples cover vertices. Dark-corner contrast still failed. |
| 13 | `d52e2f2` | All 52 selected tests passed. New freeze-specific telemetry confirmed five player freezes and one teammate freeze in a 540-frame scripted Foundry fight. Second light trial failed. Keep the same thresholds while correcting the rear material and lighting. |
| 14 | `53ec24c` | All 52 selected tests passed. The R3 heel and camera-space lighting passed 24 motion cases at 960×540 in Pump House and 16 static cases at 1280×540 across Pump House and Spillway. At least 3,859 foreground pixels surrounded the gauge in the moving dark-corner tests against 480 required. |
| 15 | `8160785` | Pulse C3 in Foundry Deathmatch. First three hits matched v1.5.7 by frame and damage. Third hit region varied. 53 tests, 28,224 projections, 12 moving and 12 static checks passed. Two-client Pump House DM, observer handoff, burst, delay, late join and audio passed. Separate light-hit scenario still expected a kneel. |
| 16 | intermediate | All 53 tests and three live firefight scenarios passed against light step behavior. Review found an extra zero-time camera query advanced the slide. |
| 17 | `1279272` | Zero-time repeat preserves slide and meter. Of 61 passing tests, finishing shot warned about an absent optional medal clip. All five firefight scenarios passed, including an ordinary death followed by 14 contacts, three detachments and a single frag. Wounds passed 35 CTF and Freeze checks. Both listen and dedicated reaction sessions passed with rendering. |
| 18–20 | intermediate | Corrected the missed firing cue at 20 Hz and optional medal fallback. Arc passed mechanical and grip review. Narrow framing and gauge checks failed in PT19. PT20 passed Arc movement but Eclipse failed its uncalibrated support anchor and dim corner checks. |
| 21 | `bb68029` | Arc r01 and Eclipse r01 passed 62 tests, 28,224 projection cases, 24 moving and 16 static views. Both injected collector faults recovered. Foundry Deathmatch then exposed an Arc spray and Eclipse's oversized near-camera shell on 63 and 26 accepted shots respectively. |
| 22 | intermediate | Added Prism r02 and Flux r02. Removed generic muzzle bursts and repeated Arc contact fountains, attached owner beams to rendered bores and reduced the Eclipse shell near the camera. All 49 reference views, collector and loadout passed. Eclipse test lacked a local controller. Narrow framing failed for both new models. The Flux clearance test expected a firearm flash. |
| 23 | intermediate | After correcting 4:3 offsets, explicitly setting up the local camera and requiring no flash geometry for Flux, all 65 tests and 28,224 projections passed. 48 moving and 32 static views passed across four items with at least 1.91 cm near clearance and 0.33 cm wall clearance. Independent review identified a heavy contact blast and a false spectator-ready light. |
| 24 | `1446cb9` | All 66 tests passed. Confirmed Flux contact produces no blast in both trigger fixtures. Four ordinary melee swings dealt damage at 1.28–1.623 m in a scripted Foundry match with five camera repositionings. Arc and Eclipse fired 63 and 26 times respectively. Independent review cleared the spray and near-eye disk. Arc's bright center can obscure fine detail. Prism's initial spectator fix set the manual flag instead of the recharge flag. Repeat with a direct test of both emitters. |
| 25 | `fd45630` | Comet and Vortex each fired six times. Prism fired three times and the watched meter test passed. 66 tests, 28,224 projections, collector, loadout, 24 static and 36 moving checks passed. Review caught a bright foreground rocket wash. Updated the proof reader for short beam contact marks, corrected test arguments and reran DM, Circuit late join, audio and pulse checks successfully. |
| 26 | intermediate | Reduced near-camera rocket, nozzle, exhaust and light opacity. Same six launch timings. Worst bright coverage in the barrel sample fell from 74% to 6%. All 69 tests, projections and collector passed. Beacon identity and surface data require matched clients. |
| 27 | `6b2a1ac` | Installed Impact Hammer and Translocator. All 69 entries, 28,224 projections, collector recovery, Circuit pulses, late join and audio passed. Review identified an unreachable contact mark. |
| 28 | `39f78db` | Enabled the first contact mark. Hammer reached two scripted opponents at 1.632 m and 1.563 m, each from 100 HP to zero. The server, owner and observer passed all seven beacon states. The scripted disc was intercepted at frame 42. 69 entries, projections and collector passed. |
| 29 | intermediate | Tested direct interception and wall contact. Off-axis launch at frame 30 produced a 2.586 m teleport at frame 114. Visible cradle restored at frame 144. Hammer and disc clip passed independent review with settings hint visible. Vault calibrated. 69 entries, projections and collector passed. Clearance runner rejected the new names. |
| 30 | `7ff74eb` | Installed Chorus. Added Vault hold and accepted release cues and restored Hammer wall feedback. All 70 entries, 28,224 projections and collector passed. Initial Pump House clearance failed 13 comparisons. Revisit the projected active area, motion timing and low-light response. |
| 31 | `985b6f5` | All 70 checks, 28,224 projections, collector, 32 static comparisons and paired observer plus audio passed. Chorus alternate sustained for 37 frames. Translocator failed nine moving views. Vault recording stopped at frame 127 on early release cue loss. |
| 32 | `80478ab` | Vault and Wisp alternate charge and release, paired join and audio, 24 static and 36 moving comparisons passed, including Translocator. Wisp failed the unloaded action test and narrow frame. This commit also contains two later Duet pose changes first tested in 33. Charge review pending. |
| 33 | `330d69d` | Corrected Wisp framing and seeded the first load only in its test. New Duet and Minigun. All 75 entries, 28,224 projections, collector, Circuit late join and audio passed. Primary captures recorded 5 Duet hits and 7 Minigun hits. Three static and 21 moving comparisons failed. Sample actual lit surfaces and check glove and corner clearance. |
| 34 | `756fc9a` | Knot installed for both loadouts. All 75 checks, projection, collector, Circuit late join and audio passed. Replaced center sampling with each illuminated surface. Minigun corner collision remained, paired trial lost its pickup to a bot and the Salt proof attempted a rifle purchase with pistol cash. |
| 35 | `4d76f19` | All 75 checks, projection, 24 static and 12 Minigun 4:3 moving cases passed. Measured the posed glove. Duet and Wisp failed 4:3 cuff clearance. Duet acquired the seeded pickup on foot and alternated 26 shots. Minigun alternate recorded 9 hits. Pending player review. Salt both clients verified blade extension, return and no flash. Partial and empty reloads passed on 8 firearms, then team check failed. Include the two later firearms and test the live buy zone. |

Pulse C3 passed independent concept review. Initial staging identified 48 undersized faces in four fastener slots. The corrected import and fresh reload match all 30,856 triangles. Glacier's baked frost pattern stays static. Its sliding plate and cyan indicator provide the moving feedback. The PT10 comparison uses the preserved editor binary before the first 1.5.8 compile. Repeat on the final candidate.

| Batch | Scope | First acceptance check |
| --- | --- | --- |
| 1 | Pulse, Lance and Glacier | Clean sustained carbine fire. Reserve the integrated forearm mount for Lance. Review Glacier separately in InstaFreeze and InstaFreeze CTF. |
| 2 | Nine remaining Arena weapons | Industrial silhouettes. Keep the shoulder-fired Prism distinct from Lance. |
| 3 | Twelve Unreal Shooter / Circuit weapons and one variant | Both triggers, charge, ricochet, beacon, spin and projectile states. Compare single and dual Enforcers after a dropped pistol pickup. |
| 4 | Eleven Modern Strike weapons | Grounded near-future designs. Maintain sightlines, reload timing, magazine alignment and suppressor behavior. |
| 5 | Twelve Squad Fortress / Relay catalog entries and two shared uses | Class-specific rigs, melee, tools, role switches and correct owner and observer cues. |
| 6 | Rime, Surge, grapple, ordnance and interactions | Verify throw, placement, pickup, idle and activation states where applicable. Check all mod overrides. |

### Coverage at the pushed tip

- **Circuit and switches.** [ArenaGear.cpp](../Source/ModArena/ArenaGear.cpp) changes Duet cadence and HUD state on dual pickup. Verify that both pistols actually appear and animate for owner and observer. [ArenaRunner.cpp](../Source/ModArena/ArenaRunner.cpp) builds the offhand grapple cable and anchor from a panel and an engine sphere. Check switch 16 on and off, including previous-weapon selection, concurrent fire and release. On eligible maps compare weapons with Quad Damage, Haste, Mega Health, Regeneration, Invisibility and Battle Suit active or expiring. Check remote visibility and cadence in particular.
- **Modern Strike.** [SaltGrenades.cpp](../Source/ModArena/Conversion/SaltGrenades.cpp) uses HE, Smoke, Flash and Molotov in that order. Include Molotov quick-buy, cycling, throw and smoke extinguishing fire. [SaltTransfers.cpp](../Source/ModArena/Conversion/SaltTransfers.cpp) shows C4 when dropped, planted or being defused. The defender kit changes defuse time and HUD status. The only direct `SM_Salt_DefuseKit` reference found is in [asset preview](../Source/ModArena/ArenaAssetPreview.cpp). Verify visibility in play. Check M4A1-S suppression, Chime healing and Veil recall separately. Verify the nine detachable `_Open` and `_Mag` pairs, Fold's shell reload and Knot's melee grip.
- **Relay.** Verify all nine roles and their [support actions](../Source/ModArena/Conversion/RelaySupport.cpp) with their primary weapons. Check the nine crew packs for clearance and the Spy's disguised weapon and grip from both viewpoints. The shared Knot is the Spy's knife. Courier, Warden, Anchor and Weaver use Tide. Injector uses the crew Medic tool and the Mender form. Compare its kit label with the generic form title. [RelayGrenades.cpp](../Source/ModArena/Conversion/RelayGrenades.cpp) routes Frag, Conc, MIRV, EMP and Napalm by class. Check both release and in-hand expiry, MIRV children, Warden's Detpipe and Detpack, Courier disarm and grate breach.
- **Interaction checks.** The five interaction rows identify the defuse kit and representative [Engineer target meshes](../Source/ModArena/Conversion/RelayWorkshop.cpp). For 1.5.8 review held tools, placement, contact, activation and firing feedback, including all three sentry levels. Keep structure, wearable and world pickup model redesigns in 1.5.10. Record inapplicable stages with a reason after verification.
- **Projectiles.** Check the five authored [projectile meshes](../Source/ModArena/ArenaProjectileArt.cpp) with their launchers. Comet, alternate Wisp and Bastion use Grenade. Vortex, primary Wisp, Anchor, Incendiary and level-three sentry rockets use Rocket. Crown, Loop and alternate Bloom use Redeemer, Ripper and FlakShell respectively. Include generated bolts, globs, shards, discs, cores and nails. Keep conventional blast debris at detonation and verify normal and reduced effects.

### Mod overrides

| Source | Existing weapon checks |
| --- | --- |
| [CrestDuel, GlyphDuel, TempoDuel and CadenceDuel](../Mods/Fixtures/) | All four use `pulse`, `fan` and `burst` in order. Verify Pulse, Tide and Nova with the Beacon, Swell and Flare art where supplied, resource overrides in Tempo and Cadence, and alternate intervals in Cadence. |
| [Bouncy Rockets](../Mods/Examples/BouncyRockets.weaponpack.json) | Slot 4, Ricochet Comet. Slot 1, Flak Tide. Check projectile and pellet behavior with the stock models. |
| [Vampire Rails](../Mods/Examples/VampireRails.weaponpack.json) | Slot 7, Crimson Prism. Slot 2, Fang Nova. Check beam and hitscan presentation with the stock models. |

The two example packs declare slot rules. [ArenaCorePlay.cpp](../Source/ModArena/ArenaCorePlay.cpp) has a loader and a firing branch, but no gameplay caller of `LoadWeaponPack` was found at the pushed tip. Confirm activation before claiming in-match coverage. Add any new catalog, loadout or visually distinct variant to the checklist when found.

### Address the two playtest complaints first

- **Deathmatch carbine (Pulse).** Measure the first-person flash in `ArenaViewModel.cpp` separately from the Niagara event in `ArenaGearArt.cpp` and `ArenaVFX.cpp`. Capture each alone and combined under tap and sustained fire. Check the actual transformed muzzle through recoil, movement, reduced FX and remote observation. Require a short bore-aligned flash, restrained light and no muzzle spark shower. Keep justified surface impacts separate. Preserve authoritative shot paths and damage. These are diagnostic leads, not a confirmed cause.
- **Instagib railgun (Lance).** Follow the selected A2 direction. Check the right forearm entering the locking cuff, the internal grip, a single copper collar and the blue-white channel. The split shells travel 1.4 cm at peak recoil, leaving 0.6 cm at the collar and 0.4 cm above the return line. Drive the ten receiver segments and six cuff segments from actual charge state. At 1280×720 start near a muzzle position of (720, 490) and keep both displays above the HUD at y=624. Verify in motion, including recovery, and keep pickup and remote meshes free of the private arm. Recheck Glacier separately. The Arena railgun is Prism.

## Image generation before Blender

For every weapon, collect the current game image, a description of both actions, relevant mod inspiration and John's three supplied references. Preserved local originals are under `D:\MA\ModReference\Weapons158\` outside Git.

1. `01-forearm-schematic.png` guides construction, cutaway presentation, visible articulation and attachment logic.
2. `02-industrial-horror.png` guides material contrast, exposure and first-person composition in a dim industrial corridor.
3. `03-bright-desert.png` guides daylight readability, scale and weathering in a bright desert.

Use the image-generation tool with the actual references attached. Adapt this prompt to each weapon.

> Design a new, original 2027 cyberpunk version of [weapon, mod, role, signature action and current visual problems]. Use the attached current weapon image and visual references. Preserve its gameplay identity and aiming space. Give it a distinctive silhouette, layered casing, deliberate material transitions, readable moving parts and plausible grip and hand contact. Produce a presentation schematic with side, front, rear and three-quarter views, an articulation study and a clear indication of what moves during each action. Show the same design in first person in a bright desert with a distant cyberpunk city and in a dim industrial horror corridor. Use a cinematic 35 mm camera aesthetic, Nanite-style surface detail and Lumen-style global illumination. Keep the geometry, proportions, handedness, colors and materials consistent across views. Avoid recycled decorations, arbitrary neon, toy-like surfaces and painted-on mechanisms. Use original ModArena designs.

Generate separate matched views where needed. Use the approved design as a visual reference for subsequent views. Give shared variants their own gameplay comparison. Review the schematic and both environments together before starting Blender for that weapon. Treat the 35 mm look as concept direction. Validate the actual game FOV and renderer independently.

## Production and adversarial review

1. **Concept review.** An independent reviewer compares the images directly with the supplied material and current gameplay. Require written defects, severity, likely cause, a recommended change and a repeatable verification step. Revise and resubmit. John selects the flagship direction before construction.
2. **Blender.** Work outside live Content. Build editable geometry, separate moving components, pivots, materials and collision where applicable. Track the body, `_Action` mesh, reload pieces, grips and sockets together. Audit an exported FBX reimported into a clean scene. Measure muzzle and grip placement from final geometry, plus scale, orientation, normals, UVs, intersections, LODs and material cost. Compare textured studio renders at close and gameplay distances to the approved design.
3. **Animation.** Drive equip, idle, movement, primary and alternate fire, recoil, recovery, switching, reload, empty, melee, throw, charge, vent, spin and interruption states as applicable from actual game events. Verify first- and third-person contact, mechanical timing, sound and effects. Preserve collision, aiming, fire cadence, ammo and multiplayer authority unless a gameplay change is separately approved.
4. **Unreal.** Validate staged imports in a development editor. Check daylight and low light, clipping, surface effects and flashes, normal and reduced FX, 4:3 through 32:9, pickup and dropped views, populated matches, remote observers, late joins and respawns. Confirm the intended renderer features on the relevant assets. Compare performance on the same PC with the pre-overhaul baseline. Investigate regressions above 10%.
5. **Independent rejection loop.** A fresh reviewer examines actual evidence for each revision against the original inspiration and approved concept. Fix confirmed defects and repeat the same views and gameplay tests until no critical or high issues remain. If progress stalls, record the blocker and seek an art decision. A retry limit never counts as approval. Keep medium and cosmetic exceptions visible.
6. **Player review.** Track concept, implementation, automation, visual QA and John's approval separately per row. Include the exact version, playtest, source revision, a verified latest launcher and a short local phone MP4 for each visual batch. Keep the phone copy below 3 MB and expire it after 24 hours. Follow AGENTS.md for temporary evidence, cleanup and shipping approval. Keep references and review media out of Git and public issues.

## Verification and release decision

From the project root, run `pwsh -NoProfile -File .\Tools\TestWeapons158.ps1`. This read-only check compares the checklist with source declarations and bundled override mappings. It checks 140 Unreal package headers including the private arm, reload parts and authored projectiles. Loading assets in Unreal, testing effects and reviewing gameplay remain separate steps.

After an ArmoryFilm run with `-ArmoryReferenceViews`, use `pwsh -NoProfile -File .\Tools\TestArmoryReferenceViews.ps1 -Directory <capture-folder>` on Windows with PowerShell 7.4 or later. Keep the original PNGs, their timestamps and Game.log together. The verifier expects project version 1.5.8 unless explicitly given `-ExpectedVersion` for another baseline. Check the playtest label separately. PT04 requires 49 distinct views including Lance and Glacier. The 48 PT01 views document the earlier shared rig.

For a separate ArmoryFilm run with `-RailgunReview`, inspect three 90-frame clips in order, Prism, Lance and Glacier. Confirm the correct private arm, moving parts and cooldown on the camera rig. Use `Tools/TestGearProjection.ps1` for the 49-entry, 48-form sweep. Test both rail modes separately in play.

Start with the project's current art inventory, collector recovery, weapon projection, live firefight, Circuit gear and late-join, Relay crew and roles, Modern Strike transfers and shop, reaction network and wound checks. Verify coverage for each new action and alternate trigger. Read individual automation results and record gaps. Do not relax thresholds to make failures disappear.

Use FORGE-9 through FORGE-14 with RAIL, VIEW, UNREAL and other existing stories. Reconcile GitHub status before closing any story. Deliver one release named **Mod Arena - Weapons 1.5.8** only after the checklist, tests, independent reviews and player sign-off are complete.
