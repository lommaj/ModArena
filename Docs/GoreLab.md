# ModArena damage lab

Press **F2** in the desktop demo. **F1** returns to the selected arena, rules and practice choice. The lab uses the armored Manny and Quinn mannequins. It keeps a local health counter separate from match scoring.

| Input | What to observe |
| --- | --- |
| Left click the mannequin | The marker and spray start at the cursor trace contact. The hit branch briefly reacts, then blends back to animation. A fallen body receives a local physics response. |
| Right click a limb or head | The affected branch detaches at its supported joint. Its existing attached marks travel with it. A torso click makes a local hit. |
| Left click a loose part | Kick a moving or settled part into another short arc. |
| Right click a loose part | Split a larger part into smaller pieces. Smaller pieces break down without producing more pieces. |
| Left click the pane | The first hit cracks the pane around the cursor. Click again to break out a patch. Pieces that lose their connection to the frame also fall. |
| Right click the pane or press G | Release the rest of the glass. G starts at a repeatable point. Shards collide with each other, the frame, the floor and the animated physics bodies. |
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
6. Press F1 and check the selected arena returns without lab props.

## In-game captures

[Impact](Lab/Lab_Ready.png) · [First cracks](Lab/Lab_Stress.png) · [Local break](Lab/Lab_Crack.png) · [Miss](Lab/Lab_Miss.png) · [Embedded glass](Lab/Lab_Glass.png) · [Shockwave](Lab/Lab_Shockwave.png) · [Loose fragments](Lab/Lab_Fragments.png)

## Verification

Run `.\BuildLab.ps1 -Test` with the editor closed. The two-model sequence checks collision contact, joint selection, repeat cuts, loose-part kicking and breaking, physical contact between a limb and the case stack, case movement after a wave and a cursor push, glass contact damage, blast response and effect cleanup. Look for `LAB test complete` and no `Error: LAB` lines in `Saved/Coverage.log`.

For the variable-step test plus a rate sweep, run `.\BuildLab.ps1 -Test -LabRates 30,600,1000`. Each fixed-step run writes a separate `Saved/LabRate<rate>.log`. The checks cover contact and gameplay outcomes. The number of individual shard collisions and final debris poses can vary.

Run `.\Tools\TestLabPhotos.ps1` for rendered inspection. To run directly, launch the project with `-game -RenderOffscreen -LabSurvey` using the default lab map. A single-model sequence requests `Saved/Lab_Ready.png`, `Saved/Lab_Glass.png`, `Saved/Lab_Shockwave.png` `Saved/Lab_Fragments.png`, `Saved/Lab_Crack.png`, `Saved/Lab_Miss.png` and `Saved/Lab_Stress.png`, then exits. The survey is separate from the two-model regression.

## Comparison with QuankFree

Reference revision `eecdc4b` on main. The Godot ragdoll code uses rigid debris. The later web study contains the panel, glass contact and shockwave behavior in `web/src/panel-stage.js`, `glass-contacts.js` and `shockwave.js`. The bounded effects branch predates those studies. No models or scenes were transferred.

- **Fracture.** The UE pane generates 80 convex cells around the initial hit, with two jagged rings and 20 radial sectors. Adjacent pieces share edges. Local breaks also release unsupported islands. Chaos handles the released glass. Reset changes the pattern.
- **Contacts.** Pre-contact linear and angular motion are sampled separately. Cuts use relative motion at the contact point. Each piece can cut once. Up to 12 cuts, eight embedded chips and three cuts per region are allowed. The HUD counts cuts and lodged pieces separately.
- **Waves.** The three presets use the reference distances, strengths and separation limits. The lab ranks five major regions before detaching any of them. Each pulse can lift settled pieces. A weaker wave can leave a cracked pane standing and subsequent waves accumulate stress.
- **Regression.** The two-model sequence covers a full break and an offset miss, a partial opening, two successive small waves, a medium wave and a large wave. Check for the release of all 80 cells, intact HP on a miss and cleanup on reset. Contacts can vary between runs.

## Remaining differences

UE projects contacts onto nearby triangles influenced by the same body region. The mark and lodged tip then follow the three animated vertices. If the mesh has no CPU-readable skin data or no matching triangle lies within 13 cm, the bone attachment remains active. Detached branches retain their marks. The test log reports triangle anchors and follow updates separately from total cuts. The pane uses a procedural pattern with a game stress threshold. Each loose branch retains a single pose. Chaos moves a capsule fitted between the joint and its most distant child. Small pieces use rounded colliders. These shapes can leave visible gaps or clip nearby geometry, particularly on bent joints. Each cargo case has one box collider. Droplets still use a flat floor. The screen ring visualizes a world-space event. Obstacle shielding, timber panels and material-specific clothing responses remain open. These interactions are local to the lab. The automated runs use muted audio.

## Phone previews

From the project root, run `.\BuildLab.ps1` and then `.\Tools\PreviewLab.ps1`. The opt-in `-LabPreview` path uses the normal glass and wave logic in an offscreen game session. The default clip shows glass, embedded shards and a wave. Pass `-Cases` to see the forearm hit the stack before a wave moves the cases. Playback is 0.4× speed, with 60 simulation ticks per second and 24 video frames per second. Audio and the interactive HUD are omitted.

Each run writes one dated 840 × 1050 H.264 MP4 under `Saved\Reviews`. The script checks capture success, decodes and counts all 156 frames, verifies format, duration and a 5 MiB ceiling, then prints one line with the path. Unreal output stays in `Saved\LabPreview-console.txt` and `Saved\LabPreview.log`. Use `-EncodeOnly` to reuse the latest frames in `Saved\PreviewFrames` when adjusting labels. If needed, pass `-FFmpeg` with the path to an FFmpeg executable with drawtext and H.264 support and ffprobe in the same directory. The files stay on the workstation.
