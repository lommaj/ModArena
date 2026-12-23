## Scope

Living release review · one integration owner. Tools/TestReactionNet.ps1 -Render, Tools/CompareReactionPerformance.ps1 and the paired local review. Separate machine results from the player decision. Prior timing runs predate the material pass.

**Requires** #308, #352, #355.

## Verification

- [ ] Run at least three matched off/on pairs in alternating order on a single build for each host type. Include a representative full match and exercise all eight outfits. Report hardware, player count, frame and tick p95/p99, bytes and packets per second by role. Compare like-for-like medians. Flag p95 frame increases above 5%, simulation or bandwidth above 10%, and any repeatable p99 increase above 10% for investigation and explicit disposition before sign-off.
- [ ] Randomize 12 unlabeled normal-speed living clips balanced by arm/leg, side and distance at 5, 10 and 20 m. Keep normal FOV, HUD and effects. Include paired side views only after the first response. The reviewer should identify at least 10 of 12 struck limb sides and at least 3 of 4 at 10 m. Record answers, count and missed examples. Keep the criteria fixed before playback.
- [ ] Require an explicit player verdict on impact, grip recovery and interrupted motion. A passing benchmark alone leaves this open. Route revisions to their owning issues before repeating the failed cases.

Keep open for a recorded player decision. Record the build, test conditions and measured results before closure. Keep clips and raw captures local.
