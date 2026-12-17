# Stable view

## First-person equipment

In the lobby or the match menu, set **Settings → Equipment motion → Stable** to keep the held item fixed relative to your screen. The body, ring and crystal stay still through idle breathing, running, turns, jumps, landings, damage, use and selection. The item remains visible. Its usual position and size still adapt to the viewport. Clean view hides it as usual.

The crystal and trim dim during recovery, brighten as the item becomes ready, and give a small brightness response on use and confirmation. The geometry stays the same size. Stable view works at every effects level. Switching back clears old motion so a previous jump or turn cannot replay.

While following another player, your own setting controls the motion of their first-person model. You see their confirmed item. The option changes local presentation only. It has no effect on aim, cooldowns, movement, third-person animation or another player's preferences.

### Equipment checks

[ModArena.Gear.StableView](../Source/ModArena/ArenaStableGearProof.cpp) exercises the [motion calculation](../Source/ModArena/ArenaViewModel.cpp) at 30, 60, 144 and 1,000 updates per second. It checks both effects paths and both aspect constraints at 4:3, 16:9 and 32:9. It also checks an immediate selection, interruption and return to ordinary motion, and the relative brightness of recovery, ready, use and confirmation.

Run `.\Tools\TestStableGear.ps1` after building the Windows editor module. The [runner](../Tools/TestStableGear.ps1) uses a hidden 960 × 540 D3D12 Pump House practice process with a private user directory. It requires successes for **StableView** and **StableFrames** plus a `STABLE_GEAR` line ending in `pass=1`. It writes the log, editor module hash and measurements under `Saved/StableGear/<run>`. Use `.\Tools\TestStableGear.ps1 -ReviewRun <run>` to recheck the saved log offline. Without the fixture flag `-StableGearProof` the frame test skips capture.

**StableFrames** uses the Pulse model at the shutter. It checks a temporary follow target and the return to local view before reading six frames in memory. The camera stays fixed as synthetic velocity, turn, airtime and damage inputs drive the real model update. The clean-view frame identifies the visible item. Stable movement and restoration must each change fewer than 5% of its pixels by 32 display levels. Recovery must change at least 80 pixels by 16 levels. Ordinary motion must change at least 300 pixels by 32 levels and exceed three times the stable difference. The test also checks visibility, first-person ownership, unchanged camera pose and aim, and clearance around the reticle. The network test below covers a live handoff. The frame measurements apply to Pulse.

## December 16 editor checks

- The controls test used two launches with an isolated profile. It selected Stable in the lobby, verified the loaded value after a restart and travel into a match, then restored Dynamic in the match menu. Default equipment motion is Dynamic. Look controls, impact intensity and the field camera are independent.
- The 960 × 540 run measured 35,315 item pixels. Only 27 crossed the change threshold with Stable selected, compared with 27,234 in Dynamic. Recovery changed 7,145 pixels at the lower threshold. No item pixels crossed the reticle threshold.
- The loopback follow test used three clients. Aster saw a fixed pose during follow and an item change. Birch saw motion on the same item. The test followed a second handoff, checked permission loss, removed the departing player and returned both remaining players to their own cameras after respawn.

Reproduce with `Tools/TestControls.ps1`, `Tools/TestStableGear.ps1` and `Tools/TestGearFollow.ps1`. These tests do not set a runtime frame limit or change the player's settings.
