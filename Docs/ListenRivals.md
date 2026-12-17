# Deathmatch with a player host

A player hosting a Deathmatch from setup can reserve up to four of eight places for rivals. With four bots, four human seats remain, including the host. Players can still choose a human-only room. Bot count is separate from **Solo opponents**. A vote or room edit cannot remove a seat already occupied by a human.

During the match each rival has a replicated contestant, an individual score, an equipment selection and a neutral team. Rivals compete with other rivals as well as players. Only humans join ready and return votes. When a guest leaves, the server retires the old target and keeps the seat available for a new guest. Changing to a human-only game clears the previous rivals and their active effects.

The replicated game state gains a runner-roster flag. The project network version for this change is 1.0.1. Use matching clients and servers. The earlier Rivals package contains solo and rematch changes. Roster101 also includes player-hosted rivals.

## Play in a local room

1. In **ModArena** choose Deathmatch and press **H** for **Host local room**. In the waiting room use **Bot slots** to pick zero to four rivals. Select **Apply and reopen room** before anyone votes. A change to the settings resets readiness.
2. Open a second copy on this PC and select **Join server → Join local room**. The guest chooses **Ready up** and the host chooses **Start match**. The host can play while running this room. Closing it ends the session for everyone.
3. For a separately hosted two-player server use [the Docker option](PlayerBuild.md#on-the-build-pc). The player-hosted option uses loopback and a different port.

## Packaged check

Two separate Roster101 installations opened a Foundry room from setup. The host's first start attempt left the room waiting. Once the guest voted, all four independent rivals spawned. Telemetry recorded ten actions from the host and nine from the guest during the initial exchange. Rival 10003 scored against 10004 at 1,728 ms, then 10001 scored against 10003 at 1,931 ms. Rival 10002 scored against the host at 1,960 ms. Rival activity continued after guest departure. The host closed the room at event 142, and both clients exited through setup. Monitoring recorded 181 observations, loopback game traffic and no matching firewall events.

```powershell
$p='D:\MA\ArenaPackages\Shipping\20261216-183359'
.\Tools\TestShippingHostedRivals.ps1 -PackageRoot $p -InstallPair
.\Tools\TestShippingHostedRivals.ps1 -PackageRoot $p -InstallPair -ReviewRun '20261216-184356-50768'
```

The second command replays the saved checks without starting either game. A full match to results and a replacement join are covered independently by [Docker tests](ShippingMatrix.md).

## Reproduce locally

Run from PowerShell 7.4 or later with a current editor module and no other use of the selected ports. Game traffic is on loopback. The stock editor can open its own [trace control port](LocalShipping.md#editor-diagnostics).

```powershell
.\Tools\TestListenRivals.ps1
.\Tools\TestListenRivals.ps1 -Delayed
.\Tools\TestHostTools.ps1 -Mode DM,TDM,CTF
.\Tools\TestReturnVote.ps1
.\Tools\TestListenRoom.ps1 -DropCountdown
.\Tools\TestDedicatedReplay.ps1
```

The first two scripts use an isolated [CrestDuel](Mods/CatalogRecipe.md) installation, two normal ready actions and four rivals. They replace the first guest during a live match. They validate that the new guest receives a distinct ID, check all four rivals for matching health, score, deaths and equipped slot samples, and reconcile server points with the preceding deaths. Replaying with `-ReviewRun` and the directory name reads the saved receipts and history without starting Unreal.

| Saved/ListenRivals | Guest IDs | Server events | Points | Points against another bot |
| --- | --- | ---: | ---: | ---: |
| 20261216-182150-2752 | 257 then 258 | 197 | 15 | 11 |
| 20261216-182241-49316 | 257 then 258 | 224 | 18 | 12 |

The second test checked that the host and both clients applied 60 ms of simulated delay, 20 ms of variance and 2% packet loss. Each guest had at least one matching nonzero score sample. Clients see delayed updates, so the samples need not arrive on the same frame. The host remains authoritative for inventory and scores.

The separate Pump House run `Saved/HostToolsProof/20261216-182205-41832` verified a room with one bot, denied guest edits, returned everyone to the room and started again with zero bots. The test shortened the travel delay to check that an in-flight visual did not survive the transition. `Saved/ReturnVoteProof/20261216-182242-45772` exercised vote expiry, a declined vote, a successful vote and another game with only the two human votes counted.

## Regression checks

The same editor build passed the following independent checks.

| Evidence in Saved | Observed behavior |
| --- | --- |
| `HostToolsProof/20261216-182303-8992` and `20261216-182344-44720` | Team Deathmatch and CTF kept team assignments through two games and four rooms. |
| `RoomProof/20261216-182434-36788` | Departure during the countdown canceled the start. Guest 258 took the previous guest 257’s place and both players entered the live game. |
| `DedicatedReplay/20261216-182411-33164` | A human-only server kept two clients, received four ready votes and played two games with matching first results and a fresh rematch. |
| `LobbyTest/20261216-182515-39540-Units` and `Unassisted/20261216-182527-29560` | All 26 unit tests passed. Solo Deathmatch and replay finished on Foundry, Pump House and Spillway. |

These checks exercise independent game processes on one PC. Player approval, testing across computers and wider network conditions remain separate.

## Waiting room

The host and guest roster now has room for eight entries. Names, team labels, the local marker and readiness use separate columns. The header keeps the reservation count and gameplay settings above the list. The name fitter keeps the identifying suffix of a long duplicate name. If an oversized roster arrives, the header reports the visible count and the list keeps the local entry.

`Tools/TestLobby.ps1 -Case Units` passed all 28 editor tests in `Saved/LobbyTest/20261216-183135-11272-Units`. The room test used actual font metrics for eight cases at each of 1024 × 768, 1920 × 1080, 2560 × 1080 and 3840 × 2160. The cases cover up to eight regular entries, overflow, long duplicate names, team labels, status labels, the smallest permitted text height, label intersections and notice clearance. This is a layout check. Two actual clients verified the canceled countdown and replacement in `Saved/RoomProof/20261216-183246-34240`. The rendered return-vote flow passed in `Saved/ReturnVoteProof/20261216-183244-19728`.
