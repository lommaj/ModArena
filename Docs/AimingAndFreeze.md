# Editor playtest · December 17

Close and reopen **ModArena Demo** after an update. Press **M**, select a mod with the arrows and press **Enter** to play. The paired Windows 1.0.6 release and Docker server still use the previous names and rules.

| Selection | Right mouse | Server ID |
| --- | --- | --- |
| Deathmatch, Team Deathmatch, Capture the Flag | Hold to zoom. Release to restore the previous view. | `DM`, `TDM`, `CTF` |
| Instagib, Freeze Tag, InstaFreeze | Hold to zoom. Left mouse fires the equipped weapon. | `INSTAGIB`, `FREEZE`, `INSTAFREEZE` |
| Unreal Shooter | Fire the selected weapon’s alternate attack. | `CIRCUIT` |
| Modern Strike | Click to raise the weapon and narrow the view. Click again to lower it. | `SALTRUN` |
| Squad Fortress | Use the selected class’s secondary action. | `RELAY` |

Left mouse still fires while zoomed. Modern Strike uses **V** for the medic rifle’s heal or the recall pistol’s return. Community profiles that explicitly provide alternate timing can retain secondary attacks.

## Freeze Tag and InstaFreeze

Freeze every opponent at the same time to score one team point. Stay within 1.8 m with clear sight for three continuous seconds to free a teammate. The frozen body and ice burst on rescue or a team wipe. The rescued player respawns on their team’s side, away from the frozen body. Enemy shots leave ice intact. See the [rules comparison](Rules/FreezeAndRail.md). If both teams freeze together, replay the round without awarding a point.

Both teams respawn after each nonfinal wipe. The score carries over through a two-second countdown. First to three wins by default. You can set a target from 3 to 30. There is no match timer in either variant.

## Checks

- The editor input test exercised held zoom, primary fire, release, returning to menus and Unreal Shooter secondary fire. The shop test covered aim on all nine Modern Strike kits, including heal and recall. The launch test started all bundled modes. The host options test covered the new names and legacy IDs.
- Both Freeze variants reached three points in solo matches and local server tests with three clients. The server tests covered rescue, a simultaneous wipe, team resets and results. The clock test used a five-point target.
- Bots take time to acquire and track targets, turn at limited speed and recover between bursts. The same 128 seeded trials ran at 30, 60, 144 and 480 Hz. Normal bots hit the stationary test target 59 times and the moving target 36 to 42 times. These counts describe the test layout. Player feedback on difficulty and the ice effect remains open.
- Unassisted Deathmatch and Instagib matches and rematches finished on Foundry, Pump House and Spillway. The CTF defense check exercised flag pickup, drop and return.

The updated packaged-room checks expect a three-point series. A new packaged client and Docker pair have yet to run those checks.
