# First-person gear at arena walls

Run `Tools/TestGearClearance.ps1` in PowerShell 7.4 or later after building the editor module. This is a standalone practice test. It uses a separate offscreen D3D12 process for each arena and viewport, a disposable user directory, a 60 FPS test limit, disabled messaging and loopback binding. It does not require a running editor, server or desktop capture.

```powershell
.\Tools\TestGearClearance.ps1 -Maps PumpHouse -Widths 960
.\Tools\TestGearClearance.ps1
.\Tools\TestGearClearance.ps1 -ReviewRun <saved-run-name>
.\Tools\TestGearClearance.ps1 -Items Tide,Nova
.\Tools\TestGearClearance.ps1 -Items Lance,Glacier -Maps PumpHouse -Widths 960
.\Tools\TestGearClearance.ps1 -Motion -Items Lance,Glacier -Maps PumpHouse -Widths 960
.\Tools\TestGearClearance.ps1 -Items All -Widths 960
.\Tools\TestGearClearance.ps1 -Items All -Widths 960 -ReviewRun <saved-batch-name>
.\Tools\TestGearClearance.ps1 -Motion -Items Pulse,Eclipse -Maps PumpHouse -Widths 720
.\Tools\TestGearClearance.ps1 -Motion -Widths 720,960,1280,1920
.\Tools\TestGearClearance.ps1 -Motion -Widths 720,960,1280,1920 -ReviewRun <saved-motion-name>
```

For offline review, repeat the original map, width and item filters with `-ReviewRun`. The saved run is under `Saved/GearClearance` with a module digest, editor logs and, after success, `measurements.csv`. The offline check reads the original logs. No image files are required or retained.

## Coverage

Without `-Motion` or `-Items` the runner preserves the full Pulse sweep at 960 × 540 and 1280 × 540. At each location it varies world FOV (80, 106, 125), quality or competitive graphics, and normal or reduced effects independently. All 96 cases require three rendered frames each.

The Pulse receiver is `SM_Pulse158`. Use `-LegacyPulse` with `-ReviewRun` for earlier `SM_Pulse` logs. Keep the logical selector `-Items Pulse` for either version.

Use `-Items` for a shorter sample per model. Even `-Items Pulse` runs the shorter sample. The CSV adds `Item` and `Slot`. Every sample checks the catalog mesh, matching action and Ion material slot. A mismatch or fallback fails the run.

| Items | CSV slots | Selection and checks |
| --- | --- | --- |
| Pulse, Tide, Nova, Flux, Comet, Vortex, Arc, Prism, Eclipse | 1–9 | The practice player visits the pickup locations and uses the bound keys in slot order. Each case checks local and authoritative selection and full inventory. |
| Lance | 10 | The review mount displays the Instagib row with `SM_LanceSleeve` and its private arm. The right glove stays hidden and the support hand stays out of view. |
| Glacier | 11 | The review mount displays the InstaFreeze row with `SM_Glacier158`, both gloves and no private arm. |

Slots 10 and 11 are test identifiers. The review mount preserves the practice inventory. Selecting both rails uses mask 1536. `-Items All` includes all eleven models. To replay an older nine-item batch with mask 511, specify `-Items Pulse,Tide,Nova,Flux,Comet,Vortex,Arc,Prism,Eclipse`.

Each item gets four cases per arena and width. Quality with normal effects uses FOV 80 at the first location and 125 at the second. Competitive with reduced effects reverses the FOVs. All eleven items across both arenas take 88 cases (264 measured frames) at one width or 176 (528 frames) at both default widths.

| Location | Physical checks |
| --- | --- |
| Pump House roller door | Forward wall 36 cm away under the low maintenance bridge |
| Pump House corner | Forward and right walls 36 cm away under the side deck |
| Spillway colonnade | Near the outer face of a support with a clear trace toward the directional light |
| Spillway culvert | Near the bypass wall under the deck with a blocked trace toward the light |

The test checks the real camera position and projection, the first-person mesh and procedural surfaces, and the local fill light. It transforms each vertex into first-person space and requires positive clearance from the near plane and the tested wall and ceiling planes. The light must use only the local lighting channel, with shadows, global illumination and reflections disabled. Clean view must hide every attached part and the fill.

## Pixel checks

The test holds the selected model at a fixed pose, disables HUD drawing and applies the two endpoints of the recharge timer to the actual view-model updater. It also requests clean view with the same camera. After settling frames, the test measures coverage around the projected receiver mount. The core and charge checks share one disk of radius 6.5% of the viewport height. The disk centers on the mount for the nine arena models, the ten-bar receiver display for Lance and the rear cyan slit for Glacier.

- At least 3,000 pixels around the mount and 480 in the core region must differ from clean view by at least 30 on an 8-bit color channel.
- At least 100 of those core pixels must change by at least 16 between full and empty charge.
- The difference between the 90th and 10th percentiles of display luma for the changed pixels must be at least 35.
- At most 25 pixels in the central 29 × 29 reticle region may differ from clean view by more than 44. This allows small changes from temporal shading.

The same thresholds apply to all eleven models at 540 pixels tall. The test samples the endpoints of the visual state directly, so it does not verify recharge timing, scoring, switch animation, multiplayer visibility or live mode selection. Use `Tools/TestGearProjection.ps1 -AllRates` for the separate catalog geometry and movement sweep.

## Movement at a wall

`-Motion` selects all eleven items by default and accepts the same `-Items` filter. Widths of 720, 960, 1280 and 1920 at a fixed 540 pixels high cover 4:3, 16:9, ultrawide and 32:9. Each item runs all four poses at 80°, 106° and 125° on each map and viewport. The full four-width run covers 1,056 cases and 4,224 viewport readbacks. The default motion timeout is 600 seconds per process. Repeat `-Motion` and the original filters for offline replay.

| Pose | Pump House / Spillway | Graphics | Effects |
| --- | --- | --- | --- |
| Sprint and turn | Shutter / sun | Quality | Normal |
| Rise and turn | Corner / shade | Quality | Reduced |
| Drop and turn | Shutter / sun | Competitive | Normal |
| Land and turn | Corner / shade | Competitive | Reduced |

Each case starts with a rested dynamic pose. The fixture drives the real motion calculation at 60 updates per second, feeding lateral speed, turn, airborne state and vertical velocity. The landing case gives the rig four grounded updates after the fall. The presenter consumes the inputs synchronously and the fixture returns control to the original aim before the next world tick. The player remains at the measured wall. The rendered frames show rest, the resulting moving pose, recovery at that same pose and clean view. This isolates framing from changes to the background. It does not exercise traversal physics or measure sustained frame rate.

* The moving mount must shift at least half a pixel and at least 300 visible pixels must change by 32 or more levels from rest. Recovery must retain the same projected mount within 0.01 pixel.
* The reticle check combines all three visible states against the clean background. The normal clearance, coverage and charge checks still apply.
* The test projects every shell and moving ornament through the live first-person transform and the local player's viewport matrix. Edges that continue below the window are cut at the bottom of the screen before measuring the right margin. A margin below one pixel fails. The CSV adds `Pose`, `ShiftPx`, `Moved` and `RightPx`.
* Starting with 1.5.8 PT75 the straight Lance forearm can enter through the lower right corner. For its private garment alone, measure the right margin over the upper 75% of the frame and require the entire terminal ring below the bottom edge. The metal cuff, receiver, rails and all other weapons retain the full-height check. Near-plane and wall tests still include every garment vertex. Older garment margins measured the full screen height and cannot be compared directly.

## PT10 baseline

PT10 measured `SM_LanceSleeve` and the previous `SM_Lance` Glacier with its five-bar rear display. Use the PT10 verifier at `52f473d` for those logs. Repeat the sweep on `SM_Glacier158` before crediting the new model.

Run `20261226-024242-27000` passed eight rail cases across 24 frames in Pump House at 960 × 540. The command used `-Items Lance,Glacier -Maps PumpHouse -Widths 960`. Both models left the central reticle clear. In the reduced-effects corner, Lance produced 4,059 visible pixels, including 1,048 in the gauge region and 308 that changed with recharge.

| Model | Minimum near clearance | Minimum wall clearance | Minimum changed charge pixels |
| --- | --- | --- | --- |
| Lance | 2.89 cm | 1.69 cm | 223 |
| Glacier | 1.90 cm | 1.06 cm | 1,651 |

### Earlier arena runs

Run `20261216-170652-32824` passed 96 cases and 288 frames on D3D12. The smallest measured distance was 4.55 cm from the near plane and 14.13 cm from the walls. At least 1,256 core pixels changed between charge endpoints. No central reticle pixels exceeded the difference threshold. The component check excludes the editor's camera and frustum visualizations and still requires all four gameplay components and the isolated light.

Run `20261216-181019-50592` passed all 144 batch cases across 432 rendered frames using `Tools/TestGearClearance.ps1 -Items All`. Both arenas, 960 × 540 and 1280 × 540, and all nine base models were present. Minimum near clearance was 4.55 cm, wall clearance 11.18 cm and charge indication 631 pixels. This batch uses four representative poses per model, arena and aspect ratio. It supplements the denser Pulse run above.

### Sprint and jump coverage

Run `20261216-224929-9344` passed all 864 cases and 3,456 D3D12 frames on December 16. Each of the nine models ran through sprint with a turn, ascent, descent and landing in Pump House and Spillway. The four widths were 720, 960, 1280 and 1920 at height 540, each at fields of view of 80°, 106° and 125°. The closest approach to the near plane was 4.35 cm and the nearest wall margin was 11.05 cm. The narrowest right edge margin was 9.88 pixels. No model entered the central reticle check. At least 482 pixels changed with charge and 7,482 with motion. Minimum observed movement was 2.31 pixels.

These are repeatable pose and clearance measurements. They leave the subjective feel of the animation and the appearance of other kits for separate review.
