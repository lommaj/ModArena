# First arena review · December 15, 2026

Double-click **ModArena Demo** on the desktop. Use **F5** for a solo run, **F3** to change gravity and **F4** to switch arenas. Each switch restarts the round. Foundry remains available as a reference.

## [Pump House](Maps/PumpHouse.md)

Follow either staircase to the gallery. Run past the windows, turn across the end bridge, then drop into the turbine aisle. Check whether the lower service entrances stand out when you come down at speed.

![Player view of the Pump House turbine aisle](Maps/PumpHouse.png)

## [Spillway](Maps/Spillway.md)

Climb the ridge, cross the channel at the far gates and come back through the shaded culvert. Check how soon you can pick out an opponent when coming back into daylight.

![Player view of the Spillway channel](Maps/Spillway.png)

## Movement baseline

The build and damage lab regression passed. All six map and rules combinations passed the arena smoke test. All twelve fixed-step runs completed across three maps, two profiles and two rates. The rates below are simulated with rendering disabled. GPU performance and frame pacing still need a desktop playtest.

[The input script](../Source/ModArena/ArenaReview.cpp) settles the pawn, applies forward input for about 0.78 seconds, releases until horizontal speed falls below 1 cm/s, then resets position and jumps three times from rest. Standard loads Foundry.ini. The measurements below use the original Foundry map.

| Rules | Step rate | Speed (cm/s) | Stop (cm) | Jump (cm) | Three hops (s) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Standard | 60 Hz | 820 | 123.38 | 118.45 | 2.100 |
| Standard | 120 Hz | 820 | 116.54 | 118.49 | 2.075 |
| Orbit | 60 Hz | 950 | 209.83 | 245.86 | 4.650 |
| Orbit | 120 Hz | 950 | 201.91 | 245.86 | 4.625 |

Each course starts separately. The runner steers toward each waypoint using ordinary movement input. Timing ends within 45 cm horizontally of the final marker. The test also checks elevation on raised routes and a ground landing after the drop.

| Route, seconds | Standard 60 Hz | Standard 120 Hz | Orbit 60 Hz | Orbit 120 Hz |
| --- | ---: | ---: | ---: | ---: |
| Pump House lower circuit | 15.083 | 15.025 | 13.017 | 12.967 |
| Pump House stairs, gallery and drop | 17.600 | 17.533 | 15.950 | 15.867 |
| Spillway ridge and culvert | 15.450 | 15.392 | 13.383 | 14.400 |
| Spillway service stairs and drop | 2.617 | 2.608 | 3.417 | 3.142 |

Recessing the Pump House columns brought Orbit gallery times down from 23.716 and 24.333 seconds. The Spillway Orbit lap still varies by 1.017 seconds between step rates. Check turns and landings before tuning acceleration.

## Remaining review

- Compare the [five Poly Haven materials](Art/SurfaceSources.md) in neutral light. The current views use arena lighting. Check Lumen coverage, shadows, reflections and Nanite visualization in motion.
- Check the cliff edges and spawn exits manually. The rocks use simplified collision boundaries. The reeds are procedural placeholders.
- Practice opponents follow scripted paths. Bot navigation, multiplayer and hosting remain separate milestones.

## Repeat from the project root

```powershell
.\BuildLab.ps1 -Test
.\Tools\TestArena.ps1
.\Tools\TestRoutes.ps1
.\Tools\TestRoutes.ps1 -Photos
```

The last command writes three 1920 × 1080 views per new arena to Saved. The two images above use view 0 with the Field treatment. Use `-Photos -ClearCamera` for the original camera treatment.

## Detail pass

Pump House now has pressure gauges, valve wheels, trench grates, conduit and suspended cables. Spillway has numbered floodgates, depth markings, work lights and access ladders. The new fittings use instanced geometry with collision disabled. The green case with illuminated crosses replaces the placeholder pickup. All recorded route times above were reproduced after the detail pass.

The arena smoke test also switches camera treatment, toggles the HUD, compares aim direction and FOV, adjusts sensitivity, toggles inversion and resets the preferences without writing to the player's settings.
