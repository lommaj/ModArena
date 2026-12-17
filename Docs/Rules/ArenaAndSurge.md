# Arena and Surge rules review

## Reference and scope

Use the original Quake III Arena multiplayer rules for comparison. We use original levels, visuals and implementation. The [PC manual](https://files.replacementdocs.com/Quake_III_-_Manual_-_PC.pdf#page=24) describes frag and capture limits and configurable friendly fire. The [released match logic](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/g_main.c#L1188-L1290) checks ties before awarding a time-limit win. Exact server limits belong to each playlist.

| Mode | Reference | Current ModArena and review |
| --- | --- | --- |
| Deathmatch | Individual frags, personal penalties for self-elimination or environmental death. See [combat scoring](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/g_combat.c#L472-L519). | Arena pickups, individual standings, score target, optional clock and sudden death. Compare self-damage, world hazards and disconnect penalties before claiming equivalent scoring. |
| Team Deathmatch | Team totals follow points earned and lost by members. Friendly fire is a server option. See [score accumulation](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/g_combat.c#L43-L65). | A successful frag advances the team. [HurtPlayer](../../Source/ModArena/ArenaSession.cpp) rejects damage within the same team. A friendly-fire preset needs explicit teamkill and suicide rules. |
| Capture the Flag | Bring their flag to your own home flag, return dropped friendly flags, separate personal contributions from captures. See [flag handling](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/g_team.c#L656-L777) and [flag timers](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/g_team.h#L22-L44). | Own flag must be home. [Dropped flags](../../Source/ModArena/ArenaObjectives.cpp) return after 15 seconds in ModArena versus 40 seconds in the reference. Sunlock scores at the stand, Cableworks on the gallery. Carrier kills alone cannot win. Keep assist awards separate from team points. |
| Surge | A ModArena sample conversion. No historical mod is claimed. Compare the frag and tie handling above. | [SurgeMode](../../Source/ModArena/Conversion/SurgeMode.cpp) awards three points when the shooter is within a 405 cm horizontal radius of the center at award time, one elsewhere. Height and the victim’s location do not determine the multiplier. Conduit has one rifle, double jump and a dedicated HUD. |

## Movement and weapons

The original [movement implementation](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/bg_pmove.c#L32-L44) distinguishes ground acceleration, air steering and friction. Preserve ModArena’s existing movement tuning while testing momentum after landing, turn control and jump timing across uncapped render rates. The user’s base right-click is hold-to-zoom. Per-weapon alternate attacks belong to conversions that request them.

Compare the original [weapon timing by slot](https://github.com/id-Software/Quake-III-Arena/blob/master/code/game/bg_pmove.c#L1555-L1598) to the [UE catalog](../../Source/ModArena/ArenaCatalog.cpp). The two weapon sets differ even though both have nine slots. ModArena adds a starter carbine and lacks a separate high-cost rapid energy launcher. Verify the gauntlet’s reach, pellet spread, sustained bullet accuracy, arcing grenade bounces, rocket splash and self-boost, lightning range, rail continuation and plasma travel separately. A pickup name is insufficient evidence of behavior.

## Acceptance checks

1. Enter from setup and from a hosted lobby. Confirm no points during warmup. Test score limit, tied clock, first decisive action, scoreboard, rematch and restored controls in every mode.
2. Test opponent kill, same team, self-hit, falling, simultaneous scoring and a departing leader. Compare individual, team and telemetry totals before and after each event.
3. Capture with the home flag missing, then returned. Test a teammate recovering the dropped flag before timeout and a defender touching it at expiry. Check Cableworks from directly beneath the elevated zone.
4. In Surge test the shooter at 404, 405 and 406 cm, then cross the boundary between firing and impact. Ensure no score accrues just for standing inside. Verify a triple-point frag can overshoot the target and trigger only one win.

See [match timing](../MatchDeadline.md), [room checks](../PartyFlow.md) and [arena layout notes](../Maps/Fortress.md) for the existing proof coverage.
