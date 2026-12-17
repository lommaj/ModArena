## Player experience

Movement should feel predictable while turning, hopping and landing. Keep the player's current feel and use the Pump House and Spillway routes to catch regressions.

## Behavior

- Treat the classic arena acceleration model as a feel reference. Capture routes, jump timing, missed inputs, camera style, FOV and sensitivity with the build ID. Preserve saved settings when changing maps or restarting.

## Automated checks

Run identical indoor and outdoor routes at 60 and 120 FPS, then an uncapped sanity check. Compare landing position, reversals, jump buffering and recovery. Capture the player's comments independently from automated thresholds.
