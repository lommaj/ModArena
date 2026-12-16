## Player experience

Hold Tab for live standings and release it to keep playing. When the game ends, the final rankings stay on screen with a clear winner and a choice to play again, return to setup or quit.

## Behavior

- Use the server scorecard. Include humans and bots once, highlight the viewer, sort by mode-relevant scores and support enough rows for a full room. Keep team totals distinct from individual frags.
- Swallow the click that ended play. A guest cannot restart the host. Rematch restores the configured mode, map, mutators and score limit while resetting timers, inventories, scores and objective ownership.

## Automated checks

Win a short game, assert that final standings take focus, choose rematch and verify new scores. Complete a second match, leave with Escape and confirm the lobby selection. Cover both pointer and keyboard input and a client observing a remote win.
