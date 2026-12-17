# Standalone team bots

Choose team deathmatch or capture the flag in a solo match. Once warmup ends the arena fills the remaining three slots for two players per side. The human plays on red with Rook. Kite and Flint play on blue. Use `-NoTeamBots` to leave a team arena empty. Dedicated servers, clients, free runs and standard deathmatch keep their normal behavior.

Each bot possesses an arena character, has a team player state and enters the same player list as a human. The normal character movement component handles acceleration, collision and jumps. Bots send the existing player action through the normal server path. Respawns, friendly fire checks, pickups, flag touches, returns and scoring all use the game mode's ordinary rules. Bots never assign themselves a capture or a score.

In CTF, runners head for the opposing flag and carry it to their side's capture zone. A defender guards the home flag, pursues a carrier and recovers drops. Sunlock and Cableworks use a graph of the fortress map's spawn exits, routes, cross-links and returns. The graph distinguishes points at different heights. Cableworks has a raised capture zone, so touching the home flag at ground level is insufficient. In the original arenas bots steer directly across the interior. They can sidestep and jump when blocked.

## Relay

[Relay](Relay.md) uses the same normal 2v2 roster. The two attacking bots start as Couriers. The home guard starts as a Warden. Bots use the shared E ability when they can assist a moving teammate or a flag carrier, contest a recovery or respond to contact. They check the same 600-unit range, visibility, existing effect and cooldown as players. A free Courier covers home while a teammate carries. The dedicated two-seat human room stays free of bots.

## Verify in the Unreal Editor build

Run the following from the project root in PowerShell 7.4 or later.

```powershell
.\Tools\TestTeamBots.ps1
.\Tools\TestTeamBots.ps1 -Map Cableworks -Scenario Defense
.\Tools\TestTeamBots.ps1 -Map Sunlock,Cableworks -Scenario CTF -Profile Orbit
```

The default matrix runs CTF, defense and TDM on Sunlock, Cableworks and Foundry. The harness starts one hidden game instance at a time with a fixed 60 Hz simulation step and no rendering. Each case keeps its own log and local stats below `Saved/TeamBots`. The process fails on a timeout, a game-side test error or a missing result or event. It starts no public match.

| Scenario | Setup and required evidence |
| --- | --- |
| CTF | `-TeamBotTest` in CTF isolates one unopposed courier. Actor 10001 must take a flag, reach the capture zone and score a real team point. |
| Defense | `-TeamBotDefense` in CTF adds a red defender. The defender waits for the steal, intercepts the carrier and returns the dropped flag before auto-return. Stats must identify actor 10002 as the player returning it. The courier must respawn. |
| TDM | `-TeamBotTest` in TDM uses all three bots. A player defeat, team point and bot respawn are required. |

Use these checks to diagnose routing and game-rule integration. The isolated CTF drills do not measure full-match balance, human play quality or multiplayer performance.

## Local verification results

The Win64 Development editor completed nine Foundry-profile checks and four Orbit capture drills. Times below are simulated match seconds from the game log, excluding warmup. A dash indicates a case outside this run.

| Arena | Foundry CTF | Foundry defense | Foundry TDM | Orbit CTF |
| --- | ---: | ---: | ---: | ---: |
| Sunlock | 26.33 | 15.52 | 9.72 | 22.87 |
| Cableworks | 19.27 | 12.42 | 8.22 | 16.73 |
| Foundry | 4.75 | 3.82 | 3.00 | — |
| PumpHouse | — | — | — | 7.75 |
| Spillway | — | — | — | 7.65 |

All four Orbit logs completed the capture test and closed with zero dropped stats events. Each JSONL file identifies courier 10001 as the scoring player. The Orbit launcher was stopped for another build during the last case. The individual game logs and event records confirm all four outcomes independently. The Foundry harness returned success for all nine cases, including the defender's return and courier respawn on both fortress maps.

These results are recorded under `Saved/TeamBots/20261215-185008-38704` and `Saved/TeamBots/20261215-185223-36604` on the test machine. The harness creates a new folder for every run.
