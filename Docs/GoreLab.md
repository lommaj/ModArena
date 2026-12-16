# ModArena damage lab

Press **F2** in the desktop demo. **F1** returns to the selected arena, rules and practice choice. The lab starts on Manny. Tab also selects Quinn and the locally generated [Courier-01](RigCourier.md) when installed. It keeps a local health counter separate from match scoring.

| Input | What to observe |
| --- | --- |
| Left click the mannequin | The marker and spray start at the cursor trace contact. The hit branch briefly reacts, then blends back to animation. A fallen body receives a local physics response. |
| Right click a limb or head | The affected branch detaches at its supported joint. Its existing attached marks travel with it. A torso click makes a local hit. |
| Left click a loose part | Kick a moving or settled part into another short arc. |
| Right click a loose part | Split a larger part into smaller pieces. Smaller pieces break down without producing more pieces. |
| Left click the pane | The first hit cracks the pane around the cursor. Click again to break out a patch. Pieces that lose their connection to the frame also fall. |
| Right click the pane or press G | Release the rest of the glass. G starts at a repeatable point. Shards collide with each other, the frame, the floor and the animated physics bodies. |
| J | Switch between the Relay-01 shell and the plain template body, resetting the room. |
| M | Reset and cycle through idle, forward jog, right and left strafe, jump and land. |
| K | Reset and cycle the lab effects preset. The lab reads the saved arena choice on entry. K changes this visit only. |
| H | Toggle a seven-board timber screen. Left click chips a board, then splits it on the second hit. Right click splits it at once. |
| C | Toggle a stack of three cargo cases and reset the room. Click a case near an edge to tip it. |
| V | Reset and switch between the default pane angle and an offset position. Compare the same break with the mannequin out of the way. |
| 1 / 2 / 3 | Select a small, medium or large wave. The default is large. |
| B / Left Shift + B | Start a wave at the mannequin or at the surface under the cursor. Wait for the flash and ring to fade before sending the next wave. |
| T | Toggle one-fifth simulation speed. |
| Z | Zoom toward the cursor or restore the original camera. |
| R or Tab | Restore the mannequin and pane, clear all moving and attached effects, and reset health. Tab also changes models. |

## Review sequence

1. Click an arm close to its edge. Look for contact feedback at the cursor. Detach the same branch, kick it after landing, then break it down.
2. Reset and press G. Check the panel empties, the frame remains and the cyan pieces follow the animated rig. A cut removes two game HP. A cut that leaves a chip attached removes four in total. A second press has no effect until reset.
3. Reset and press 3, then B with the pane intact. Inspect the world lighting, scattered glass, radial ring and loose parts. Confirm that the ring, light and sparks expire. Press R and repeat on the other model.
4. Press V and click the pane twice near one corner. Check that a local opening forms. Press G to drop the remainder. Watch for bounces and confirm a miss leaves HP intact. V resets the room and brings the pane back.
5. Press C and right-click the forearm nearest the cases. Watch it deflect or tumble. Click the top case off center, then use Shift + B on the floor by the stack. Reset to restack the cases. Press C again for the clear floor.
6. Turn cases off, press H and click a plank twice. Reset, select 3 and use Shift + B on the center plank. The boards split into 14 colliding pieces. Compare the mannequin's health and attached parts with a second wave after the gap opens.
7. Press F1 and check the selected arena returns without lab props. The Surge profile returns to its conversion game mode.

## Impact presentation

`FArenaImpact` in `ImpactEvent.h` carries a region, world contact, outward direction, intensity, seed, sequence and separation flag. `PresentImpact` accepts increasing positive sequence numbers per rig. A rebuild keeps the last accepted number so delayed packets cannot replay a prior life. The seed controls initial spray and fragment variation. Chaos contacts can vary. Match scoring and health stay outside this presentation method.

Each rig reuses up to 128 spray meshes and 96 surface marks. Droplets sweep the segment they traveled. Marks use a flat triangle fan aligned to the first blocking face, with the perimeter sampled against the same component. A downward trace finds a support for each growing pool. The mesh follows its receiver and disappears when the receiver is removed. A reset releases the pool components. The sampling approximates curved edges and small gaps.

## Excessive effects

Press K until the HUD shows **Excessive**. Select 3 and press B, or right click an arm and then the released piece. Press T to follow the motion at one-fifth speed. Switch to Reduced with K to repeat the comparison after the reset.

The additional soft pieces use four procedural shapes. A curled tube and a broad ribbon bend along ten links. A lobed fragment and a tapered chip use shorter links with stronger bend resistance. One strand can stay attached to the moving joint for the first 0.52 seconds. Gravity then carries the free pieces down to the lab floor. The simulation also checks the rear wall. It omits prop, glass and body collisions for these presentation-only pieces.

The lab keeps up to 24 reusable soft meshes. Later bursts replace older slots. Pieces shrink in the final second and disappear at 5.75 seconds. Reset destroys the pool. Only Excessive adds these shapes. Reduced also skips spray and growing pools while keeping the detachable parts and their interactions available. Hybrid and Restrained use the regular parts with their respective spray settings.

The December 15 fixed 60 Hz test exercised all four presets on Manny, Quinn and Courier. The seeded strand tip moved 97.26 cm in half a second, with matching endpoints at 30 and 120 update calls per second. Each large wave produced five separations, 25 rigid pieces and zero remaining HP. Excessive added 24 soft pieces. Reduced added zero. The test checked slot reuse, expiry, duplicate event rejection and reset. These checks cover simulation and resource counts.

### Arena elimination hook

`AImpactRig::PresentElimination(bExcessive, Seed)` receives the viewing player's preference. The first down-state notification spends the current life’s event. Repeated snapshots cannot spawn a second burst. A false value also clears any pieces already on screen. The next `Rebuild` restores eligibility. Dedicated servers skip this presentation.

An arena burst contains eight pieces. Each sweeps its eleven nodes against static and dynamic world geometry once per simulation update. These traces never impart forces. The meshes have no gameplay collision or navigation effect. Their motion follows a local simulation, so final poses can differ on clients. In the lab, the approximated floor and wall remain in use for the higher piece count.

The arena regression in `-LabTest` creates a separate opponent above an 88 cm deck. It checks that the burst hits the deck, repeated down-state notifications stay idempotent, a reduced viewer sees no extra pieces and a new life permits one more burst. The hook leaves health, score and physics-bearing parts to the game mode.

## Character choice and provenance

The first native variant is **Relay-01 v1**, defined in [LabRigProfile.h](../Source/ModArena/LabRigProfile.h). It uses Manny as its primary body and Quinn as its alternate. Press Tab to compare their silhouettes. Press J to compare the fitted shell with the base mesh.

| Candidate | Close-up detail and editing | Rig compatibility | Decision |
| --- | --- | --- | --- |
| SKM_Manny_Simple | 92,178 triangles at LOD0 across two sections, three LODs, normal and packed material maps, plus two dedicated bent-normal textures. The body is an editable UE asset. | Shared SK_Mannequin, PA_Mannequin and six unarmed sequences. | Primary for the close-up coupling study. The original demo already uses Manny for its reference camera. |
| SKM_Quinn_Simple | 87,280 triangles at LOD0 across two sections, three LODs, normal and packed material maps. Separate body proportions make this a second fit check. The body is an editable UE asset. | Uses the same skeleton, physics asset and motion set. | Alternate for shell alignment, joint coverage and contact regression. |

Both meshes come from the local UE 5.9 installation under `Templates/TemplateResources/High/Characters/Content/Mannequins`. On December 15, 2026, SHA-256 comparisons matched both meshes, the skeleton, physics asset and all six clips against the local copies under `Content/Characters/Mannequins`. Neither mannequin folder contained editable FBX, Blender or Maya files. The source of the new shell is [LabGauntlet.cpp](../Source/ModArena/LabGauntlet.cpp), outside the ignored template folder. The variant reuses the supplied skeleton and body. [Courier-01](RigCourier.md) adds an independently imported full-body mesh under `/Game/Rigs/Courier`. Visual approval remains open.

| Local mesh | SHA-256 |
| --- | --- |
| Manny | `BE9F011191EE1887B97CD13BCE09886A6066C2FD62C619991070EC142184E1BF` |
| Quinn | `1EF45D92507A76D74A5E06737F94CAD40EB7D5F5769DFBB63F7F74E784A178C6` |

Epic supplies these template assets under Unreal's licensing terms. The repository excludes the template folder and the profile references the local installation's assets. Before distributing a game, creator kit or editable files, check the agreement applicable to that installation and the proposed package. Epic distinguishes source and object distribution and has additional conditions for development tools. See [Unreal Engine EULA, sections 1–4 and 7](https://www.unrealengine.com/eula/unrealengine). The project grants no independent license to Epic's assets.

## Armored forearms

The original shell in `LabGauntlet.cpp` scales to the distance between each elbow and wrist. Its segmented plates, wrist rings and paired mechanical faces use procedural mesh sections. The sleeve follows the animated lower arm. At separation the sleeve and glove leave together, while the matching socket follows the upper arm. Manny and Quinn provide the posed glove, skeleton and underlying body. A missing region name leaves health, sequence and detachment state unchanged. A hit on an unmapped bone can use a supported ancestor. If a valid forearm has no direct wrist or its reach lies outside 18–42 cm, the captured branch provides the fallback. Courier uses its own glove and base armor.

In the lab and arenas, Chaos simulates detached parts with rounded collision shapes. Arena pieces collide with world geometry and ignore player movement and visibility traces. A body-free arena pane can run the fracture simulation without applying lab health changes.

## In-game captures

[Impact](Lab/Lab_Ready.png) · [First cracks](Lab/Lab_Stress.png) · [Local break](Lab/Lab_Crack.png) · [Miss](Lab/Lab_Miss.png) · [Embedded glass](Lab/Lab_Glass.png) · [Shockwave](Lab/Lab_Shockwave.png) · [Loose fragments](Lab/Lab_Fragments.png)

## Verification

Run `.\BuildLab.ps1 -Test` with the editor closed. The sequence on all installed bodies checks collision contact, joint selection, repeat cuts, loose-part kicking and breaking, physical contact between a limb and the case stack, case movement after a wave and a cursor push, glass contact damage, blast response and effect cleanup. It also checks duplicate impact rejection, seeded replay, a wall, ramp, walkway, pool reuse, receiver removal and an independent arena pane. The rig checks sample actual bone positions in all six clips, check physics bodies for 13 regions and exercise missing names, parent and child cuts, mirrored sides and ragdoll transitions. A timber check compares two waves at the same origin with intact and broken cover. Three additional rigs drop authored forearms on a stair tread, an incline and an elevated platform. The log reports settled clearance and speed. Look for `LAB test complete` and no `Error: LAB` lines in `Saved/Coverage.log`.

For the variable-step test plus a rate sweep, run `.\BuildLab.ps1 -Test -LabRates 30,600,1000`. Each fixed-step run writes a separate `Saved/LabRate<rate>.log`. The checks cover contact and gameplay outcomes. The number of individual shard collisions and final debris poses can vary.

Run `.\Tools\TestLabPhotos.ps1` for rendered inspection. To run directly, launch the project with `-game -RenderOffscreen -LabSurvey` using the default lab map. A single-model sequence requests `Saved/Lab_Ready.png`, `Saved/Lab_Glass.png`, `Saved/Lab_Shockwave.png` `Saved/Lab_Fragments.png`, `Saved/Lab_Crack.png`, `Saved/Lab_Miss.png` and `Saved/Lab_Stress.png`, then exits. The survey captures one selected body. The regression cycles through every installed body.

### Combined physics stress test

Run `.\Tools\TestLabStress.ps1 -Cycles 6` with the current editor build. It launches one game process with graphics disabled, excludes a full warmup cycle and records 900 frame intervals. Each cycle runs for 150 simulation frames at 60 Hz. Manny, Quinn and Courier rotate in order when installed. The script accepts 1–60 cycles. Use a multiple of three to compare equal numbers of passes on all three models.

Every cycle releases all 80 glass pieces, starts a forward jog with lateral travel, traces three impacts on the moving body and fires the large wave while shards remain embedded. The checks require moving contact positions, continuing surface tracking, five separated branches and cleanup after rebuilding the room. They also check high-water limits of 128 drop meshes, 96 stains, 24 flexible pieces and 750 other effect components. Old components must be unregistered and the rig must return to its initial component count. The stress scene uses Excessive without changing saved preferences.

The results under `Saved/LabStress/<run>` include `LabStress.log`, `Frames.csv` and `Summary.json`. CSV frame 149 includes the cost of rebuilding. The script reports nearest-rank p50, p95, p99 and maximum wall time between successive game-mode ticks. These include engine scheduling and log overhead. Fixed simulation time does not determine the measured wall time. The default headless run does not measure graphical frame rate.

Add `-Rendered` for the separate offscreen 1280×720 run. Add `-MaxP99Ms` with an explicit budget to fail a run that exceeds it. Without a supplied budget the script treats timing as observational and fails on simulation, cleanup or data errors. Compare the same build, machine, mode and cycle count. Chaos contacts and frame intervals can vary.

The December 15 headless run `639329769889751117` completed six measured cycles and 900 intervals. Each model ran twice. Each cycle triggered three moving hits, released 80 shards, embedded seven or eight and left 25 rigid pieces after the wave. Counts peaked at 128 drop meshes, 96 stains, 24 flexible pieces and 201 other effect components. All restart checks returned to the 38-component baseline. Wall intervals measured 1.55 ms at p50, 6.51 ms at p95, 13.20 ms at p99 and 17.16 ms at maximum.

### Measured on December 15, 2026

The 60 Hz headless regression completed with no lab errors. The measurement below uses the distance from the head bone to the left foot bone, which excludes the extremities of the mesh. Both the base and Relay-01 profiles ran for each body.

| Model | Distance | Mapped physics bodies | Moving clips | Chained cuts | Separate right hand check |
| --- | --- | --- | --- | --- | --- |
| Manny | 154.3 cm | 13/13 | 6/6 | 12 | Passed |
| Quinn | 154.4 cm | 13/13 | 6/6 | 12 | Passed |
| Courier | 154.3 cm | 13/13 | 6/6 | 12 | Passed |

The three sets of three landing tests recorded 0.000 cm clearance within log precision and zero final linear speed. With seven boards broken, the initially shielded mannequin retained 81 HP on the two mannequin runs. These are simulation outcomes. They do not measure rendered frame rate or constitute visual approval.

## Comparison with QuankFree

Reference revision `eecdc4b` on main. The Godot ragdoll code uses rigid debris. The later web study contains the panel, glass contact and shockwave behavior in `web/src/panel-stage.js`, `glass-contacts.js` and `shockwave.js`. The bounded effects branch predates those studies. No models or scenes were transferred.

- **Fracture.** The UE pane generates 80 convex cells around the initial hit, with two jagged rings and 20 radial sectors. Adjacent pieces share edges. Local breaks also release unsupported islands. Chaos handles the released glass. Reset changes the pattern.
- **Contacts.** Pre-contact linear and angular motion are sampled separately. Cuts use relative motion at the contact point. Each piece can cut once. Up to 12 cuts, eight embedded chips and three cuts per region are allowed. The HUD counts cuts and lodged pieces separately.
- **Waves.** The three presets use the reference distances, strengths and separation limits. The lab ranks five major regions before detaching any of them. Each pulse can lift settled pieces. A weaker wave can leave a cracked pane standing and subsequent waves accumulate stress.
- **Regression.** The two-model sequence covers a full break and an offset miss, a partial opening, two successive small waves, a medium wave and a large wave. Check for the release of all 80 cells, intact HP on a miss and cleanup on reset. Contacts can vary between runs.

The rendered run `639329770311948485` passed the same 900 intervals at 1280 × 720. Wall intervals measured 6.81 ms at p50, 12.52 ms at p95 and 32.44 ms at p99. The worst interval was 8,562 ms during cycle 2 at frame 143. Packaging and shader work overlapped this run. Treat this as a functional result. It cannot establish normal gameplay performance.

With all builds stopped, two fresh rendered runs repeated the same 900 intervals each. Run `639329778970731251` recorded p95 9.97 ms, p99 15.43 ms and peak 27.14 ms. Run `639329779135728863` recorded p95 10.54 ms, p99 16.26 ms and peak 26.95 ms. No frame exceeded 28 ms in either run. The multi-second stall did not reproduce. These runs cannot distinguish resource contention from a cold shader cache or other startup work. No performance budget was applied.

## Remaining differences

UE projects contacts onto nearby triangles influenced by the same body region. The mark and lodged tip then follow the three animated vertices. If the mesh has no CPU-readable skin data or no matching triangle lies within 13 cm, the bone attachment remains active. Detached branches retain their marks. The test log reports triangle anchors and follow updates separately from total cuts. The pane uses a procedural pattern with a game stress threshold. Outside the authored sleeve, a detached branch retains the pose captured at release. Chaos moves a capsule fitted along the branch. Small pieces use rounded colliders. These shapes can leave visible gaps or clip nearby geometry, particularly on bent joints. Each cargo case has one box collider. The screen ring visualizes a world-space event. Lab waves sample the intact timber and cargo box transforms at launch. An obstructed path passes 18% of the wave strength. The stack receives the impulse together. This is a game approximation for these props. The timber uses split boards with a staggered join and simple color materials. Material-specific clothing responses remain open. The automated runs use muted audio.

## Phone previews

From the project root, run `.\BuildLab.ps1` and then `.\Tools\PreviewLab.ps1`. The opt-in `-LabPreview` path uses the normal glass and wave logic in an offscreen game session. The default clip shows glass, embedded shards and a wave. Pass `-Courier -Excessive` to show the imported character and the flexible effects in the same study. Pass `-Cases` to see the forearm hit the stack before a wave moves the cases. Use `-Timber` for a supported board, a shielded wave and the same wave after collapse. Use `-Motion` for the six animation samples at equal durations. The preview supplies a short vertical arc during the jump. Use `-Forearm` for close views of the worn shell, elbow socket and loose module. Playback is 0.4× speed, with 60 simulation ticks per second and 24 video frames per second. Audio and the interactive HUD are omitted.

Each run writes one dated 840 × 1050 H.264 MP4 under `Saved\Reviews`. The script checks capture success, decodes and counts all 156 frames, verifies format, duration and a 5 MiB ceiling, then prints one line with the path. Unreal output stays in `Saved\LabPreview-console.txt` and `Saved\LabPreview.log`. Use `-EncodeOnly` to reuse the latest frames in `Saved\PreviewFrames` when adjusting labels. If needed, pass `-FFmpeg` with the path to an FFmpeg executable with drawtext and H.264 support and ffprobe in the same directory. The files stay on the workstation.
