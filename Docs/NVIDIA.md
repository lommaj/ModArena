# NVIDIA client settings

## Reflex Low Latency

In a Windows game open Escape or F10, select **NVIDIA Reflex**, then press Enter or an arrow key. The setting takes effect immediately. Off is the initial default. The game stores the preference in the local `ModArena.View` section of GameUserSettings. A client with no compatible device or with more than one pacing provider sees **Unavailable** and keeps the saved preference for a future supported session. The dedicated server excludes the Reflex plugin and its build dependency.

The game uses Epic's bundled Reflex 1.6 library. It requests ordinary low-latency mode, leaves the game frame limit alone and keeps the same latency markers active for both measurements. The game checks the current mode when drawing the menu. If integrating a separate DLSS package, ensure there is only one active Reflex provider. Repeat the latency and persistence tests with DLSS on and off.

## Measuring the difference

Run `./Tools/TestReflex.ps1` in PowerShell 7.4 or later after an editor build. Add `-PackageRoot <Windows job directory>` for a packaged Development game. Use `-Arena Spillway` for the outdoor comparison. Use a supported GPU and avoid simultaneous rendering, profiling or build jobs. The test uses a real D3D swap chain with VSync disabled. The window is started hidden. No footage or timing data leaves the machine.

The first process uses NullRHI to exercise the unavailable path. Four game launches then share a new isolated user folder. The test exercises the real menu action, verifies persistence on relaunch, and turns the option back off. Each measurement repeats a fixed camera pan from the Pump House or Spillway start with no opponents. The first 200 frames warm up and the next 360 supply the comparison. The default test is GPU-heavy by design, using a 1920 × 1080 viewport and a 150% screen percentage. This supersampling is confined to the test. DLSS and frame generation are absent.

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
