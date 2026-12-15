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
