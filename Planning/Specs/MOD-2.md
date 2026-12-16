## Player experience

Creators should be able to change the game through clear versioned contracts while players can always return to the base game.

## Behavior

Resolve dependencies in a deterministic order, enforce typed ranges and construct a canonical rules snapshot. Keep defaults immutable and report the first actionable conflict.

## Automated checks

Test a healthy chain and missing, cyclic, duplicated or conflicting dependencies. Compare resolved hashes on the server and client. Exercise valid and malformed inputs, confirm the selected rules digest and inspect behavior after returning to a clean session.
