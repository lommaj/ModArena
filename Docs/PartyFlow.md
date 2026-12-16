# Multiplayer room controls

## Playing with a group

Choose **Host local room** on the setup screen to run a listen game on this PC. Guests choose **Join server** and **Join local room** in their own game windows. For a separate private network client use the [Docker instructions](PlayerBuild.md). A listen room has a player host. The Docker server runs independently of either player.

- In the waiting room, each guest chooses **Ready up**. Only the listen host can start play. If the roster changes during countdown, the room asks everyone to confirm again.
- The host can edit the base playlist, arena, score target, clock and gameplay switches. Capture the Flag selects a fortress map. Deathmatch and Instagib allow zero through four bot opponents unless the server enforces human play. Apply edits to move the group to a new room, or discard them. Clients see the current settings and vote again after travel. Active conversions keep their own rules.
- Hold Tab for standings. At the end, the host can choose **Reopen room** to keep the party together. A guest can leave or quit. **Close room** releases the group. During play, the host can use Escape → Return party to room → End match for everyone. This clears scores. Keep playing cancels.
- Dedicated rooms return to the waiting room after 15 seconds on the results screen. A matching head count is insufficient to begin another match. Both players must confirm readiness.

## Verification

Tests use isolated UE processes on this computer over loopback. All use the regular game UI or the same actions as the visible rows. The victory fixtures invoke server scoring to reach results without a human aim test. The tests below cover network and input behavior. Two people finishing a normal match on separate computers remains a release gate.

| Test in Tools | What the test checks |
| --- | --- |
| `TestPartyFlow.ps1` | Three players with distinct aliases and looks. A guest wins the first game and the host wins the second. The test agrees on all scores across all three processes before each host rematch, then changes to Team Deathmatch on Spillway while one vote is pending. The group must have fresh scores and confirm again. |
| `TestListenRoom.ps1 -Identity -DropCountdown -Port 17867` | A guest votes and leaves during the countdown. Its replacement requests the host's name and preferred team. Check alias disambiguation, team balance, appearance, one canceled countdown and one live match. |
| `TestHostRecovery.ps1` | Host closes while waiting, closes at results, and exits while a guest is actually traveling. A separate case injects the engine's missing-package failure. Check a single return to setup, an explanatory message, retained local selection and a fresh match on Spillway. |
| `TestLobby.ps1 Units` | Results input at 1440 × 810, 2560 × 1080 and 1024 × 768. The handler receives synthetic pointer and key events, including the shot that ended the match. Check guest permissions, ranking and paging for up to 33 records. Quit is checked at action selection. |
| `TestHostTools.ps1` | A host adds a bot in a two-player room, ends the match through the in-game menu, then removes the bot. Check the replicated presence, appearance, equipment attachment and cleanup on both peers. |
| `TestDedicatedReplay.ps1` | Two clients complete one dedicated server game, return to the waiting room and vote again. Hold the room at zero and one votes longer than a countdown to catch a premature start. |

## Findings

A departing host can leave Unreal waiting for the previous session while browsing to a new match. On timeout the old connection used to take the guest away from setup again. Recovery cancels that pending connection, keeps the first error message and opens a fresh setup world. A separate test timing issue occurred when one guest started voting before another had finished loading. The three-player harness now waits for each participant to observe the roster before beginning the test vote. Actual play does not use test markers.

## December 16 verification

The editor module with SHA-256 `38BD308F6F3182ED613B8E3762F9BDA5C7D77A1FD7A45B4963CC7DE6376B36A0` passed the lobby journey, all seven automation checks and the 21 match and replay combinations. All 42 bot games reached a result without injecting a winner. The separate multiplayer fixtures used scripted scoring. Local evidence under `Saved` includes the following runs.

| Run | Result |
| --- | --- |
| `PartyProof/20261216-090715-19540` | Four rooms, three starts, eight early attempts rejected. Two different winners observed by all three players, followed by a mode and arena change. |
| `HostToolsProof/20261216-090706-804` | One added opponent, party returned from play and zero opponents after removing the slot. |
| `DedicatedReplay/20261216-090659-48492` | Two independent guests cast four votes across two starts. No automatic replay at the same head count. |
| `Recovery/20261216-090311-41292` | Four cases passed including a real loss in transit and an injected missing-package error. |
| `LobbyTest/20261216-090703-19540-Units` and `LobbyTest/20261216-090823-17320-Journey` | Results input, ranking, navigation, replay, overtime and return to setup passed. |
| `Unassisted/20261216-090833-17320` | Deathmatch, team play, both fortresses and all six optional playlists reached results and replayed. |
| `ModAdmission-43896-*.log` | Mismatched profile, full server, expired listing and recovery passed in the listing browser. |

## Checking a new rules profile in the editor

In a listen room for Deathmatch, Team Deathmatch or Capture the Flag, open **Gameplay switches** with G. Cycle **Rules profile** to Foundry, Orbit or an installed community profile. Return and choose **Apply and reopen room**. This feature is in the current editor. The 093257 packaged pair predates it.

Before changing profiles the host resolves the chosen rules locally and asks each current guest to resolve the same profile. The check compares the resolved configuration, so matching names alone are insufficient. It does not transfer files. Replies belong to a single request and a specific player. Old replies, duplicate replies and an altered roster cannot trigger travel. After eight seconds without agreement the room keeps its current settings. Players can retry with an available profile or leave. A successful change clears ready votes before the next countdown.

This check covers numeric rule profiles. Larger content packs still need their own versioned compatibility checks. Guest voting on an early return and team bot slots remain open.

### Loopback results

Both profile tests on editor module `766471E3543B14E9AEA62F4220B07D80C8B616836A1B4A3CC4AAA3E594BDE555` passed with a listen host and two guests. Each test played two matches on Pump House and reached a third live match in Team Deathmatch on Spillway with the same players. Both guests confirmed Orbit after the first attempt failed. The earlier single ready vote survived the failed check. The successful change cleared all votes, results and scores.

- `Tools/TestPartyFlow.ps1 -Profiles` gave Drift to the host and only one guest. See `Saved/PartyProof/20261216-095320-45728`.
- `Tools/TestPartyFlow.ps1 -DifferentRules` gave every player Drift 1.0.0 with a different speed on the last guest. See `Saved/PartyProof/20261216-095451-31860`.
