# ModArena damage lab

Press **F2** in the desktop demo. **F1** returns to the selected arena, rules and practice choice. The lab uses the armored Manny and Quinn mannequins. It keeps a local health counter separate from match scoring.

| Input | What to observe |
| --- | --- |
| Left click the mannequin | The marker and spray start at the cursor trace contact. The hit branch briefly reacts, then blends back to animation. A fallen body receives a local physics response. |
| Right click a limb or head | The affected branch detaches at its supported joint. Its existing attached marks travel with it. A torso click makes a local hit. |
| Left click a loose part | Kick a moving or settled part into another short arc. |
| Right click a loose part | Split a larger part into smaller pieces. Smaller pieces break down without producing more pieces. |
| Left click the pane | Break out a patch around the cursor. Pieces that lose their connection to the frame also fall. |
| Right click the pane or press G | Release the rest of the glass. G starts at a repeatable point. Shards collide with each other, the frame, the floor and the animated physics bodies. |
| V | Reset and switch between the default pane angle and an offset position. Compare the same break with the mannequin out of the way. |
| B | Trigger the stylized shockwave once per reset. Hold left Shift and press B at a visible surface to move the origin. An intact pane scatters, five major branches separate on a fresh rig and a burst of smaller fragments travels outward. An orange light and sparks fade as the ring expands. |
| R or Tab | Restore the mannequin and pane, clear all moving and attached effects, and reset health. Tab also changes models. |

## Review sequence

1. Click an arm close to its edge. Look for contact feedback at the cursor. Detach the same branch, kick it after landing, then break it down.
2. Reset and press G. Check the panel empties, the frame remains and the cyan pieces follow the animated rig. Each embedded shard removes four game HP. A second press has no effect until reset.
3. Reset and press B with the pane intact. Inspect the world lighting, scattered glass, radial ring and loose parts. Confirm that the ring, light and sparks expire. Press R and repeat on the other model.
4. Press V and click the pane near one corner. Check that a local opening forms. Press G to drop the remainder. Watch for bounces and confirm a miss leaves HP intact. V resets the room and brings the pane back.
5. Press F1 and check the selected arena returns without lab props.

## In-game captures

[Impact](Lab/Lab_Ready.png) · [Local break](Lab/Lab_Crack.png) · [Miss](Lab/Lab_Miss.png) · [Embedded glass](Lab/Lab_Glass.png) · [Shockwave](Lab/Lab_Shockwave.png) · [Loose fragments](Lab/Lab_Fragments.png)

## Verification

Run `.\BuildLab.ps1 -Test` with the editor closed. The two-model sequence checks collision contact, joint selection, repeat cuts, loose-part kicking and breaking, glass contact damage, blast response and effect cleanup. Look for `LAB test complete` and no `Error: LAB` lines in `Saved/Coverage.log`.

Run `.\Tools\TestLabPhotos.ps1` for rendered inspection. To run directly, launch the project with `-game -RenderOffscreen -LabSurvey` using the default lab map. A single-model sequence requests `Saved/Lab_Ready.png`, `Saved/Lab_Glass.png`, `Saved/Lab_Shockwave.png` `Saved/Lab_Fragments.png`, `Saved/Lab_Crack.png` and `Saved/Lab_Miss.png`, then exits. The survey is separate from the two-model regression.

On December 15, 2026 the automated run passed on Manny and Quinn. The full pane released 76 convex pieces. Contacts varied with animation and step timing. Both offset tests left the mannequin at 100 HP. The rendered views show a separate run. The blast on a fresh rig separated five branches and created 25 loose parts including the gibs. A separate rendered run captured the views above. Both tests used muted audio. The impact, glass and blast sounds still need a listening pass.

## Prototype limits

Hit locations use the rig's animated physics shapes. The separation planes still follow the existing 13 supported joints. Loose-part interaction uses approximate segment shapes and a flat floor. A Voronoi fracture is generated on first impact. Every piece has its own procedural mesh and slightly inset convex Chaos collision shape. Pattern and launch variation use a local random stream. R changes the pattern. The solver determines contacts. A small fast fragment can stick if its edge meets a physics body before the floor or frame. The game uses a speed and orientation threshold to determine sticking. Only attached chips deal glass damage. Subsequent strikes on the same pane release existing cells. The glass material and fracture pattern approximate real glass. There is no stress simulation. The ring is a screen overlay centered on the 3D event. The light, sparks, detached branches and loose pieces live in world space. Effect counts are bounded and reset with the rig. These interactions are local to the lab.
