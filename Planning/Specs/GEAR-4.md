## Player experience

Take a high route to collect the floating Aegis shield. It adds up to 25 armor, with a separate meter beside health and a brief cue showing the amount gained. These five locations give players a reason to leave the floor-level health and equipment routes.

| Arena | Route | Center in cm |
| --- | --- | --- |
| Pump House | Upper gallery | 0, 1390, 376 |
| Spillway | North bench | 0, -1190, 388 |
| Foundry | Side catwalk | 0, 941, 356 |
| Sunlock | Sunwalk deck | 0, 0, 436 |
| Cableworks | Busway deck | 0, 0, 496 |

## Behavior

- The server awards a single pickup to an eligible player or team bot within 106 cm. Base Deathmatch, Team Deathmatch, CTF and free practice permit Aegis. Spectators, defeated players, frozen players, full armor and waiting rooms cannot consume it.
- Replicate availability to everyone and armor to its owner. A successful grant starts the shared 12-second refill timer. Partial armor only receives the missing amount. Keep the inventory selection intact and clear armor on respawn.
- Resolve ordinary eligibility and friendly-fire checks before armor. Armor absorbs two thirds of the incoming game damage rounded up, capped by remaining points. Apply the balance to health, record pickup.armor and impact.armor, and retain existing defeat and scoring rules. A 12-point hit at full armor leaves 96 health and 17 armor.

## Automated checks

Run `ModArena.Gear.Armor` for grant, exhaustion, cap, rounding and route separation. Start each arena with `?Practice=1?Front=Match` and `-ArmorProof -game -nullrhi -UseFixedTimeStep -FPS=60`. Require a clear standing capsule and floor on each route, the named mesh, pickup and HUD cue, server damage split, two refill cycles, refusal of duplicates, reset and the corresponding `AEGIS passed` log. Retest `Tools/TestGear.ps1` for equipment regressions and verify the shared pickup in a two-player match.
