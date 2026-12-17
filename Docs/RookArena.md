# Rook team colors in motion

Run `.\Tools\TestRookArena.ps1` after building the Windows editor module. Use `-Maps PumpHouse` or `-Maps Spillway` for one arena. Each map runs in a separate hidden 1280 × 720 D3D12 practice process, with a private user directory, loopback binding and messaging disabled. Recheck a run with `.\Tools\TestRookArena.ps1 -ReviewRun <run>`, using the same map selection. The runner stores the editor module hash, game logs and measurements under `Saved/RookArena/<run>`. Viewport pixels stay in memory.

[ModArena.Cast.RookArena](../Source/ModArena/ArenaRookArena.cpp) watches two moving [Rooks](Rook.md) with the local player's camera at a 90° field of view. The fixture uses the arena's lights, post-processing and shadows. Clean view removes the player's equipment and HUD. A second pass swaps the teams on the same paths so a red wall or a blue reflection cannot satisfy the paired color check.

* Each arena covers four appearances under Quality and Competitive. Every pass uses the standard outfit helper and the forward jog selected by `ArenaBotMotion`. The fixture advances the skeletal pose at fixed 1/60 second intervals and translates each rig at 425 cm/s. It checks for at least 10 cm of foot motion relative to the root.
* At frames 10, 25 and 40 the game projects a 38 × 32 cm rectangle around the moving upper torso on each lane. The two passes must agree on its pixel coordinates. Its center must move at least eight pixels farther from the screen center during the approach. The two maps together produce 96 paired measurements from 96 viewport readbacks.
* A red pixel needs a red value of at least 48, leading blue by 20 and green by eight. A blue pixel needs a blue value of at least 48, leading red by 20 and green by six. Each team must cover at least one eighth of the rectangle with its color, outnumber opposite colors by more than two to one, and flip at least one pixel in 16 between red and blue on the matched passes.

`ROOK_JOG` records the smaller foot excursion of each pair. `ROOK_ARENA` records the screen rectangle, both teams' color counts, overlapping changes and active graphics variables. The [runner](../Tools/TestRookArena.ps1) rejects missing or duplicate cases, model fallback, failed rendering or static projections.

The default check isolates front-facing jersey readability on the central lane at roughly 8–10 metres. The separate [portrait test](RookDistance.md) checks facial contours and longer distances.

## Grayscale symbols in motion

Run `.\Tools\TestRookArena.ps1 -Shape` for the shape check on both maps. The separate run uses the same player camera, jog, lighting and frame numbers as the color check. A full run makes 36 viewport readbacks per map and measures two contestants in each frame. Every view repeats with the teams swapped on the same paths.

* Each preset covers a frontal approach, a retreat and a lateral crossing. Quality shows the left sleeve on the lateral pass, Competitive shows the right. Styles 0 and 1 run in Quality and styles 2 and 3 in Competitive. The test checks for at least 10 cm of foot motion and seven pixels of symbol travel per sequence.
* The [fixture](../Source/ModArena/ArenaRookShape.inl) projects a 17 × 17 grid on the curved backing. It requires 6.5–11 metres from camera to panel, a projected width of five pixels, height of six and a projected axis area of 35 square pixels or more. The paired symbol centers must agree within 0.1 pixel.
* The classifier receives the interior 15 × 15 grid of screen samples in Rec. 709 grayscale. It correlates them with two independent masks for chevrons and a dotted ring. Both masks can move up to half a pixel on each axis for antialiasing. Pearson correlation removes the mean brightness and scales by standard deviation. The expected team enters only after both scores have been calculated.
* A correct detection needs a grayscale standard deviation of at least seven on the 0–255 scale, a correlation of at least 0.20 and a lead of 0.05 over the other shape. Each team in each lane must win at least two of three frames and average at least 0.08 lead across all three. `ROOK_SHAPE` reports both scores in thousandths. The script checks all 72 rows per map and recomputes the verdict.

Add `-Preview` for a local MP4 with matching color and grayscale crops. Each row shows red on the left and blue on the right. The 4 fps sample sequence shows the measured poses at reduced speed. These magnified crops are for review only. The measurements use the original 720p frame. The optional reel keeps 18 small raw crop grids per map in `Rook.bgra`. Recheck with `-Shape -ReviewRun <run>` or include `-Preview` again to re-encode without starting Unreal. Use the same map selection.

Both arena checks use transient animated rigs and known panel locations. They do not measure search time, human identification, network interpolation, AI or obstruction by equipment. The side tests split the two sleeves between presets. The historical color results below predate the chest panel.

## December 16 grayscale results

Run `Saved/RookArena/20261216-213034-49108` passed all 144 individual readings on Pump House and Spillway. The lowest three-frame average lead over the competing shape was 0.262. The optional nine-second local reel uses the same measured poses, with both teams shown before the lane swap.

| Panel | Correct readings across both maps | Distance | Smallest projected width | Smallest score lead |
| --- | ---: | ---: | ---: | ---: |
| Chest | 48/48 | 7.36–9.49 m | 13 px | 0.340 |
| Back | 48/48 | 7.61–9.75 m | 13 px | 0.319 |
| Left sleeve | 24/24 | 7.87–8.37 m | 5 px | 0.207 |
| Right sleeve | 24/24 | 7.89–8.35 m | 6 px | 0.180 |

The narrowest sleeve spans five pixels in the measured frame. At that size a clean classifier result gives no guarantee that a player can recognize the mark during a fight. Longer distances, crowding, obstructions, other render scales and player recognition remain unverified.

## December 16 color measurements

The live run and offline replay passed all 96 paired measurements under `Saved/RookArena/20261216-184956-40096`. Each group below includes two lanes, three sampled jog frames and all four appearances. The percentage is the smallest share of projected chest pixels in a single sample that changed from team red to team blue across the paired views.

| Arena | Preset | Samples | Minimum change |
| --- | --- | ---: | ---: |
| Pump House | Quality | 24 | 86.92% |
| Pump House | Competitive | 24 | 87.96% |
| Spillway | Quality | 24 | 65.11% |
| Spillway | Competitive | 24 | 64.04% |

The chest symbol retest in `20261216-213136-50592` passed all 96 pairs. The smallest color change fell from 64.04% to 43.61% because the new white marking occupies part of the colored chest panel. All pairs exceeded the 6.25% minimum and retained dominant team colors. The separate grayscale check measures the benefit of that tradeoff. Neither test replaces player review at combat distances.
