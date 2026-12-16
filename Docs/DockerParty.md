# Party dedicated server verification, 2026-12-16

> This page records the earlier Development release. See [the Shipping release](PlayerBuild.md) for the current desktop shortcuts and ZIP.

The Party Linux server was built for UE 5.9.0 from the same project revision as the packaged Windows client `C:\Users\John\ArenaPackages\20261216-090818`. Of 363 project inputs, 362 matched directly by SHA-256. The Windows snapshot adds packaging settings in `Config\DefaultGame.ini`. Both cook configurations include the same six extra directories.

## Observed results

All four scripted tests passed with packaged game processes connecting through loopback UDP 7777 on one PC. The final container was removed and the port released. These tests cover replicated play, session handling and admission. A second computer, human input and rendering require separate checks.

| Test | Observed result |
| --- | --- |
| Game | Both players readied up in Pump House. IDs 256 and 257 entered live Deathmatch. The server recorded two players and no bots. |
| RoundProof | The server and both clients confirmed the scripted rematch. Player 256 finished with two frags and zero deaths. Player 257 finished with zero frags and two deaths. Both received opponent snapshots and the orb. |
| Reconnect | With simulated lag and packet loss, player 256 retained one frag and one death. A new process took the vacated slot as player 258 with a clean score. |
| Capacity | The server refused the third login 234 ms after countdown began. That process received the full-room message, received no welcome and returned to setup 37 ms after the network failure was logged. Players 256 and 257 finished the countdown and entered play without bots. |

All four server logs and the nine admitted client logs were clear of errors, failed ensures and checksum mismatches. The tenth client logged only the expected capacity refusal. That client loaded setup directly, avoiding the default lab map.

## Evidence

Each server directory contains `Server.log`. Each client directory contains `First/Client.log` and `Second/Client.log`. Reconnect adds `Return/Client.log` and Capacity adds `Third/Client.log`.

| Test | Server directory under `Saved/DockerProof` | Client directory under `Saved/DockerClients` |
| --- | --- | --- |
| Game | `20261216-091517-Game-23416` | `Room-20261216-091530-c3af101d8cfc45a28eb58a36381649f9` |
| RoundProof | `20261216-091540-RoundProof-23416` | `Deathmatch-20261216-091549-a66adfda81814f37bf0d89635fcf2884` |
| Reconnect | `20261216-091557-Reconnect-23416` | `Reconnect-20261216-091606-1dd521d213b04f0596af194db02e0f34` |
| Capacity | `20261216-091623-Game-23416` | `Room-20261216-091632-5ff175fa03734ae3b3e8fbdc9c010070` |

## Listen host recovery

The separate editor test `.\Tools\TestHostRecovery.ps1 -Port 17892` passed four cases in `Saved/Recovery/20261216-090311-41292`. A real listen host left a waiting room, closed a session during results and exited during travel to Spillway. The last case waited about 20 seconds for the test connection timeout, then restored setup within 64 ms. A fourth test injected Unreal's missing-package event. All four restored the selected map, showed one notice and opened a fresh live match against four bots.

## Repeat the packaged tests

With PowerShell 7.4 or later, the local `ModArenaDocker` WSL distribution and the verified Party image active, run the following from the project directory. Each proof creates a fresh local container and removes it when done.

```powershell
$job = @{ Snapshot='Party'; ArchiveName='ArchiveParty' }
$package = 'C:\Users\John\ArenaPackages\20261216-090818'
.\Tools\LinuxServer.ps1 @job -Step Verify
foreach ($scenario in 'Game','RoundProof','Reconnect') {
    .\Tools\DockerArena.ps1 @job -PackageRoot $package -Step Proof -Scenario $scenario
}
.\Tools\TestCapacity.ps1 @job -PackageRoot $package
.\Tools\DockerArena.ps1 -Step Status -Port 7777
```

A rebuild uses `.\Tools\DockerArena.ps1 @job -Step Build` and replaces the local `modarena-server:5.9` tag. The preceding [TeamPlay release](DockerRoster.md#teamplay-packaged-release-2026-12-16) remains available in `D:\MA\Linux59\ArchiveTeamPlay` and as `modarena-server:teamplay-backup`. Use the matching Windows package when changing releases.

## Verified artifacts

| Artifact | Value |
| --- | --- |
| Archive | `D:\MA\Linux59\ArchiveParty\LinuxServer` with 3,484 files totaling 783,948,898 bytes |
| Linux inputs SHA-256 | `54618C7AE0B646B1FDA996CD2A8A48638F9AE71FF85C6698D496853C2EE03A6D` |
| ModArenaServer SHA-256 | `E0C0E4C9539A318386A108AEC5885685E8514477FBC099B3642F62A6564AE1FB` |
| Packaged Win64 ModArena.exe SHA-256 | `0B2510D3CA0871F992AB16E5D6526F9FC2C0B7CB894481185E6B153D64FF489E` |
| Docker manifest list | `sha256:d41294844a7d983252c35acf44c8e5bbc19751c5d1741191cee0075538d13235` |
| Build and staging logs in `D:\MA\Linux59` | `Server-20261216-090754.log`, `Cook-Party\Editor-20261216-091113.log`, `Cook-Party\Cook-20261216-091113.log`, `Stage-20261216-091244.log` |
| Build and launch checks | `Saved/ServerContainerPartyBuild.log` |

The Linux cook processed 750 packages with zero errors and zero warnings. Stage verification included the Entry map, Rook, Aegis, all nine collectibles, three mod profiles and both fortress layouts. The runtime dependency check passed, and the launch check selected a two-player Pump House Deathmatch waiting room without bots.

## Two-client playlist starts

Run `Tools\TestDockerPlaylists.ps1 -PackageRoot "$HOME\ArenaPackages\20261216-090818"` with PowerShell 7.4 or later. This test uses temporary containers bound to loopback on UDP 17779. The input manifests, binary hash and headers are checked against the paired snapshot, so a newer editor checkout can coexist with the release.

Each row below reached live play after a single two-vote countdown. Both packaged clients loaded the intended map, observed no bot opponents and received different player IDs. These are automated starts. They do not measure full match duration or player experience. Switch values are the four-bit rule mask. The freeze playlists enforce their elimination limit even when supplied with another target.

| Mode | Arena | Rules | Effective target | Switch mask |
| --- | --- | --- | ---: | ---: |
| Deathmatch | Pump House | Foundry | 3 | 0 |
| Team Deathmatch | Spillway | Orbit | 5 | 3 |
| Capture the Flag | Sunlock | Foundry | 2 | 1 |
| Capture the Flag | Cableworks | Orbit | 3 | 8 |
| Instagib | Foundry | Foundry | 10 | 4 |
| Freeze | Pump House | Orbit | 1 | 2 |
| Instafreeze | Spillway | Foundry | 1 | 15 |

The run index in `Saved/DockerPartyPlaylists.log` links each result to server and client logs. Evidence spans server runs `20261216-091739-Game-37180` through `20261216-092019-Game-37180`. The initial attempt correctly detected that the working editor header had changed during the run. The rerun checked the packaged header against its own matching frozen server sources.
