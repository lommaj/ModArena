# Solo and party checks

## Relay 1.1 editor sweep

Run `Tools/TestUnassistedMatches.ps1 -Modes DM,TDM,CTF,INSTAGIB,FREEZE,INSTAFREEZE,SALTRUN,SURGE,RELAY -Replay` with PowerShell 7.4 after the editor build. The test drives setup, plays to the selected goal through ordinary bots, requests a rematch and returns to the base setup. The player remains idle in play. These results do not establish human match balance.

All 21 combinations passed twice in `Saved/Unassisted/20261216-121248-43376`. Every game had dressed opponents. Deathmatch, Team Deathmatch, Instagib, Freeze and Instafreeze each ran on Foundry, Pump House and Spillway. CTF and Relay ran on Sunlock and Cableworks. Salt Run used Saltworks and Surge used Conduit.

The local collector accepted 2,506 events from the 42 sessions, including 180 frags, 180 deaths and 32 team points. A second replay marked all 2,506 as duplicates and added zero events. Both passes reported zero gaps. See `Collector-41020/replay.json` in the run folder. The independent [Relay team test](Relay.md) checks two captures per game and both class abilities.

## Life boundaries in lobby games

The server protects a living player for one second after a spawn or fall. This applies to human runners, team bots, and the guides in solo Deathmatch, Surge and Instagib. Freeze games also give one second after a thaw. Firing does not cancel, renew or extend protection. Team bots choose to wait before shooting. Players can move and act immediately when their mode allows it. Salt Run still prohibits contact until its live phase. The buy phase consumes the ordinary spawn timer.

The server checks the timer at impact. Direct hits, delayed contacts and area effects cannot use a previous life to bypass the timer. A moving effect expires when its owner dies, starts a new life or leaves the room. Self recovery from a navigational stall keeps the current life. A fall resets inventory, movement, health and protection, releases objectives and records a fall against the old life before the spawn of the new one. A fall alone grants no frag or additional death.

The local HUD shows tenths of a second and a shrinking bar. A visible protected rival gets a text marker only if there is a clear trace from the viewer to their torso. The regular ally marker includes the protection state. Guide snapshots carry a boolean. Runners replicate a display value in tenths. The replicated fields affect only the HUD.

### December 16 evidence

- Editor module `7EEA2AE5BFC3A2B1A11249679BACCF0129D7AB9B683462277DDD96447DE49AE3` passed the two-client test in `Saved/HostToolsProof/20261216-104641-36080`. Both players and a guide showed protection in replication, then lost it. Both processes observed the moving effect at travel and the host still saw it at teardown. No old visual, score, damage cue or health change carried into the new start over 5.2 seconds.
- The later editor test in `Saved/BotSupplies/20261216-104750-38092` added a moving effect for the falling player as well as the falling guide. All six checks passed, including protected and unprotected contacts, inventory reset and Instagib falls. The first version of this test caught a missing initial Instagib life. Startup now registers guides created before telemetry opens. The final module was `99EFE6AAD84A740A8E4931F3FF1387071DF916206387C98172B527A4DEFED4F1`.
- [Fortress tests](BotSupplies.md) distinguished an ordinary steering correction from a new life in both Cableworks CTF games. Eleven additional map and mode combinations with rematches passed in `Saved/Unassisted/20261216-104442-15640` for Instagib, Freeze, InstaFreeze, Salt Run and Surge. A local collector replay of 66 sessions verified 6,807 events, 816 numbered spawns and eight falls twice without gaps. The HUD's readability still needs visual review.

## December 16 at 10:24 ET · Life boundaries

The editor now numbers each participant's lives within a session and records a fall against the previous life. Both a player with a collected item and a guide with a full inventory fell once on each standard map. All six falls produced one clean reset each and no score. The test also checked retirement of moving effects, empty inventory after the fall and grace before a later successful contact. A guide in base lobby Deathmatch now has a one-second protection window after spawn as well.

The fixture set in `Saved/BotSupplies/20261216-102406-31460` and the two-client listen test in `Saved/HostToolsProof/20261216-102410-44632` passed using editor module `8B5DB6A52897B611C683CDF2A68F91B07A46D97332E66792169575B0DB48A5E8`. The listen test exercised adding one guide, leaving live play, removing the guide and starting again. It did not force an effect to be in flight at the exact instant of travel. Conversion-specific protection review and that network case remain open.

## December 16 at 10:08 ET · Respawn and protection

The TeamRooms build tags delayed gameplay effects with the originating life. An elimination, fall or new inventory generation retires the old moving effect. The three base lobby modes respect the runner's grace window on direct contacts. Conversions retain their own contact rules.

`Tools/TestBotSupplies.ps1 -Suite Fixtures` passed six checks on editor module `CC35189DEDB1090FD9BF12CB4DD6BE1E202BD1D4DA810DF1B17003E0A6470423`. Foundry, Pump House and Spillway covered guide death, falling, protected contacts and the matching post-protection control. Foundry TDM covered direct and delayed runner contacts and the removal of active effects after an owner reset or death. Instagib retained its fixed kit. See `Saved/BotSupplies/20261216-100825-47212`. The later editor tests above add lifetime identifiers and matching player falls.

## December 16 at 10:01 ET · Shared supplies and difficulty

The editor allows Normal or Hard in Settings for solo Deathmatch and Team Deathmatch. The choice follows the player through local travel. Team opponents now use a separate seeded stream per slot to vary how soon they scan, react and try again. The same charge, pickup timer and cooldown rules apply at both levels. Losing a contested pickup releases the detour. A guard, flag carrier or player on a return route stays on the objective.

The earlier team timing test produced identical results on Normal 7919 and Hard 9371 for all three maps. After the change, all 18 ten-point matches below finished. An idle local player was present. All times are simulated seconds from the stats stream. Each cell lists **time to first frag / time to win / upgraded bot actions**.

| Map | Mode | Seed | Normal | Hard |
| --- | --- | --- | --- | --- |
| Foundry | DM | 7919 | 3.667 / 64.166 / 33 | 3.050 / 64.066 / 54 |
| Pump House | DM | 7919 | 4.967 / 137.394 / 56 | 3.767 / 66.766 / 36 |
| Spillway | DM | 7919 | 4.967 / 104.041 / 38 | 3.767 / 106.775 / 92 |
| Foundry | TDM | 7919 | 1.350 / 17.150 / 23 | 1.233 / 13.850 / 25 |
| Foundry | TDM | 9371 | 1.483 / 14.667 / 15 | 1.267 / 13.600 / 20 |
| Pump House | TDM | 7919 | 1.817 / 17.467 / 19 | 1.617 / 14.600 / 12 |
| Pump House | TDM | 9371 | 1.483 / 17.050 / 18 | 1.617 / 13.933 / 9 |
| Spillway | TDM | 7919 | 1.817 / 23.766 / 12 | 1.617 / 18.000 / 12 |
| Spillway | TDM | 9371 | 1.483 / 15.817 / 15 | 1.617 / 15.833 / 9 |

At Normal 7919 the three team games used upgrades 54 times, compared with the earlier 51. The first scorer's last recorded item action before the opening frag was Prism in eight of twelve team matches. This association alone cannot show which item caused that frag. The short openings warrant a human pacing review before changing balance. No pass threshold or frame cap was imposed.

Reproduce from PowerShell 7.4 or later. The editor uses a fixed timestep only in these tests.

```powershell
.\Tools\TestBotSupplies.ps1 -Suite Matches -Modes DM -Difficulty Normal,Hard -Seeds 7919
.\Tools\TestBotSupplies.ps1 -Suite Matches -Modes TDM -Difficulty Normal,Hard -Seeds 7919,9371
.\Tools\TestBotSupplies.ps1 -Suite Fixtures
.\Tools\TestBotSupplies.ps1 -Suite Fortress
.\Tools\TestLobby.ps1 Journey
```

The match logs under `Saved/BotSupplies/20261216-095739-48804` and `20261216-095733-22276` use editor module `74E4B53269BCFD1C2F931B6C10403C34C7B89C4A3F3C148E2879C52091C55A9D`. The runner checks one winner, ten points, complete stats, item ownership per life, charges and cooldowns. Later checks with the setup difficulty control and fall reset use module `CCEC935C5AB1F8E0DE037F33C12749BA3EF71902331CF4FA56D823A508AC9EBC`. The menu journey at `Saved/LobbyTest/20261216-100103-44756-Journey` selected Hard and returned to Normal, finished the match, replayed and returned to setup.

The same later module passed the five checks in `Saved/BotSupplies/20261216-100114-6836`. Route and timing automation covered stolen supplies, stalls, repeatability and independent timing. Foundry, Pump House and Spillway each had a contested grant, exhaustion, elimination and fall. The guide returned with full health and default inventory after each reset. Stats showed exactly two spawns per tested guide. Instagib rejected upgrades. The fortress run in `Saved/Unassisted/20261216-100118-3316` recorded two Sunlock captures at 41.316 seconds and two Cableworks captures at 61.249 seconds. Spawn protection and the lifetime of delayed effects remain separate checks under AI-4.

## December 16 at 08:51 ET · TeamPlay regression

All 21 mode and arena combinations completed a game and a rematch from setup on the corrected editor revision below. The two runs in `Saved/Unassisted/20261216-081353-10972` and `Saved/Unassisted/20261216-084932-4960` covered five team combinations and sixteen other combinations, respectively. They produced 42 unique sessions, 42 victory events and 1,674 events with zero drops. The local player remained idle. These are headless keyboard checks with normal scoring.

The same module passed the five-map item test in `Saved/Loadout/20261216-081539-38784`. See the [packaged match checks](PackagedParty.md) and [container evidence](DockerRoster.md#teamplay-packaged-release-2026-12-16) for the separate client and server runs.

## December 16 at 08:13 ET · Team equipment and recovery

The short match suite showed that bots finished matches using only Pulse. The first change let them compete for upgrades but made a Cableworks courier repeatedly replan its flag route. The regression run in `Saved/Unassisted/20261216-080748-44700` recorded no pickup, flag take or score before timeout. The fix preserves the objective route and only adjusts the next local waypoint. Carriers, guards and bots recovering their own flag stay on task.

The corrected editor SHA-256 is `4EA29DCFE5F678F453C627A0B83D510AC7357D8633ED3C30B8F5B9FF48BEF516`. All five team journeys passed twice in `20261216-081353-10972`. Both Cableworks matches reached a capture in 61.249 simulated seconds. Both Sunlock matches reached a capture in 41.316 seconds. All ten matches included a bot use of equipment beyond Pulse. This changes the solo opponents in Team Deathmatch and Capture the Flag. Deathmatch opponents use a separate controller.

The longer Team Deathmatch checks use ordinary bots, a stationary local player, the shared item pool and a target of ten. Each nonstarter event must match an earlier pickup by the same bot for the same item. Run `Tools/TestUnassistedMatches.ps1 -TeamEquipment`. Use `-ReviewRun 20261216-081349-25420` to check the original streams.

| Arena | Completion in simulated seconds | Uses of collected equipment | Equipment used beyond Pulse |
| --- | ---: | ---: | --- |
| Foundry | 15.667 | 18 | Tide, Nova, Comet, Arc, Prism |
| Pump House | 15.367 | 17 | Tide, Nova, Arc, Prism |
| Spillway | 15.900 | 16 | Tide, Nova, Prism |

The short recorded match lengths and repeated Prism pickups merit a balance review during human play. These tests establish pickup use and match completion.

## December 16 at 08:03 ET · Updated editor regression

All **21 lobby journeys and 42 matches** passed on the Win64 editor module built at 08:03:15 Eastern, SHA-256 `478C22DCBE9396FDF85CE031CCE588F4542E90D9B5AC74EB11AE853BFBDBB2D1`. The expected matrix consists of 15 journeys on the three standard arenas, four on the two fortress maps and one each on Conduit and Saltworks. Every expected pair appeared exactly once.

The keyboard test started in setup, selected each mode or bundled mod, let regular bots finish with the local player idle, checked results, requested a rematch and verified fresh match state. Each second win led back to setup, where the test restored the base game. Each pair reached victory at the same simulated time as its 01:03 baseline. Salt Run reported different representative player IDs in its two sessions, 257 and 258. Both belonged to team 0, which won 2–1 in both games at 120.478 seconds.

| Run under `Saved/Unassisted` | Modes | Journeys | Matches | Events |
| --- | --- | ---: | ---: | ---: |
| `20261216-080355-46412` | Capture the Flag, Relay, Salt Run | 5 | 10 | 934 |
| `20261216-080356-50288` | Deathmatch, Team Deathmatch, Instagib, Surge | 10 | 20 | 360 |
| `20261216-080356-50172` | Freeze Tag, InstaFreeze | 6 | 12 | 260 |

All 42 distinct telemetry streams had consecutive sequence numbers, one opening, one victory, one closing and zero dropped events. The logs contained 1,554 events in total, including eight captures and 24 freezes. The 14 individual games each loaded four opponents. The 28 team games each loaded three bots and balanced both sides at two players. The combined logs recorded 140 Rook assignments.

The bots emitted 124 `gear.use` events across Team Deathmatch and Capture the Flag. Every use was the starter in slot 0. These runs show no bot equipment pickups. Player selection of all nine items is covered by the separate [loadout checks](PackagedParty.md). This regression ran headlessly at a fixed 60 Hz simulation step with short score limits. It did not evaluate live human play, rendering or network behavior.

The following commands rechecked all three groups from the stored logs and event streams.

```powershell
.\Tools\TestUnassistedMatches.ps1 -ReviewRun 20261216-080355-46412
.\Tools\TestUnassistedMatches.ps1 -ReviewRun 20261216-080356-50288
.\Tools\TestUnassistedMatches.ps1 -ReviewRun 20261216-080356-50172
```

## December 16 at 01:03 ET · 21 lobby journeys and 42 games

All 21 supported mode and arena combinations passed a complete keyboard-driven lobby journey on the Windows editor module built at 01:03:50, SHA-256 `61854BF98BA267CD88E23CF22630B64D92D64BD72F6CECF334D35E4689E2765C`. Each entered through the Pump House setup screen. The test selected the playlist or activated a bundled mod, changed the arena and score target where applicable, then pressed Enter. The local player stayed idle while ordinary bots played. The test required final standings to take focus, pressed Enter for a rematch, waited for another victory, returned to setup with Escape, checked retained options and restored the base game via Mods.

Both games in every case began with a clean clock, empty scores, fresh health, no active lifecycle state and no outstanding flag possession. Salt Run also reset its round number, attacking side, site, credits and kit. The test checked team balance, actual model assignment, ordinary score and objective events, two unique telemetry sessions with continuous sequence numbers and zero dropped events. Each stream contained one victory. No scores were injected. Each pair produced the same result time at a 60 Hz simulation step. The results establish reproducibility under fixed conditions. Assessing how bots adapt to a human player requires a separate test.

| Group under `Saved/Unassisted` | Playlists | Arenas | Full journeys | Wins |
| --- | --- | --- | ---: | ---: |
| `20261216-010416-10040` | Capture the Flag and Relay, Salt Run | Both fortresses, Saltworks | 5 | 10 |
| `20261216-010417-23336` | Deathmatch, Instagib, Team Deathmatch, Surge | Foundry, Pump House, Spillway, Conduit | 10 | 20 |
| `20261216-010417-48452` | Freeze Tag, InstaFreeze | Foundry, Pump House, Spillway | 6 | 12 |

Run the complete matrix or recheck the individual saved groups without restarting the game.

```powershell
.\Tools\TestUnassistedMatches.ps1 -Replay -Modes DM,TDM,CTF,INSTAGIB,FREEZE,INSTAFREEZE,SALTRUN,SURGE,RELAY
.\Tools\TestUnassistedMatches.ps1 -ReviewRun 20261216-010416-10040
.\Tools\TestUnassistedMatches.ps1 -ReviewRun 20261216-010417-23336
.\Tools\TestUnassistedMatches.ps1 -ReviewRun 20261216-010417-48452
```

The tests use short one-point games and Salt Run's first-to-two rule. The live-play watchdog allows 75 simulated seconds for ordinary games, 135 for capture modes and 320 for Salt Run. A timeout fails the journey. Individual path loops that do not block a win, high-score balance, pointer interaction, rendered HUD quality and real network play lie outside this matrix.

### TDM identity, balancing and replacement guest

`.\Tools\TestListenRoom.ps1 -Identity -Port 17867` passed on the same module. The test selected TDM on Pump House with an isolated test preference for host alias Cobalt, blue team and style 2. Guest Juniper requested blue, received red and left before voting. A new guest requesting Cobalt and blue was assigned Cobalt #2 and red. Host and replacement client saw the other player's correct style and team. The 2.99 and 3.00 second countdown observations led to a match with two human-controlled slots and no bots. The lobby remained at zero elapsed match time until the new arrival. The profiles were supplied through per-process preferences and connection options. This check does not drive name editing or test preference storage across restarts. Evidence is in `Saved/RoomProof/20261216-010505-2348`.

## Earlier baseline checks

On December 16, 2026, the Windows UE 5.9 editor game client passed the solo mode, waiting room, practice menu and seven team bot fixtures below. The tested `UnrealEditor-ModArena.dll` timestamp was 00:02:19 Eastern, SHA-256 `AE83948ACDCBC1981AE0EE885ED6621434F8AF6697C6BA97D2AB7896F2732DF1`. These checks run headless. They do not evaluate HUD composition, character appearance, human input feel, a packaged build or a container.

## December 16 at 00:21 ET · Rebuilt game client

The new editor module has SHA-256 `662D5B5A397C22DE2E3B091F999CCA460FA1652C3A4A6D925DF2E1BA3DA527ED`.

### 21 of 21 ordinary matches passed

All nine lobby playlists reached a result across their eligible arenas with one idle local player. The runner used the regular opponent logic, one-point targets where configurable and the full Salt Run first-to-two rule. Each of the 21 event streams closed with one victory and zero dropped events. All team cases recorded three Rook assignments covering both sides. Each Instagib game ended on the first recorded impact. The times below are game-clock seconds to victory, excluding startup and countdown.

| Playlist | Foundry | Pump House | Spillway | Sunlock | Cableworks | Other |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| Deathmatch | 8.083 | 8.983 | 8.567 | — | — | — |
| Team Deathmatch | 1.783 | 1.783 | 1.783 | — | — | — |
| Capture the Flag | — | — | — | 51.383 | 31.050 | — |
| Instagib | 3.017 | 3.017 | 3.017 | — | — | — |
| Freeze Tag | 3.483 | 3.717 | 3.233 | — | — | — |
| InstaFreeze | 2.350 | 2.350 | 2.350 | — | — | — |
| Salt Run | — | — | — | — | — | Saltworks 120.478 |
| Surge | — | — | — | — | — | Conduit 7.067 |
| Relay | — | — | — | 78.069 | 72.734 | — |

Local evidence is under `Saved/Unassisted`. Use these commands to verify both groups again from the event streams without replaying the games.

```powershell
.\Tools\TestUnassistedMatches.ps1 -ReviewRun 20261216-002148-16356
.\Tools\TestUnassistedMatches.ps1 -ReviewRun 20261216-002150-48328
```

These passes establish that ordinary opponents can finish short games with the proper character rigs loaded. Full-length balance, manual play and the per-playlist rematch journey remain outside this test.

### Guest replacement

`.\Tools\TestListenRoom.ps1 -Port 17867 -ReplaceGuest` passed. Host 256 refused an early start. Guest 257 left unready. The server recorded the departure before guest 258 joined. The replacement joined with zero elapsed game time and pressed Ready. The host and guest saw a countdown of 2.99 and 3.00 seconds respectively. Both entered live Deathmatch with four additional bots and exited cleanly. The server log and stats are in `Saved/RoomProof/20261216-002144-14916/Listen`. The departing guest and the final guest have independent logs in the adjacent `Leaving` and `Guest` directories. The script disables editor MCP auto-start only for the child process and no listener conflict occurred. Single-player refusal and cancelling an already-cast vote remain separate checks.

## LOBBY-2 · Team bot results

Run `.\Tools\TestSoloModes.ps1` from the project in PowerShell 7.4 or later. The script launches each mode through its `Front=Match` URL with a 60 Hz fixed simulation step. Each match had one idle local player and three bots, two players per team. The event streams recorded a single round victory for the winning team and no dropped events.

| Mode | Arena | Team 0 – Team 1 | Observations |
| --- | --- | --- | --- |
| Freeze Tag | Foundry | 0–1 | 6 contacts, both opponents frozen, zero individual frag awards |
| InstaFreeze | Foundry | 0–1 | 2 contacts, both opponents frozen, zero individual frag awards |
| Salt Run | Saltworks | 2–1 | 3 rounds, 9 bot purchases, 5 contacts, site reached, attacking side changed in round two, final Results phase |

Local evidence lives in `Saved/SoloModes/20261216-000649-bdcb8d7fdb5440fa84fe7251c94f66a1`. Each mode has a game log and an isolated JSONL stats stream. The solo test observes the final game result. It does not select modes with a mouse, inspect the rendered scoreboard or demonstrate a thaw.

## LOBBY-3 · Local waiting room

Run `.\Tools\TestListenRoom.ps1 -Port 17867` with that loopback port free. The test checked that the host owned the UDP endpoint at `127.0.0.1:17867` before launching a second game process. The guest joined the Pump House Deathmatch room and the host attempted a start before the guest was ready. The game refused, then accepted the guest's Ready action and the host's Start action. The host saw 2.98 seconds on the countdown and the guest saw 3.00. Players 256 and 257 both entered live play. The host reported four additional Deathmatch bots. Both processes exited cleanly.

The logs are `Saved/RoomProof/20261216-000612-30596/Listen/Game.log` and `Saved/RoomProof/20261216-000612-30596/Guest/Game.log`. An editor MCP listener logged a port 8000 conflict independent of the working game endpoint. The test uses the Ready and Start row actions directly. This earlier run did not exercise a departing guest. The guest-replacement test on the rebuilt client is documented above. Neither run covers single-player start refusal, cancelling readiness, the full scoreboard or a complete dedicated-server game.

## Regression fixtures

| Command | Result | Local evidence under Saved |
| --- | --- | --- |
| `.\Tools\TestPracticeMenu.ps1` | Focus, resume, Hard difficulty, map and profile travel, lab return and free run passed on the legacy practice menu | `PracticeMenu/20261216-000637-30596` |
| `.\Tools\TestTeamBots.ps1 -Map Foundry,PumpHouse,Spillway -Scenario TDM` | All three maps recorded team points, frags, deaths and a respawn within 3 seconds of live play | `TeamBots/20261216-000647-26588` |
| `.\Tools\TestTeamBots.ps1 -Map Sunlock,Cableworks -Scenario CTF,Defense` | A courier scored and a defender returned the dropped flag in separate scenarios on each fortress | `TeamBots/20261216-000725-26588` |

The TDM fixture stops at a score and a respawn. The CTF fixtures isolate a courier or a courier and a defender. A successful fixture establishes those events only.

## Matches with ordinary opponents

`Tools/TestUnassistedMatches.ps1` checks the regular match after selection. One local player stays idle and observes. There is no forced scoring, test route, special bot roster or server override. The runner uses the same game mode, profile, switches and arena URL as the lobby. It requests one point except for Salt Run, which owns its two-round goal. It uses an automated 60 Hz simulation and bounded runtime, then checks the event stream and the opponent model logs separately. The game must record a victory through ordinary gameplay and a complete stat stream. In Salt Run the server credits a representative of the winning team, which can be the idle local player. Team modes must include all four participants, balanced across two sides, and dress bots on both teams.

```powershell
.\Tools\TestUnassistedMatches.ps1 -Modes DM,TDM,CTF,INSTAGIB,FREEZE,INSTAFREEZE,SALTRUN,SURGE,RELAY
.\Tools\TestUnassistedMatches.ps1 -ReviewRun 20261216-000858-44792
```

The second command reads a previous run and applies current checks without modifying its evidence. It returns an error for failed cases. The initial partial run in `Saved/Unassisted/20261216-000858-44792` found two gameplay issues that isolated fixtures missed.

| Mode | Recorded results on the 00:02 build |
| --- | --- |
| Deathmatch | Bots won on Foundry at 8.083 s, Pump House at 8.983 s and Spillway at 8.567 s. The Rook model loaded. |
| Team Deathmatch | A bot won on all three maps at 1.783 s. No Rook dressing event occurred. |
| Capture the Flag | A courier won after 51.383 s on Sunlock and 31.050 s on Cableworks with three competing bots. No Rook dressing event occurred. |
| Instagib | Foundry recorded four deaths without a single frag or match win. The idle player received several incremental hits per life. |

This initial run ended early to allow an editor rebuild. The team model failure also affected the three modes covered by the earlier solo fixtures. A headless model marker confirms the rig assignment only. Appearance and readability require a rendered check. The runner starts at match entry, so a complete menu and rematch exercise remains separate.
