# First arena review · December 15, 2026

Double-click **ModArena Demo** on the desktop. Use **F5** for a solo run, **F3** to change gravity and **F4** to switch arenas. Each switch restarts the round. Foundry remains available as a reference.

## [Pump House](Maps/PumpHouse.md)

Follow either staircase to the gallery. Run past the windows, turn across the end bridge, then drop into the turbine aisle. Check whether the lower service entrances stand out when you come down at speed.

![Player view of the Pump House turbine aisle](Maps/PumpHouse.png)

## [Spillway](Maps/Spillway.md)

Climb the ridge, cross the channel at the far gates and come back through the shaded culvert. Check how soon you can pick out an opponent when coming back into daylight.

![Player view of the Spillway channel](Maps/Spillway.png)

## Movement by frame rate

[The course](../Source/ModArena/ArenaReview.cpp) settles the pawn, applies forward input for about 0.78 seconds, releases until speed falls below 1 cm/s, then resets position and jumps three times from rest. Standard loads Foundry.ini. Stops now start at input release. The previous test included one extra frame of running, so its distances aren't directly comparable.

These runs rendered Foundry offscreen at 1280 × 720 with a temporary frame cap. The measured rate is the average during the hop stage. Normal play remains uncapped.

| Rules | Cap (FPS) | Measured (Hz) | Speed (cm/s) | Stop (cm) | Jump (cm) | Three hops (s) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Standard | 60 | 59.98 | 820 | 115.48 | 118.45 | 2.101 |
| Standard | 120 | 119.99 | 820 | 115.48 | 118.49 | 2.075 |
| Orbit | 60 | 60.00 | 950 | 200.69 | 245.86 | 4.650 |
| Orbit | 120 | 119.98 | 950 | 200.69 | 245.86 | 4.626 |

Both profiles also passed with rendering disabled at 60, 120, 240, 360, 600 and 1,000 simulated Hz. Speeds and distances matched the table to two decimals. Jump height varied by up to 0.04 cm, and three-hop timing varied by up to 0.030 s. Takeoff and landing are sampled on game ticks. These tests do not establish peak GPU throughput or identical movement around corners.

Ground friction and acceleration use short math steps within the engine's movement update. The sweep uses average velocity, and an unobstructed run carries forward the final velocity. When a collision changes the sweep, Unreal keeps its collision response. The expected full-speed stopping distance is 0.845 × speed / friction because braking switches to constant deceleration below 31% of run speed. The course checks that distance within 0.5 cm.

## Fixed-step routes

Each course starts separately. The runner steers toward each waypoint using ordinary movement input. Timing ends within 45 cm horizontally of the final marker. The test also checks elevation on raised routes and a ground landing after the drop.

| Route, seconds | Standard 60 Hz | Standard 120 Hz | Orbit 60 Hz | Orbit 120 Hz |
| --- | ---: | ---: | ---: | ---: |
| Pump House lower circuit | 15.033 | 15.025 | 12.967 | 12.958 |
| Pump House stairs, gallery and drop | 17.567 | 17.516 | 16.233 | 16.158 |
| Spillway ridge and culvert | 15.400 | 15.400 | 13.983 | 13.958 |
| Spillway service stairs and drop | 2.617 | 2.608 | 3.467 | 3.400 |

The course driver now steers toward the next marker immediately. The old driver released input for a frame at every corner. With that gap removed, the Orbit ridge lap differed by 0.025 seconds between rates. The largest remaining difference was 0.075 seconds on the Orbit gallery route. Manual turns and landings still need a playtest.

## Remaining review

- Compare the [five Poly Haven materials](Art/SurfaceSources.md) in neutral light. The current views use arena lighting. Check Lumen coverage, shadows, reflections and Nanite visualization in motion.
- Check the cliff edges and spawn exits manually. The rocks use simplified collision boundaries. The reeds are procedural placeholders.
- Practice opponents follow scripted paths. Bot navigation, multiplayer and hosting remain separate milestones.

## Repeat from the project root

```powershell
.\BuildLab.ps1 -Test
.\Tools\TestArena.ps1
.\Tools\TestRoutes.ps1
.\Tools\TestRoutes.ps1 -Map Foundry -Rates 60,120,240,360,600,1000
.\Tools\TestRoutes.ps1 -Map Foundry -Render -Rates 60,120
.\Tools\TestRoutes.ps1 -Photos
```

The last command writes three 1920 × 1080 views per new arena to Saved. The two images above use view 0 with the Field treatment. Use `-Photos -ClearCamera` for the original camera treatment.

## Detail pass

Pump House now has pressure gauges, valve wheels, trench grates, conduit and suspended cables. Spillway has numbered floodgates, depth markings, work lights and access ladders. The new fittings use instanced geometry with collision disabled. The green case with illuminated crosses replaces the placeholder pickup.

The arena smoke test also switches camera treatment, toggles the HUD, compares aim direction and FOV, adjusts sensitivity, toggles inversion and resets the preferences without writing to the player's settings.

## Input regression

A press up to 120 ms before landing queues the next jump. Holding Space continues hopping. Air acceleration adds velocity along the requested direction and preserves perpendicular momentum. On the floor, a turn cannot add speed above the run limit, but incoming excess momentum can decay through friction.

The arena test compares diagonal speed to forward speed and verifies a perpendicular airborne input increases speed. It sweeps yaw at 690 degrees per second with changing pitch under each lens preset and compares the camera to the controller every frame. A short jump buffer is exercised immediately before landing. Player sign-off on the feel of these changes remains open.

## Windows candidate 20261215-200125

The Windows game passed all eight launch cases in headless mode and again with offscreen rendering. The rendered lab loaded the three-level Courier with 89 bones, 13 mapped regions and six animation clips. The rig checks recorded 12 chained separations. All six arena and profile combinations reported valid Nanite data. The Surge conversion completed its restart check.

I reviewed the 1440 × 810 spawn images for Pump House with Foundry and Spillway with Orbit. Health, score, mode and input prompts are readable in both. In Pump House the dark galleries contrast with the white suits, though the roof lights clip to white. On Spillway the default white crosshair overlaps the light suit at center and the speed readout sits on sunlit ground. Use the reticle contrast setting to add a black backing and yellow center. Check readability while moving between bright and sheltered lanes before changing the default. A still image cannot establish tracking or motion clarity.

The desktop shortcut still opens the editor game in Pump House. The [packaged launchers](Packaging.md) open a separate Development build. Movement approval, hardware budgets and promotion to the stable demo remain open.

## Windows candidate 20261215-203654

After the refresh fix, I compared the new 1440 × 810 views at the start and after fall recovery on both profiles. The dark outline keeps the white reticle arms distinct on a light suit. The optional yellow center reads more clearly against the suit. The speed label stays legible over the bright, wet ground. Pump House has a bright opening beyond the suits and dark side aisles. Spillway's pale background still reduces contrast on the far suit, while its helmet and moving limbs remain visible. The roof lights remain very bright. The HUD backing adds no change to collision or movement.

[Clearance and fall checks](Art/LightingReview.md) and [24 complete rounds](Session.md) supplement the earlier full-speed runs. These observations cover route and HUD visibility. Movement feel and final player approval stay open.

## Packaged movement at 60 and 120 FPS

Run `./Tools/TestPackagedRoutes.ps1 -PackageRoot "$HOME\ArenaPackages\20261215-221508"` to repeat the two route stages in Pump House and Spillway. To review an existing run without starting the game, add `-CheckOnly Saved/Movement/20261215-224641-33420`. Each test has an isolated settings directory. The script checks the client and both profiles against the release manifest.

These runs use the packaged Windows Development client with offscreen D3D12 at 1440 × 810, full render scale, VSync off and real elapsed time. Only the test processes set a frame cap. The two-frame GPU queue is specific to the offscreen benchmark. Each profile runs the same speed, stopping and three-jump sequence followed by two independently started routes. The course uses normal movement input after each start. The first stage circles the arena. The second takes the gallery or service stairs to a drop. Its time ends at the last marker. A separate check requires the runner to land on the lower floor.

The measured rate uses the first and last timestamps of the full frame trace. The verifier checks both this average and the three-jump rate within the [existing movement test](../Tools/TestRoutes.ps1) tolerance of 5%. The averages do not establish a minimum frame rate.

| Arena | Profile | Cap | Measured Hz | Circuit s | Upper route s | Jump cm | Stop cm |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Pump House | Foundry | 60 | 60.02 | 15.050 | 17.583 | 118.45 | 115.48 |
| Pump House | Foundry | 120 | 119.98 | 15.042 | 17.567 | 118.49 | 115.48 |
| Pump House | Orbit | 60 | 60.02 | 13.017 | 15.233 | 245.86 | 200.69 |
| Pump House | Orbit | 120 | 119.98 | 12.992 | 15.167 | 245.86 | 200.69 |
| Spillway | Foundry | 60 | 60.04 | 15.400 | 2.650 | 118.45 | 115.48 |
| Spillway | Foundry | 120 | 119.85 | 15.401 | 2.633 | 118.49 | 115.48 |
| Spillway | Orbit | 60 | 60.04 | 13.317 | 2.267 | 245.86 | 200.69 |
| Spillway | Orbit | 120 | 119.89 | 13.308 | 2.267 | 245.86 | 200.69 |

All eight runs passed, covering 20,966 frames and 72 ordered waypoint crossings. Foundry held 820 cm/s and Orbit held 950 cm/s. The largest difference between caps on a single route was 0.066 s on the Pump House gallery. Under Orbit the last marker was reached while airborne. The lower-floor check finished about 0.25 s later in Pump House and 0.4 s later in Spillway. Every final view reached Z = 156.15 cm. Comparing caps within each arena and profile, the final horizontal camera positions differed by 9.49 to 17.78 cm.

These are automated paths on the 20261215-221508 client. The earlier fixed-step table used an older build. Compare rates within each table. Manual reversals, landing feel and preferred settings remain open for player review.
