# Pump House and Spillway lighting studies

On December 15, 2026 the Win64 development game ran five passes per arena under Foundry rules. All 30 images were rendered at 1280 × 720 with the standard camera. Each pass repeated the clearance checks. Pump House passed 84 of 84 and Spillway passed 116 of 116. The tests cover static exits and selected lanes, with details in the [indoor](../Maps/PumpHouse.md) and [outdoor](../Maps/Spillway.md) route sheets.

## Materials at player height

The neutral pass whitens fixture light colors and glowing environment materials, and hides exponential fog. It preserves the positions and intensities of the lights, sky, material colors and exposure. The sky still adds blue light outdoors. The reference objects use the [Poly Haven surface library](SurfaceSources.md).

| Location | Neutral | Final |
| --- | --- | --- |
| Pump aisle | ![Neutral pump aisle](PumpHouse/Neutral0.png) | ![Cool roof light on wet concrete](PumpHouse/Final0.png) |
| South service corridor | ![Neutral service pipes](PumpHouse/Neutral2.png) | ![Amber lamp over the pipe trench](PumpHouse/Final2.png) |
| Spillway channel | ![Neutral channel and gates](Spillway/Neutral0.png) | ![Haze on the eastern gatehouse](Spillway/Final0.png) |
| Culvert | ![Neutral storm outlets](Spillway/Neutral2.png) | ![Warm lamps and sunlit columns](Spillway/Final2.png) |

* **Indoor.** The 2 m concrete tile carries across the broad floor. Irregular puddle edges interrupt the roof reflection and leave matte strips beside the drains. The paired painted lines and the 27 cm service grate remain distinct at eye level. Surface wear reads most clearly on the rust-colored casings and pipes. The roof lamps and clerestory lights clip to white. The ribs, handrails and floor below them remain legible.
* **Outdoor.** Each 4.08 m concrete panel leaves a 2 cm expansion joint. The water sheen changes at the joints and catches the green supply case. The lower yard uses a 2 m compacted soil tile and the ridge uses a 2.46 m gravel tile. Dark runoff surrounds the culvert outlets. The 2.70 m rock texture covers generated crags. Near rock ridges have actual relief against the farther skyline. The repeating block shapes of the low covers remain conspicuous. Reed silhouettes use instanced geometry.

| Pump House gallery | Spillway ridge |
| --- | --- |
| ![View along the gallery toward the opposite bridge](PumpHouse/Final1.png) | ![Light ridge gravel above the darker compacted soil](Spillway/Final1.png) |

## Render diagnostics

| Map | Nanite triangles | Lumen overview |
| --- | --- | --- |
| Pump House | ![Pump House triangle coverage](PumpHouse/Nanite0.png) | ![Pump House scene and reflections](PumpHouse/Lumen0.png) |
| Spillway | ![Quarry triangle coverage](Spillway/Nanite0.png) | ![Quarry scene and reflections](Spillway/Lumen0.png) |

* **Nanite.** Dense colored triangles follow the quarry crags and loose rubble. The large planar walls, gallery, gate faces and slab panels show sparse, wide triangles. Cylinder-based pump bodies and pipe runs, text and reeds have black areas in the triangle view. They are visible in the final render. The logs reported no material compile failures, missing usage flags or default material warnings.
* **Lumen.** The scene and hardware reflection panels retain the main walls, floor, pump bodies, rock banks and gatehouse. Small labels and drain fittings show yellow culling. Isolated pieces of outdoor gravel have pink surface cache gaps. A black central mask obscures part of the upper diagnostic panels, so coverage behind that mask is unverified. The normal game frame has no matching black patch. Pillars cast connected shadows onto the damp floor. No broad light leak through the deck or rear wall was apparent in these views.

## Shade to daylight

| Past pump P-04 | Leaving the culvert |
| --- | --- |
| ![P-04 in motion](PumpHouse/Pan1.png) | ![Culvert lip facing gate 03](Spillway/Pan1.png) |

The indoor camera moves from (280, 1510) to (280, 100) while turning from yaw −75° to −6°. The outdoor camera travels east along Y 1110 from X 16 to 1786 and turns from −10° to −52°. Both use capsule height 92 cm and pitch −4°. Three frames sample each continuous pan. At the culvert mouth, the near column passes in front of the gatehouse and the ladder shadow remains attached to the wall. The amber work lamps and dark pipe recesses give way to a sunlit yard without losing the gate numbers. The deepest recesses lose some detail. Fixed exposure shows no obvious brightness jump between samples. These samples cannot rule out a single-frame artifact.

## Reproduction

Run [TestStudies.ps1](../../Tools/TestStudies.ps1) from the project directory after building the editor target. It saves three views per pass in `Saved/Studies/PumpHouse` and `Saved/Studies/Spillway`. View 0 faces down the main aisle, view 1 is the upper path and view 2 is the service passage. Use `-Map Spillway -Study Lumen` to repeat one pass against its normal reference. Avoid concurrent photo surveys because Unreal writes the same initial filenames.

The script checks image dimensions, timestamp, file hashes, contrast, view mode markers, map checks and material errors. It also samples an 80 × 45 grid. The values below are mean absolute RGB channel differences from the matching normal frame on a 0–255 scale. A near-zero difference across all three views can indicate an ignored diagnostic mode. Image quality requires separate visual review.

| Map | Neutral 0 / 1 / 2 | Nanite 0 / 1 / 2 | Lumen 0 / 1 / 2 |
| --- | --- | --- | --- |
| Pump House | 6.47 / 7.72 / 8.24 | 71.87 / 57.18 / 58.32 | 30.59 / 26.85 / 21.45 |
| Spillway | 8.71 / 7.67 / 7.73 | 106.18 / 106.84 / 64.31 | 31.64 / 30.63 / 21.49 |

## Clearance during matches

The earlier survey predates the current match check. With the pane installed, a player-sized sweep along Pump House's lower gallery struck the frame near X 615 at Y 1390. Moving the center 140 cm toward the wall, to Y 1515, cleared the route. The match test sweeps a capsule through this lane before breakage, during the debris effect and after restoration. Both Foundry and Orbit passed all three states, the original 84 clearance checks and the two glass rule settings.

Spillway now runs 156 checks per profile. The extra 40 sweep a player capsule from inside toward each of four perimeter rails at five positions and two heights, 1450 and 2920 cm. Each sweep must start clear and meet the rail at its expected distance. All 40 passed with both profiles. Both arenas and the training room also passed a fall from below the floor with lateral and downward velocity. Afterward the player was grounded back at spawn with full health, zero velocity, active spawn protection and the same score.

Run `./Tools/TestArena.ps1` for both profiles on the three layouts. The routes and player settings are covered in [Arena review](../ArenaReview.md).
