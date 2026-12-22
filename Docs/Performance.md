# ModArena performance baseline

**December 15, 2026 · Windows · 2560 × 1440 and 1440 × 810 at 100% render scale**

These measurements are observational. Performance budgets remain open. **Foundry showed long frame stalls even after other Unreal jobs finished.** Reducing the resolution cut the length and frequency of these stalls. Their cause remains unresolved. The separate lab and environment camera runs had substantially steadier timing.

## Test machine and build

* The machine used an Intel Core i7-13700K with 16 cores and 24 logical processors, 63.8 GiB of visible RAM, an NVIDIA GeForce RTX 3090 on driver 32.0.16.2124, and Windows 11 Pro build 26300.
* The UE 5.9 development game ran through UnrealEditor-Cmd with D3D12, hardware ray tracing, offscreen rendering, sound disabled, VSync disabled and no frame cap. The initial source base was `b8e31973e524c1dcbd1dc4b6d78c97d5182b7fd8` plus local changes. [First capture metadata](Art/Benchmarks/Run.json) includes the exact DLL SHA-256 and worktree status before the soil import and subsequent gameplay edits. [Isolated 1440p](Art/Benchmarks/Foundry1440/Run.json) and [isolated 810p](Art/Benchmarks/Foundry810/Run.json) used the same later DLL.
* Quality used Lumen screen probe downsampling 16, reflection downsampling 1 and shadow quality 5. Competitive used 32, 2 and 2. Each engine process logged the effective settings. The optional field camera was off. Film grain, edge darkening and color fringing are separate from the graphics preset. No geometric lens distortion was applied.

## Isolated Foundry retest

| Resolution | Preset | Cold p95 / p99 | Warm p95 / p99 | Game CPU p95 | Render CPU p95 | GPU p95 | Peak sampled resident MiB | Lap seconds |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 2560 × 1440 | Quality | 28.23 / 124.12 | 11.88 / 245.79 | 1.85 | 6.88 | 13.17 | 5656 | 6.877 |
| 2560 × 1440 | Competitive | 11.90 / 164.47 | 18.86 / 225.16 | 1.80 | 6.54 | 11.71 | 5480 | 8.407 |
| 1440 × 810 | Quality | 7.18 / 36.55 | 6.28 / 67.31 | 1.87 | 6.15 | 6.13 | 5383 | 6.896 |
| 1440 × 810 | Competitive | 6.61 / 34.50 | 5.85 / 68.70 | 1.87 | 5.76 | 5.68 | 5546 | 6.915 |

The [1440p trace set](Art/Benchmarks/Foundry1440/) contains 26 Quality and 29 Competitive warm frames over 100 ms. GPU p99 stayed below 14 ms in both cases. Several slow frames coincide with render-thread samples over 200 ms. At [810p](Art/Benchmarks/Foundry810/) there were six and seven warm frames above 100 ms respectively. The unusually long Competitive lap at 1440p reached all four waypoints. A single pass per setting cannot establish how often this occurs in a visible game window.

## Initial 2560 × 1440 capture

Each cell is in milliseconds unless marked otherwise. Cold covers the first 1.5 seconds of gameplay after the benchmark command. Warm includes the rest of that process. The machine's shader, disk and OS caches were retained. This comparison includes launch settling and excludes engine boot. It cannot measure an empty-cache first install.

| Scene | Preset | Cold p95 / p99 | Warm p95 / p99 | Game CPU p95 | Render CPU p95 | GPU p95 | Peak sampled resident MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Foundry | Quality | 31.36 / 118.05 | 45.59 / 196.03 | 1.86 | 8.22 | 12.26 | 5194 |
| Foundry | Competitive | 29.74 / 119.17 | 22.00 / 178.22 | 1.92 | 9.69 | 11.29 | 5188 |
| Effects lab | Quality | 11.34 / 14.98 | 11.46 / 14.32 | 4.46 | 11.36 | 10.23 | 3307 |
| Effects lab | Competitive | 10.61 / 11.91 | 10.69 / 12.99 | 4.44 | 10.58 | 9.59 | 3300 |
| Pump House pan | Quality | 13.71 / 16.54 | 14.39 / 15.40 | 1.78 | 14.41 | 13.10 | 3327 |
| Pump House pan | Competitive | 12.80 / 16.55 | 13.32 / 14.83 | 1.77 | 13.36 | 12.00 | 3345 |
| Spillway pan | Quality | 14.04 / 18.35 | 12.96 / 14.45 | 1.77 | 12.97 | 11.76 | 3399 |
| Spillway pan | Competitive | 18.32 / 27.06 | 11.88 / 13.56 | 2.17 | 11.90 | 10.82 | 3422 |

The [summary](Art/Benchmarks/Summary.csv) also records sample counts, median, GPU p99 and texture pool usage. [Frame traces](Art/Benchmarks/) retain camera position, pitch and yaw for each frame. Wall time measures actual intervals between game-thread frame completions. Game and render CPU figures exclude idle time. GPU measurements come from the latest available RHI timestamp and can lag. These threads overlap. The figures cannot be added to estimate presentation time.

The Foundry lap took 6.997 s on Quality and 6.922 s on Competitive. There were 24 and 25 warm frames over 100 ms respectively, while GPU p99 remained under 13 ms. Offscreen command submission can bunch frames, and other engine test processes overlapped these captures. The measurements alone do not identify the cause. The Pump House and Spillway passes include three screenshot readbacks each and are diagnostic only.

## Matching the runs

1. Run [TestArena.ps1](../Tools/TestArena.ps1) separately. Both Foundry and Orbit passed in all three layouts in this session. The [check log](Art/Benchmarks/Checks.txt) contains the six completions, the two lab completions, route times, visual markers and seed.
2. Run [TestPerformance.ps1](../Tools/TestPerformance.ps1) after other Unreal jobs exit. It runs the Foundry course, the full lab sequence and two camera pans on both presets. Use `-Scene Foundry -Repeats 2` for fresh process repeats. Results live in a timestamped folder under `Saved/Performance`. Do not run simultaneous surveys because the initial engine capture filenames are shared.
3. For a lower-resolution comparison use `-Width 1440 -Height 810`. The script reports frame times without thresholds. Gameplay checks and trace validity still determine whether a run completes.

The [benchmark collector](../Source/ModArena/ArenaBenchmark.cpp) only runs with `-ArenaBenchmark` and `ModArena.Benchmark`. It keeps frames in memory until exit. The collector samples resident memory and streaming demand every 60 frames. Zeros between samples mean no memory poll. Percentiles use the nearest rank of positive readings. The collector seeds the game random stream with 7919. The lab additionally seeds individual impact events with their sequence multiplied by 2654435761 modulo 2³². Matching seeds do not guarantee identical physics at different frame rates.

The Foundry run measures acceleration, braking and three jumps before traversing (-1100, -305), (1100, -305), (1100, 305), (-1100, 305) and back to the start. The lab starts at (-410, 0, 130), pitch −5°, yaw 0°. Both lab runs exercised both models, the heavy burst, repeated waves, contact and cleanup.

## Visual comparison

Each preset followed the [same indoor and outdoor pans](Art/LightingReview.md). At the three sampled positions, the largest coordinate difference between presets was 0.324 cm. Both presets passed all 84 Pump House and 116 Spillway checks. The original 1440p frames are in `Saved/Performance/20261215-175256-36172` on the capture machine. Each filename combines the scene, preset, repetition and sample number.

* The near pump dial, P-04 label, distant valves and silhouette of the support column remained distinct in both presets. Wet areas in the aisle still reflected the roof lights. The slightly softer reflections on Competitive were easier to see near the floor than on the painted metal.
* The culvert lip, ladder rungs, gate numbers, overhead lines and hard shadow boundaries remained visible through the outdoor turn. The three sampled positions show no obvious large smear or missing texture. A complete motion review still needs continuous playback and a player moving across the bright opening.
* Peak estimated streaming demand was 6 MiB in Foundry, 2 MiB in the lab, 38 MiB indoors and 50 MiB outdoors on both presets. The reported pool was 1000 MiB in every case. No over-budget streaming warning appeared. This is the engine's estimate of streamable content, excluding other GPU allocations.

## Foundry pacing investigation

All four Quality runs used the same seed and course at local revision 40b318b. Other builds had finished. The warm portion starts after 1.5 seconds. Capture requests one PNG at each of the first three corners. Times are milliseconds except the last column, which locates the slowest interval on the wall clock.

| Size | Capture | Game p95 | Render p95 | GPU p95 | Frame p95 | Frame p99 | Worst | Time (s) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1440 × 810 | Off | 1.834 | 6.098 | 5.830 | 6.315 | 61.518 | 100.344 | 6.068 |
| 1440 × 810 | On | 1.759 | 5.725 | 5.918 | 5.694 | 63.599 | 464.726 | 7.033 |
| 2560 × 1440 | Off | 1.776 | 7.040 | 12.522 | 50.557 | 202.469 | 273.485 | 5.813 |
| 2560 × 1440 | On | 1.756 | 6.260 | 12.498 | 8.101 | 269.490 | 704.169 | 10.250 |

The four runs under Saved/Performance end in -28420. Each includes the twelve slowest warm intervals with position, game thread, render thread and GPU times. Six screenshots were saved in the capture runs. The periodic stalls survived when capture was off. Capturing increased the worst observed frame for both sizes. Game thread p95 stayed below 2 ms. These are single-run comparisons on an offscreen viewport, so they cannot establish normal on-screen frame rates or prove a driver cause.

A separate `-FinishFrame` trial set r.FinishCurrentFrame to 1 in the benchmark process. Its 1440p p99 was 215.761 ms and 810p p99 was 57.535 ms. Both worst frames increased relative to the uncaptured runs, reaching 303.139 and 108.083 ms. The option remains a diagnostic. The normal game configuration is unchanged.

### Offscreen queue test

Use `Tools/TestPerformance.ps1 -Scene Foundry -Preset Quality -BenchmarkQueue -Repeats 2`. The collector inserts one GPU fence per sampled frame and waits on the render thread for the sample from two frames ago. This bounds the backlog of work submitted without a swap-chain presentation. The code requires the offscreen, benchmark and queue flags together. It sets no frame-rate target. The run logs confirm t.MaxFPS 0, VSync off, 100% screen percentage and the same GI, reflection and shadow settings. Each run completed the same movement checks. No image-quality setting changed.

| Resolution | Unqueued p99 (ms) | Bounded p99 (ms), two runs | Bounded worst (ms), two runs |
| --- | ---: | ---: | ---: |
| 1440 × 810 | 61.518 | 7.125, 6.780 | 8.394, 8.094 |
| 2560 × 1440 | 202.469 | 13.403, 13.321 | 13.849, 13.766 |

The paired results are under Saved/Performance in folders ending in -27680. A slower median is expected when the game waits for submitted work. The steady intervals track GPU time more closely. The result applies to the Foundry offscreen harness and excludes screenshot readback. It does not demonstrate an improvement to live desktop play.

## Capture-free resolution checks

Use `./Tools/TestPerformance.ps1 -PackageRoot <job> -MeasureRaster -BenchmarkQueue -Width 3840 -Height 2160 -ScreenPercentage 50` with an instrumented Development package. Omit the package option for the rebuilt editor. Repeat at 100 to measure native resolution on the same paths. Both scenes and both graphics presets run by default in this mode. The two percentages are benchmark options. They do not change saved player preferences.

The raster check measures the actual post-opaque viewport before upscaling and samples the HUD canvas during drawing. It requires stable scene and HUD dimensions, checks sample coverage against the trace length and rejects incomplete camera movement or an unexpected turn. The runner follows a timed continuous pan with scripted movement, a live HUD and no opponents. This test does not write screenshots during the run. Preserve the original survey mode for visual comparisons. The hardware report records CPU thread times, GPU times, the application working set, texture demand and warm and cold frame intervals.

## Patch comparison

Run the same Development build configuration on the same PC, with other games, captures and builds stopped. Record the package hash and the exact revision for both runs. Keep the renderer, driver, power settings and background load consistent. Use a separate output directory for each run.

```powershell
foreach ($job in $baselinePackage, $candidatePackage) {
    ./Tools/TestPerformance.ps1 -PackageRoot $job -Scene PumpHouse,Spillway -Preset Quality,Competitive -Width 1440 -Height 810 -MeasureRaster -Repeats 3
}
$rows = ./Tools/ComparePatchPerformance.ps1 -Baseline $baselineRun -Candidate $candidateRun
$rows | Export-Csv ./Saved/PatchComparison.csv
$rows | Where-Object Investigate
```

Pass the two printed results directories as `$baselineRun` and `$candidateRun`. Keep cold and warm results separate. For each map and preset, compare the median of three runs for frame p95 and p99, game thread, render thread and GPU p95, resident memory and required streaming memory. A rise above 10% in any median requires investigation before release. Check the three raw values, shader and streaming warnings and the same route on a repeat run. Keep the first result in the report even when a repeat clears it. The route benchmark does not measure a crowded multiplayer fight.

### 1.4.1 investigation on December 22

Measured the 1.4.0-era Development build (`588B19EE04E4`) and 1.4.1 Development candidate (`7F02C1DF9D58`) at 1440 × 810, 100% scale on the same RTX 3090 with seed 7919. The reference predates the final launch and test-script changes. These are comparable Development executables. They are separate from the public Shipping binaries. The old Spillway run required a diagnostic exception for the known instanced-rock fallback. The candidate passed the normal material checks.

| Warm p95 in ms | Reference | Candidate | Change |
| --- | ---: | ---: | ---: |
| Pump House Quality | 6.803 | 6.938 | +1.98% |
| Pump House Competitive | 5.944 | 5.970 | +0.44% |
| Spillway Quality | 6.928 | 7.010 | +1.18% |
| Spillway Competitive | 5.430 | 5.534 | +1.92% |

Two of 56 medians triggered investigation. Both were cold Pump House Quality readings. Frame p99 rose from 9.004 to 10.310 ms (+14.50%) and render-thread p95 rose from 7.237 to 8.145 ms (+12.55%). Of the 19 candidate frames over 9 ms in those first 1.5 seconds, 16 occurred in the first 0.2 seconds. The number of GPU samples over 8 ms stayed at eight across the three passes on each build.

Repeated that route with three fresh launches per build in reverse order. The candidate measured 8.661 ms against 9.799 ms for frame p99 and 7.062 ms against 7.452 ms for render p95. All 14 repeat medians were within budget. The initial spikes were transient in this test. Recheck on the final build. The diagnostic does not identify a root cause or establish a performance gain.

### Final 1.4.1 comparison

Development client `921DEC3FAFF8` completed 12 fresh launches against the recorded `588B19EE04E4` reference on the same PC at 1440 × 810. The same camera course, seed 7919, 100% scale and 1.5-second cold phase were used. The reference has the Spillway material exception described above. Both runs used the RTX 3090. Each row reports the median of three launches. Timings are in milliseconds and memory in MiB.

| Scene and preset | Phase | Frame p95 | Frame p99 | Game p95 | Render p95 | GPU p95 | Resident | Streaming required |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Pump House Quality | Cold | 7.159 | 9.066 | 1.904 | 7.253 | 6.093 | 2020 | 38 |
| Pump House Quality | Warm | 6.872 | 7.163 | 1.659 | 6.872 | 6.330 | 1736 | 38 |
| Pump House Competitive | Cold | 5.840 | 10.864 | 1.679 | 5.931 | 5.179 | 2057 | 38 |
| Pump House Competitive | Warm | 5.952 | 6.224 | 1.651 | 5.950 | 5.509 | 1751 | 38 |
| Spillway Quality | Cold | 7.665 | 12.383 | 1.843 | 8.210 | 7.253 | 2069 | 48 |
| Spillway Quality | Warm | 6.837 | 7.421 | 1.758 | 6.839 | 6.417 | 1803 | 49 |
| Spillway Competitive | Cold | 5.853 | 8.024 | 1.552 | 5.986 | 5.292 | 2054 | 48 |
| Spillway Competitive | Warm | 5.505 | 5.956 | 1.318 | 5.503 | 5.081 | 1736 | 49 |

None of 56 medians exceeded the agreed 10% investigation threshold. The largest increase was Pump House Competitive cold p99, from 10.074 to 10.864 ms (+7.84%). Warm frame p95 changed by +1.01%, +0.13%, −1.31% and +1.38% in the scene order above. The earlier cold Pump House Quality flags did not recur. The threshold applies to medians and does not exclude individual frame spikes.

## Optional performance budgets

No frame-time or memory limits are agreed. The usual command only measures. To compare a report with agreed limits, use `./Tools/TestPerformanceBudget.ps1 -Report <folder> -Budget <file.json>` or pass `-Budget` to the benchmark. Keep separate budget files for each resolution and render scale. The comparator reads the active adapter from the Unreal log and checks that the test settings match the specified configuration. A limit applies to every repetition of its scene, preset and phase. A missing measurement, mismatched environment or value above the maximum fails the command. The benchmark data remains available.

Use the corresponding Run.json values for `resolution`, `screenPercentage`, `measureRaster`, `benchmarkQueue`, `finishCurrentFrame`, `courseCapture`, `warmupSeconds` and `seed`. Add `build` (Package or Editor), `gpu` (the device name logged by Unreal) and a nonempty `limits` array. Each entry contains `scene`, `preset`, `phase` (Cold or Warm), `metric` and a positive numeric `max`. Frame and thread times use milliseconds. Memory uses MiB. `./Tools/TestPerformanceBudgetChecks.ps1` exercises nine synthetic cases without applying any limits to the project.

## RTX 3090 packaged resolution comparison

On December 15 the 20261215-211439 Development build completed 16 uninterrupted pans. Each uses a 1.5 second cold interval followed by the warm portion of a 6.3 second simulated path. The [32 phase summaries](Art/Benchmarks/RTX3090-Raster.csv) preserve p50, p95, p99 and peak wall intervals, CPU and GPU timing, process memory and texture demand. MeasuredPairs is the full run count repeated for each phase. Frames counts samples in that phase. Local raw traces are under Saved/Performance in the listed report folders.

The table converts the warm median frame interval to FPS. Within each cell, Quality is first and Competitive second.

| Output and render scale | Pump House | Spillway |
| --- | ---: | ---: |
| 1920 × 1080 at 100% | 115.8 / 124.6 | 126.0 / 134.5 |
| 2560 × 1440 at 100% | 78.0 / 85.0 | 88.6 / 95.4 |
| 3840 × 2160 at 100% | 40.1 / 44.2 | 48.8 / 52.8 |
| 3840 × 2160 with TSR at 50% | 95.2 / 100.6 | 101.4 / 106.3 |

The 50% row measured 1920 × 1080 at the scene pass and 3840 × 2160 at the HUD. Native input matched the HUD in the other rows. The 8,950 paired observations showed no change in dimensions within a run. These are separate camera runs per configuration on a single machine. No gameplay frame limit, dynamic resolution, DLSS or frame generation was active. The first run had a cold peak of 227 ms. The warm results cannot predict startup, full multiplayer load, display latency or image quality during combat. This comparison supplies measurements without setting targets.

## Saved render scale

In the 20261215-213001 Windows review build use **Escape → Render scale** to select Auto, TSR 50% or Native 100%. The setting applies to the local client only. It changes the 3D render size within the selected output. A 1440 × 810 window remains 1440 × 810. Start the packaged game with `-windowed -ResX=3840 -ResY=2160` on a suitable display for a 4K window. Render scale and Quality / Competitive can be selected separately. The desktop shortcut keeps the original launch parameters.

The packaged check started with a fresh user folder. On this system Auto selected a 1920 × 1080 scene at a 3840 × 2160 output. This depends on Unreal's display-based selection. Explicit TSR 50% matched that input and persisted on the other map. Native 100% selected a 3840 × 2160 scene both immediately and after relaunch. Returning to Auto restored the original render size and setting, including on the next launch. The 75% console override remained at 2880 × 1620. The menu reported Unavailable for an external override and for a renderer-free launch. No step changed the player's own settings.

Reproduce with `./Tools/TestRenderScale.ps1 -PackageRoot <job>`. The nine launches are documented in the local Saved/ScaleChecks/20261215-213302-20628 folder. The eight graphics runs each checked 181 scene and HUD pairs. The HUD remained 3840 × 2160 in every one. This fixed-step test checks dimensions and persistence. Use the separate uncapped comparison for performance.

## Lifecycle review client at 1440 × 810

The 20261215-214823 client ran the standard two camera pans at full internal resolution with no opponents. All 4,063 scene and HUD frame pairs held 1440 × 810. The RTX 3090 used the benchmark-only queue setting. Each line represents one run after 1.5 s of warmup. The FPS column is 1,000 divided by the median frame time in milliseconds.

| Arena | Preset | Median FPS | Frame p95 ms | Frame p99 ms | GPU p95 ms |
| --- | --- | ---: | ---: | ---: | ---: |
| Pump House | Quality | 159.8 | 7.047 | 7.401 | 6.362 |
| Pump House | Competitive | 167.5 | 6.661 | 7.272 | 6.032 |
| Spillway | Quality | 162.8 | 7.000 | 7.780 | 6.483 |
| Spillway | Competitive | 168.3 | 6.973 | 7.741 | 6.299 |

See `Saved/Performance/20261215-215853-11584` for the 48ecc8c build metadata, matching release hash, cold intervals, CPU timings, memory and outliers. No frame-rate target or budget was applied. These camera runs are separate from the multiplayer tests.

## Synchronized graphics preset review

Run `./Tools/PreviewPresets.ps1 -PackageRoot "$HOME\ArenaPackages\20261215-214823"` in PowerShell 7.4. The script uses the existing packaged client and FFmpeg. If only encoding failed, pass `-EncodeOnly` with the printed capture directory. All media stays local. The comparison uses Quality above Competitive. Watch the metal railings and wet floor in Pump House, then the fence lines and transition out of shade in Spillway.

The 20261215-220312-34652 run used the same executable SHA-256 as the 1440 × 810 benchmark and verified each preset's actual lighting, reflection and shadow settings. Each pass recorded 192 images and 191 camera samples using a 30 Hz capture clock. All recorded positions and viewing angles matched across the presets at the two-decimal precision of the camera trace. The camera traveled 14.1 m indoors and 17.7 m outdoors. Both presets passed the same map clearance checks. The highest sampled texture streaming demand was 37.9 MiB indoors and 48.9 MiB outdoors on both presets, with a 1,000 MiB pool. These are streaming estimates only.

The local 8.8-second review uses 132 moving frames per map. Both views were downsampled to 960 × 540 and stacked with separate labels. The file passed H.264, 30 fps, 264-frame and motion checks. Re-encoding the saved sequences produced identical file hashes. The phone copy can hide small differences through scaling and compression. Keep the original PNGs for close comparison. The capture clock and image writes make these runs unsuitable for timing. The adjacent uncapped benchmark supplies the frame times. Player preference remains open.
