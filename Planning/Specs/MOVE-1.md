## Player experience

Players can build momentum, reverse course and land at the intended spot on every supported frame rate. The classic Quake III arena feel is the reference for responsiveness.

## Behavior

Record grounded speed, falling velocity, jump apex, airtime, responsiveness and landing point in a bounded course. Mark transitions and collision contacts so errors can be traced back to the ground or air integration.

## Automated checks

Compare two runs of one input stream. Flag any change in jump count or route completion before tuning constants. Use the same timestamped input, start position and map seed for fixed-rate comparisons. Check a normal uncapped run as well. Preserve the saved camera and input settings.
