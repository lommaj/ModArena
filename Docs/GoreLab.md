# ModArena damage lab

Press **F2** in the desktop demo. **F1** returns to the selected arena, rules and practice choice. The lab uses the armored Manny and Quinn mannequins. It keeps a local health counter separate from match scoring.

| Input | What to observe |
| --- | --- |
| Left click the mannequin | The marker and spray start at the cursor trace contact. The hit branch briefly reacts, then blends back to animation. A fallen body receives a local physics response. |
| Right click a limb or head | The affected branch detaches at its supported joint. Its existing attached marks travel with it. A torso click makes a local hit. |
| Left click a loose part | Kick a moving or settled part into another short arc. |
| Right click a loose part | Split a larger part into smaller pieces. Smaller pieces break down without producing more pieces. |
| G or click the cyan glass | The pane breaks. Loose slivers fall, while shards with valid mannequin contacts attach to the moving rig. The HUD lists the number embedded and remaining HP. |
| B | Trigger the stylized shockwave once per reset. An intact pane scatters, five major branches separate on a fresh rig and a burst of smaller fragments travels outward. An orange light and sparks fade as the ring expands. |
| R or Tab | Restore the mannequin and pane, clear all moving and attached effects, and reset health. Tab also changes models. |

## Review sequence

1. Click an arm close to its edge. Look for contact feedback at the cursor. Detach the same branch, kick it after landing, then break it down.
2. Reset and press G. Check the panel empties, the frame remains and the cyan pieces follow the animated rig. Each embedded shard removes six game HP. A second press has no effect until reset.
3. Reset and press B with the pane intact. Inspect the world lighting, scattered glass, radial ring and loose parts. Confirm that the ring, light and sparks expire. Press R and repeat on the other model.
4. Press F1 and check the selected arena returns without lab props.

## In-game captures

[Impact](Lab/Lab_Ready.png) · [Embedded glass](Lab/Lab_Glass.png) · [Shockwave](Lab/Lab_Shockwave.png) · [Loose fragments](Lab/Lab_Fragments.png)

## Verification

Run `.\BuildLab.ps1 -Test` with the editor closed. The two-model sequence checks collision contact, joint selection, repeat cuts, loose-part kicking and breaking, glass contact damage, blast response and effect cleanup. Look for `LAB test complete` and no `Error: LAB` lines in `Saved/Coverage.log`.

Run `.\Tools\TestLabPhotos.ps1` for rendered inspection. To run directly, launch the project with `-game -RenderOffscreen -LabSurvey` using the default lab map. A single-model sequence requests `Saved/Lab_Ready.png`, `Saved/Lab_Glass.png`, `Saved/Lab_Shockwave.png` and `Saved/Lab_Fragments.png`, then exits. The survey is separate from the two-model regression.

On December 15, 2026 the automated run passed on Manny and Quinn. Each fresh pane produced eight contacts and left 52 HP. The blast on a fresh rig separated five branches and created 25 loose parts including the gibs. A separate rendered run captured the views above. Both tests used muted audio. The impact, glass and blast sounds still need a listening pass.

## Prototype limits

Hit locations use the rig's animated physics shapes. The separation planes still follow the existing 13 supported joints. Loose-part interaction uses approximate segment shapes and a flat floor. Glass contact is selected by seeded traces at shatter time. Shards move to those contacts in the local bone space. The pane and debris use stylized proxy geometry. The ring is a screen overlay centered on the 3D event. The light, sparks, detached branches and loose pieces live in world space. Effect counts are bounded and reset with the rig. These interactions are local to the lab.
