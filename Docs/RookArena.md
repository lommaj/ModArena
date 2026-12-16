# Rook team colors in motion

Run `.\Tools\TestRookArena.ps1` after building the Windows editor module. Use `-Maps PumpHouse` or `-Maps Spillway` for one arena. Each map runs in a separate hidden 1280 × 720 D3D12 practice process, with a private user directory, loopback binding and messaging disabled. Recheck a run with `.\Tools\TestRookArena.ps1 -ReviewRun <run>`, using the same map selection. The runner stores the editor module hash, game logs and measurements under `Saved/RookArena/<run>`. Viewport pixels stay in memory.

[ModArena.Cast.RookArena](../Source/ModArena/ArenaRookArena.cpp) watches two moving [Rooks](Rook.md) with the local player's camera at a 90° field of view. The fixture uses the arena's lights, post-processing and shadows. Clean view removes the player's equipment and HUD. A second pass swaps the teams on the same paths so a red wall or a blue reflection cannot satisfy the paired color check.

* Each arena covers four appearances under Quality and Competitive. Every pass uses the standard outfit helper and the forward jog selected by `ArenaBotMotion`. The fixture advances the skeletal pose at fixed 1/60 second intervals and translates each rig at 425 cm/s. It checks for at least 10 cm of foot motion relative to the root.
* At frames 10, 25 and 40 the game projects a 38 × 32 cm rectangle around the moving upper torso on each lane. The two passes must agree on its pixel coordinates. Its center must move at least eight pixels farther from the screen center during the approach. The two maps together produce 96 paired measurements from 96 viewport readbacks.
* A red pixel needs a red value of at least 48, leading blue by 20 and green by eight. A blue pixel needs a blue value of at least 48, leading red by 20 and green by six. Each team must cover at least one eighth of the rectangle with its color, outnumber opposite colors by more than two to one, and flip at least one pixel in 16 between red and blue on the matched passes.

`ROOK_JOG` records the smaller foot excursion of each pair. `ROOK_ARENA` records the screen rectangle, both teams' color counts, overlapping changes and active graphics variables. The [runner](../Tools/TestRookArena.ps1) rejects missing or duplicate cases, model fallback, failed rendering or static projections.

The test isolates front-facing jersey readability on the central lane at roughly 8–10 metres. Its subjects are transient animated rigs. It does not measure AI, network interpolation, symbol recognition, side or rear views, other routes or human identification speed. The separate [portrait test](RookDistance.md) checks facial contours and longer distances.

## December 16 measurements

The live run and offline replay passed all 96 paired measurements under `Saved/RookArena/20261216-184956-40096`. Each group below includes two lanes, three sampled jog frames and all four appearances. The percentage is the smallest share of projected chest pixels in a single sample that changed from team red to team blue across the paired views.

| Arena | Preset | Samples | Minimum change |
| --- | --- | ---: | ---: |
| Pump House | Quality | 24 | 86.92% |
| Pump House | Competitive | 24 | 87.96% |
| Spillway | Quality | 24 | 65.11% |
| Spillway | Competitive | 24 | 64.04% |
