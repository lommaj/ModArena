# First-person gear at arena walls

Run `Tools/TestGearClearance.ps1` in PowerShell 7.4 or later after building the editor module. This is a standalone practice test. It uses a separate offscreen D3D12 process for each arena and viewport, a disposable user directory, a 60 FPS test limit, disabled messaging and loopback binding. It does not require a running editor, server or desktop capture.

```powershell
.\Tools\TestGearClearance.ps1 -Maps PumpHouse -Widths 960
.\Tools\TestGearClearance.ps1
.\Tools\TestGearClearance.ps1 -ReviewRun <saved-run-name>
```

For a partial run, supply the original map and width filters to `-ReviewRun`. The saved run is under `Saved/GearClearance` with a module digest, editor logs and, after success, `measurements.csv`. The offline check reads the original logs. No image files are required or retained.

## Coverage

The default sweep uses 960 × 540 and 1280 × 540. At each location it varies world FOV (80, 106, 125), quality or competitive graphics, and normal or reduced effects independently. All 96 cases require three rendered frames each.

| Location | Physical checks |
| --- | --- |
| Pump House roller door | Forward wall 36 cm away under the low maintenance bridge |
| Pump House corner | Forward and right walls 36 cm away under the side deck |
| Spillway colonnade | Near the outer face of a support with a clear trace toward the directional light |
| Spillway culvert | Near the bypass wall under the deck with a blocked trace toward the light |

The test checks the real camera position and projection, the first-person mesh and procedural surfaces, and the local fill light. It transforms each vertex into first-person space and requires positive clearance from the near plane and the tested wall and ceiling planes. The light must use only the local lighting channel, with shadows, global illumination and reflections disabled. Clean view must hide every attached part and the fill.

## Pixel checks

The test holds the Pulse starter model at a fixed pose, disables HUD drawing and applies the two endpoints of the recharge timer to the actual view-model updater. It also requests clean view with the same camera. The comparison uses the rendered game viewport, after settling frames, and a core center projected from the camera mount.

- At least 3,000 pixels around the mount and 480 in the core region must differ from clean view by at least 30 on an 8-bit color channel.
- At least 100 of those core pixels must change by at least 16 between full and empty charge.
- The difference between the 90th and 10th percentiles of display luma for the changed pixels must be at least 35.
- At most 25 pixels in the central 29 × 29 reticle region may differ from clean view by more than 44. This allows small changes from temporal shading.

The thresholds are regression checks for this model and resolution. The test samples the endpoints of the visual state directly, so it does not verify recharge timing, scoring, switching, multiplayer visibility or the rest of the catalog. Use `Tools/TestGearProjection.ps1 -AllRates` for the separate catalog geometry and movement sweep.

## Rendered result

Run `20261216-170652-32824` passed 96 cases and 288 frames on D3D12. The smallest measured distance was 4.55 cm from the near plane and 14.13 cm from the walls. At least 1,256 core pixels changed between charge endpoints. No central reticle pixels exceeded the difference threshold. The component check excludes the editor's camera and frustum visualizations and still requires all four gameplay components and the isolated light.
