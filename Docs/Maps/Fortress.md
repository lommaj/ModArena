# Fortress arenas

> **Retired December 28, 2026.** Sunlock and Cableworks are no longer in any menu, map list or rotation. [2Fort](../../Mods/Fortress/2Fort.map.json) is the main fort map, and an old setting, server plan or address that names either map starts 2Fort. Their two data files still ship so that a new game can join an older server. Everything below is history.

The Godot project at revision `eecdc4ba3756df306bc8920bc73aa2d559185012` defines two procedural selectors in `mods/fortress/maps`. Both descriptors have an empty geometry field. Their actual layouts are created by scripts. The UE maps retain the IDs as provenance and the distinction between ground and elevated capture. They are independent layouts.

- `src/arena/twofort_builder.gd` builds a canyon with stone fortresses, a moat, a covered timber bridge, upper rooms and skylights. Sunlock uses a dry industrial basin. Its inspection walk does not reproduce the original moat, bridge or fort interiors.
- `src/arena/arena_builder.gd` builds Twin Forts in `_build_twinforts_layout`. It includes a bridge roof route, gated approaches, upper battlements, ramps, four jump pads and resupply. Cableworks has a playable raised return. Compare each route and resupply location separately before declaring the Godot map complete.

The dimensions, floor plans, scenery and names here are original. The Unreal maps use the project's existing [surface library](../Art/SurfaceSources.md).

| UE layout | Legacy source selector | Size | Objective |
| --- | --- | --- | --- |
| [Sunlock](../../Mods/Fortress/Sunlock.map.json) | `ctf_2fort` | 93 × 48 m | Bring the opposing flag back to the ground circle at the home flag. |
| [Cableworks](../../Mods/Fortress/Cableworks.map.json) | `ctf_twinforts` | 72 × 40 m | Take the opposing flag onto your team's elevated gallery. Running underneath the capture point stays outside its trigger. |

## Sunlock

Two opposing concrete works overlook a dry settling basin. The rear screens protect four starts per side. A runner can enter the vault from behind a baffle, go wide beside the boundary wall or cross the basin via a raised inspection walk. Two cut-throughs under that walk connect the north and south flanks. Concrete gate blocks and the central rotor screen hide the longer approaches.

* **Red** starts in the west at X −4200 and **blue** in the east at X 4200. Both teams have starts at Y ±1280 and ±1670. The flags and capture circles are at (±3800, 0, 0).
* **Sunwalk** climbs 360 cm in a 900 cm horizontal run. The upper face is 480 cm wide. The center crossing leaves 312 cm of clear height below it.
* **Settling Ponds** changes direction twice behind the north basin. **Rotor Court** extends south to Y 1900. Both stay at ground level.

## Cableworks

The cable depot retains the legacy Twin Forts distinction between a low flag pickup and a separate upper scoring point. It provides paired team ramps, four optional lifts, a covered passage and an exposed gallery crossing. The runner can enter via a flank, switch to a lift, or take a longer route without using a lift.

* Red and blue start at X −3270 and 3270 respectively, with slots at Y ±1060 and ±1470. Flags are at (±2990, 0, 0). The 130 cm radius scoring circles are at (±1540, 0, 420).
* **Relay Hall** passes under the steel busway, which has 380 cm of clearance. **Busway** connects the two scoring galleries. Its ramps rise 420 cm over 600 cm of run, about 35°. Following the upper route from an enemy flag to the home circle is 68.62 m. A ground-level carrier at their own flag can reach their scoring circle using either 37.82 m ramp approach.
* **Outer Track** runs along the north boundary. **Cable Run** turns inwards between the transformer housings. Both connect to landing pads at X ±900 and Y ±1250. The marked landings at X ±1540 sit directly on the elevated galleries.

## Distances

Each route below connects the two **flag bases**. The times are nominal distance divided by the configured steady speed, 820 cm/s in Foundry and 950 cm/s in Orbit. They include the slopes' geometric length. They exclude acceleration, turning, jumps, time in combat and server simulation. The carrier can score earlier on an upper Cableworks route.

| Layout | Route | Length | Foundry | Orbit |
| --- | --- | ---: | ---: | ---: |
| Sunlock | Sunwalk | 101.39 m | 12.364 s | 10.672 s |
| Sunlock | Settling Ponds | 121.80 m | 14.854 s | 12.821 s |
| Sunlock | Rotor Court | 114.00 m | 13.902 s | 12.000 s |
| Cableworks | Relay Hall | 78.20 m | 9.537 s | 8.232 s |
| Cableworks | Busway | 106.45 m | 12.981 s | 11.205 s |
| Cableworks | Outer Track | 93.60 m | 11.415 s | 9.853 s |
| Cableworks | Cable Run | 111.00 m | 13.537 s | 11.684 s |

## Unreal integration

The [map API](../../Source/ModArena/Fortress.h) and [room builder](../../Source/ModArena/Fortress.cpp) use plain JSON in `Mods/Fortress`. Ship both files with the project and keep the server and clients on matching data. The files describe geometry and objectives. Rule profiles still use their own manifests.

1. Use `FFortressMap::Load(Layout, Map)` with either layout ID. The reader allows two fixed names and rejects missing or oversized files, invalid fields and incompatible route endpoints before creating room components. A failed load leaves the caller's object unchanged. Load once per map and keep a copy for game logic.
2. X increases east and Y increases south. Distances are in centimeters and Z increases upward. The bounds array holds positive half widths in X and Y and the height limit in Z. The shared floor is at Z 0. Box dimensions are full widths. A ramp's start and end are points on its walkable face. The builder sinks the thickness below that face and fills the wedge. It creates the same collision layout on each peer. Scenery, lights, labels, markers and glowing strips are cosmetic.
3. Red has index 0 and faces east. Blue has index 1 and faces west. JSON starts use floor points. The loader raises only `Spawns` by 92 cm for the runner capsule. `Flags`, `Captures`, `Routes`, `Returns`, `Exits`, `Links` and pad endpoints retain surface Z. Use the carrier's foot location and a vertical tolerance when checking a capture. A purely horizontal test can score through the upper deck.
4. `Routes` lead from red flag to blue flag. Reverse them for the opposite run. `Exits[team][slot]` lead from that spawn to the home flag. `Returns[team]` lead from that flag to either side of the elevated capture point. The empty return set on Sunlock means flag and capture coincide. `Links` let a bot change routes. They do not substitute for a navigation mesh.
5. `FFortressLift` data is separate from the base game's outward pads. Walking onto a gold plate starts a 1.95 second arc. [ArenaObjectives.cpp](../../Source/ModArena/ArenaObjectives.cpp) divides displacement by flight time and adds half the positive gravity magnitude times the flight time to vertical velocity. The server uses the runner's actual starting position and current gravity. The offline test assumes no air steering and gravity of 980 cm/s² multiplied by the active profile.

## Verification

Run `./Tools/TestFortress.ps1 -SelfTest` from the project root. It selects the engine's Python interpreter. To run without Unreal, use Python 3.10 or newer and `python Tools/TestFortress.py --self-test`.

The [validator](../../Tools/TestFortress.py) checked 20,865 support points in Sunlock and 24,192 in Cableworks. It swept each path against cover, sampled support and headroom at its center and both margins every 10 cm or less, checked the 16 spawn sightlines from grade at midfield and tested 40 lift arcs across four pads, two gravity profiles and five starting positions. It rejected 11 deliberately broken copies in memory. The checks cover the named lanes and sampled trajectories. They do not certify competitive balance or all possible player movements.

For an in-engine check append `-FortressCheck` to a game launch using the desired arena. The builder probes the loaded geometry on the following tick with a 34 cm radius, 88 cm half-height capsule, downward support traces and eight sightline tests. Look for `FORTRESS check <layout> total=... failed=0`. This diagnostic leaves the game open.

## Timed crossings

Run `./Tools/TestTeamBots.ps1 -Map Sunlock,Cableworks -Scenario Routes` and repeat with `-Profile Orbit`. The test parks the observer outside the play area. One bot switches sides after each score, using all four spawn exits per team. It receives movement inputs through the usual controller and follows a different restricted waypoint graph per pair. The first run on each side sends the carrier below the floor after pickup to verify immediate flag recovery and spawn location, then restarts the timer. The test requires eight capture events, a 4–4 score and at most 0.25 seconds between paired runs. This measures the routes in isolation. Combat and human route choice still need playtesting.

| Map | Foundry round trips | Orbit round trips | Largest red/blue difference |
| --- | --- | --- | --- |
| Sunlock | 26.30–31.62 s | 22.87–27.46 s | 0.01 s or less |
| Cableworks | 23.39–32.21 s | 20.27–27.93 s | 0.02 s |

Each map passed eight captures and two recoveries per profile at 60 simulation steps per second. Sunlock covers Sunwalk, Settling Ponds and Rotor Court. Cableworks covers Relay Hall, Busway, Outer Track and Cable Run, including the upper capture decks.

## Relay class mode

Launch `./Tools/StartLocalRotation.ps1 -Config Mods/relay-host.json` for a local eight-slot host. Join using the printed address. The first match runs on 2Fort and the next on Well. Rejoin on the same address after the next host starts. The default rotation length is 900 seconds per map. Use the game class `/Script/ModArena.RelayMode` for this CTF variant. The class inherits flag handling from the base game. Players can still launch ordinary CTF on either layout.

At a friendly spawn with full health, press **1** to play Courier or **2** to play Warden. Couriers move at 110% of profile speed. Wardens move at 90%. A living Warden within 600 cm of the home flag stand restores 5 health per second to living teammates in that area, including the Warden. Extra Wardens do not multiply the bonus. Carriers cannot switch classes. Class choice persists through respawns.

`./Tools/TestLocalSession.ps1 -Mode CTF -Arena Sunlock -Relay -Stats` and its Cableworks counterpart passed on a local server and two clients. The test resets both players to spawn before role assignment, rejects a role change away from spawn, verifies friendly recovery, excludes opponents and caps health at 100. Both games completed 3–0. A separate four-second rotation started and cleanly stopped both map processes.

## Route visibility review

The December 15 survey used three 960 × 540 player-height views per arena. Repeat with `./Tools/TestMapStudies.ps1 -Map Sunlock,Cableworks`. Local images and logs go to Saved/MapStudies. The logs record actual settled capsule positions to distinguish ground-level and elevated routes.

In Sunlock the long exposed walk has a clear view of the blue base sign. The concrete dividers block views across the lower paths. In the north lane the shadowed underpass has a visible exit, while the south wall's red cladding and the base stripes remain distinct in sunlight. In Cableworks the upper span overlooks the lower blocks. A gap beside the center wall leads toward the shaded passage and a lit pickup marks the lower approach. Both upper cameras settled within 2 cm of the intended height. The gameplay runs above cover travel, collision, both directions, team changes and recovery.

The long walls are repetitive and the bases still share a similar silhouette. FORT-5 tracks distinctive landmarks, surface detail and route cues for both maps. Preserve the collision and timing comparisons when adding scenery.

## Landmark pass

The second six-view survey repeated the previous cameras and poses. Sunlock now has an elevated reservoir, exposed water mains, numbered service bays and arrows on the high walk. Cableworks has overhead cables, hoist wheels, transformer housings and a distinct lower deck. The bridge exit and shaded approach remain visible from both camera heights. The new art uses 2,008 instances in 20 batches on Sunlock and 2,246 in 19 on Cableworks. It introduces no new lights or collision. Dedicated servers skip the visual components.

After rebuilding, the two layouts passed the offline self-test and all four live route runs with Foundry and Orbit. Every run recorded eight crossings, two fall recoveries and a 4–4 score. The paired starts met the 0.25 s tolerance. These tests cover the authored routes. They do not establish how players will use the new landmarks in a match.
