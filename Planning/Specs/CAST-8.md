## Player experience

Every contestant should look convincing at gameplay distance and close up. Start the comparison after #296 receives player approval. Preserve each character's silhouette and team identity.

## Checks

- [x] Review the revised roster animations alongside Ranger. The player approved the movement shown in the December 22, 2026 preview, including the fast side reversals.
- [x] Compare Visor, Commando, Xan, CT, T, Trooper and Cryo with Ranger under consistent lighting. Record what to keep or refine for each face or helmet, hands, armor, materials and level of detail.
- [x] Check side reversals, foot contact, shoulders and grips with representative weapons for each mode. Include Xan's shoulder during a fast direction change. Compare bots with a remote human.
- [x] Re-run roster weight checks and verify that the chosen skin persists through elimination, fragments and respawn where applicable. Preserve movement and hit detection.
- [x] Record per-character results and player feedback. Keep visual reviews local. See [movement checks](https://github.com/lommaj/ModArena/blob/v1.3.1/Docs/ListenMotion.md) and [elimination checks](https://github.com/lommaj/ModArena/blob/v1.3.1/Docs/ContestantFalls.md).

## Baseline checks after approval

On December 22, 2026 the player approved Ranger's movement, shoulder deformation and weapon handling in #296. Running `Tools/TestRosterShoulders.py` in the Unreal editor found no stray leg or lower-arm weights in the upper regions checked on any of the eight rigs.

| Rig | Upper vertices checked |
| --- | ---: |
| Ranger | 10,203 |
| Visor | 8,018 |
| Commando | 9,063 |
| Xan | 11,055 |
| CT | 9,428 |
| T | 9,431 |
| Trooper | 9,547 |
| Cryo | 9,853 |

## Fast reversal measurements

The December 22 local pass keeps the approved Ranger unchanged. For the other seven rigs, Blender smoothed weights over connected shoulder and upper sleeve surfaces with a fade into the surrounding skin. Xan’s separate right plate now shares one blend of collar, upper arm and upper spine. Full-detail positions, triangles, materials, textures and weights outside the shoulder region match the originals. All three levels of detail retain their triangle counts. Unreal regenerated the reduced meshes, with small changes in simplification on Xan, T and Trooper.

Each rig used its own catalog weapon for two 1.4-second lateral cycles at 30 Hz. The table compares v1.4.0 and the revised assets using the same 84 poses per character. For each full-detail edge with midpoint 10–42 cm from the centerline and 130–164 cm above the reference floor, measure its greatest increase in length over the reference pose. Count each indexed edge once. UV seams can have duplicate geometry.

| Rig | Catalog and row (zero-based) | Worst extension in cm, before → after | Edges over 2 cm, before → after |
| --- | --- | ---: | ---: |
| Ranger | Arena 5 | 6.96 → 6.96 | 198 → 198 |
| Visor | Arena 7 | 6.76 → 2.86 | 90 → 18 |
| Commando | Circuit 5 | 5.94 → 3.49 | 95 → 31 |
| Xan | Circuit 6 | 5.62 → 2.54 | 155 → 9 |
| CT | Salt 2 | 7.45 → 3.34 | 90 → 24 |
| T | Salt 1 | 4.31 → 2.74 | 87 → 12 |
| Trooper | Relay 3 | 4.78 → 3.11 | 58 → 10 |
| Cryo | Arena 7 | 5.18 → 3.33 | 64 → 25 |

On Xan’s isolated 768-triangle right plate, peak positive extension dropped from 3.69 cm to below 0.01 cm. The measure cannot detect compression, clipping, contact with the floor or a distracting change in silhouette. The numbers serve as regression checks for the same rig and motion. Different weapon poses and mesh densities make cross-character rankings unreliable.

### Repeat locally

1. Run the Unreal commandlet described in `Tools/TestRosterShoulders.py` with `MODARENA_SHOULDER_DIR` set to a fresh geometry directory. Run `Tools/TestRosterSurfaces.py` separately for materials, maps and reduced mesh statistics.
2. Run `ModArena.QA.VisualAudit` on PumpHouse in practice DM with `-UseFixedTimeStep -FPS=30 -VisualAudit -RosterReview -MeasureOnly -StrafeFilm=<absolute pose directory>`. The test checks foot motion and trigger-hand alignment before writing the skin transforms. Omit `-MeasureOnly` for the local close-up and full-body review.
3. Run `python Tools/TestRosterMotion.py <geometry directory> <pose directory>` with NumPy installed. Keep the same poses when comparing two weight edits.

The saved skins passed the static check, LocomotionAnim, HandsAndGrips and FallReview. Circuit late join passed again after the edits in `Saved/Gear/b4f00c1a37ce42ef8f1c9215be041821`. See [remote motion coverage](../../Docs/ListenMotion.md) and [death and respawn coverage](../../Docs/ContestantFalls.md).

## Material and distance review, December 22

The approved Ranger is the control. All seven revisions retain the original 2048² color, normal, metallic, roughness and cavity maps. The materials reuse the existing samples. For armored rigs, metallic coverage controls how much of the original roughness to retain. The CT and T materials use a different curve to preserve matte cloth while distinguishing the smoother gear. The full-detail mesh positions, triangles and weights match the approved motion pass.

| Character | Decision for the local review | Check during playback |
| --- | --- | --- |
| Visor | Keep the head profile and gloves. Give metal panels a narrower highlight. | Visor against the face surround as the camera turns |
| Commando | Keep nonmetal face and hand regions unchanged. Retain more geometry on both reduced meshes. | Head silhouette and plated shoulders |
| Xan | Keep the shared right plate weights. Reduce roughness most on metal and preserve more geometry. | Helmet, knuckles and each plate as lighting changes |
| CT | Keep the matte uniform and original team colors. Increase contrast on smooth gear. | Mask, gloves and webbing remain distinct |
| T | Keep the original face and cloth geometry. Apply the same tactical finish as CT. | Exposed skin and equipment under the key light |
| Trooper | Preserve glove fabric, refine armor highlights and retain more geometry. | Shoulder outline and fingers against the grip |
| Cryo | Keep the original silhouette and color. Use the existing lower metallic coverage to vary highlights. | Head and gloves remain readable at range |

For Commando, Xan and Trooper the two reduced levels now have 11,198 and 5,248 triangles, up from 8,748 and 4,374. The 35,000-triangle close mesh and switching distances stay unchanged. The other five retain all three original counts. Reweighting simplification alone produced little improvement. The selected settings use 32% and 15% of the original triangle count. Performance with a crowded roster still needs a match benchmark.

To evaluate this change, measure the distance from each full-detail triangle center to the nearest point on the reduced mesh in the reference pose. The table shows the 95th percentile, in millimeters. Head samples use Z above 156 cm, absolute X below 15 cm and Y above −10 cm. Shoulder samples use Z above 134 cm and absolute X above 21 cm.

| Rig and region | Middle before → after | Far before → after |
| --- | ---: | ---: |
| Commando head | 4.21 → 3.07 | 6.87 → 6.36 |
| Xan shoulder | 3.77 → 3.01 | 6.57 → 5.78 |
| Trooper shoulder | 5.24 → 3.91 | 7.54 → 7.10 |

Run the PumpHouse visual audit above with `-RosterSurfaces` in place of `-RosterReview`. The camera travels from the head and weapon to a full-body view. It checks the sight line and requires all three automatic mesh levels on every rig. Use `-MeasureOnly` to skip frame output. The surface audit also reports open edges on some reduced meshes, including Ranger. Inspect for visible gaps at transitions.

[Uneven-ground tests](../../Docs/RosterGround.md) passed on all eight rigs, including inclined strafes and a split step. [Remote motion checks](../../Docs/ListenMotion.md) passed all 40 observations across five loopback modes. The editor also passed the final LocomotionAnim, RosterGround, HandsAndGrips and FallReview runs after the asset edits. On December 22, 2026 the player approved all seven finishes and distance changes in the table, shoulder motion and visible boot contact on stairs. This completed [#299](https://github.com/lommaj/ModArena/issues/299).
