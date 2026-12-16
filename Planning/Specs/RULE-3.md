## Player experience

The host can independently configure arena mutators and each participant can tell which rules are active.

## Behavior

Offer a fictional self-propulsion action gated by the active rules. Keep the movement effect separate from screen shake and local cosmetic preferences. Reset transient boosts on restart.

## Automated checks

Run the same authored game scenario with the option off and on. Compare simulated movement and reject duplicate events. Treat server settings as the source of truth. Compare enabled and disabled runs with the same game inputs, and retest returning to defaults.
