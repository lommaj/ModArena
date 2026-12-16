## Player experience

The two original fortress layouts should support coordinated attacks, defensive rotations, role choice and a readable return route for both teams.

## Behavior

Translate both original layout identifiers, coordinates, dimensions and objective markers into a versioned Unreal description. Validate axes, scale, bounds and mandatory team anchors before constructing the world.

## Automated checks

Parse both valid maps and reject missing spawns, invalid anchors and duplicated IDs. Compare distances and spawn facing against the original definitions. Use the project’s own map definitions and original art. Compare both teams at game speed and include bot runs, carrier loss and round reset.
