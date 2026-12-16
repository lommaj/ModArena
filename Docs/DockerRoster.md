# Roster and TeamPlay multiplayer verification, 2026-12-16

See [TeamPlay packaged release](#teamplay-packaged-release-2026-12-16) for the paired TeamPlay client and server.

## Roster editor release

All three scripted tests passed against the UE 5.9 Linux dedicated server in Docker under WSL2. Each test used two Windows editor clients on one PC. The server released the port after each test, and the final status check returned no containers for the host name. Human play, rendering and cross-machine transport still need separate checks.

| Scenario | Container prefix | Observed result |
| --- | --- | --- |
| Game | `b08a7c6fa351` | Player 257 saw the first ready vote before voting. Both clients saw 2.97 seconds remaining and entered live Deathmatch. The server recorded two players, zero bots and no automatic ready votes. |
| RoundProof | `9a4ddab40a52` | Both clients and the server verified the scripted Pump House rematch. Player 256 finished with two frags and zero deaths. Player 257 finished with zero frags and two deaths. Both clients received opponent snapshots and the orb. |
| Reconnect | `a0d345b384d2` | One client left. Player 256 retained one frag and one death. The replacement process joined as 258 with a fresh zero score and zero deaths. The test requested 60 ms of lag, 20 ms of variance and 2% packet loss. |

The rematch and reconnect fixtures used four simulated opponents. Each client received a welcome, and all seven logins supplied the same equipment catalog digest `9bf630ab200eb7a873cf0da90ed1e1dc`. The server used release changelist override 61469031. The clients reported NetCL 61469031 and checksum 875192603. The three server and seven client logs contained no errors, failed ensures or checksum mismatches.

## Reproduction

From the project root in PowerShell 7.4 or later, use the existing local archive and WSL distribution `ModArenaDocker`. The three tests use fresh containers bound to `127.0.0.1:7777/udp`. The clients use the frozen editor build at `D:\MA\Linux59\Cook-Roster\Project`. No LAN or firewall settings are needed.

```powershell
$job = @{ Snapshot='Roster'; ArchiveName='ArchiveRoster' }
.\Tools\LinuxServer.ps1 @job -Step Verify
.\Tools\DockerArena.ps1 @job -Step Build
foreach ($scenario in 'Game','RoundProof','Reconnect') {
    .\Tools\DockerArena.ps1 @job -Step Proof -Scenario $scenario
}
.\Tools\DockerArena.ps1 @job -Step Status
```

The image build replaces the local `modarena-server:5.9` tag and checks the working project's headers against the archived manifest. To repeat only the tests against an existing matching image, skip the build. The preceding version remains in `ArchiveNext` under the same Linux build directory and as image `modarena-server:next-backup`. Use its matching client if rolling back.

## Build evidence

The source snapshot, warm project, cook and archive used the same 358-file manifest with SHA-256 `A972F2D7E4367CABFA5BA82A422C7B96F8F3172998BB281BF9B4275D56AE1C9C`. The LinuxServer cook processed 750 packages with zero errors and zero warnings. Archive checks covered the x86-64 server ELF, Entry, Rook, Aegis, all nine collectible models, three pairs of mod settings and manifests, and the Cableworks and Sunlock layouts.

| Artifact | Value |
| --- | --- |
| Linux archive | `D:\MA\Linux59\ArchiveRoster\LinuxServer` with 3,484 files totaling 783,948,834 bytes |
| ModArenaServer SHA-256 | `A232504EDF9FDE934E15EDAC1343188D55B1194E49EB36B9BAB581BB7F03DFF9` |
| Docker manifest list | `sha256:d8b0e66bbbc3d262bd3563c141b1a4807d15cb297e1f991f717d964bebb2a24a` |
| Server and staging logs under `D:\MA\Linux59` | `Server-20261216-074203.log`, `Stage-20261216-075321.log` |
| Client and cook logs under `D:\MA\Linux59\Cook-Roster` | `Editor-20261216-074214.log`, `Cook-20261216-074214.log` |
| Image build and launch check | `Saved/ServerContainerRosterBuild.log` |

## Run logs

| Scenario | Directory under `Saved/DockerProof` | Directory under `Saved/DockerClients` |
| --- | --- | --- |
| Game | `20261216-075607-Game-38292` | `Room-20261216-075615-973cd3ebc93c4f2e9452c2e93579e6b5` |
| RoundProof | `20261216-075634-RoundProof-38292` | `Deathmatch-20261216-075643-3dc96de89ecb4ff285f5f98dc4e2c6ff` |
| Reconnect | `20261216-075659-Reconnect-38292` | `Reconnect-20261216-075707-08e2481cfb7042a0a49dc35c5dfc10a4` |

The corresponding files are `Server.log`, `First/Client.log`, `Second/Client.log` and, for Reconnect only, `Return/Client.log`. Each test also produced a summary at `Saved/Docker-Roster-<scenario>.log`.

## DOCKER-3 packaged room capacity

Two loopback runs passed with three independent packaged Windows processes against the two-seat Roster image. The third process launches only after both existing clients receive their welcome. The test requires exactly two admissions, an explicit capacity refusal in the server and third client logs, and uninterrupted live play for both existing players. A timeout, mismatched build or disconnected server cannot substitute for the refusal.

```powershell
.\Tools\TestCapacity.ps1 -PackageRoot C:\Users\John\ArenaPackages\20261216-074203 -Snapshot Roster -ArchiveName ArchiveRoster
```

On the repeat run, container `0d513e27d6bb` started its countdown at 13:07:10.167 UTC and rejected the third login 401 ms later. The third client recorded “Arena full. Choose another host or wait for a free slot.” and received no welcome. The server entered live Deathmatch with two players and zero bots. Both original clients confirmed live play as IDs 256 and 257. The test stopped after that confirmation. It does not measure long-session stability or check the rendered refusal dialog.

The container was removed, no test clients or bridge processes remained, and Windows released UDP 7777. See `Saved/Docker-Roster-Capacity.log`, `Saved/DockerProof/20261216-080622-Game-38920/Server.log` and the `First`, `Second` and `Third` client logs in `Saved/DockerClients/Room-20261216-080707-fc7ce2458b324863a133c7ea9863ef8e`.

## TeamPlay packaged release, 2026-12-16

The Linux TeamPlay build pairs with Windows package `C:\Users\John\ArenaPackages\20261216-081447`. The two snapshots match on 357 files by SHA-256. The only other input, `DefaultGame.ini`, adds the same six directories to both cooks. The Linux cook processed 750 packages with no errors or warnings. It ran after Windows packaging because an overlapping build caused the first UnrealBuildTool SDK check to report conflicting instance 10. The archive passed verification, including Rook, Aegis and the nine collectible models.

| Artifact | Verified value |
| --- | --- |
| Archive | `D:\MA\Linux59\ArchiveTeamPlay\LinuxServer` with 3,484 files and 783,952,930 bytes |
| Linux manifest SHA-256 | `6B9B8F2CB47C3580761EEAB735D7F2896B477B125CADDDE2E7AC7F6B8F71EAAD` |
| ModArenaServer SHA-256 | `D17F1927E553019DD94364B246FEFEDC8428CCCCE644502C9D27E83CCF746DEA` |
| Image at verification | `modarena-server:5.9` with manifest list `sha256:6f1d67ee58618549155aa8040a55986579807e77d7c8daa6ec09d6f025ef3028` |
| Build logs in `D:\MA\Linux59` | `Server-20261216-081418.log`, `Cook-TeamPlay\Cook-20261216-081851.log`, `Stage-20261216-081908.log` |
| Docker build and launch check | `Saved/ServerContainerTeamPlayBuild.log` |

The preceding Roster release remains in `ArchiveRoster` and is tagged `modarena-server:roster-backup`. Use these commands from the project root while the TeamPlay image is active.

```powershell
$pair = @{
    PackageRoot='C:\Users\John\ArenaPackages\20261216-081447'
    Snapshot='TeamPlay'
    ArchiveName='ArchiveTeamPlay'
}
foreach ($scenario in 'Game','RoundProof','Reconnect') {
    .\Tools\DockerArena.ps1 @pair -Step Proof -Scenario $scenario
}
.\Tools\TestCapacity.ps1 @pair
```

All four tests passed over loopback. The first two clients reached live Deathmatch without bots. The scripted rematch finished with scores of 2/0 and 0/2. Under simulated loss, the retained client ended at 1/1 and the replacement joined at 0/0. In the separate capacity test, container `6f25a05f4acb` refused the third client 234 ms into the countdown. The two original clients reached live play as IDs 256 and 257. The only network errors in these logs were the expected full-room refusal on the third client. After cleanup, the named container, test processes and UDP listener on port 7777 were absent.

| Test | Server directory under `Saved/DockerProof` | Client directory under `Saved/DockerClients` |
| --- | --- | --- |
| Game | `20261216-082155-Game-18568` | `Room-20261216-082204-aa6d4ec6275d483cb430675a0a475d06` |
| RoundProof | `20261216-082213-RoundProof-18568` | `Deathmatch-20261216-082222-73e6cdaeac3b4d72bf7d5ad51178809b` |
| Reconnect | `20261216-082230-Reconnect-18568` | `Reconnect-20261216-082239-6ceab784b89c4ce599370c3fbc34fb7a` |
| Capacity | `20261216-082303-Game-5416` | `Room-20261216-082311-4672e3a03ef840beb95eef0db3e04d23` |

These checks verify connectivity, replicated match state and the two-seat limit on one machine. Solo team bot behavior and two-PC play require separate tests.
