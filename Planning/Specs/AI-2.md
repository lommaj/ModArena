## Player experience

A solo game should finish by normal play in every advertised mode. Bots should attack, defend, recover and use routes appropriate to the arena. A rematch should be as playable as the first round.

## Behavior

- Build the matrix from supported lobby combinations. Select a short match using the same actions as the player, record seed and roster, and bound each run by a mode-specific timeout.
- Measure time outside spawn, participation, objective progress, pickups, line-of-sight loss, recovery and scores for both sides. Detect loops and stationary bots outside legitimate defense, freeze, countdown or buy phases.

## Automated checks

Run seeded fixtures on both indoor and outdoor maps, both fortresses and each conversion. Require a legitimate result, replay and return to setup with fresh state. Preserve failing logs and seed, and distinguish a forced score fixture from genuine completion.
