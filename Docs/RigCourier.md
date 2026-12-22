# Courier-01 | imported character

**Courier-01** is an original sealed pressure suit for the damage lab. It has an enclosed helmet with a continuous visor, joint covers, chest harness, rear service pack, segmented gloves and boot plates. The original mesh is imported from FBX as `/Game/Rigs/Courier/SK_Courier`. Its skeleton, physics asset and six animations come from the installed UE 5.9 development template.

## Try it

- Open the lab with F2. Press Tab twice from the default Manny model to reach Courier. The HUD shows **COURIER**. Tab cycles back to Manny.
- Press M to move through idle, forward jog, strafe right, strafe left, jump and landing. Press J to compare the integrated base glove with the additional Relay sleeve.
- To capture the motion study, run `./Tools/PreviewLab.ps1 -Motion -Courier` on a built project. The preview supplies the vertical jump arc and retimes each motion to 26 frames.
- If the generated asset is absent, the interactive lab retains both original mannequin options. The explicit Courier preview fails if the rig is unavailable.

## What was authored

[Courier.py](../Tools/RigForge/Courier.py) generates all positions, faces, normals, UVs, material assignments and joint weights. Each plate follows one joint. Every triangle stays within a single joint, allowing separation without stretching triangles across a cut. The base geometry includes its own forearm and hand. The optional close-up coupling is the same runtime component used on the mannequins.

[The FBX bridge](../Tools/RigForge/RigBridge.cpp) reads bind transforms from a temporary local template export, discards the template mesh and materials and constructs a new mesh and skin. [The importer](../Tools/RigForge/ImportRig.py) assigns the existing skeleton and physics asset and builds seven materials. A separate [source check](../Tools/RigForge/CheckSource.py) validates normals, UVs, face areas, dimensions, joint coverage and material use.

No additional asset downloads, plugins from third parties, external rigging services or DCC installations were used. The local machine had Visual Studio C++ and the engine's Python 3.13 and Autodesk FBX SDK 2020.2 runtimes. No standalone Blender or Maya installation or suitable editable character source was found. [Quaternius Universal Base Characters](https://quaternius.com/packs/universalbasecharacters) describes a retargetable humanoid rig with Blender sources in a separate edition. [Virtual Filmer's example](https://virtualfilmer.com/cc0/) documents a mannequin-compatible assembly pipeline involving additional tools. Neither candidate supplied a verified drop-in, fully outfitted source character for this build. Their files were not used.

## Reproduce on a fresh checkout

Use the Windows editor project with the UE 5.9 High Characters template under `Content/Characters/Mannequins` and Visual Studio x64 C++ tools. With the editor closed, run the following from the project root.

```powershell
.\BuildLab.ps1
.\Tools\RigForge\MakeCourier.ps1
.\Tools\RigForge\StageDistance.ps1
.\Tools\RigForge\RunEditor.ps1 -Step ImportDistance
.\BuildLab.ps1 -Test -LabRates 60
```

The generator stops if the target mesh already exists. It compiles the local FBX helper, exports the temporary reference using an Unreal Python commandlet, generates and validates the original suit, then imports it with a second commandlet. The first build provides the project module and restores the mannequin folder if absent. For a partial template, [restore the missing files](Art/Inventory.md) first. The inventory will continue to report missing Courier packages until the import.

A separate export of commit `6189135` compiled the editor and regenerated all nine Courier packages from scratch. The bind pose, material description and three control mesh hashes matched the original. UE verified 89 bones, seven sections at each detail level, and 30,752, 18,368 and 11,584 triangles respectively. The nine serialized packages differed from the frozen release. Use the frozen files when exact package hashes are required.

The distance profile uses LF line endings when hashing the exporter source. The importer recognizes the two older profiles of this same geometry that used mixed or CRLF line endings. It verifies the skeleton, physics, materials and per-section detail before accepting either existing mesh.

All intermediate files, including the temporary reference, generated FBX, executable, geometry and logs, stay in `Saved/RigForge`. The asset folder ignores generated Unreal packages. The authored scripts provide the editable source. This workflow does not grant a separate license to distribute Epic's template files or Autodesk's SDK. Check the applicable engine terms before distributing the compiled product, development tools or raw assets. See [Unreal Engine EULA](https://www.unrealengine.com/eula/unrealengine).

## Distance detail candidate

The optional sibling mesh is `/Game/Rigs/Courier/SK_Courier_Distance`. Staging and import are separate steps. The offline stage needs the existing `Saved/RigForge` inputs from the initial authoring pass. It invokes the already compiled FBX exporter and bundled Python.

```powershell
.\Tools\RigForge\StageDistance.ps1
```

The stage writes two FBX files and `Report.json` under `Saved/RigForge/Distance`. [StageDistance.py](../Tools/RigForge/StageDistance.py) compares regenerated LOD0 with the original control mesh by SHA-256. It rejects changed material order, missing weighted joints, triangles spanning multiple joints, invalid normals or UVs, degenerate faces, open edges and inconsistent winding. Each of 193 independently weighted solids must stay closed. The 18 lower-arm and hand parts keep identical positions, normals, UVs, local indices and joint ownership at every level. This protects the interfaces beneath the live Relay components.

| Level | Screen size target | Triangles | Reduction from LOD0 | 99th percentile shape change | Maximum shape change |
| --- | --- | --- | --- | --- | --- |
| LOD0 | Nearest | 30,752 | — | — | — |
| LOD1 | 0.35 | 18,368 | 40.3% | 0.201 cm | 0.319 cm |
| LOD2 | 0.15 | 11,584 | 62.3% | 0.494 cm | 0.593 cm |

These offline measurements compare each solid's outermost projection in 26 directions in the bind pose, giving 5,018 samples per level. The check limits the worst sampled change to 0.35 cm at LOD1 and 0.65 cm at LOD2. Every level keeps the seven material slots, 89-bone bind input, 55 weighted joints and 13 impact regions. Reduced angular subdivisions account for most of the savings. LOD2 also simplifies small bevels while retaining broad chamfers.

To opt in with the editor closed, run the import step below. Repeating it checks the saved sibling without appending more levels. A different existing candidate is left untouched.

```powershell
.\Tools\RigForge\RunEditor.ps1 -Step ImportDistance
```

[ImportDistance.py](../Tools/RigForge/ImportDistance.py) duplicates the base, imports both FBXs, sets screen-size targets, and checks the skeleton, physics asset, per-material triangle counts and material references before saving. The log is `Saved/RigForge/ImportDistance.log`. To review transitions, use the candidate in a skeletal mesh preview with automatic LOD, then compare forced levels on both strafes and the jump. Check the inner elbow, wrist and outer shoulder at maximum bend. Compare identical rendered camera passes at each forced level and automatic switching before deciding on deployment. Lower triangle counts alone do not establish frame cost.

## Recorded checks

On December 15, 2026, the local importer saved the mesh and seven materials without FBX warnings. The source validator measured 180.61 cm overall height, 32,474 generated control points and 55 joints carrying nonzero weights. Unreal reported 30,752 triangles, seven material sections, one LOD and 89 skeleton bones.

On the same date the distance import created `SK_Courier_Distance`. A second editor process opened the saved package and logged `RIG distance verified existing`. All three levels matched the table, including each slot's triangle count. The skeleton and physics asset matched the original. The original local mesh has seven named sections but zero assigned material interfaces. Its package remains untouched. The new sibling resolves the seven materials by imported slot name and verified all seven references after reopening. Fresh base imports now write the updated material structs back to the array and assert the assignments before saving. The December 16 clean export repeated the base import. Reopening the new base mesh confirmed seven assigned material interfaces. The earlier frozen base mesh still reports zero. Both distance meshes passed all three level checks and retained all seven materials after reopening. The lab prefers the distance mesh.

The fixed 60 Hz headless regression recorded all three bodies in `Saved/LabRate60.log`. Both `modarena.courier-01` and `courier-base` passed the 13-region mapping, six motion samples, missing-bone rejection, 12 chained separations, a separate mirrored hand check and ragdoll transition. The head-to-foot bone distance was 154.3 cm. Three dropped modules settled on the stair, slope and elevated deck. The glass study recorded 12 tracked surface marks and seven lodged pieces. The run reached `LAB test complete` with no lab errors.

## Rendered distance check

The lab prefers the distance mesh, then the original Courier, then the bundled mannequin choices. The original asset stays untouched. Run `./Tools/TestCourierDistance.ps1` to reproduce the local 840 × 840 offscreen test. A field-of-view sweep changes projected size while keeping the camera clear of the room walls. Unreal selected 0 → 1 → 2 → 1 → 0. The test then holds a close camera and forces each detail level through idle, run, both strafes, jump and land. Both forearm sleeves stayed within 0.25 cm of their attachment points and met the 0.98 direction threshold across all 630 pose samples.

| Detail | Triangles | Frames | Median wall interval | p95 |
| --- | ---: | ---: | ---: | ---: |
| 0 | 30,752 | 210 | 4.793 ms | 5.496 ms |
| 1 | 18,368 | 210 | 4.711 ms | 5.441 ms |
| 2 | 11,584 | 210 | 4.719 ms | 5.334 ms |

These are whole-frame intervals for this specific run. Small differences may reflect scheduling noise. The separate rendered six-cycle stress test passed 900 frames with p99 17.34 ms. Use `./Tools/PreviewLab.ps1 -Courier -Forearm` for the local close-up of both sides of the coupling.

**Limits.** The original Courier asset has one mesh LOD, rigid joint plates and simple physically based materials. Generate the sibling separately on a fresh checkout. The initial headless regression covered the base mesh, and the distance import checked the sibling's asset data. Its motion uses the existing skeleton and animations. The test checks bone movement and mechanics. Camera appearance, armor clearance during extreme poses and final visual approval require a rendered review.

## Matched armor and forearm study

Run `./Tools/TestCourierSurvey.ps1` for twelve 1080 × 1080 diagnostic images under Saved/CourierSurvey. This uses its own camera and capture sequence. The script verifies both mesh detail selections, synchronized animation time and elbow positions. The detached pieces are held facing the camera so the sleeve and socket surfaces can be compared. Use the normal lab for movement and physical separation.

All twelve captures passed on December 15. I compared the strafe and jump at all three levels. The orange seals, wrist stripes and leg armor stay attached to the joint without a sheet of stretched geometry spanning the elbow or knee. The detached left and right ends both have concentric mechanical fittings, orange seals, gray rings, perimeter bolts and turquoise cores. The paired ends stay filled at each level. Darker socket shading distinguishes the recessed end. LOD2 shows angular edges around the arm and chest ring when enlarged, especially in the jump. It is intended for distant views.

The earlier distance sweep verifies automatic switching, 630 animated samples and frame costs. The matched stills establish appearance at those sampled poses. The continuous review below covers movement through separation.

## Continuous forearm review

Run `./Tools/PreviewLab.ps1 -BothArms` on a built editor target. The clip follows the left forearm, then the right, for 78 frames each. Both takes use 60 simulation steps per second and play at 24 fps. Each starts on the animated suit and releases the sleeve at frame 26. Only the camera follows the moving parts. The arena path runs with spray turned down to zero so the fittings remain visible.

Both takes passed on December 15. Each sleeve tracked its elbow within 0.25 cm through release. Afterward, the socket remained on the parent bone and the sleeve followed the simulated glove assembly within 0.25 cm of the physics joint. Both gaps exceeded 60 cm by the last frame. The local MP4 passed the 156-frame, 840 × 1050 H.264 check. The player approved both sides in motion on December 22, 2026 as part of the first 1.4.1 review group, completing [#53](https://github.com/lommaj/ModArena/issues/53).
