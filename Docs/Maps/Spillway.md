# Spillway • outdoor route sheet

[In-game views and measured route times](../ArenaReview.md)

Spillway is a dewatered quarry basin looking east toward three floodgates. Rusted hoists and a corrugated blue control hut identify the east end from the central run. A terraced stone ridge is on the left as you spawn. The right-hand deck shades a colonnaded culvert, with amber work lights and a pair of pipes along its back wall. White-edged ochre arrows mark launch pads on both sides.

The level is assembled by `AArenaMode::BuildSpillway` in [Spillway.cpp](../../Source/ModArena/Spillway.cpp). The underlying channel floor is continuous at Z 0. The detailed panels and drain strips vary visually by a few centimeters. Both high paths top out at Z 312. These are game coordinates in centimeters. In the plan, east is increasing X and south is increasing Y.

## Plan view

```text
                         NORTH    Y -1865
        ┌────────────────── quarry wall ─────────────────────┐
        │     stairs ╱═════ RIDGE 312 ═════════╲ stairs     │
        │                   ↑                     ▣         │
        │               launch N                cover       │
  WEST  │   START →   A ───────── + ─── C ─────── D    ▥    │ EAST
        │     ▣                 pickup    launch S     ▥    │ GATES
        │   cover                            ↓         ▥    │
        │       ┌────────────── B ─────────────────┐        │
        │   →   │   CULVERT 0   /   DECK 312       │  →     │
        │       └─────────────────╲ stairs ────────┘        │
        └────────────────── quarry wall ─────────────────────┘
                         SOUTH    Y +1865
```

## Traversal checks

Use the Foundry rules first, then Orbit. Center coordinates use Z 92 for ground and Z 402 on the upper paths. The calculated times are horizontal distance divided by the steady Foundry run speed of 820 cm/s. They exclude acceleration, launch airtime and turns. They are reference values, not measured results.

| Route | Start → end or waypoints | Distance and nominal run time | Check |
| --- | --- | --- | --- |
| Center sprint | (-1810, 0, 92) → (0, 0, 92) → (2040, 0, 92) | 38.5 m · 4.70 s | Cross the central health pickup and reach the east end without catching a floor seam. |
| North ridge | (-1950, -1110, 92) → (-1130, -1110, 402) → (1110, -1110, 402) → (1950, -1110, 92) | 39 m · 4.76 s | Ascend and descend 13 steps per side without jumping. The straight upper section alone is 22.4 m · 2.73 s. |
| Culvert | (-1400, 1110, 92) → (1400, 1110, 92) | 28 m · 3.41 s | Enter from bright west gravel, pass the amber lamps, exit to open gravel. Clear height under beams is 238 cm, versus 270 cm under the slab. |
| Service stairs | (1270, 1534, 92) → (385, 1534, 402) → (385, 1110, 402) | 13.1 m · 1.60 s | Climb west, then turn north through the opening in the handrail. Drop from the front edge to rejoin the lower route. |
| Perimeter lap | (-2040, -1110) → (2040, -1110) → (2040, 1110) → (-2040, 1110) → start | 126 m · 15.37 s | Cross both ends of the channel, the crest and the lower culvert. Run in reverse and inspect for shoulder snags. |

| Marker | Coordinates | Purpose |
| --- | --- | --- |
| Player | (-1810, 0, 92), yaw 0, pitch -4° | Face the gates. A baffle to the south breaks sight to the lower culvert entrance. The west cross lane offers an exit to either flank. |
| Health | (0, 0, 65) | Exposed at center. Both launch approaches offer escapes. |
| North pad | (-450, -490, 0) | Start stationary above the marker at Z 94. Expect outward launch toward the ridge. |
| South pad | (450, 490, 0) | Start stationary above the marker at Z 94. Expect outward launch toward the deck. |
| Opponents | A (-1020, 0), B (-330, 1110), C (675, -142), D (1740, 0) | All originate at Z 0. A stays still, B and C move ±175 along Y and D traverses ±515. |

The lower route passes beneath the deck. A player on the ridge cannot see through its slab or pillars. A player on the deck can see the exposed channel but loses sight of the space beneath their feet. Each end has a full-width cross lane to change routes. Check the outer rock margins at speed and review whether the center sprint gives too much visibility to incoming opponents.

## Visual and collision review

- From spawn, check the separation of the three hoists against the sky and the silhouette of the first opponent against the gates.
- At (-1400, 1110, 92) facing east, check the warm lights in the cool culvert. At (385, 1110, 402) facing north, compare the ridge and floor brightness.
- The exposed sun uses the existing runner's fixed camera exposure. Revisit intensity if the project switches to automatic exposure or a physical camera.
- The perimeter uses simple walls with tall hidden limits. The generated crags, reed clumps and pipes are decorative. The crests, stair risers, culvert pillars, roof and walls carry gameplay collision. Inspect rock overlap along the boundaries separately from centerline tests.
- The reed clusters use instanced tapered geometry as a first pass. Replace these with licensed foliage when the asset audit is complete. Current enemies follow scripted lanes. This layout does not add navigation or a second player spawn system.
