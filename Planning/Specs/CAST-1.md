## Player experience

A player starting an arena match from the front end sees clothed human opponents with visible eyes, hair, faces and fabric. The silhouette and contrasting shoulder bands remain legible in the shade of Pump House and out on the exposed bridges. A stationary opponent breathes, a moving opponent steps in the direction of travel and a fallen opponent stays down until respawn. Solo bots, team bots and other players use the same presentation.

## Behavior

- Import the Rook outfit on the same skeleton and physics asset as the current playable character. Fit a field jacket, jeans, boots, raised webbing, reflective shoulder markers and a back insignia. Document the asset provenance, transformations and reproducible import route. Preserve the existing template files.
- Apply the outfit to each lobby match opponent on the existing skeletal component after it is spawned or rebuilt. Keep the local first-person view clear. Skip cosmetic work on dedicated servers. Leave the damage lab and legacy review fixtures on their selected rigs.
- Start a looping idle and let the existing movement controller select run, reverse and left or right sidestep from velocity. Preserve the simulation during a fall. A respawn must restore the outfit and animation.
- Preserve movement collision, joint lookup, damage, scoring, objective ownership and bot decisions. An absent rig or incompatible skeleton must leave the original character usable and identify the fallback in the log.
- Provide stable visual variations using match identity. Team colors take priority for identification. Character selection is tracked separately in CAST-2.

## Automated checks

1. Verify the pinned source digests and regenerate from the existing local template bind. Reject invalid indices, missing bone bindings, nonpositive or unnormalized weights and degenerate faces. Check that the imported skinned asset references the original skeleton and physics asset and all ten sections have materials.
2. Exercise a lobby-started solo match, a team match and a two-client match. Require a Rook appearance for each visible opponent with the expected team, 89 bones and ten sections. Require no Rook appearance events on a dedicated server. Check a late join and a rebuilt opponent after respawn.
3. Sample standing, forward, reverse and sideways animation on the existing movement tests. Check the template joint names, motion, capsule alignment and physics handoff. Repeat with the original lab and map tests to catch changes outside lobby matches.
4. Capture the front, profile and rear views in daylight and shade. Flag missing materials, missing eyes, strong clipping around the collar and cuffs, floating straps and visibly sliding feet for visual review. Confirm both cooked and editor builds can find the outfit.
