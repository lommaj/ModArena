## Player experience

A burst throws a visible spray, then larger and smaller pieces leave blood where they actually land. Marks follow the direction of travel and walls get downward trails. They should remain legible after a respawn.

## Behavior

Use physical contacts from flying limbs and rigid gibs and swept contacts from soft fragments. Exclude players and avoid projecting through surfaces. Limit successful splashes to one per piece, use a bounded local pool and keep dedicated servers free of rendering work.

## Acceptance checks

Test an elevated platform, a wall, a removed receiver, slot reuse and rest. In a rendered match check for contacts from a large limb, a small gib and a soft fragment. Confirm the restored player can move at a different location. Get player review for color, density and persistence.
