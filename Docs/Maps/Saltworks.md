# Saltworks

Saltworks is an original 84 × 55 m desert processing yard for Salt Run. Eleven stepped evaporation pans separate a west loading shed from an east dispatch yard. Site A sits in the open beneath the north wall. Site B is sheltered by the eastern cooling hall. A 3.6 m inspection bridge crosses the yard above a north–south cut-through.

![Scaled overhead plan showing the two courtyards, eleven salt pans, elevated crossing, cooling chambers, both objectives and team starts](Saltworks.svg)

## Routes

The west team can run north onto the high walk or turn south through the shade. The north rim stays on the ground alongside the brine pans. The low crossing alternates between a shaded chamber, a narrow strip of direct daylight and the roof of site B. The south rim circles the chambers past a glazed inspection alcove. From the east, the north approach reaches A early, while B takes a longer turn around the pump housing.

| Route | Endpoints | Length | Nominal time |
| --- | --- | ---: | ---: |
| High walk | West start to A | 81.31 m | 13.58 s |
| Cooling chambers | West start to B | 73.90 m | 12.35 s |
| North rim | High walk fork (−2450, −1060) to A | 61.70 m | 10.31 s |
| South rim | Cooling hall fork (−2240, 1800) to B | 43.50 m | 7.27 s |
| East access A | East start to A | 28.00 m | 4.68 s |
| East access B | East start to B | 52.50 m | 8.77 s |
| East rotation | A to B via X 2690 | 61.30 m | 10.24 s |
| Underpass | North rim to low crossing along X 0 | 33.50 m | 5.60 s |

Times use the first slot on each side and assume constant movement at 598.6 cm/s, the Foundry profile's 820 cm/s scaled by Salt Run's 0.73 multiplier. These are estimates along authored paths. Acceleration, turning, air movement and interruptions will affect play.

### Approach timing from every start

The offline validator also computes time to the edge of each objective from all eight starts per side. The estimates integrate ground drag and directional acceleration at 1,200 steps per second. They retain velocity when the route turns and use horizontal distance on ramps. The model omits steering corrections, collision, jumps, traffic and network delay. Use the times to choose playtest routes.

| Objective | West main | West rim | East main |
| --- | ---: | ---: | ---: |
| A | 12.57–14.09 s | 14.41–15.93 s | 3.85–5.37 s |
| B | 11.49–13.01 s | 11.19–12.71 s | 7.85–9.37 s |

The slowest east start reaches A about 7.2 seconds before the fastest west approach. At B the minimum head start is about 1.8 seconds. Review how much time defenders have to settle at A and whether the shorter south rim at B leaves enough incentive to use the covered chambers. The teams exchange ends between rounds.

## Geometry and landmarks

* **Starts.** [Saltworks.h](../../Source/ModArena/Saltworks.h) stores capsule-center coordinates at Z 92. Eight team-local slots fit under each roof. The first west start is (−3730, 430, 92), facing east. The first east start is (3650, −610, 92), facing west. Each side has a solid central screen and a marked exit in either direction.
* **Objectives.** The amber A circle is centered at (2030, −1790, 0). The teal B circle is centered at (830, 1820, 0). Both use a radius of 180 cm at grade. Salt Run checks foot height to distinguish a player in B from a player standing on its roof.
* **Vertical routes.** Two 820 cm ramps reach the bridge at Z 360. The deck leaves 320 cm of clearance underneath. The two cooling roofs begin at Z 355 and 413. The terraced pools have flat, walkable collision. Shallow wet surfaces and mineral crusts are decorative. There is no water simulation.
* **Materials and lighting.** The [room builder](../../Source/ModArena/Saltworks.cpp) reuses the [project surface library](../Art/SurfaceSources.md). One directional sun casts shadows. A skylight with continuous capture disabled and four short-range unshadowed fixtures light the chambers. Cliffs, storage bins and windcatchers sit outside the playable walls. Floor rings, lamps, signs and pipe runs have no collision.

## Verification

The December 15, 2026 local session recorded `SALTWORKS check total=1636 failed=0` independently on the dedicated server and both clients. All three processes reached their session completion markers. The automated two-round scenario ended with red 2 and blue 0. This was a headless test, so it provides no rendering or frame-time measurements.

Run `python Tools/TestSaltworks.py` with Python 3.10 or newer. The [offline test](../../Tools/TestSaltworks.py) reads the C++ layout tables, checks support every 10 cm or less, checks starts and their two exits, traces 64 sightlines from the sites and crossings and checks both objective circles. These tests cover specified paths. A runner can still be visible to another player using a different angle.

After building the editor target, run `./Tools/TestLocalSession.ps1 -Arena Saltworks -Mode SALTRUN` from the project root. It enables `-SaltworksCheck` on the server and both clients. The diagnostic sweeps a 34 cm radius, 88 cm half-height player capsule along the paths and from each start, checks support at intervals up to 65 cm, checks sightline cover and tests sixteen radial paths at each site. Other runners are excluded from these static tests.
