## Player experience

Each connected player owns their controls and preferences. Shared scores, world changes and match rules agree on all clients.

## Behavior

Keep the authoritative game mode in charge of scoring and transitions. Replicate roster and objective state on game state, per-player totals on the scorecard, and transient input on the owning pawn.

## Automated checks

Attempt actions before possession and after elimination. Assert that other players' controls, settings or local effects never change. Use separate client processes and user folders. Compare authoritative events and observed results using the same player and round IDs.
