# Mod Arena - Weapons 1.5.8

**Next goal after the 1.5.7 source push** · Planning approved · Production pending · Shipping requires John's explicit sign-off

## Handoff

Start immediately after verifying the 1.5.7 work on GitHub. Keep all new weapon assets, animations and fixes in 1.5.8. The planning baseline is `work/v1.5.7-classic-parity` at `0d0a358`. If the pushed tip changes, reconcile the catalog and merge the planning commit onto a fresh 1.5.8 work branch based on that tip. Preserve any intervening fixes. Verify the actual editor version and playtest label before each review. Use **v1.5.8 / Playtest 01** for the first new editor pass, then advance the playtest number whenever the reviewed build changes.

First reproduce the Deathmatch spray and capture the current Instagib railgun. Present three Lance concepts for John's style selection. Finish and validate the winner in a live match as the visual standard for the rest of the arsenal. Run independent concept and modeling work in parallel after the pilot, with one owner for each asset and serialized Unreal imports. Keep release builds, public uploads, tags and distribution on hold until explicitly authorized.

## Scope and sequence

[Weapon and equipment checklist](Weapons158.csv) · [Backlog](BACKLOG.md) · [Roadmap](ROADMAP.md)

At the planning baseline, 49 catalog rows reference 48 unique meshes. Lance and Glacier share geometry. Two additional Relay loadouts reuse the knife and shotgun. Twelve equipment items need an active-use check. Review all 63 rows. Verify additions from custom catalogs, rule packs, class abilities and new loadouts against the actual playable game. Add any missing weapon or visually distinct variant before declaring coverage complete.

| Batch | Scope | First acceptance check |
| --- | --- | --- |
| 1 | Pulse, Lance and Glacier | Clean sustained carbine fire. Approved arm cannon with distinct Instagib and InstaFreeze feedback. |
| 2 | Nine remaining Arena weapons | Industrial silhouettes. Keep the shoulder-fired Prism distinct from Lance. |
| 3 | Twelve Unreal Shooter / Circuit weapons | Distinct mechanical actions and both triggers, including charge, ricochet, beacon, spin and projectile states. |
| 4 | Eleven Modern Strike weapons | Grounded near-future designs. Maintain sightlines, reload timing, magazine alignment and suppressor behavior. |
| 5 | Twelve Squad Fortress / Relay catalog entries and two shared uses | Class-specific rigs, melee, tools, role switches and correct owner and observer cues. |
| 6 | Rime, Surge, explosives and equipment | Verify throw, placement, pickup, idle and activation states where applicable. Check all mod overrides. |

### Address the two playtest complaints first

- **Deathmatch carbine (Pulse).** Measure the first-person flash in `ArenaViewModel.cpp` separately from the Niagara event in `ArenaGearArt.cpp` and `ArenaVFX.cpp`. Capture each alone and combined under tap and sustained fire. Check the actual transformed muzzle through recoil, movement, reduced FX and remote observation. Require a short bore-aligned flash, restrained light and no muzzle spark shower. Keep justified surface impacts separate. Preserve authoritative shot paths and damage. These are diagnostic leads, not a confirmed cause.
- **Instagib railgun (Lance).** Develop three original directions using the supplied references. Lead with an integrated forearm sleeve, locking cuff, internal grip, split armored rails, copper coil collar and blue-white energy channel. Explore an industrial carriage and a containment-ring design as alternatives. Avoid the current box-like receiver and disconnected-looking parts. Show how the forearm enters, what moves, how the player sees the target and how the pickup reads without an arm. Recheck Glacier separately. The Arena railgun is Prism.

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

Start with the project's current art inventory, collector recovery, weapon projection, live firefight, Circuit gear and late-join, Relay crew and roles, Modern Strike transfers and shop, reaction network and wound checks. Verify coverage for each new action and alternate trigger. Read individual automation results and record gaps. Do not relax thresholds to make failures disappear.

Use FORGE-9 through FORGE-14 with RAIL, VIEW, UNREAL and other existing stories. Reconcile GitHub status before closing any story. Deliver one release named **Mod Arena - Weapons 1.5.8** only after the checklist, tests, independent reviews and player sign-off are complete.
