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
* The later [player-hosted Deathmatch checks](ListenRivals.md) cover replicated rivals and mid-match replacement. The packaged Rivals snapshot covers the solo work only.
* Separate conversion modes, practice, direct legacy test maps and editor fixtures that explicitly test snapshot guides or inject old scorecards retain their own paths. A room's FRONT live opponents count describes authored start locations. Verify actual contestants via RIVAL runner, participant.join and participant.spawn.
* The active benchmark excludes human behavior. It measures the AI on each side and cannot decide player-facing difficulty, movement feel or visual quality. The one-rival input proof establishes scoring in the other direction. Its scripted aim is not a measure of human performance.
* Editor-only automation results do not establish packaged or network parity. No frozen client or server release was rebuilt for this report.

## Rematch starting positions

Run `Tools/TestRivalRotation.ps1` to repeat the solo start checks. The editor may use `UE_SKIP_UBT_SDK_SETUP=1` in the test process when the installed editor and game module are already built. Six checks passed in `Saved/RivalRotation/20261216-181559-20272`. Two sets of five Pump House games rotated the four different rivals through the starts and returned each to its original position. The human start and individual player identities were unchanged. Foundry and Spillway also passed the spectator checks and the Foundry duel retained its start. The active seed 7919 baseline keeps the same initial positions as the recorded film. Rotation distributes starting positions across identities. It does not establish balance between physical routes or team spawns.

## Who scores first after a rematch?

`Tools/TestRivalOpenings.ps1` plays five ten-point solo Deathmatch games per arena. A human pawn stays idle at start 0. The same four rivals each occupy starts 1 through 4 exactly once, then repeat the opening formation. The test remembers the direct launch URL once, waits for a natural winner, then uses the ordinary rematch handler. It never grants equipment or scores and never moves a player. The explicit seed, difficulty, arena, profile, score limit and roster stay fixed across the cycle.

`-ReviewRun` audits existing evidence without launching Unreal. It reads the roster, physical locations, difficulty and results in each game log and checks the five JSONL streams for the same map, score target, human and rivals. It reconciles damage with health and spawn protection, deaths with frags, upgrades with ownership in that life, and the winner with the ten-point result. `-SelfTest` checks seven deliberate in-memory corruptions per map. The gameplay hash includes every timestamp, event, actor and value through victory in order, substituting a stable label for the local player's temporary ID. The wrap check compares game five with game one. Opening counts exclude game five.

### Original Foundry opening

The following runs used editor module `D5F9C78BEC18D5A242D2FC1EE15204AECCF7B23F8D942DBC6AF4FBCA5C76E7D9`. Each run covers Foundry and Pump House. Run `Tools/TestRivalOpenings.ps1 -ReviewRun <run> -SelfTest` to audit the reports under `Saved/RivalOpenings`.

| Run | Difficulty and seed | Foundry start 3 openings | Foundry start 3 wins | Pump House openers by start |
| --- | --- | ---: | ---: | --- |
| 20261216-213016-49212 | Normal 7919 | 4/4 | 1/4 | 3 twice, 4 twice |
| 20261216-213105-47684 | Normal 9371 | 4/4 | 3/4 | 1 twice, 3 twice |
| 20261216-213143-30308 | Hard 7919 | 4/4 | 3/4 | 1 once, 3 twice, 4 once |

On Foundry the rival starting at position 3 took Prism at 333 ms and scored first in all twelve measured openings. In each case a Prism action by that player immediately preceded the lethal damage at the same timestamp. Start 3 won seven of the twelve matches. The ID at start 3 changed each rematch. On Pump House, all twelve first scorers last used the starter. All six repeat matches reproduced the corresponding opening game's gameplay hash. Event adjacency describes timing and cannot establish causality for delayed effects.

The stock Foundry Prism lies 280.1 cm from position 3 and 419.2 cm from position 2. The next rival starts are 541.5 and 868.5 cm away. The player begins 1,658.5 cm away. These are horizontal straight-line distances to the pickup center. They do not include obstacles or the pickup radius.

### Foundry opening trial

On standard solo Foundry DM with two to four rivals, Prism first becomes available to every contestant 2.25 seconds after warmup. Once collected it returns on its normal 12-second timer. The delay leaves Eclipse, the starting positions and movement alone. The rule excludes duels, other arenas, team modes, hosted matches, practice, conversions, alternative profiles, customized catalogs and enabled gameplay switches.

~~~powershell
.\Tools\TestRivalOpenings.ps1 -RequirePrismDelay -SelfTest
.\Tools\TestRivalOpenings.ps1 -Maps Foundry -Seed 9371 -RequirePrismDelay -SelfTest
.\Tools\TestRivalOpenings.ps1 -Maps Foundry -Difficulty Hard -RequirePrismDelay -SelfTest
~~~

Editor module `C484B6FE2B542549EC9A2AB2E5B5C6F1919E89812BAECA20098B7FF1A757F37B` passed the placement and opening rule unit tests. The timing check in the commands above requires an actual Prism grant in the series and rejects any grant before 2,250 ms. The previous 333 ms run fails that check as expected.

| Run | Difficulty and seed | First scorers by start | First Prism grants (ms) | Winners by start |
| --- | --- | --- | --- | --- |
| 20261216-213513-4724 | Normal 7919 | 3, 1, 1, 3 | 4,917 / 3,283 / 3,167 / 3,400 | 3, 2, 3, 4 |
| 20261216-213549-17132 | Normal 9371 | 1, 1, 1, 3 | 2,267 / 2,683 / 4,450 / 3,033 | 4, 4, 3, 4 |
| 20261216-213612-2996 | Hard 7919 | 3, 1, 1, 3 | 3,333 / 2,817 / 4,633 / 5,450 | 4, 2, 3, 4 |

Start 3 scored first in five of twelve measured games, down from twelve. It won four games. The first Prism pickup went to start 2 five times, start 3 once and start 4 six times. All five Pump House Normal 7919 gameplay hashes matched the original run, and every series repeated the first game's hash on wrap.

The first score moved from a mean of 1.42 to 1.90 seconds. Mean match duration rose from 24.13 to 28.19 seconds. The stationary player became the first victim in all twelve trial games, up from zero previously. Across full matches, idle deaths were 60 of 366 points in the trial and 55 of 312 before. This prompted a comparison with a moving contestant.

### Forward input on Foundry

Add `-Forward` to the commands above to run the Foundry comparison. The editor sends W to the local player's controller at the first live tick. It releases W at the first tick after 2.04 seconds or on elimination. It sends no aim, jump, strafe or action inputs. The test samples survival and closest horizontal approach to Prism on the first life through 2,417 ms at the fixed 60 Hz step. The rest of the match runs to ten points as usual. The audit rejects a missing input, less than 150 cm of progress toward the pickup, or a survival result inconsistent with the death ledger.

The runs below used module `4BF13EBF305BC4AA584765721860A3E8E9E27B460CC0F1F895EEAC3AE92765E6`. All three repeats reproduced their opening game's gameplay hash. Use `Tools/TestRivalOpenings.ps1 -ReviewRun <run> -Forward -RequirePrismDelay -SelfTest` for offline replay.

| Run | Difficulty and seed | Local first victim | Alive at sample | Closest approach range |
| --- | --- | ---: | ---: | ---: |
| 20261216-213851-40844 | Normal 7919 | 1/4 | 3/4 | 449.5–962.0 cm |
| 20261216-213913-48188 | Normal 9371 | 2/4 | 3/4 | 426.4–919.1 cm |
| 20261216-213928-5448 | Hard 7919 | 0/4 | 4/4 | 423.0–459.9 cm |

Across the twelve distinct games, rival starts 1 through 4 scored first one, five, one and five times respectively. One opening immediately followed a Prism action. The local contestant survived the sample in ten games and was first victim in three. These counts overlap because one first death happened after the sample.

Keep the 2.25-second delay for solo playtesting. It reduced the repeatable Prism advantage and shifted the first fight. The short straight run never reached the 106 cm pickup radius. A real player should test moving around opponents, contesting the pickup and playing the full match before declaring the route fair. The results cover two seeds on Normal and one on Hard, with four rivals and no local scoring. Multiplayer and team starts remain outside this trial.

### Foundry patrol trials on 17 December

The rival at Foundry home 1 starts at X = −270 cm. Its original patrol target at X = −960 cm led past Eclipse at X = −598.5 cm toward the local start at X = −1,060 cm. Home 1 collected Eclipse at 400 ms in all 12 idle and all 12 forward openings after the Prism timing change. Before spawn protection lapses, the rival has no eligible target and follows the patrol or a detour. Once opponents are visible, the nearest legal one wins the scan, regardless of identity or movement.

**First trial, rejected.** Using the opposite end from each actual spawn for every patrol took pressure off a stationary local player but funneled rivals into the forward route. Home 4 scored first 10 times in 12 idle openings. Moving players were first to die in 11 of 12 games. Pump House and Spillway each had four openings led by the same Prism start, respectively 2 and 4. These are results from editor module `41AB5698EE26E2E40ED86308741ABDC9A79F1568A48FDF248FCC0855FD497B28`.

**Second trial, retained for playtesting.** Foundry solo Deathmatch with two to four rivals divides the initial patrol among the four outer ground-level lanes at X = ±950 and Y = ±530 cm. A separate seeded draw chooses the lane offset. Each rival keeps its lane assignment while physical starts rotate on rematch. This lets different starts contest the same route across games. Item availability, detours and player choices still apply. Each rival resumes its original behavior at first sight, arrival within 106 cm, death or three seconds, whichever comes first. No later life gets the initial assignment. Duels, team games, hosted games and other arenas keep their prior patrols. The test module was `9FF6DFCC210F8985E2F0613957276C5AC5DC5DD5C4571EBEC72214084E9C33C5`.

| Foundry gameplay | Local first victim | Alive at 2,417 ms | Eclipse first pickup | Mean first score | Mean duration | Local deaths / points |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Idle, reference | 12/12 | 0/12 | 12/12 | 1.90 s | 28.19 s | 60/366 |
| Idle, opposite end | 0/12 | 12/12 | 0/12 | 2.38 s | 25.40 s | 55/331 |
| Idle, split lanes | 6/12 | 4/12 | 6/12 | 2.03 s | 25.74 s | 57/336 |
| Forward, reference | 3/12 | 10/12 | 12/12 | 2.29 s | 25.63 s | 56/326 |
| Forward, opposite end | 11/12 | 2/12 | 0/12 | 2.24 s | 26.59 s | 59/344 |
| Forward, split lanes | 3/12 | 10/12 | 6/12 | 2.40 s | 26.79 s | 64/342 |

With split lanes, homes 1 through 4 scored first 6/0/3/3 times in idle games and 1/4/2/5 in forward games. Every home won at least one game in each set. All ten individual Pump House and Spillway control games, including wrap repeats, reproduced the original pre-trial gameplay hashes. The moving totals hide differences by seed. On Normal 9371 the forward opener cost the local player two first deaths before and zero after. On Hard 7919 it went from zero to two. The share of points from local deaths over complete games rose slightly for idle and from 17.2% to 18.7% for forward. The forward test releases W after about two seconds and stays idle thereafter. These results cover four rivals at 60 Hz and need player feedback on both opening movement and subsequent match pacing.

#### Evidence and replay

Each row is one five-game rotation under `Saved/RivalOpenings`. The summary uses the first four distinct starts and holds the fifth game for replay checks. The Normal 7919 reference runs used the 1.0.6 editor immediately before the change. The other two reference pairs use the earlier recorded Prism-delay builds above.

| Input | Difficulty | Seed | Reference | Opposite end | Split lanes |
| --- | --- | ---: | --- | --- | --- |
| Idle + controls | Normal | 7919 | 20261217-000008-40060 | 20261217-000400-36636 | 20261217-000643-45392 |
| Idle | Normal | 9371 | 20261216-213549-17132 | 20261217-000402-29004 | 20261217-000646-41792 |
| Idle | Hard | 7919 | 20261216-213612-2996 | 20261217-000526-12788 | 20261217-000723-41792 |
| Forward | Normal | 7919 | 20261217-000054-40060 | 20261217-000453-36636 | 20261217-000741-45392 |
| Forward | Normal | 9371 | 20261216-213913-48188 | 20261217-000510-12788 | 20261217-000703-41792 |
| Forward | Hard | 7919 | 20261216-213928-5448 | 20261217-000540-12788 | 20261217-000743-41792 |

~~~powershell
.\Tools\TestRivalOpenings.ps1 -Maps Foundry,PumpHouse,Spillway -RequirePrismDelay -SelfTest -CompareRun 20261217-000008-40060
.\Tools\TestRivalOpenings.ps1 -Forward -RequirePrismDelay -SelfTest -CompareRun 20261217-000054-40060
.\Tools\TestRivalOpenings.ps1 -ReviewRun 20261217-000646-41792 -CompareRun 20261216-213549-17132 -RequirePrismDelay -SelfTest -RequireFullReplay
~~~

The third command reads existing logs only. Substitute the candidate and corresponding reference IDs above. Each new run with `-CompareRun` writes Comparison.json alongside Results.json. The audit pairs identical start assignments and positions, seed, difficulty, input and score target across builds. It verifies each patrol goal, first sight, movement toward a goal and first target identity on wrap. FirstTargets displays target home numbers in order of rival home 1 through 4, with 0 for the local player. LocalFocus counts rivals that first noticed the local player by the first point. First sight precedes a targeting decision and does not establish who took damage. No particular winner or victim is required.

The comparison requires all opening events to match on wrap through the later of the first point and 2,417 ms. It also reports complete gameplay hash equality and the first difference if any. The strict `-RequireFullReplay` option requires the full game through victory to repeat. All 40 split-lane games including controls passed both levels and the in-memory corruption checks. The opposite-end trial on Normal 9371 idle failed strict replay at 20,167 ms. Rival 10001 on life five collected Comet at 19,433 ms and acted at 19,467 ms in both games. Its next use was at 20,617 ms in game one and at 20,167 ms on wrap, at the 700 ms acceptance boundary. Both reached the same winner at 29,066 ms. The event stream cannot determine the cause of the timing difference.
