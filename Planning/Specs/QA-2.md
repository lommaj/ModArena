## Player experience

Performance reporting should explain where frames are spent under real play. Keep normal gameplay uncapped and report raw measurements until the player chooses budgets.

## Behavior

- Record hardware, version, scale, resolution, camera path, opponents and effect seed. Split cold startup, warm play, CPU and GPU time, percentiles, working set and streaming stalls. Keep capture caps scoped to the measurement process.

## Automated checks

Run a repeatable 1440 × 810 pass in both spaces. Check frame sample counts and invalid values, compare warm runs and confirm the optional budget gate only runs when configured. Leave thresholds undecided until approved.
