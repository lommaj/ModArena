# Docker multiplayer verification, 2026-12-16

The Linux dedicated server ran in Docker Engine under WSL2. Two independent Windows game clients connected through the local UDP bridge. The room, rematch, reconnect and two restart cycles passed. No game container remained after testing. The named save volume remains available.

These automated tests used headless UE 5.9.0 game clients on one PC. They cover replicated game state, persistence and connectivity. A two-person play session, cross-machine networking and visual review require separate checks. The waiting room uses the players-only server configuration. The rematch and reconnect tests use scripted server fixtures with replicated opponents.

## Build and reproduce

The [Next Linux archive](LinuxServer.md#verified-next-build-2026-12-16) and client were frozen from the same 335 input files. The local build used `D:\MA\Linux59\ArchiveNext\LinuxServer` and `D:\MA\Linux59\Cook-Next\Project\ModArena.uproject`. The Docker image was tagged `modarena-server:5.9`. Its manifest list digest is `sha256:3eb46d62c8231c77e85c6f00af07468395a958fe316042b7130a3052b7ee0b02`. The clients reported NetCL 61469031 and network checksum 875192603. The source-engine server used the matching release changelist override. Build output is in `Saved/ServerContainerNextBuild.log`.

From the project root, use PowerShell 7.4 or later with the local `ModArenaDocker` WSL distribution available. The script checks the staged inputs and image label, then runs each proof in a fresh container using UDP 7777 on loopback.

```powershell
$job = @{Snapshot='Next'; ArchiveName='ArchiveNext'}
.\Tools\DockerArena.ps1 @job -Step Build
foreach ($scenario in 'Game','RoundProof','Reconnect') {
    .\Tools\DockerArena.ps1 @job -Step Proof -Scenario $scenario
}
.\Tools\DockerArena.ps1 @job -Step Status
```

## Host launcher and private guest

The Windows host launcher works with Windows PowerShell 5.1. Local play uses the loopback address by default. An operator can explicitly choose LAN in the launcher and supply the host's private IPv4 address and one invited guest's private IPv4 address. The bridge requires both `--lan-address` and `--guest-address`, accepts only distinct addresses from the RFC 1918 ranges and binds only the specified host address alongside loopback. Docker itself continues publishing on loopback. The filter checks the sender address and does not authenticate a person's identity. Use it on a trusted private network. The launcher makes no firewall changes.

The bridge tracks the receiving socket and source port together so two PCs can use identical client ports. Run its self-test without opening a LAN listener.

```powershell
& "$HOME\Epic Games\UE_5.9\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe" -B .\Tools\DockerLoopback.py --self-test
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\HostParty.ps1 -Check
```

On 2026-12-16, synthetic private addresses passed admission and rejection checks. Loopback addresses 127.0.0.1 and 127.0.0.2 exchanged binary UDP packets on identical source ports and received the correct replies in reverse order. Windows PowerShell 5.1.26100.10068 ran the host check and DockerArena Start, Status and Stop actions on port 17875. Container `2d5a8376f4ff` reported healthy at `127.0.0.1:17875`. Both headless clients entered players-only play through the bridge. Player IDs 256 and 257 saw a 2.97 second countdown. The container was removed and final Status returned no rows. Logs are under `Saved/DockerClients/Room-20261216-072705-92c2dfa223a54ab8a55153b3f5384a3e`. A physical LAN session with a second computer remains unverified.

## Observed results

| Scenario | Container ID prefix | Outcome |
| --- | --- | --- |
| Game | `eb76a388cf99` | Player 257 observed a single ready vote before adding the second vote. Both players 256 and 257 saw 2.97 seconds remaining in the countdown and entered live Deathmatch. The server recorded two players and zero AI. Each client loaded SK_Rook with 89 bones and ten material slots. |
| RoundProof | `eb32b938c783` | Server and both clients verified the Pump House rematch. Player 256 finished with two frags and zero deaths, player 257 with zero frags and two deaths. Both received opponent snapshots and the orb. The two effects settings produced zero and eight soft pieces respectively. |
| Reconnect | `45a49e5977bc` | The test requested 60 ms packet lag with 20 ms variance and 2% loss. One client disconnected, the server reported a single remaining player, and a new process joined the freed slot. Player 256 retained one frag and one death. Returning player 258 started at zero frags and zero deaths. |

The three server logs and seven client logs contained no error, failed ensure, fatal error or checksum mismatch markers. Each participating client recorded a server welcome. The host clock uses local time for file names and UTC inside Unreal logs.

| Scenario | Server directory under `Saved/DockerProof` | Client directory under `Saved/DockerClients` |
| --- | --- | --- |
| Game | `20261216-012007-Game-18296` | `Room-20261216-012015-5efb3ce9e20a48e3a864fc1046aa3d9c` |
| RoundProof | `20261216-012034-RoundProof-18296` | `Deathmatch-20261216-012043-bc1ba45485424272a94d28111ec8f419` |
| Reconnect | `20261216-012059-Reconnect-18296` | `Reconnect-20261216-012106-9d107dab28f44d1ba3d885a57b1f49bf` |

Open `Server.log` in each server directory. Client logs are `First/Client.log`, `Second/Client.log` and, for Reconnect, `Return/Client.log`.

## Packaged game through the desktop host

On 2026-12-16 at 07:33 local time, Windows PowerShell 5.1 launched `Tools/HostParty.ps1 -Local` in process 33164 with a test-only stop file. The initial test runner passed its PowerShell 7 module path into Windows PowerShell and could not load Get-FileHash. The successful test used Windows PowerShell's own module search path for the child process. No system settings changed.

The launcher started container `22cdadb3614d` and the bridge on `127.0.0.1:7777`. Two instances of the packaged executable from `C:\Users\John\ArenaPackages\20261216-072439` reached the room through that same bridge. Both reported NetCL 61469031 and network checksum 875192603. Player 257 saw a single ready vote before confirming. Both clients observed a 2.97 second countdown. The dedicated server recorded two ready votes and started Deathmatch with two connected players and zero bots. Creating the sentinel triggered a clean host exit, removed the named container and released the UDP port.

Host output, the server log and cleanup checks are in `Saved/DockerProof/20261216-073225-HostParty-41568`. The packaged client logs are in `Saved/DockerClients/Room-20261216-073311-4160e54a0fdd49889f5c9ca17ccd19fa`. This verifies the packaged connection and ready flow through the real local launcher. Human input and a second physical PC remain untested.

To reproduce interactively, run the host from a Windows PowerShell window in the project root.

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\HostParty.ps1 -Local
```

Once the bridge reports Windows UDP ready, run the packaged test in a PowerShell 7.4 or later window. HostParty already provides the relay.

```powershell
.\Tools\TestDockerClients.ps1 -Scenario Room -PackageRoot "$HOME\ArenaPackages\20261216-072439"
```

Press Ctrl+C in the host window after the clients exit. For unattended tests, pass `-StopFile` and an absolute path to a new local file when launching with `-Local`. Create the file after the clients exit. `Tools/HostParty.ps1 -Check` should return no rows after shutdown.

## Save volume and restart

Two separate `-Step Start` and `-Step Stop` cycles created containers `3474fdd87bd8` and `27da22a4a8d2`. Docker reported both healthy, running as UID and GID 19001, with the game port published only at `127.0.0.1:7777/udp`. Each mounted `modarena-save-7777` read-write at `/opt/modarena/ModArena/Saved`. The first boot generated `01A27D83B45E79D686ECFA84B13ECF04.jsonl` in Stats. The second boot retained it and generated `01A27D83E15D7E2CA3CE2833E097CF6D.jsonl`. Both stops removed their container. `-Step Status` returned no rows after each stop.

Evidence is under `Saved/DockerProof/20261216-012150-Restart-38384` in `Check.log`, `Start-1.log` and `Start-2.log`. To repeat, run the following with the same `$job` and an unused local server slot. Check that the first statistics file is still listed on the second boot.

```powershell
foreach ($cycle in 1,2) {
    .\Tools\DockerArena.ps1 @job -Step Start
    try {
        .\Tools\DockerArena.ps1 @job -Step Status
        wsl.exe -d ModArenaDocker -u root --exec docker exec modarena-local-7777 ls -1t /opt/modarena/ModArena/Saved/Stats
    } finally {
        .\Tools\DockerArena.ps1 @job -Step Stop
    }
}
.\Tools\DockerArena.ps1 @job -Step Status
```
