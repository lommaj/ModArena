## Player experience

The player always understands the objective, current score and next action. Every competitive result comes from the authoritative match.

## Behavior

Keep warm-up, live play, result and restart transitions explicit. Freeze scoring after a winner is chosen, release carried objectives and reset player state once for each new round.

## Automated checks

Run a short match to completion, trigger nearly simultaneous final events and verify a single winner, then rematch and inspect the fresh clock, inventory and score. Use complete rounds in addition to isolated event tests. Compare the player’s HUD with the scorecard and event stream.
