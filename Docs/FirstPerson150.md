# First-person framing for 1.5.0

Candidate for VIEW-1 through VIEW-6. Player sign-off is pending. All positions in the composition tables are percentages of the active image measured from the upper left. The world horizon remains halfway down the picture at level aim.

## Camera and equipment

`ArenaView::Framing` derives the profile from the displayed catalog form on every update. Each affected pack has its own forms. The local pawn uses the displayed slot and a followed teammate uses the confirmed slot. This also resets the lens when leaving a pack. The independent weapon projection and camera-relative mount move together. The world lens, eye position, collision capsule, controller direction and server shot origin are unchanged.

The table uses stable hip poses at 16:9. Coordinates are forward, right and up in centimeters. Angles are pitch, yaw and roll in degrees. Depth is the Unreal first-person scale applied around the eye. The size multiplier is applied to the animated model.

| Reference | Lens | Depth | Size | Center | Rotation |
| --- | ---: | ---: | ---: | --- | --- |
| Previous default and Squad Fortress | 76° | 0.309 | 1 | 52, 16.2, −12.25 | 2, −5.5, −15 |
| Modern Strike · Wave | 73° | 0.309 | 0.95 | 56, 19.6, −13.15 | 2.15, −4, −7 |
| Unreal Shooter · Vault | 74° | 0.315 | 1 | 56.5, 21.2, −11.5 | 0.2, 2.5, −11 |
| Arena · Vortex | 76° | 0.309 | 0.98 | 56.75, 14.4, −13 | −4.5, −4, −11 |

* Modern Strike brings the rifle up over a mirrored support hand. The support palm follows each handguard and transitions to the magazine or pump during reload. Reach and Salt Prism use a smaller scale and a different yaw. Compact items retain their own handling. For fully raised sights, Salt Prism and Reach retain the smaller rifle scale. Both keep the receiver 54 cm forward, then compensate the vertical position using the authored optic center to hold the same sight line. The former full-size Salt Prism muzzle reached 38.10 cm in a 36 cm wall test.
* Unreal Shooter places the launcher farther right. Duet uses less yaw. Vault and Nexus keep a larger body on wide screens.
* Arena puts the muzzle inward and down. Tide, Eclipse, Prism, Nova and Flux receive individual angular adjustments. Ranged Arena receivers carry a charge gauge because the original crystal is hidden by the imported shells.
* On narrow displays the shared fit limits weapon width and the tactical and heavy profiles also bring the stock inward. Squad Fortress, Surge and fixed kits retain their original on-screen composition. A uniform camera-origin scale keeps the sleeve clear of the near plane at peak recoil without shifting the projected silhouette.

## Weapon handling

With full motion, the local view lets the barrel trail a turn and settle as the player stops. Heavier weapons trail farther. Firing starts a weapon-specific return and a short squeeze of the grip. Sustained fire restarts the impulse without stacking an unlimited offset. The knife keeps its own thrust. Flux reaches forward on contact and returns without firearm recoil. Its three-segment charge gauge sits on the rear of the gauntlet. Reloading and grenade throws take priority in Modern Strike. Alignment at full aim uses the authored optic position.

Stable view, reduced motion, the lowest effects preset and following another player disable this additional motion. None of it issues a camera rotation or alters the shot direction.

The editor test `ModArena.Gear.WeaponHandling` exercised all 36 forms at 30, 60, 144 and 1000 Hz, including burst limits and resets. The separate geometry sweep still samples the earlier reference motion for repeatability. It passed 21,312 cases and does not measure the new transient offsets. Use the rendered clearance test and a match to check those offsets.

## Measurements at rest

`VIEW_FRAMING` logs positions at 1920×1080 and world FOV 106°. Wave uses its authored front sight at local (41.73, 0, 5.7) for comparison. The other two anchors are the center of the muzzle. The design ranges are composition guides, separate from the reticle and visibility checks.

| Anchor | 1.4.1 x, y | 1.5.0 x, y | Guide x, y |
| --- | --- | --- | --- |
| Wave front sight | 57.39, 56.46 | 61.48, 57.93 | 60–63, 55–59 |
| Wave muzzle | 56.00, 57.22 | 59.72, 58.58 | — |
| Vault muzzle | 58.82, 65.27 | 65.93, 65.75 | 65–75, 60–70 |
| Vortex muzzle | 58.48, 64.07 | 57.69, 69.84 | 55–62, 67–73 |

Projected shell bounds use every LOD0 vertex before clipping. A bottom above 100% means the handle continues off screen.

| Shell | 1.4.1 left, top, right, bottom | 1.5.0 left, top, right, bottom |
| --- | --- | --- |
| Wave | 55.35, 52.37, 81.78, 98.13 | 59.38, 53.70, 84.03, 97.61 |
| Vault | 55.68, 58.04, 83.36, 107.30 | 62.38, 58.21, 85.76, 100.85 |
| Vortex | 54.24, 54.20, 87.31, 105.01 | 53.48, 57.73, 80.17, 100.15 |

## Validation results

* All 21,312 geometry cases passed for 37 catalog entries, 36 forms and 48 sampled poses. The minimum share of visible shell vertices was 81.5%. The minimum measured shell depth was 11.29 cm and minimum reference glove depth was 10.08 cm against the 10 cm near plane.
* Salt Prism at 24° and Reach at 42° passed all 72 positions in the scoped wall sweep. Across the two rifles the closest wall gap was 0.277 cm and the minimum near-plane gap was 0.881 cm. The sight centers remained on the original projected rays to 0.0001 pixel.
* Six aim rooms passed. The two Pump House Circuit routes exercised all nine models, checking 166 and 111 accepted uses respectively, each paired with an action cue. Neither route reported a charge or cooldown mismatch.
* The Modern Strike inventory run passed all nine kits, two team restrictions, armor, 18 live actions and the return to Pulse. The inventory test checks the actual field of view against the two scope settings, the unchanged knife lens and the standard firearm aim multiplier. The offline checker requires eight pellets per Fold shot and no projectile cue for either knife swing. The Wave drill fired 18 rounds across hip and raised aim. The handling drill fired 13 Wave, ten Skip, two Fold and one Salt Prism rounds and checked brass, smoke and a broken pane.
* `ModArena.Gear.BaseCombat`, `ModArena.Gear.HandsAndGrips` and `ModArena.Gear.StableView` passed separately.
* All 108 motion checks on the nine base Arena weapons passed at 1280×540 across 432 rendered frames. The smallest measured clearances were 1.04 cm at the near plane and 0.58 cm at the wall. The smallest visible change in a charge indicator was 448 pixels. Flux initially failed 11 of its 12 checks before the rear gauge was fitted. The 100-pixel minimum was unchanged.
* All 24 rendered Pulse and Vortex comparisons passed across 96 frames at 960×540. Minimum margins were 1.04 cm at the near plane, 3.77 cm at the wall and 172.65 pixels at the right edge. The moving model shifted by at least 2.36 pixels and changed at least 2,156 model pixels. The charge indicator changed at least 789 pixels.
* The 960×540 comparisons use a level camera with horizon at row 270. All six takes reported eye heights of 158 cm standing and 118 cm during the scripted dip. A 180 cm vertical span projected to 120.57 pixels at 540 cm and 64.78 pixels at 1,005 cm along the camera axis. The 100 cm cover edge at 460 cm projected to row 315.61 standing and 284.15 lowered. These are geometric spans before occlusion.

## Repeatable checks

From the repository root, after building `ModArenaEditor`, run the following in PowerShell 7.4 or later.

```powershell
./Tools/TestGearProjection.ps1 -AllRates
./Tools/TestGearClearance.ps1 -Maps PumpHouse -Widths 960 -Items Pulse,Vortex -Motion
./Tools/TestGearClearance.ps1 -Maps PumpHouse -Widths 1280 -Motion
./Tools/TestLobby.ps1 -Case Aim
./Tools/TestLobby.ps1 -Case SaltInventory
./Tools/TestLoadout.ps1 -Arenas PumpHouse -Pack Circuit
./Tools/TestLoadout.ps1 -Arenas PumpHouse -Pack CircuitAlt
./Tools/PreviewPerspective.ps1
```

The first two scripts retain measurements and logs under `Saved/GearProjection` and `Saved/GearClearance`. Neither stores image sequences.

1. Projection runs in standalone practice with the null renderer. It mounts each catalog entry on the local pawn and checks world FOV, eye position, controller rotation, stable pose, support contact and clean view. It then projects imported LOD0 geometry and the reference glove through Unreal’s first-person and scene matrices. The reticle exclusion area is a centered square with side length 5% of viewport height. The sweep covers 1440×1080, 1920×1080, 3440×1440 and 5120×1440, world FOV 80°, 106° and 125°, full and reduced motion, and sampling at 30, 60, 144 and 1000 Hz. The six samples are rest, sprint, firing while strafing, rise, drop and landing. The equip transition is intentionally excluded. A separate scope check steps each precision rifle from hip to full aim at nine fractions on each display. It tests the shell, muzzle and reference glove against the near plane and a 36 cm forward wall. At full aim the original optic ray must project within 0.01 pixel.
2. Wall clearance runs with the D3D12 renderer, normal practice inventory, pickup and selection on Pump House. The player stands 36 cm from a shutter or corner. Each comparison reads the resting, moving, recovering and clean views. It checks the near plane, wall gap, right edge, charge feedback, motion and center clearance. It hides HUD drawing to isolate the weapon pixels.
3. The six aim rooms, nine-kit inventory check and both Circuit passes use live controls in the null renderer. Verify primary, secondary, zoom and charge events in the logs. Run `./Tools/ConfirmSaltInventory.ps1 -Log <SaltInventory.log>` to check a completed inventory run offline. For the separate Saltworks firing drill, use the match URL `/Engine/Maps/Entry?game=/Script/ModArena.SaltRunMode?Arena=Saltworks?Profile=Foundry?Front=Match` and `-game -StrikeDrill -UseFixedTimeStep -FPS=30 -ExecCmds="Automation RunTests ModArena.QA.StrikeDrill" -TestExit="Automation Test Queue Empty"`. The default sequence tests the magazine and grenade inputs. Add `-WaveReview` for firing and sights or `-HandlingReview` for casings and smoke. Omitting `?Front=Match` disables first-person equipment.
4. The film uses a fixed 30 Hz path, a 960×540 view for each take and a 106° world lens. Wave, Vault and Vortex each get three seconds. The previous 1.4.1 mount plays above the proposed view. The same 56 cm lateral excursion, scripted 40 cm crouch-height drop and two cosmetic fire cues repeat in both halves. This is an editor-only comparison. It uses a center marker, leaves the pawn's local eye offset unchanged and sends no gameplay shots. The game camera path must agree within 0.05 cm across all six takes. Run `./Tools/ExportPhonePreview.ps1 -Source <finished.mp4>` for a phone copy. After verifying the copy, remove the numbered frames and large review encode. Keep the test log and expire shared previews after 24 hours.

## Limits of the checks

`AArenaMode::Pulse` takes the authoritative start and direction from the eyes and controller. Neither is derived from the first-person muzzle. The sweep checks those inputs and the reticle exclusion area. The projectile, spread, penetration, collision and hit rules remain independent of the local weapon transform. The offscreen film does not test networked hit registration.

The rendered wall samples cover two Arena weapons at 960×540 and all nine at 1280×540. Coverage of additional weapons and aspect ratios is geometric. Player review in the actual modes still needs to cover HUD overlap, scoped transitions in motion, alternate-fire appearance, moving reload hands, opponent visibility above cover and comfort during prolonged play. Keep VIEW-6 open until the framing is approved.
