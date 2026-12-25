# Squad Fortress Engineer

At full health in spawn, choose **9** or select Engineer in the class menu. You cannot change classes while carrying the enemy flag. Switching away removes your structures. Each Engineer can maintain one structure of each type.

Hold a build key and look down to see the proposed footprint. Release to construct, or press the alternate-fire binding to cancel while holding the key. The server checks funds, reach, line of sight, ground support and clearance again on release. Buildings become active after 1.6 seconds.

| Key | Structure | Metal |
| --- | --- | ---: |
| Z | Sentry | 130 |
| X | Dispenser | 100 |
| V | Teleporter entrance | 125 |
| N | Teleporter exit | 125 |

Use **Q** or the mouse wheel to switch from the rail pistol to the wrench. Hit friendly structures at close range. Repairs take priority and restore up to 35 HP for 15 metal. Each upgrade takes eight 25-metal swings. The level 2 sentry has 180 HP and two rotary guns. Level 3 has 216 HP and fires rockets with travel time and splash damage. At levels 1 and 2, a wrench strike reloads up to 40 bullets for 10 metal when 25 or fewer remain. At level 3, the same cost replenishes up to 40 bullets and four rockets whenever either supply is low. The sentry holds 12 rockets. Check the lower left display for ammo and upgrade progress. An empty or critically damaged gun pulses red.

The dispenser restores 10 health and 25 Engineer metal per second to nearby teammates with a clear supply path. Spawn and the home flag supply 12 metal per second. The metal limit is 200. Teleporters have a five-second cooldown. An occupied friendly exit or an obstructed landing blocks travel.

## Verification

Run these commands from the project directory in PowerShell 7.4+ after building ModArenaEditor.

- `./Tools/TestWorkshop.ps1` checks placement, upgrades, supplies, wall protection, pad safety, rocket flight and splash in 2Fort and class selection and resupply in Dustbowl.
- `./Tools/TestTeamBots.ps1 -Map 2Fort -Scenario CanalCrew -TimeoutSeconds 180` checks complete construction by both Engineers during six-on-six combat.
- `./Tools/TestRelayRoles.ps1 -Maps Sunlock -Engineer -Jitter -TimeoutSeconds 150` checks a dedicated server and two clients. It uses the role key, holds and releases Z, selects the wrench and checks the 25-metal upgrade on all three peers.
- Run `ModArena.Maps.Camera` with `-WorkshopTour -SkylineFrames=54 -SkylineCamera=<folder>` on the offscreen renderer for the staged equipment showcase. A local softbox lights the machines. The tour drives assembly, aiming, firing and damage presentation independently of the combat tests.

## Asset rebuild

Use a fresh staging directory. Set `MA_ATELIER` to that path and run Blender in background mode with `Tools/ArmoryForge/Atelier/Engineer.py`. Then use `./Tools/ArmoryForge/Atelier/InstallEngineer.ps1 -Stage $env:MA_ATELIER -Install`. This stages the existing Armory finishes in an isolated Unreal project, imports and reloads the ten meshes, and writes the workshop inventory. Run `./Tools/TestArtInventory.ps1` to verify the installed packages. Keep the stand fixed, the cradle at 48 cm, and the pitch pivot at 73 cm above the floor.

