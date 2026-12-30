---
name: modarena-3d-qa
description: >-
  Independent 3D asset, weapon, character, animation, Unreal Engine, and gameplay
  quality-assurance workflow for ModArena (UE 5.9 multiplayer FPS). Use whenever
  creating, modifying, importing, rigging, animating, tuning materials/VFX for,
  or reviewing 3D models and visual milestones in ModArena, and always run as a
  separate adversarial QA pass after implementation before declaring work complete.
---

# ModArena 3D Asset Quality Assurance

Target bar: **AAA-quality visual presentation, animation, and physical interaction** for ModArena (Unreal Engine 5.9 multiplayer FPS).

Independently verify work using **Blender, Unreal Engine, and actual gameplay** before declaring anything complete. Never rely on successful compilation, asset inventory verification, source `.blend` files, generated manifests, or passing automated tests alone.

## Independent QA Pass Rule

After finishing implementation, perform a **separate quality-assurance pass** (or invoke a fresh adversarial review subagent per `AGENTS.md`). Approach the deliverable as an independent reviewer actively looking for reasons to reject the work:

- Provide the reviewer with requirements, references, matched close and gameplay-distance renders, measured geometry data, and individual test outputs.
- Require specific defects, likely root causes, and concrete verification steps for each fix.
- Fix confirmed issues, re-verify the revision, and report any unresolved gaps honestly.

## 1. Project Environment & Pre-Flight

- **Project**: `<project folder>`
- **Blender**: `5.3.1`
- **Unreal Engine**: `%USERPROFILE%\Epic Games\UE_5.9`
- **Weapon source assets**: `C:\MA-Work\MeshyWeapons`
- **Processed weapon assets**: `C:\MA-Work\ArmoryMeshy151`
- **Asset pipeline**: `Tools/ArmoryForge`

Before starting any QA pass:

1. Read `AGENTS.md`, `Planning/ISSUES.md` (and relevant GitHub issues), asset manifests (e.g., `C:\MA-Work\ArmoryMeshy151\manifest.json`), and the existing test scripts you plan to run.
2. Determine the **current version** (e.g., `ProjectVersion` in `Config/DefaultGame.ini`) and **playtest number** from project configuration.
3. Reference the current version and playtest number in every review, visual preview, and test report.

## 2. Independent Blender Geometry Audit

Use Blender's Python API (`bpy`) in background mode to import the **actual exported FBX files** into an empty scene (`bpy.ops.wm.read_factory_settings(use_empty=True)`). Do not rely exclusively on source `.blend` files, generated manifests, or successful import logs.

Measure and inspect directly for every asset:

- Actual dimensions and world-space bounding boxes
- Orientation, scale, origin, and applied transformations
- Triangle and vertex counts
- UV mapping and texture coverage
- Material assignments and unused material slots
- Inverted normals, degenerate geometry, and unwanted disconnected components
- Intersecting or floating attachments
- Geometry density and suitability for first-person and third-person rendering
- LODs and potential performance problems

For weapons, additionally verify directly against geometry and Unreal code (e.g., `Source/ModArena/ArenaViewModel.cpp`):

- Actual muzzle location against Unreal's configured muzzle coordinates
- Barrel alignment and firing direction
- Rear grip, forward grip, trigger, and stock positions
- Magazine insertion and removal paths
- Sight alignment
- Mechanical components and their ability to animate independently

> **Never trust metadata without measuring vertices.** In a previous audit, the Anchor rocket launcher was scaled to 78% of its original size: its actual barrel ended at 32.63 cm while its configured muzzle remained at 45.50 cm—a 12.87 cm discrepancy missed by ordinary projection tests.

## 3. Blender Visual Inspection

Generate temporary Blender studio renders (store bulky temp output in `C:\MA-Work\<task>`) using consistent lighting and camera settings, and inspect every rendered image directly.

Inspect each weapon from:

- Both sides (left and right)
- Front and rear
- Top and three-quarter perspectives
- First-person camera perspective
- Third-person equipped perspective

Actively screen for common AI-generated model defects:

- Melted mechanical details
- Rounded or distorted hard-surface geometry
- Fake openings and painted-on components
- Floating accessories
- Nonsensical mechanical assemblies
- Repetitive decorative elements
- Excessive emissive lighting
- Plastic-looking metal
- Incorrect proportions

Confirm each weapon has a distinct silhouette, recognizable purpose, and believable mechanical construction.

### Outline check against the design sheet (weapons and characters)

When a weapon or character has a design sheet with straight side, front or rear views, compare outlines **before** texturing and again before sign-off:

1. Work on copies in `C:\MA-Work\VisualCheck\<asset>`. Render the exported FBX in Blender with an orthographic camera and a transparent background, same side as the sheet (`outline_render.py`).
2. Cut the sheet's outline from its background and overlay both (`outline.py`): one scale and one shift per view, never stretch a view to fit. Red = only in the design, blue = only in the model.
3. Read the **map, not just the number**. Look at every red or blue area, find the part, and decide: fault, or deliberate change with a written reason. A low overlap can come from one moved part.
4. Keep one view (usually three-quarter) out of the measuring and use it only for the final look, so nobody works towards the number.
5. No sheet with straight views: say so and skip this check. Never measure against a different asset or a perspective picture.

This finds wrong proportions and misplaced parts. It says nothing about material, detail or beauty, and never replaces looking at the renders. Maps only need a quick visual check.

## 4. Character Models & Animations

Inspect skeletal rigs, skin weights, bone orientation, joint limits, and deformation.

Test **all eight character skins** through:

- Idle and breathing
- Forward and backward running
- Strafing and diagonal movement
- Jumping and landing
- Crouching
- Weapon handling and reloads
- Directional bullet impacts
- Interrupted recovery
- Death and ragdoll transitions
- Limb separation and subsequent impacts

Pay particular attention to **shoulders, elbows, wrists, fingers, hips, knees, and ankles**.

**Automatic rejection criteria**: visible shoulder collapse, twisted limbs, sliding feet, frozen poses, excessive stretching, or weapons floating outside the hands.

## 5. Unreal Engine Validation

A clean Blender render does not establish gameplay quality. Inspect imported Unreal assets and verify:

- PBR material compatibility
- Normal map orientation (DirectX vs OpenGL green channel)
- Roughness, metallic, and emissive behavior
- Collision and physics assets
- Skeletal animation compatibility
- First-person and third-person attachment transforms
- Muzzle flash, tracer, and projectile origins
- Lighting under different map conditions
- Weapon clipping during movement and firing

Test across **`4:3`, `16:9`, `21:9`, and `32:9`** aspect ratios where applicable.

## 6. Automated Tests

Inspect scripts and their parameters before executing. Run the relevant project scripts from `<project folder>`:

```powershell
.\Tools\TestArtInventory.ps1
.\Tools\TestCollectorRecovery.ps1
.\Tools\TestGearProjection.ps1
.\Tools\TestGear.ps1 -Circuit -LateJoin
.\Tools\TestReactionNet.ps1
.\Tools\TestWounds.ps1
.\Tools\TestRelayRoles.ps1
.\Tools\TestRelayCrew.ps1
.\Tools\TestSaltShop.ps1
```

Run the appropriate Unreal automation groups covering:

- `ModArena.Gear`
- `ModArena.Reaction`
- `ModArena.Reactions`
- `ModArena.Cast`
- `ModArena.Animation`
- `ModArena.Circuit`
- `ModArena.Relay`
- `ModArena.Salt`

Test execution discipline:

- Select appropriate fixtures and exclude capture-only tests from unattended test batches.
- **Always inspect individual automation test results.** Unreal can exit with code `0` even when individual tests fail.
- **Never** weaken assertions, increase tolerances, or remove failing tests to manufacture a pass. Investigate whether each failure is a gameplay regression, an outdated expectation, or an invalid test setup.

## 7. Actual Gameplay Verification

The Damage Lab is a development tool—**final acceptance must occur during real matches** using the same gameplay systems available to players.

Verify every relevant weapon (primary and alternate fire) across supported game types and confirm:

- Ordinary bullets produce visible, directional physical reactions.
- Automatic fire produces believable repeated impacts.
- Flak shards and nonexplosive projectiles cause localized damage.
- Explosive weapons produce appropriate explosive reactions.
- Death preserves the character's current skin, pose, and momentum.
- Ragdolls react to subsequent impacts beginning **25 ms after death**.
- Remaining limbs continue reacting independently after separation.
- Bodies do not launch unnaturally or freeze with their legs in the air.
- Post-death impacts never award additional kills or damage respawned players.
- Multiplayer observers receive the correct weapon, projectile, and reaction presentation.

Test across: **local player, bots, listen server, dedicated server, remote clients, and late joiners** where supported.

## 8. Performance Evaluation

Measure performance in populated matches with multiple simultaneous effects and compare against the agreed baseline on the same machine.

Record:

- Frame time
- GPU and CPU cost
- Draw calls
- Material counts
- Texture memory
- Skeletal animation cost
- Physics simulation cost
- Network traffic

Flag any regression **exceeding 10%** for investigation.

## 9. Visual Evidence, Temporary Approval Packs & Cleanup

Follow `AGENTS.md` and the ModArena preview workflow (`$modarena-preview`):

- Produce short, relevant gameplay MP4s for visual acceptance (e.g., `.\Tools\PreviewLab.ps1` or matching capture script, then `./Tools/ExportPhonePreview.ps1 -Source <finished.mp4>` with PowerShell 7.4+ for compact phone playback).
- Keep phone previews and showcase highlight reels **under 3 MB** (H.264 `yuv420p`, `+faststart`).
- Display the **version and playtest number** prominently.
- Prefer actual game speed; use slow motion when diagnosing physical interactions.
- Keep bulky temporary work in `C:\MA-Work\<task>`. D: is a hard disk and is for archives only.
- Stage temporary 3D approval assets outside Git at `C:\MA-Work\Approval\<version>\`:
  - `highlights\` — curated showcase sheets/composites + one `<3 MB` H.264 MP4 reel eligible to post to the GitHub Release page once approved and shipped.
  - `review\` — per-asset verification renders organized by domain (`Armory\`, `Crew\`, `Workshop\`, `Maps\`, etc.).
  - `APPROVAL.md` and `manifest.json` — version/commit/playtest metadata, QA verdict, honest milestone separation, carried-forward notes, and exact release/cleanup commands.
- Clean up temporary studio renders, raw frames, superseded rejected-round PNGs (keeping `.log` receipts until sign-off), full-size previews, temporary audio, and duplicate video files once the verified compact preview/pack is ready (preserve builds, test evidence, source assets, `C:\MA-Work\ModReference\`, and user files).
- **Post-ship lifecycle:** Never upload review media publicly before approval. When the version ships, post only `highlights\` to that version's GitHub Release page, then run a dry-run preview and execute cleanup:

```powershell
# Preview only (default dry-run)
pwsh -NoProfile -ExecutionPolicy Bypass -File .\Tools\Clean-ApprovalAssets.ps1 -Version <version> -PurgeAll

# Remove locally after highlights are posted to the GitHub Release
pwsh -NoProfile -ExecutionPolicy Bypass -File .\Tools\Clean-ApprovalAssets.ps1 -Version <version> -PurgeAll -Execute
```

  Use `-KeepHighlights` instead of `-PurgeAll` to delete only `review\` (and optional `-VerifyDirs Verify_*`), keeping `highlights\`, `APPROVAL.md`, and `manifest.json`.
- Expire shared previews after **24 hours**.
- **Never** upload review media publicly prior to shipping approval.

## 10. Honest Reporting & Release Gates

Include the current **version** and **playtest number** at the top of every QA report, and provide structured evidence for every category:

| Category | Required Evidence |
| :--- | :--- |
| Blender geometry | Actual measured dimensions, vertex/tri counts, UVs, normals, and defects |
| Materials | Visual inspection and Unreal PBR/shader validation |
| Weapon alignment | Measured muzzle, barrel, sight, and grip discrepancies vs Unreal config |
| Animation | Movement, reload, impact, ragdoll, and deformation results across all 8 skins |
| Physics | Actual gameplay impact, limb separation, and post-death (25 ms+) results |
| Multiplayer | Verified local, bot, listen/dedicated server, remote client, and late-joiner behavior |
| Performance | Measured comparison against same-machine baseline (flag >10% regressions) |
| Automated tests | Individual pass and failure counts per script and Unreal automation group |
| Outstanding work | Specific defects (with severity), likely causes, and recommended fixes |

Reporting and approval rules:

- Classify every finding as **`critical`**, **`high`**, **`medium`**, or **`cosmetic`**.
- Explicitly distinguish between four separate milestones: **implemented**, **automatically tested**, **visually reviewed**, and **player-approved**.
- Never declare AAA quality based solely on compilation, asset inventory verification, or passing automated tests.
- **Never package, publish, or distribute a release until John has explicitly approved it.**
