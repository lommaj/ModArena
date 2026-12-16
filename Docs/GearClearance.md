# First-person gear at arena walls

Run `Tools/TestGearClearance.ps1` in PowerShell 7.4 or later after building the editor module. This is a standalone practice test. It uses a separate offscreen D3D12 process for each arena and viewport, a disposable user directory, a 60 FPS test limit, disabled messaging and loopback binding. It does not require a running editor, server or desktop capture.

```powershell
.\Tools\TestGearClearance.ps1 -Maps PumpHouse -Widths 960
.\Tools\TestGearClearance.ps1
.\Tools\TestGearClearance.ps1 -ReviewRun <saved-run-name>
.\Tools\TestGearClearance.ps1 -Items Tide,Nova
.\Tools\TestGearClearance.ps1 -Items All -Widths 960
.\Tools\TestGearClearance.ps1 -Items All -Widths 960 -ReviewRun <saved-batch-name>
```

For offline review, repeat the original map, width and item filters with `-ReviewRun`. The saved run is under `Saved/GearClearance` with a module digest, editor logs and, after success, `measurements.csv`. The offline check reads the original logs. No image files are required or retained.

## Coverage

Omitting `-Items` preserves the full Pulse sweep at 960 × 540 and 1280 × 540. At each location it varies world FOV (80, 106, 125), quality or competitive graphics, and normal or reduced effects independently. All 96 cases require three rendered frames each.

Use `-Items` for a shorter sample per model. Choose one or more of Pulse, Tide, Nova, Flux, Comet, Vortex, Arc, Prism and Eclipse, or `All`. Even `-Items Pulse` runs the shorter sample. The same practice player visits the pickup locations and uses the bound selection keys in slot order. Each sample checks the local and authoritative selection, full inventory, catalog mesh and Ion material slot. The CSV adds `Item` and `Slot`. A mismatch or fallback fails the run.

Each item gets four cases per arena and width. Quality with normal effects uses FOV 80 at the first location and 125 at the second. Competitive with reduced effects reverses the FOVs. All nine items across both arenas take 72 cases (216 measured frames) at one width or 144 (432 frames) at both widths.

| Location | Physical checks |
| --- | --- |
| Pump House roller door | Forward wall 36 cm away under the low maintenance bridge |
| Pump House corner | Forward and right walls 36 cm away under the side deck |
| Spillway colonnade | Near the outer face of a support with a clear trace toward the directional light |
| Spillway culvert | Near the bypass wall under the deck with a blocked trace toward the light |

The test checks the real camera position and projection, the first-person mesh and procedural surfaces, and the local fill light. It transforms each vertex into first-person space and requires positive clearance from the near plane and the tested wall and ceiling planes. The light must use only the local lighting channel, with shadows, global illumination and reflections disabled. Clean view must hide every attached part and the fill.

## Pixel checks

The test holds the selected model at a fixed pose, disables HUD drawing and applies the two endpoints of the recharge timer to the actual view-model updater. It also requests clean view with the same camera. The comparison uses the rendered game viewport, after settling frames, and a core center projected from the camera mount.

- At least 3,000 pixels around the mount and 480 in the core region must differ from clean view by at least 30 on an 8-bit color channel.
- At least 100 of those core pixels must change by at least 16 between full and empty charge.
- The difference between the 90th and 10th percentiles of display luma for the changed pixels must be at least 35.
- At most 25 pixels in the central 29 × 29 reticle region may differ from clean view by more than 44. This allows small changes from temporal shading.

The same thresholds apply to each standard arena model at 540 pixels tall. The test samples the endpoints of the visual state directly, so it does not verify recharge timing, scoring, switch animation, multiplayer visibility or conversion catalogs. Use `Tools/TestGearProjection.ps1 -AllRates` for the separate catalog geometry and movement sweep.

## Rendered result

Run `20261216-170652-32824` passed 96 cases and 288 frames on D3D12. The smallest measured distance was 4.55 cm from the near plane and 14.13 cm from the walls. At least 1,256 core pixels changed between charge endpoints. No central reticle pixels exceeded the difference threshold. The component check excludes the editor's camera and frustum visualizations and still requires all four gameplay components and the isolated light.

Run `20261216-181019-50592` passed all 144 batch cases across 432 rendered frames using `Tools/TestGearClearance.ps1 -Items All`. Both arenas, 960 × 540 and 1280 × 540, and all nine base models were present. Minimum near clearance was 4.55 cm, wall clearance 11.18 cm and charge indication 631 pixels. This batch uses four representative poses per model, arena and aspect ratio. It supplements the denser Pulse run above.
