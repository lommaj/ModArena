# Solo Deathmatch rivals and active lineups

Standard solo Deathmatch now puts each rival in a possessed runner with a player state, equipment bag and independent score. The local player occupies slot 0 and the four rival IDs run from 10001 through 10004. Everyone has team −1. Visibility tests exclude the observer, the current player, downed players and players under spawn protection. Team Deathmatch retains separate sides.

## Reproduce

Use a current editor build with PowerShell 7.4 or later. Each game runs separately with a private user directory, loopback binding, disabled messaging, no graphics or audio and a fixed 60 Hz test step. Gameplay rendering stays uncapped.

~~~powershell
.\Tools\TestUnassistedMatches.ps1 -Modes DM -Replay
.\Tools\TestBotSupplies.ps1 -Suite Rivals
.\Tools\TestBotSupplies.ps1 -Suite Active -Maps Foundry
.\Tools\TestBotSupplies.ps1 -Suite Active -Difficulty Normal,Hard -Seeds 7919,9371
~~~

The replay test selects the ordinary mode in setup, checks the complete roster, reaches results, plays another match and returns to setup. Rivals uses direct solo match URLs. Each arena runs once with zero bots for six live seconds, once with one opponent to one point, and once with the default four to ten points. The human pawn is idle. A one-opponent game must produce a matched human death and bot score. Full games require a bot victim, fresh lives and spending a collected upgrade.

Active uses the same live game and scoring logic. Only the explicit editor switch -ActiveBotMatch removes the local contestant before spawn. The player controller owns no pawn. Its spectator card cannot claim gear, take damage or contribute a point. The four AI controllers use slots 0–3 in both modes. Team Deathmatch alternates assignments for two contestants per side. The editor switch -RunnerMatchProof validates possession, absence of snapshot rigs and the final observer state before exiting. Neither switch supplies input, changes health or scores, or grants inventory.

Each run prints its directory under Saved/BotSupplies. Keep the original Game.log, Saved/Stats JSONL and Results.json files. The supply ledger checks cooldowns and charge balances within each life. TestBotOpenings reconstructs health, spawn protection, deaths, individual and team awards and the final result. Use -Partial for short runs. Without it, the audit requires Normal and Hard pairs for each of the three arenas, both modes and at least two seeds. The report includes opening times, the last action before the opening score, same-tick Prism activity and final margins. Delayed effects make action attribution approximate.

## December 16, 2026 evidence

Editor module SHA-256 A706FC2B54560010F199D2492BC1BB6E7FDE7961EA396C3517E8DEFBEE3A476D. The original build under test allowed only team bots to claim pickups. In run 20261216-175714-37156, four rivals scored 20 points but spent no upgrades. After extending eligibility to possessed standalone Deathmatch rivals, the following checks passed.

| Standard solo, Normal 7919 | Duel win (ms) | Four rival scores by ID | Bot deaths | Human deaths | Pickups / upgraded actions | Lives | Finish (ms) |
| --- | ---: | --- | ---: | ---: | --- | ---: | ---: |
| Foundry | 1,950 | 8 / 6 / 10 / 7 | 25 | 6 | 13 / 13 | 35 | 28,933 |
| Pump House | 2,283 | 10 / 5 / 7 / 5 | 18 | 9 | 8 / 17 | 30 | 34,066 |
| Spillway | 2,283 | 10 / 8 / 5 / 8 | 26 | 5 | 11 / 16 | 34 | 30,333 |

The three full matches had 69 rival-on-rival points and 20 against the idle player. Each opponent scored in each match. The zero-bot controls recorded one human spawn and no points, damage or actions. Each duel recorded one rival point against that player.

~~~powershell
.\Tools\TestBotSupplies.ps1 -Suite Rivals -ReviewRun 20261216-175922-48920
.\Tools\TestBotSupplies.ps1 -Suite Rivals -ReviewRun 20261216-180036-35028
.\Tools\TestBotOpenings.ps1 -ReviewRun 20261216-180007-11416 -Partial -SelfTest -ReferenceRun 20261216-103702-42704
~~~

The lobby test in Saved/Unassisted/20261216-175934-2576 reached a one-point winner, replayed and reset all three maps. The respective winners were 10003, 10003 and 10001 on both passes. Saved/PackReview/20261216-175856-13508 recorded rival 10002 acquiring an allowed upgrade in CrestDuel with inventory mask 5 against allowed mask 7. The proof rejects a direct grant of slot 8 to any rival and checked inventories on 2,152 frames of the 36-second match. It also verified rematch and return to the full 511 mask. The [historical opening study](BotOpenings.md) covers the older snapshot implementation.

## Four active contestants

Saved/BotSupplies/20261216-180134-24996 passed all 24 cases and the independent offline audit. Every FFA contestant earned points in every game. Both teams scored in every team game. No human pawn joined or took damage. DM recorded 342 points, 370 lives, 122 pickups and 211 upgraded actions. TDM recorded 215 points, 242 lives, 109 pickups and 141 upgraded actions. The earliest damage followed a spawn by 1,200 ms in each mode.

~~~powershell
.\Tools\TestBotOpenings.ps1 -ReviewRun 20261216-180134-24996 -SelfTest -ReferenceRun 20261216-103702-42704
.\Tools\TestBotSupplies.ps1 -Suite Active -ReviewRun 20261216-180134-24996
~~~

The first command rechecks all games, rejects six in-memory corruptions and compares each opening against the same mode, map, difficulty and seed in the historical idle study. DM opened and ended sooner in all 12 comparisons. TDM ended later in 11. Both the roster and game build changed. These differences should guide playtesting, not score-limit changes on their own.

Scores are in ascending actor ID order (10001 to 10004) in DM and team 0 then team 1 in TDM. The opener lists the scorer and the latest slot they used. The pickup and action columns count upgrades only.

| Arena | Mode | Difficulty | Seed | Opening (ms) | Opener / slot | Scores | Pickups / actions | Finish (ms) |
| --- | --- | --- | ---: | ---: | --- | --- | --- | ---: |
| Foundry | DM | Normal | 7919 | 1650 | 10004 / 7 | 6/6/6/10 | 15 / 22 | 30683 |
| Foundry | DM | Normal | 9371 | 1400 | 10004 / 7 | 8/4/5/10 | 12 / 18 | 28400 |
| Foundry | DM | Hard | 7919 | 1233 | 10004 / 7 | 7/5/10/9 | 11 / 15 | 28666 |
| Foundry | DM | Hard | 9371 | 1233 | 10004 / 7 | 7/3/8/10 | 13 / 31 | 29800 |
| Foundry | TDM | Normal | 7919 | 1350 | 10002 / 7 | 8/10 | 13 / 23 | 24566 |
| Foundry | TDM | Normal | 9371 | 1483 | 10002 / 7 | 7/10 | 13 / 39 | 23383 |
| Foundry | TDM | Hard | 7919 | 1233 | 10002 / 7 | 5/10 | 10 / 18 | 17600 |
| Foundry | TDM | Hard | 9371 | 1267 | 10002 / 7 | 6/10 | 12 / 18 | 20183 |
| PumpHouse | DM | Normal | 7919 | 1900 | 10004 / 0 | 10/9/3/9 | 14 / 12 | 42966 |
| PumpHouse | DM | Normal | 9371 | 1833 | 10004 / 0 | 10/6/2/4 | 7 / 9 | 30916 |
| PumpHouse | DM | Hard | 7919 | 1700 | 10004 / 0 | 6/7/4/10 | 9 / 11 | 33933 |
| PumpHouse | DM | Hard | 9371 | 1617 | 10004 / 0 | 10/2/3/6 | 8 / 16 | 28150 |
| PumpHouse | TDM | Normal | 7919 | 1817 | 10002 / 7 | 9/10 | 8 / 7 | 19967 |
| PumpHouse | TDM | Normal | 9371 | 1483 | 10002 / 7 | 9/10 | 8 / 8 | 20333 |
| PumpHouse | TDM | Hard | 7919 | 1600 | 10003 / 0 | 10/9 | 8 / 6 | 18517 |
| PumpHouse | TDM | Hard | 9371 | 1617 | 10004 / 0 | 10/9 | 9 / 2 | 17933 |
| Spillway | DM | Normal | 7919 | 2333 | 10001 / 0 | 10/5/7/6 | 7 / 13 | 29100 |
| Spillway | DM | Normal | 9371 | 2267 | 10001 / 0 | 9/7/9/10 | 9 / 25 | 35783 |
| Spillway | DM | Hard | 7919 | 2050 | 10001 / 0 | 9/6/10/9 | 9 / 20 | 32683 |
| Spillway | DM | Hard | 9371 | 2033 | 10001 / 0 | 6/5/10/9 | 8 / 19 | 29866 |
| Spillway | TDM | Normal | 7919 | 1817 | 10002 / 7 | 8/10 | 7 / 10 | 19600 |
| Spillway | TDM | Normal | 9371 | 1483 | 10002 / 7 | 8/10 | 7 / 4 | 17483 |
| Spillway | TDM | Hard | 7919 | 1600 | 10003 / 0 | 10/8 | 7 / 1 | 19150 |
| Spillway | TDM | Hard | 9371 | 1617 | 10004 / 0 | 10/9 | 7 / 5 | 17917 |

Foundry deserves a route review. Bot 10004 claimed Prism at 333 ms and opened all four active DM matches there. In TDM player 10002 claimed Prism at 567 ms, opened all four and played on the winning side each time. Across the three arenas team 1 won eight games and team 0 won four. All four Pump House team matches ended 10–9. Two seeds alone do not establish a balance target.

## Player-controlled duel and rematch

In the Deathmatch lobby press G, move down four rows to Solo opponents and use Left or Right. The selector wraps from 0 through 4. One opponent starts a duel and zero starts a solo match with no rival. The Start label reflects the choice. Escape returns to setup. A new game session defaults to four. Rematch and return to setup retain the selection for this process. The value is independent of the host's reserved bot slots and does not change other modes.

~~~powershell
.\Tools\TestRunnerDuel.ps1 -SelfTest
.\Tools\TestRunnerDuel.ps1 -ReviewRun 20261216-181019-28024 -SelfTest
~~~

The first command starts a headless editor and the second reads the saved run only. In Saved/RunnerDuel/20261216-181019-28024, editor module 0DABAEF0F60DE6E7C11298B257641F8E23D94833D6D6E77B9ADE71A4B6D7A890, the proof used ordinary key presses to select Foundry, a one-point limit and a duel. It checked counts 4, 3, 2, 1, 0, 4, 0, 1, plus the separate hosted URL retaining four slots. It sent movement keys, mouse deltas and a secondary action through the local player controller. It reads the rival's position to choose test inputs. It never relocates either player or writes aim, health, protection, inventory or score.

Both matches started with a clean countdown, one rival and no points. Local players 257 and 258 each moved 264.8 cm, received 90 mouse-axis inputs and won with one click at 1,100 ms. Both 15-event streams recorded the player's starter action, 100 damage to rival 10001, one death, one point, the winner, the winning player's departure and session close. Enter launched the rematch. Escape returned to setup with the one-rival selection. The initial validator incorrectly assumed travel would omit the local departure. The revised audit requires it exactly once after victory, and rejected premature, duplicate and wrong-player departures in both in-memory replays.

## Scope and follow-ups

* Direct solo launch URLs support ?BotSlots=0 through ?BotSlots=4. The room customization controls refer to hosted matches.
* A listen server with requested Deathmatch bots still uses snapshot rivals. It needs replicated runner lifecycles, reserved human capacity, join and disconnect handling, and a client-by-client equipment and scoring test. Hosted team modes already use runner bots. Dedicated human-only matches remain unchanged.
* Separate conversion modes, practice, direct legacy test maps and editor fixtures that explicitly test snapshot guides or inject old scorecards retain their own paths. A room's FRONT live opponents count describes authored start locations. Verify actual contestants via RIVAL runner, participant.join and participant.spawn.
* The active benchmark excludes human behavior. It measures the AI on each side and cannot decide player-facing difficulty, movement feel or visual quality. The one-rival input proof establishes scoring in the other direction. Its scripted aim is not a measure of human performance.
* Editor-only automation results do not establish packaged or network parity. No frozen client or server release was rebuilt for this report.

## Rematch starting positions

Run `Tools/TestRivalRotation.ps1` to repeat the solo start checks. The editor may use `UE_SKIP_UBT_SDK_SETUP=1` in the test process when the installed editor and game module are already built. Six checks passed in `Saved/RivalRotation/20261216-181559-20272`. Two sets of five Pump House games rotated the four different rivals through the starts and returned each to its original position. The human start and individual player identities were unchanged. Foundry and Spillway also passed the spectator checks and the Foundry duel retained its start. The active seed 7919 baseline keeps the same initial positions as the recorded film. Rotation distributes starting positions across identities. It does not establish balance between physical routes or team spawns.
