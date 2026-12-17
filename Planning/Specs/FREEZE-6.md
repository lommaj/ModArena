## Player experience

Leave the ice intact through repeated enemy hits. At three seconds of uninterrupted help or when a team is fully frozen, burst the ice and body with a sharp positional pop.

## Behavior

Use a single server event for each affected player. Emit fragments at the old location even when the next round teleports everyone. Return the rescued player at a separate team spawn with protection. Keep scores and hit tests independent of debris.

## Acceptance checks

Check frozen, rescuer and opponent views in both playlists. Interrupt a rescue, fire directly into a block and close a round. Verify one burst per thaw or wipe, zero server effects and no extra scores.

See the project rules review in `Docs/Rules/FreezeAndRail.md` for the reference and current behavior.
