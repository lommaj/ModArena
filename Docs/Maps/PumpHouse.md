# Pump House · indoor arena

[In-game views and measured route times](../ArenaReview.md)

The player enters from beneath the west maintenance bridge facing the main turbine aisle. The four pump bodies break up the view across the hall while both gallery landings overlook the center pickup. A warm service corridor wraps under each gallery. The roof lights, green machinery on the left and rust-colored machinery on the right provide landmarks.

## Route plan

Coordinates are in centimeters. X increases to the right of this diagram and Y increases downward. The diagram shows route connections rather than exact distances.

```text
                 west                                      east
 ground   ┌──────────────── warm service corridor ──────────────┐
          │    stairs ←           pad ↑                         │
          │  cabinet      P-01            P-03                  │
          │    spawn ── target ── health ──────── shutter       │
          │  cabinet      P-02            P-04                  │
          │    stairs ←           pad ↓                         │
          └──────────────── warm service corridor ──────────────┘

 upper    ┌──────────── rail ─── landing ─── rail ──────────────┐
          │ stairs                                 east bridge │
          │ west drop      open turbine hall       east drop   │
          │ stairs                                             │
          └──────────── rail ─── landing ─── rail ──────────────┘
```

The playing area spans X ±2250 and Y ±1700. The floor is Z 0. The upper deck is Z 300. A grounded player capsule center is approximately 90 cm above either surface. Use Z 92 or 392 when teleporting for a test.

| Test | Coordinates and expected result | Estimated travel at 820 cm/s |
| --- | --- | --- |
| First sightline | Spawn (-1850, 0, 92), yaw 0, pitch -4. The first opponent is at (-1060, 0, 0). The path stays clear to the pickup at (0, 0, 65). | 18.5 m to center, 2.26 s |
| Under-deck loop | Start (-1970, -1390, 92). Visit (1400, -1390), (1400, 1390), (-1970, 1390) and return to start. Use the outside of the west staircase and the inside of the east shutter. | 123 m, 15.0 s |
| Stair ascent | Start (-1030, -915, 92) facing -X. Run to (-1950, -915, 390). Repeat at Y +915. Eighteen treads climb 300 cm without a jump. | 9.2 m horizontal, 1.12 s minimum |
| Gallery loop | Start (-1970, -1390, 392). Visit (1970, -1390), (1970, 1390), (-1970, 1390) and return. The rail spans leave clear central landings. | 134.4 m, 16.39 s |
| Return drop | Start (-1950, 0, 392). Run east past X -1760 and land in the main aisle. Mirror from the east bridge in the opposite direction. | 3 m drop, about 0.55 s of free fall at default gravity |
| Pad ascent | Stand at (0, -840, 92) or (0, 840, 92). Release movement. The launch travels toward the outer wall. Under Foundry rules the capsule should clear the edge at absolute Y 1080 and land near absolute Y 1298. | About 0.95 s to the deck at default gravity |

Times are geometric estimates for route comparison. They exclude acceleration, turning and interruptions. Record measured 60 and 120 FPS lap times separately. Orbit uses lower gravity and may carry a player farther across the gallery.

## Review points

- Try both exits behind the west switchboards. They shelter the player's flanks while leaving the center sightline open for the scripted first impact.
- Check the near corners of the plinths at X ±661 and Y ±550, the gallery supports at X ±674 and Y ±1103, and the lower west staircase exits. Each can hide a player crossing the aisle.
- Check that daylight on wet concrete preserves opponent contrast while transitioning from the service corridor. Inspect upper windows, pump collars, crane supports and desk-height views down the stairs for visible clipping.
- The environment is built at runtime in Source/ModArena/PumpHouse.cpp. Navigation, multiple competitive spawn points and multiplayer playtest remain separate work. The existing four practice targets use the arena's scripted movement.
