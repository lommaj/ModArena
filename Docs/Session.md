# Local session review

## Match rules

Each connected controller owns a pawn and one AArenaPlayer scorecard. A player keeps that scorecard through a respawn. The authority owns the clock, the round phase, the shared health supply, damage, orb movement, bot decisions and the winner. AArenaState publishes the room selection and shared results. The local player HUD uses its owning pawn. The Runner shortcut on AArenaMode is reserved for the automated solo course, camera survey and regression.

| Event | Outcome | Check |
| --- | --- | --- |
| Warm-up | Two seconds before scoring, skipped during course and isolated tests | Starting a new round shows READY |
| Pulse | Cyan trail, short sound, 36 regular points and 150 ms local recovery | Repeated presses within 140 ms are rejected on the server |
| Burst | Amber trail, lower tone, 105 points and 670 ms local recovery | Requests within 650 ms of the previous burst are rejected |
| Two hits on one opponent | Authority processes requests in arrival order. Only the first transition to zero awards a frag. Later contacts can affect the presentation. | Session test hits the same player twice after damage |
| Simultaneous winning hits | First valid score reaching the limit closes the round. No further award changes the result. | Arena automation attempts extra awards after the goal |
| Health contention | First eligible player in join order takes up to 35 HP. The supply returns after nine seconds. | Arena automation checks that the supply disappears |
| Respawn | Player returns after 1.2 seconds. Bot returns after 3.25 seconds. A returning player has one second of protection from bot targeting. | Session and arena checks |
| Results | Solo R starts a fresh instance of the selected map, rules and mode | Surge scoring test travels through R |

## Host proof

The installed UE 5.9 build contains Engine/Build/InstalledBuild.txt. The local development server target probe returned exit code 6 and reported that this distribution does not support server targets. The captured log is Saved/HostProbe.log. Reproduce from the project root in PowerShell with an engine that provides the Windows server target.

```powershell
& "$HOME\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" ModArenaServer Win64 Development "-Project=$PWD\ModArena.uproject" -WaitMutex -NoHotReloadFromIDE
```

The separate editor-runtime test uses the existing local UE binaries in server mode. Run `.\Tools\TestLocalSession.ps1` to start one loopback host and two independent client processes. The second client starts after the server has already loaded. Both players move from opposite ends of Foundry. The host applies known damage, repeats the elimination hit, waits for both respawns and checks that both scores and death counts equal one. Clients acknowledge the replicated results before shutdown. Logs are under Saved/Loopback-*.log. The script binds to 127.0.0.1 and stops only its own child processes.

The [dedicated server build record](DedicatedServer.md) covers the source checkout, Win64 SDK and toolchain. Community release requires testing a separate install with another operator. No deployment or public service is part of this test.

## Player controls

The desktop shortcut still enters Pump House. Escape or F10 opens a menu. Select a map, a rules profile and Play or Free run. Surge uses its own Conduit layout. Select Damage lab or use F2 and return with F1. Adjust reticle contrast, camera, impact intensity, volume and graphics from the same menu. Mouse clicks and arrow keys change options. Escape resumes. R restarts the active solo session.

The game remains live while the menu is open. Use Free run for a review without opponents. F8 exposes the pitch, sensitivity and field-of-view controls. Quality and Competitive leave the frame rate uncapped and change rendering settings only.

## Reproducible practice

Run `.\Tools\TestBots.ps1` for the character route and add `-Match` for score-limit play. Seed 7919 initializes the deterministic decision stream. The first of the four targets stays on its authored mark. Each mobile target uses a character capsule and the same floor, step height and gravity as the room. The server publishes their positions at 20 updates per second. Visual impact rigs do not steer navigation.

| Scenario | Starting condition | Expected result |
| --- | --- | --- |
| Pump House | Bot at (−1970, −1390, 92), four corners of the turbine loop | Return to the start and then reach a height above 270 cm on the pad |
| Spillway | Bot at (−2040, −1110, 92), four corners across the ridge and culvert | Reach the ridge above 370 cm, complete the loop and use the pad |
| Chase | Player 650 cm from a healthy bot with clear line of sight | Enter pursuit |
| Lost target | Insert a solid obstacle halfway to the player | Break pursuit and stop launching orbs |
| Unreachable supply | Health at 45 with no available route to the pickup | Break off after five seconds or after a blocked step. Delay another attempt |
| Blocked route | Less than 32 cm progress over 650 ms, objective more than 125 cm away | Move sideways for 700 ms and advance the waypoint. Alternate recovery direction |

In solo play use **Escape → Practice bots** to switch between Normal and Hard. Changes affect live bot movement and carry through arena and lab travel during the same game session. Free Run stays opponent-free. A client cannot adjust the host's setting. Run `./Tools/TestPracticeMenu.ps1` to check focus, switching, level travel, lab return and Free Run.

Normal uses 365 cm/s and Hard uses 490 cm/s. Hard briefly predicts movement and sends a pair of orbs before pausing. The second still requires visibility and a valid target. The delay varies by seed. A player returning from a death has a second to move before becoming a bot target again. Launch a different seed with `-BotSeed=123`. The test logs include the map, seed, leg and actual position when a route fails.

## Network stress run

`.\Tools\TestLocalSession.ps1 -Stress` uses four targets, 60 ms simulated lag, 20 ms variation and 2% packet loss. It delays the second connection, checks target and orb snapshots on both clients, repeats the score and death check with one client reducing effects, then replaces one disconnected client. The server verifies two occupied slots and checks for an extra scorecard. The remaining player keeps their score. The returning pilot starts a new scorecard. There is no identity-based score restoration yet.

The reference run received the reconnect in slot one after the old pawn left. Both clients acknowledged a score and a death before the reconnect. The fresh client received one of each snapshot type and began with zero frags and deaths. See `Saved/Loopback-server.log`, `Loopback-client1.log`, `Loopback-client2.log` and `Loopback-return.log`. The editor runtime can run independently of a local controller. This does not qualify the packaged dedicated server.

## Room interactions

Pump House has a breakable window at (700, 1515, 104). The Spillway window is at (−1470, 1570, 104). Each is a blocking surface until struck. The host owns the broken flag and rebuilds the window after eight seconds. Clients generate cosmetic fragments locally. Press B in solo Free run for a pressure break. The lab's mannequin damage counters stay independent of arena scoring.

## Teams and objectives

Open the menu with Escape. Pick **Arena**, **Rules** and **Match**, then **Play**. DM scores individual frags. TDM awards the team a point for each qualifying frag, rejects friendly damage and keeps the team total across player departures. CTF awards a point for a capture only while your flag is home. Three captures win. A dropped flag returns after 15 seconds or on a friendly touch. Leaving the match returns a carried flag. Team players have opposing starts and allies have a HUD marker. In standalone TDM and CTF, [three team bots](TeamBots.md) fill the other slots. Network games use human players. Practice uses the solo rules. Surge owns its scoring and map.

Sunlock and Cableworks are [original fortress layouts](Maps/Fortress.md). Choosing one defaults the menu to CTF. The Cableworks launch pads activate on touch. Pick an alternate match type after picking the map. The solo arena on the desktop remains the default.

From the menu press **G** for individual switches. Set them before starting a new round or a local host. In a network session this panel displays the host settings. Hold Space for repeated ground jumps. A second press in the air uses the extra jump when enabled. The rocket jump option adds a fictional self-launch to a nearby floor burst. Bullet penetration allows a single arena pulse to continue past a breakable pane. Ordinary arena walls always stop it.

For scripted hosting, use `?Mode=TDM?Switches=3` in the map URL. Sum any combination of 1 for low gravity, 2 for double jump, 4 for rocket jump and 8 for window penetration. The default is 0. A malformed switch value restores defaults. The command-line fallback is `-ArenaSwitches=3`.

## Verification

Run these PowerShell commands from the UE project root, one at a time.

```powershell
.\Tools\TestLocalSession.ps1 -Stats
.\Tools\TestLocalSession.ps1 -Stats -Arena PumpHouse -Mode TDM
.\Tools\TestLocalSession.ps1 -Stats -Arena Spillway -Mode TDM -Directory -Switches 15
.\Tools\TestLocalSession.ps1 -Stats -Arena Sunlock -Mode CTF
.\Tools\TestLocalSession.ps1 -Stats -Arena Cableworks -Mode CTF
.\Tools\PlayLocal.ps1 -Test
.\Tools\StartLocalRotation.ps1 -RoundSeconds 4
```

The editor server and two separate clients agreed on the controlled 2–0 Pump House team score. Duplicate damage did not award another point. Both fortress maps finished 3–0 with 29 ordered events apiece. The test drives simultaneous opposing takes, blocked capture while the home flag is away, death, recovery, return and scoring using scripted relocations. Each process passed 1,020 Sunlock geometry checks and 1,274 Cableworks checks. These checks do not establish route balance or complete movement feel.

The baseline Deathmatch loopback recorded 22 ordered events without writer drops. Only the first health claimant received supply. Both players acknowledged one death and one frag before the host processed a contested final score in order. The event writer reads the departing controller's player state because logout can follow pawn destruction. See [local statistics](StatsStream.md) for replay.

The menu check exercised mouse focus, Escape, resume, travel to Spillway with Orbit, the lab and return to Pump House in Free run. The listen test joined a second application on loopback, then recovered to the menu after losing the host. The rotation check started and shut down three editor servers in sequence. The dedicated server build is a separate gate.

Eight seeded practice matches exercised Normal and Hard opponents on Pump House and Spillway with both rule profiles. All reached their score limits without stuck time. The scripted player recorded no deaths. This is a repeatability result, with player balance review outstanding.

The effects test drove sixteen eliminations with the same contact and seed under Reduced, Hybrid, Excessive and Restrained. The recorded arena counts were 33, 147, 147 and 111 respectively. The hit result and score stayed unchanged. The Excessive setting now adds eight independent soft fragments per bot elimination. Each client derives the burst from the replicated bot life and index. Reduced viewers skip it. The 16-elimination rerun checked the eight-piece count, suppression on the other three presets and cleanup after every respawn. The raised-platform regression measured 88 supported nodes on each rig.

## Gameplay switch test

Run `.\Tools\TestSwitches.ps1` for all four combinations of low gravity and double jump on each profile in Foundry. The test uses real input, a fixed 120 Hz simulation step and an open jump lane. It checks first jump, optional second jump, rejected third jump, landing reset, enabled and disabled floor boost, solid collision, an invalid mask and menu toggles. Both profiles passed. A player under the Pump House spawn canopy can hit the ceiling. Orbit with additional low gravity can stay airborne past the original 2.8-second check. The regression now waits through that longer arc.

The Spillway server and both clients agreed on the combined mask 15. A separate Foundry run with mask 3, simulated packet loss and a returning player recorded 23 ordered events covering three joins and three departures. The [local server directory](Directory.md) read both beacons and removed both after shutdown.

## Freeze Tag and Instagib

Select **FREEZE**, **INSTAFREEZE** or **INSTAGIB** in the Match row. These are original rules in the current development build. They use the selected movement profile and remain part of the compiled game.

Freeze Tag and InstaFreeze award one team point for freezing every opponent. **First to three points wins** by default. Choose **Team points to win** in setup to raise the target as high as 30. A host can also use `?Target=5`. Values below three resolve to three. Both modes are untimed and award no individual frags or deaths.

Stand within 180 cm of a frozen teammate with a clear path for three seconds to thaw them. Leaving range cancels progress. On thaw, the server starts a new life on the player’s team side with one second of protection. The burst and blood stay where the player froze. InstaFreeze uses a single-hit precision beam. Instagib keeps Deathmatch respawns and scoring.

After a point, all players return to their team starts at full health. A two-second countdown precedes the next round. Simultaneous full-team freezes replay with no point. The scoreboard carries over between rounds, and the final wipe leads to results. The body and ice burst on a completed thaw and on a team wipe. Enemy fire against a frozen player cannot cause this effect. A rematch starts at 0–0.

```powershell
.\Tools\TestLocalSession.ps1 -Stats -Mode FREEZE -Directory
.\Tools\TestLocalSession.ps1 -Stats -Mode INSTAFREEZE -Directory
.\Tools\TestLocalSession.ps1 -Stats -Mode INSTAGIB -Directory
```

The three-client tests check thaw protection, a tied wipe, a 3–0 series and the restored roster on every client. `Tools/TestFreezeGear.ps1` requests targets of one and two and checks both resolve to three through a dedicated rematch. `Tools/TestSoloModes.ps1 -Mode FREEZE,INSTAFREEZE` reconstructs the two-on-two matches from freeze, thaw, respawn and score events. The separate handoff tests exercise player departure and a replacement connection.

## Salt Run

Select **SALTRUN** in the Match row, choose Foundry or Orbit and press Play. The conversion loads [Saltworks](Maps/Saltworks.md). Host from the local session menu with a second human. The round timer waits for players on both teams. The separate Surge conversion overrides match selection while the Surge profile is active.

During the [20-second Buy phase](Mods/Lifecycle.md), use 1 for Spark, 2 for Wave or 3 for Prism. Credits are shown alongside your kit. Switching during selection refunds the previous purchase once. Spark is free. Wave costs two credits and Prism costs four. Only Prism can pass a pulse through the scripted glass panel, and only when the host enables the window switch. Defensive play and uncontested site control are the scoring alternatives.

The attack team needs five uninterrupted seconds on A or B. Defenders win by holding out for 80 seconds. Either team can win by eliminating its opponents. A defeated player waits for the next round and spectates a surviving teammate where available. Sides swap between rounds. A win grants four credits and a loss grants two, up to ten. First to two team points wins.

```powershell
.\Tools\TestLocalSession.ps1 -Mode SALTRUN -Arena Saltworks -Stats -Port 17875 -Switches 8 -Directory
```

Two clients and the host passed 1,636 geometry probes each. Scripted assertions checked duplicate selection, lockout during play, kit permission, interrupted control, objective victory, credits, reset, side swap and elimination. The server reported a 2–0 result and 22 ordered events with zero drops. Human play balance, spectator transitions, reconnecting during an active round and deployment as an independently installable conversion are still open.

## Review capture

Run `.\Tools\PreviewLab.ps1 -Arenas` for a 6.5-second local tour of Sunlock, Cableworks and Saltworks. Timed camera paths are exclusive to `-MapReview -Survey`. The frame sequence uses 52 frames per map. Encoding verifies dimensions, H.264 pixel format, count, duration and size.

## Disconnects and overtime

CTF starts with a ten-minute limit unless the host sets `?TimeLimit=seconds` in the URL. A zero value disables the timer. A tie at expiry starts sudden death. The next capture wins. Hosts can still win by reaching the normal three captures before time expires.

```powershell
.\Tools\TestLocalSession.ps1 -Mode CTF -Arena Sunlock -Stats -Handoff
.\Tools\TestLocalSession.ps1 -Mode FREEZE -Stats -Handoff
```

Three clients acknowledge the same flag carrier or frozen player. That player leaves. After the server verifies cleanup, another client joins and confirms fresh state. The CTF test then shortens the timer to trigger overtime and wins with one capture. Freeze Tag finishes the round by freezing both remaining opponents. Four joins and four departures were recorded in each case. The CTF report had 22 events and the Freeze Tag report had 23, all ordered without writer drops.

## Two-player switch checks

Run `.\Tools\TestSwitches.ps1` for the eight Foundry and Orbit movement combinations, the invalid mask and the solid floor check. Run the following for the server-side checks in the arenas.

```powershell
foreach($room in 'PumpHouse','Spillway'){
    .\Tools\TestLocalSession.ps1 -Mode TDM -Arena $room -RuleProof -Stats -Port 17879 -Switches 15
}
```

The host repeats one scripted contact on fresh glass. With the switch off the pane breaks and the opposite player keeps 100 health. With it on, the player ends at 64 even with an immediate second request. The test also checks positive launch velocity and immediate repeat suppression. Each match then completes 2–0. The first Pump House run exposed a solid pipe behind the pane. Moving the pane 180 cm into the aisle made room for both players while preserving the solid pipe.

### Settings across restarts

Two new Pump House TDM processes used `-Directory -Stats -Switches 5` and then `-Directory -Stats -Switches 10` on the same port. Fresh client pairs checked the replicated mask, jump count and gravity. Each host advertised the chosen mask, unlisted on exit and wrote one matching `rules.switches` event. The collector tests cover all 16 masks and reject out-of-range, fractional and player-owned values.

### Jump prediction

```powershell
.\Tools\TestSwitches.ps1
foreach($mask in 3,0){
    .\Tools\TestLocalSession.ps1 -Mode TDM -JumpProof -Stats -Directory -Port 17879 -Switches $mask
}
```

The Foundry and Orbit matrix includes a press within 120 ms of landing after all available jumps have been spent. All eight combinations consumed the press once upon contact. The two Foundry clients then ran three presses each with 60 ms simulated latency, 20 ms variation and 2% loss. With mask 3 each client and its server pawn independently counted two jumps. With mask 0 each counted one. All four server observations and all four client observations showed a zero count on landing. This verifies jump outcomes and resets. It does not measure correction distance or player comfort.

## Deathmatch standings and rematches

Hold **Tab** in base Deathmatch to see players and bots ranked by frags, then deaths. A bot's score persists across its respawns. A network Deathmatch without an operator rotation resets after eight seconds of results. A timed rotation hands off to the next process. Standalone play retains R to restart. The two-round test invokes the reset directly.

```powershell
foreach($room in 'PumpHouse','Spillway'){
    .\Tools\TestLocalSession.ps1 -Arena $room -DmProof -Port 17879
}
```

Both clients observed all four opponents, a projectile and the health supply before the host resolved the first bot elimination. A repeated hit scored once. Scripted contact checks credited a bot with a frag, held a three-way tie at 1, then let the bot win at 2. No post-win points were allowed. Both clients waited for zeroed scores, restored health, new opponent lives and reset glass before a player won the rematch 2–0.

The first network rehearsal showed only one of the three detached regions on both guests. All three now travel in the same event with deterministic sequence numbers. In both arenas the host and both clients observed three regions. The clients each released 80 pane fragments, with eight additional soft fragments for Excessive and zero for Reduced. The effect changes left the score, bot deaths and rematch unchanged. Presentation events are still unreliable and a dropped event may omit a local effect. The results use independent processes on one PC. Map collision and score checks are automated, with visual judgment left to the player.

## Salt Run spectator and unload checks

Run `./Tools/TestLocalSession.ps1 -Arena Saltworks -Mode SALTRUN -Stats -Switches 8 -SaltExitProof` and repeat with `-Handoff`. The two-client round checks ordered events. The server checked the purchase window, duplicate purchases, kit-specific contact through the pane with both switch settings, interrupted site control, timeout, side swap and the win. The second session covers three players and a replacement. A defeated client followed a live teammate. The player rejoining an active round had zero health, starter equipment and four credits, watched a teammate, and regained control at the next buy phase. The match ended 2–1.

The clients then loaded Pump House and checked the base runner and state classes, fresh score, Foundry speed 820, 12-point goal and default switches. In Salt Run use F3, F4 or F5 to return to base play.

## Arena glass and cover

`./Tools/TestArena.ps1 -Map PumpHouse,Spillway,Foundry` checks each arena under Foundry and Orbit. Pump House and Spillway exercise glass contact with penetration disabled and enabled. The same pressure origin reaches the near face of the pane, while a point below the solid floor receives zero transmission. The test cycles the pane after the pressure wave, verifies that the replacement has no active ring, sparks, flare or released fragments, and checks a single death on two consecutive contacts. The Foundry training room has no pane and exercises the fallback path. The local lab retains the separate breakable timber and case shielding model.

The multiplayer Deathmatch test separately checks remote cleanup on the rematch. The window, bot pose, removed regions and soft fragments must reset on both clients before they acknowledge the next round.

## Seeded practice measurements

Run `./Tools/TestBotBalance.ps1 -PackageRoot <job>` for the stationary reference or `./Tools/TestBotBalance.ps1 -Patrol -Seed 7919` on the rebuilt editor for the moving case. The script uses 60 simulated steps per second, stores isolated settings, game logs and ordered events for each match and writes Matches.csv under Saved/Balance. Each row checks the final goal against the round result and compares the actual frag events with the reported player score and deaths. The default stationary case uses three seeds, 7919, 104729 and 65537. F5 or **Free run** removes opponents for movement practice.

The 24 stationary matches in Windows build 20261215-200125 all finished with no bot stalls. The scripted player took exactly 14 damage each time and won 12–0 on Foundry and 8–0 on Orbit. The player aims at a visible target every 0.36 s. Those wins reflect the script's precision. The moving case uses the usual input path, changes direction on both sides of the home lane, pauses for 36 steps at each end and tries an action every 0.86 s. Neither fixture changes normal gameplay.

Before the practice update, the moving case completed 13–18 crossings per match. The table shows Normal / Hard for seed 7919. Each recovery adds the preceding 0.65 s observation interval to the stall counter. The original counter could include a rapid change of direction.

| Arena | Profile | Damage received | Bot pickups | Stall seconds | Score margin |
| --- | --- | ---: | ---: | ---: | ---: |
| Pump House | Foundry | 70 / 70 | 3 / 3 | 0 / 1.30 | 12 / 12 |
| Pump House | Orbit | 42 / 70 | 0 / 1 | 0 / 0.65 | 8 / 8 |
| Spillway | Foundry | 56 / 42 | 3 / 4 | 0.65 / 0 | 12 / 12 |
| Spillway | Orbit | 28 / 14 | 1 / 2 | 0 / 1.30 | 8 / 8 |

All eight moving matches finished. In this run Hard bots used more pickups in Spillway but inflicted less damage. The scripted runner still won without dying. Difficulty tuning needs a comparison against human movement.

## Updated practice results

The recompiled Windows candidate 20261215-203654 completed 24 moving matches with `./Tools/TestBotBalance.ps1 -PackageRoot <job> -Patrol`. For each map and rules profile the fixture used the same three seeds on both difficulties. The table gives totals over three rounds per setting, Normal / Hard. The score margin compares the scripted runner with the highest-scoring bot in each match.

| Arena | Profile | Damage received | Bot pickups | Stall seconds | Lowest margin |
| --- | --- | ---: | ---: | ---: | ---: |
| Pump House | Foundry | 154 / 312 | 6 / 9 | 0 / 0 | 12 / 11 |
| Pump House | Orbit | 112 / 140 | 3 / 3 | 0 / 0 | 8 / 8 |
| Spillway | Foundry | 182 / 126 | 9 / 9 | 0 / 0 | 12 / 12 |
| Spillway | Orbit | 112 / 140 | 3 / 6 | 0 / 0 | 8 / 8 |

Hard dealt 718 damage against 560 on Normal and scored twice on Pump House. Hard still dealt less damage in Spillway Foundry. The scripted runner won all 24 matches. Human balance feedback is still useful, especially on that route. No match triggered stall recovery. The check now distinguishes turning back toward a different objective after moving more than 65 cm from oscillating near a fixed goal. The separate eight navigation tests triggered blocked-route recovery successfully on both maps, profiles and difficulties. Both editor and packaged menu tests passed including the empty Free Run case.

## Simultaneous feedback

A single notification slot previously allowed a new action to hide damage, a pickup or a frag. The score panel now carries the frag, the vitals area shows damage and health pickups separately and the reticle area reports a contact or an explicit miss. A miss comes from the authority. The client does not infer one from a delayed response.

The rendered editor tests on both maps and both profiles checked the hit marker and a rapid series of four overlapping notifications independent of score. The display check uses deliberately triggered cues. All four remained visible after 0.4 s. Seven distinct non-silent PCM waveforms passed a sample count and checksum comparison, including both attack sounds. This measures generated audio data. It does not evaluate the final speaker mix. The arena test also switches camera treatment, HUD, contrast and effects, lowers the volume and restores movement settings. The camera test checks aim alignment.

The rendered fixture uses 120 fixed steps per second to isolate screenshot writes from the jump sampling window. One variable-step screenshot run caught the descending jump at 113.6 cm against a 115 cm threshold. Gameplay remains uncapped. The test without screenshots continues to use ordinary frame timing. Use `./Tools/TestArena.ps1 -Render -Map PumpHouse,Spillway` to recreate the per-map HUD images under Saved.

## Rapid hit and miss review

For [#68](https://github.com/lommaj/ModArena/issues/68), the reticle reflects the latest server-confirmed contact. With default colors, a body hit shows white for 220 ms, a headshot gold for 300 ms and a frag red for 340 ms. High-contrast HUD mode uses yellow for body hits and orange for frags. A miss clears both the marker and its color immediately. A shot into a teammate immune to friendly fire cannot confirm a hit. Healing and other support actions use separate rules.

[ModArena.Combat.FeedbackOrder](../Source/ModArena/ArenaFeedbackTests.cpp) delivers a sequence of events without advancing a frame, with sound muted and effects reduced. A body hit after a headshot or frag must return to white. A headshot after a frag and a miss must be gold. Incoming damage, pickup and frag notifications keep independent timers of 550, 800 and 850 ms. A weapon launch by itself never confirms contact.

Run these commands against a freshly built editor module from PowerShell 7.4.

```powershell
./Tools/PreviewCombat.ps1 -Arena PumpHouse -CheckOnly
./Tools/PreviewCombat.ps1 -Arena Spillway -CheckOnly
./Tools/PreviewCombat.ps1 -Arena PumpHouse
```

The editor-only review controls one player in a normal Foundry deathmatch with four Hard bots and seed 7919. It checks that the opening hit marker is still present immediately before a miss nine simulation ticks later. The player then scores, takes damage and runs toward the central health case. The availability check requires a visible case in the player's field of view with a clear path to it while health is below maximum. Collection requires the pickup notification and the case disappearing. These checks passed on both maps. The general headless suite passed on all six layout and profile combinations.

The eight-second local MP4 samples every other tick of a 60 Hz simulation. The audio track uses the game's original 24 kHz cue samples at their trigger times and configured gain. It excludes the device mixer, music and other applications. The capture clock is confined to the review process. Use `-EncodeOnly` with the same map to repeat encoding. The timing and event checks establish which signals occurred. Player feedback is still needed to establish how easy they are to distinguish.
