# Match lifecycle for conversion mods

A conversion can own the flow of a match. For example, a multiplayer lobby can wait for both teams, open a shop for 20 seconds, start play, alternate sides and finally display results. An entirely different mod can wait for a vote, start a race and offer a rematch. The base game handles phase transitions and replication. Each mod decides what players can do and what the UI shows.

This API is for trusted C++ and Blueprint conversions built with ModArena. Numeric INI profiles remain data only. Use matching host and client builds.

## Author a flow

In a Blueprint derived from ArenaMode, open **Class Defaults → Lifecycle**. Add a row per phase. The first row starts when the server finishes building the map, before the initial players are added. Leave the list empty to keep the base playlist behavior.

Each row contains a unique Name, Seconds and a Routes map. A route maps an event name to a destination phase. Names follow Unreal FName comparisons. Use zero seconds to wait for an event or stay at a final screen. A positive duration requires a Timeout route. Empty names, duplicate phases, negative durations, unknown destinations, a Start route or a mismatched Timeout reject the whole definition and log `FLOW rejected`. A rejected definition publishes no phase. A mod should refuse phase-specific actions until it has a valid phase.

The C++ equivalent goes in the conversion game mode constructor. Here is a voting and race example.

```cpp
Lifecycle={
    {"Vote",0,{{"Selected","Race"}}},
    {"Race",15,{{"Timeout","Podium"},{"Finish","Podium"},{"Abort","Vote"}}},
    {"Podium",0,{{"Rematch","Vote"}}}
};
```

Have the server validate the winning vote and call `SignalPhase("Selected")`. A finish line can signal Finish. An empty roster can signal Abort. A full restart may require resetting your scores, players and objectives in the next phase's entry hook.

## Connect the events

| Hook | Runs on | How to use it |
| --- | --- | --- |
| On Roster Changed / C++ RosterChanged | Game mode on the server | Respond to a join or removal after the runner list changes. Blueprint receives the new count and whether a player joined. Check readiness before signaling a start. |
| Signal Phase | Server | Send an event to the current phase. Check the returned boolean. Unmapped, expired, nested and manually supplied Timeout events fail without changing state. |
| On Phase Entered / C++ PhaseEntered | Server | Apply authoritative rules once on entry. Previous, Phase, Cause and Serial describe the change. Startup has Cause = Start. Defer additional signals until the hook returns. |
| Phase Changed | Game state on host and clients | Bind a widget to this dispatcher, then read Flow immediately. Use the current snapshot to open or close the correct screen on join. |
| Phase Seconds Left | Game state | Display whole seconds using the server clock. Zero also represents an untimed phase. Use Phase to distinguish an untimed lobby from an expired timer. |

The server sets the deadline using game time and resolves expiry on the first tick at or beyond it. Each new phase receives its full duration even after a hitch. When the base mode declares a winner the server signals MatchWon once. The conversion can route it to a results screen. A phase change does not automatically pause gameplay, reset scores or open a particular widget. In native modes use ConfigureMatch to change the stock warmup and AllowContact or other mode hooks to gate gameplay.

Clients may skip brief intermediate phases during replication. Treat Flow as the current state. Use the serial to avoid playing an effect twice. Keep purchases and rewards on the server. For timed actions validate the current phase and `!Flow.Expired(GetServerWorldTimeSeconds())` on the server game state before accepting a request, even when a client still shows the menu.

## Blueprint example

To try the event hooks in an ArenaMode Blueprint, set these three entries under **Class Defaults → Lifecycle**.

| Name | Seconds | Routes |
| --- | ---: | --- |
| Grid | 0 | Ready → Sprint |
| Sprint | 12 | Timeout → Podium |
| Podium | 0 | None |

In the Event Graph, connect **Event On Roster Changed** to **Signal Phase** with Event set to `Ready`. This minimal example starts on the first roster change. For a multiplayer lobby, put a Branch before Signal Phase and check Joined and your readiness condition. A team game should check each team separately, since the count alone cannot prove that both sides have players.

Create a variable named `LastEntry` of type Arena Flow State. Connect **Event On Phase Entered** to **Set LastEntry** and pass State to the value pin. After compiling, you can inspect LastEntry on the server. A client widget should instead use Phase Changed on the replicated game state and read Flow on creation.

## Salt Run

| Phase | Duration | Routes and behavior |
| --- | --- | --- |
| Lobby | Until both teams are present | StartGame opens Buy. The host counts real players on each side. |
| Buy | 20 s | The existing kit bar accepts 1, 2 and 3. Timeout starts Live. |
| Live | 80 s | RoundWon or Timeout leads to RoundEnd. A late joiner spectates until the next Buy. |
| RoundEnd | 4 s | Timeout swaps sides and returns to Buy. MatchWon leads to Results. |
| Results | Untimed | The winning team and final score stay visible. |

When a team empties before the match is won, RosterLost returns both sides to Lobby. The conversion resets the series, credits, kits and armor. A replacement starts a full purchase window. Leaving while a teammate is still connected preserves the round.

## Verify locally

Run the Unreal automation group `ModArena.Lifecycle` for the voting example and malformed definitions. With an up-to-date editor target, run these PowerShell checks from the project root.

```powershell
./Tools/TestLifecycle.ps1
./Tools/TestLocalSession.ps1 -Arena Saltworks -Mode SALTRUN -Stats -Switches 8 -SaltExitProof
./Tools/TestLocalSession.ps1 -Arena Saltworks -Mode SALTRUN -Stats -Switches 8 -SaltExitProof -Handoff
./Tools/TestLocalSession.ps1 -Arena PumpHouse -Mode DM -Stats
```

The first check uses normal game time and logs the server interval between Buy and Live. The round and handoff checks deliberately advance deadlines to test the rest of the rules quickly. Their durations are unsuitable for timing measurements.

## Local verification on UE 5.9

The Conversion and Validation tests passed in the headless game and again in the full editor with offscreen rendering. The full editor with NullRHI failed during initialization before automation. Use the game process for NullRHI. The voting and race example exercises the transition engine only.

The editor-only `ModArena.Lifecycle.Blueprint` test builds the Grid example above in memory, compiles its event graph, sets the class defaults and recompiles. A fresh instance in an isolated game world records Grid on startup, Sprint after a simulated roster change and Podium at the deadline. The test checks the full 12 seconds at entry, advances directly to just before the deadline and then to the exact deadline, and verifies that another roster change leaves Podium in place. All three tests passed in the offscreen editor. No asset is saved. This check does not run a separate Blueprint widget or measure real elapsed time.

The two real-time Saltworks sessions measured 19.988 and 19.989 seconds between Buy and Live in the server log. Both clients observed the same transitions. The remaining client returned to Lobby and the replacement received the fresh Buy snapshot. Separate round tests reached Results at 2–0 and 2–1, verified 27 and 43 ordered telemetry events, and unloaded the conversion. Pump House deathmatch passed with 23 ordered events. These checks used an editor server and game clients on loopback. Packaged client and server archives from before this change retain the older rules.

## Play the packaged review locally

Open **Play Salt Run Multiplayer.cmd** in the dated review directory. The visible client starts on the first team. After it sees the lobby a second client joins the other team automatically. That player stays idle so one person can try the shop, the countdown and the objectives. Use 1, 2 or 3 while Buy is open. Close the game to end the session and release the helper processes. Each launch has a separate settings and log directory under `SaltReview/Saved/Lifecycle`. This rehearsal does not change your normal controls or video settings.

To create a launcher for a newly built [release pair](../DedicatedServer.md#lifecycle-release-pair), define the two paths from that page, then run the command below once. Keep both packages and the PowerShell 7 runtime in the recorded locations. The launcher is local to this machine.

```powershell
.\Tools\New-SaltReview.ps1 -PackageRoot $package -ServerBinary $server -SourceRelease59
```

The generator copies the launcher scripts and host plan outside the hashed archive. It creates the playable shortcut only after the copied runner passes an offscreen D3D12 test. Use `SaltReview/Check.cmd` to repeat the automatic test. The interactive launcher leaves the player in control through Live. The automatic check deliberately removes and replaces the second client.

## Multiplayer shop review

From the full project, run `./Tools/PreviewLifecycle.ps1` with the current editor build. It launches a loopback server and two game clients, then replaces one client. Only the reviewing client renders. The eight-second local MP4 holds the opening and closing states and plays the actual HUD countdown at six times speed, using one sample per second. The server runs in real time. If only encoding fails, use `-EncodeOnly` with the successful test directory under Saved/Lifecycle.

The Salt 1.1.0 editor review records 24 samples including all 20 Buy ticks. Key **2** buys Wave at 16 seconds, then **4** spends the other two credits on armor. A late Prism request must leave Wave, 25 armor and zero credits intact. The opposing player leaves, returning the survivor to Lobby with Spark, four credits and no armor. A replacement starts a new purchase window. Use the [equipment guide](../EquipmentCatalog.md) for carryover rules.

The two-client Saltworks test also checks denied trades, a duplicated armor request, a blocked resale and a side swap during which a survivor retains 15 armor. The next round resolves 40 points against 25 armor as 15 health damage. Elimination clears the defeated player's kit. Run `Tools/TestLocalSession.ps1 -Arena Saltworks -Mode SALTRUN -Stats -Switches 8 -SaltExitProof` for the ordered ledger. The stock zero-switch case checks the same economy. The separate spectator test uses `-Handoff -SpectatorGear` and stores its server stats in the isolated server profile.

The network test passed with all 20 countdown values in order, the initial lobby, Live, the reset lobby and the fresh shop. It covers the purchase request and replicated HUD state. Keyboard input and a separately authored Blueprint widget are outside this test.
