# NVIDIA client settings

## Reflex Low Latency

In a Windows game open Escape or F10, select **NVIDIA Reflex**, then press Enter or an arrow key. The setting takes effect immediately. Off is the initial default. The game stores the preference in the local `ModArena.View` section of GameUserSettings. A client with no compatible device or with more than one pacing provider sees **Unavailable** and keeps the saved preference for a future supported session. The dedicated server excludes the Reflex plugin and its build dependency.

The game uses Epic's bundled Reflex 1.6 library. It requests ordinary low-latency mode, leaves the game frame limit alone and keeps the same latency markers active for both measurements. The game checks the current mode when drawing the menu. If integrating a separate DLSS package, ensure there is only one active Reflex provider. Repeat the latency and persistence tests with DLSS on and off.

## Measuring the difference

Run `./Tools/TestReflex.ps1` in PowerShell 7.4 or later after an editor build. Add `-PackageRoot <Windows job directory>` for a packaged Development game. Use `-Arena Spillway` for the outdoor comparison. Use a supported GPU and avoid simultaneous rendering, profiling or build jobs. The test uses a real D3D swap chain with VSync disabled. The window is started hidden. No footage or timing data leaves the machine.

Six launches share a fresh, isolated settings folder. A NullRHI launch checks the unavailable menu. Two measured launches check Off and switch On. With On saved, a rendered launch disables the bundled pacing handler for that process using `t.DisableCustomTickRateHandler=1`. The menu must report Unavailable and ignore a toggle. Two more measured launches check that the game restores On and can switch Off again. Each measurement repeats a fixed camera pan from the Pump House or Spillway start with no opponents. The first 200 frames warm up and the next 360 supply the comparison. The default test is GPU-heavy by design, using a 1920 × 1080 viewport and a 150% screen percentage. This supersampling is confined to the test. DLSS and frame generation are absent.

The plugin reports an exponentially smoothed interval from simulation start to GPU render completion. The median and p95 in Results.csv summarize those readings. They exclude peripheral polling, display processing and scan-out. The test checks for 360 positive latency readings, checks that the median GPU time occupies at least 80% of the median frame interval and verifies the in-game cap and VSync are both zero. The 80% check identifies the workload and does not set a frame-rate target.

## Windows results on the RTX 3090

Development package 20261215-202008 passed all eight launch checks before this comparison. The four entries per row are median milliseconds from four separate launches, in order. Each used 360 readings. The driver was 621.24.

| Map | Off | Switched on | Restored on | Switched off | Median GPU time range |
| --- | ---: | ---: | ---: | ---: | ---: |
| Pump House | 51.003 | 21.052 | 20.906 | 50.906 | 13.566–14.139 |
| Spillway | 42.347 | 19.041 | 19.306 | 42.831 | 11.410–11.546 |

All eight measured launches reported VSync off and a zero frame cap at both checkpoints. Local results are under Saved/Reflex in 20261215-202516-6036 and 20261215-202617-6036. The earlier editor game test is in 20261215-201840-39384. NullRHI verified the disabled UI path. Testing a physical non-NVIDIA GPU and combining Reflex with DLSS remain outstanding.

Two packaged clients completed a 2–0 Pump House rematch on the previously staged server over loopback. A separate UE source server preflight on the updated project generated `MODARENA_REFLEX 0` and no Reflex link input. This preflight did not rebuild or replace the server binary.

## DLSS Super Resolution

The target is 1920 × 1080 input reconstructed to 3840 × 2160, with the HUD drawn at output resolution. Verify both render extents on a packaged client, compare against native 4K on the same camera path and check thin geometry, bright edges, particles and fast turns. Disable dynamic resolution and frame generation for this comparison. Test the existing renderer on hardware without DLSS.

On December 15, [NVIDIA's UE plugin listing](https://developer.nvidia.com/rtx/dlss) specified Preview 2 only for its UE 5.9 beta. The local installation is 5.9.0 release CL 61469031. The beta is outside this build. Use a compatible release for the game. An isolated experiment with a preview package requires separate approval of [NVIDIA's SDK terms](https://github.com/NVIDIA/DLSS/blob/main/LICENSE.txt) and cannot establish support for shipping.

## Packaged 4K baseline

The 20261215-205845 Windows client ran both Quality surveys on the RTX 3090 at 3840 × 2160 with 100% screen percentage. The collector verified all six PNG dimensions, dynamic resolution off and t.MaxFPS zero. The game has no DLSS or frame generation installed. The hidden benchmark uses two GPU frames in flight to control offscreen queue growth. This does not affect the ordinary game. Server archive staging was using the disk during this run.

| Quality run | Raw warm frames | Raw median / p99, ms | Median / p95 / p99 outside capture frames, ms | Median / p95 GPU outside capture frames, ms |
| --- | ---: | ---: | ---: | ---: |
| Pump House | 204 | 24.470 / 870.255 | 24.462 / 25.849 / 26.116 | 23.991 / 25.454 |
| Spillway | 240 | 20.222 / 859.597 | 20.214 / 22.493 / 23.113 | 19.698 / 22.227 |

The first 1.5 seconds form the cold interval. Each survey makes three synchronous screenshot requests. They coincided with every interval above 100 ms. The separate analysis excludes the exact logged frame IDs, independent of duration. In Pump House they were 92, 179 and 268. In Spillway they were 97, 199 and 308. Raw summaries and traces remain unchanged. A capture-free run is preferable for judging frame pacing. The figures above are a reference for a future comparison with DLSS. They do not verify the DLSS input size, image quality, latency or performance.

```powershell
./Tools/TestPerformance.ps1 -PackageRoot "$HOME\ArenaPackages\20261215-205845" -Scene PumpHouse,Spillway -Preset Quality -Width 3840 -Height 2160 -BenchmarkQueue
./Tools/MeasureSurveyFrames.ps1 -Report Saved/Performance/20261215-210636-27824
```

Use the newly printed performance folder for a repeat. The analysis rejects runs where the Unreal log counter wraps or the three captures cannot be mapped to warm frames.

## Render scale regression check

The Windows client 20261215-213001 passed TestReflex on both arenas with the default 150% workload. The menu restored the saved preference on relaunch, returned to Off and handled NullRHI. Each rendered step reported 360 valid samples. The figures are median simulation-to-render completion times in milliseconds.

| Arena | Off | Enabled | Relaunch | Disabled again | Local Saved/Reflex folder |
| --- | ---: | ---: | ---: | ---: | --- |
| Pump House | 51.95 | 21.95 | 21.89 | 51.42 | 20261215-213436-28324 |
| Spillway | 41.65 | 19.02 | 18.79 | 43.00 | 20261215-213524-28324 |

This workload uses a 1080p window. Separate [4K render scale tests](Performance.md#saved-render-scale) verify the scene and HUD sizes. Reflex with DLSS still needs testing.

## Reflex at 4K output

The following commands repeat the comparison on the same packaged client. Use a quiet GPU and run one job at a time.

```powershell
$package="$HOME\ArenaPackages\20261215-221508"
foreach ($scale in 50,100) {
    foreach ($arena in 'PumpHouse','Spillway') {
        .\Tools\TestReflex.ps1 -PackageRoot $package -Arena $arena -FourK -ScreenPercentage $scale
    }
}
```

The client requests a 3840 × 2160 window with `-ForceRes` on this 3440 × 1440 desktop. The test reads the viewport at both checkpoints and measures scene size before temporal reconstruction throughout the pan. The independent [render scale check](Performance.md#saved-render-scale) covers HUD size. A 4K render window measures the GPU workload. It does not establish 4K display output or click-to-photon latency.

All times are median milliseconds from the bundled Reflex markers on the RTX 3090. Each row shows four separate launches. The column after On checks that the game recovered the saved setting after the temporary loss of the pacing handler. The last column converts the median frame time from the first On launch to frames per second.

| Arena | Scene input | Off | On | Restored On | Off again | FPS with Reflex On |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Pump House | 1920 × 1080 | 36.845 | 17.163 | 17.425 | 37.543 | 92.2 |
| Pump House | 3840 × 2160 | 90.994 | 31.849 | 31.796 | 91.739 | 39.9 |
| Spillway | 1920 × 1080 | 33.996 | 17.527 | 16.942 | 34.268 | 99.7 |
| Spillway | 3840 × 2160 | 72.815 | 27.698 | 27.580 | 72.792 | 49.2 |

The four runs share the 20261215-221508 release executable. Its hash matched the archive manifest. Under Saved/Reflex the Pump House runs are 20261215-223944-34580 and 20261215-224132-15564. The Spillway runs are 20261215-224048-15564 and 20261215-224247-15564. Each contains Results.csv and the individual frame traces.

All 16 timed launches reported 561 consistent scene observations, TSR enabled, dynamic resolution disabled, VSync off and a zero frame cap. For each arena the 360 camera samples matched across both render sizes and all four settings to the trace's two decimal places. The tests used no opponents. Native 4K costs considerably more GPU time here. The 50% setting cuts the pixel count of the scene to one quarter and still renders the 4K output.

The rendered fallback test passed in all four runs. It disabled the bundled handler on the same GPU. A physical non-NVIDIA adapter was unavailable. DLSS and the additional Reflex provider shipped with the NVIDIA plugin were absent, so their coexistence remains unverified.
