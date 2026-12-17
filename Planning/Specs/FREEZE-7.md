## Player experience

Keep the distinction between ordinary damage, instant freezing and instant elimination clear at spawn and in the HUD.

## Behavior

Specify which weapons, ammunition and powerups reset per round. Expose the rail delay and optional pass-through independently from surface penetration. Do not inherit grapple or rail jumping from unrelated presets.

## Acceptance checks

Use two aligned opponents, a friendly frozen player, a protected opponent, glass and solid cover. Check cooldown boundaries and one score per eligible target, then compare all three modes in a real lobby.

See the project rules review in `Docs/Rules/FreezeAndRail.md` for the reference and current behavior.
