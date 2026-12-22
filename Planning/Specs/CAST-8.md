## Player experience

Every contestant should look convincing at gameplay distance and close up. Start the comparison after #296 receives player approval. Preserve each character's silhouette and team identity.

## Checks

- [ ] Compare Visor, Commando, Xan, CT, T, Trooper and Cryo with Ranger under consistent lighting. Record what to keep or refine for each face or helmet, hands, armor, materials and level of detail.
- [ ] Check side reversals, foot contact, shoulders and grips with representative weapons for each mode. Include Xan's shoulder during a fast direction change. Compare bots with a remote human.
- [ ] Re-run roster weight checks and verify that the chosen skin persists through elimination, fragments and respawn where applicable. Preserve movement and hit detection.
- [ ] Record per-character results and player feedback. Keep visual reviews local. See [movement checks](https://github.com/lommaj/ModArena/blob/v1.3.1/Docs/ListenMotion.md) and [elimination checks](https://github.com/lommaj/ModArena/blob/v1.3.1/Docs/ContestantFalls.md).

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

The weight check is static. Keep the fast reversal on Xan in the motion review and inspect the shoulder during the direction change. No visual decisions on the other seven contestants have been recorded yet.
