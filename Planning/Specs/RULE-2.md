## Player experience

The host can independently configure arena mutators and each participant can tell which rules are active.

## Behavior

Change game-world gravity separately from the airborne jump allowance. Track jumps per airborne interval and reset on genuine landing or respawn. Preserve the original movement when both options are off.

## Automated checks

Run the four combinations, count accepted jumps, measure flight time and verify a held key cannot add unintended jumps. Treat server settings as the source of truth. Compare enabled and disabled runs with the same game inputs, and retest returning to defaults.
