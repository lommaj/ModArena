## Player experience

Players can build momentum, reverse course and land at the intended spot on every supported frame rate. The classic Quake III arena feel is the reference for responsiveness.

## Behavior

Accelerate along the requested direction, preserve perpendicular speed and apply ground friction only at the appropriate contact. A buffered jump should trigger once on landing. A held key must never grant unintended mid-air jumps.

## Automated checks

Exercise a standing jump, repeated hops, an air turn and an abrupt reversal. Repeat at a ledge and under a low ceiling. Use the same timestamped input, start position and map seed for fixed-rate comparisons. Check a normal uncapped run as well. Preserve the saved camera and input settings.
