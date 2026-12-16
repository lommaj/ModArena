## Player experience

Replace the generic laser presentation with per-item hitscan, pellets, traveling projectiles, arcs, continuous effects or close-range feedback. Only intentional energy modes should look like beams.

## Behavior

- Keep the simulation entirely in game units. Register impacts and scoring on the server. Clients present the appropriate short-lived trace, surface impact, moving effect, sound, reticle cue and remaining resources. Resolve penetration using the match switch and authored surface tags.

## Automated checks

Compare event sequences at multiple render rates and on two clients under delay. Verify visible contact, appropriate travel time, no duplicate score, no beam on conventional items and clean reset during death and travel.
