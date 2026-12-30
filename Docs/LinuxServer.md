# Linux dedicated server from Windows

Build a Linux x86-64 Development server in PowerShell 7.4 or newer. Work from the ModArena project root. This workflow keeps a frozen project copy, a separate cook editor and the Linux archive under `C:\MA-Work`. The default server engine is the UE 5.9.0 source checkout at `C:\MA-Work\UE59`. The matching Windows cook uses `$HOME\Epic Games\UE_5.9`. Keep source, editor, clients and server on compatible revisions. The workflow assumes Visual Studio x64 C++ tools, 7-Zip and the UE High Characters template are present.

The project uses Unreal Engine under the [Epic license](https://www.unrealengine.com/eula/unreal). Engine prerequisites, third-party SDKs and intermediate exports are private build inputs. The Docker build receives the staged game directory only.

## Prepare a fresh job

Epic's [Linux development requirements](https://dev.epicgames.com/documentation/en-us/unreal-engine/linux-development-requirements-for-unreal-engine) link the Windows cross compiler. The source checkout pins `v26_clang-20.1.8-rockylinux8` in `Engine/Config/Linux/Linux_SDK.json`. Install downloads the [Epic toolchain package](https://cdn.unrealengine.com/CrossToolchain_Linux/v26_clang-20.1.8-rockylinux8.exe), checks its signature and SHA-256 and extracts the x86-64 SDK under the job directory. It scopes `LINUX_MULTIARCH_ROOT` to each build process. No global SDK switch is required.

Choose a new job directory for an independent run. Do this after the client editor builds successfully. Use the same snapshot name for all steps.

```powershell
$job = @{Job='C:\MA-Work\Linux59New'; Snapshot='Match'; Parallel=5}
.\Tools\LinuxServer.ps1 @job -Step Install
.\Tools\LinuxServer.ps1 @job -Step Snapshot
.\Tools\LinuxServer.ps1 @job -Step Build
.\Tools\LinuxServer.ps1 @job -Step Cook
.\Tools\LinuxServer.ps1 @job -Step Stage
.\Tools\LinuxServer.ps1 @job -Step Verify
```

Snapshot includes Content, Config, Source, Mods and ModArena.uproject. SHA-256 checks protect the snapshot during compilation and compare the editor copy before applying its cook settings. A retry can use the same frozen snapshot when inputs are unchanged. The Linux target uses the source engine. Both compiler invocations honor `-Parallel`. The Win64 editor cooks `/Engine/Maps/Entry` and the required asset directories for LinuxServer with loose files. Stage uses Unreal Automation Tool with debug files excluded and adds the Foundry, Orbit and Surge profiles plus both fortress layout files. Verify checks the ELF architecture, cooked Entry map, Rook mesh, any Aegis kit meshes in the snapshot, input record and staged mod digests. The adjacent `LinuxDependencies.json` lists direct native dependencies and GLIBC requirements. Epic's unversioned MsQuic library is a linker directive, so the verifier checks its target and inspects the versioned ELF. Container runtime checks remain necessary.

## Reuse the existing D: compile

The first local job warmed the Linux engine objects under `D:\MA\Linux59\Project\Intermediate`. The initial Project and Release copies were taken before the lobby changes were complete. Use Match for a fresh compatible pair. Start the snapshot and cook once. Wait for the initial Linux build process to exit before refreshing its inputs.

```powershell
$job = @{Job='C:\MA-Work\Linux59'; Snapshot='Match'; Parallel=5}
.\Tools\LinuxServer.ps1 @job -Step Snapshot
.\Tools\LinuxServer.ps1 @job -Step Cook
.\Tools\LinuxServer.ps1 @job -Step RefreshWarmup
.\Tools\LinuxServer.ps1 @job -Step Build -ReuseWarmup
.\Tools\LinuxServer.ps1 @job -Step Stage -ReuseWarmup
.\Tools\LinuxServer.ps1 @job -Step Verify
```

RefreshWarmup first checks the old and new inputs and rejects stale extra files. It preserves the old inputs in a timestamped Prior directory. It updates changed sources in the isolated Project copy and rechecks hashes. It keeps the absolute intermediate paths stable. The active development project stays untouched. A completed archive is preserved. Use a separate job for the next independent archive.

## Build another revision while preserving the first archive

For a subsequent incremental build in the same job, give the new snapshot and archive distinct unused names. Finish the previous build and staging steps first. The prior `Match` and `Cook-Match` copies and `Archive` directory remain available for rollback. Only the `Project` working inputs are refreshed. The second container context is `D:\MA\Linux59\ArchiveNext\LinuxServer`.

```powershell
$job = @{Job='C:\MA-Work\Linux59'; Snapshot='Next'; ArchiveName='ArchiveNext'; Parallel=13}
.\Tools\LinuxServer.ps1 @job -Step Snapshot
.\Tools\LinuxServer.ps1 @job -Step Cook
.\Tools\LinuxServer.ps1 @job -Step RefreshWarmup
.\Tools\LinuxServer.ps1 @job -Step Build -ReuseWarmup
.\Tools\LinuxServer.ps1 @job -Step Stage -ReuseWarmup
.\Tools\LinuxServer.ps1 @job -Step Verify
```

The staged data includes the built-in Foundry, Orbit and Surge profiles, the fort map layouts, and any JSON catalogs supplied under `Mods/Equipment`. Keep test fixtures, user-installed data, local host plans and credentials outside these content paths. Verification compares each staged runtime data file against the frozen snapshot.

## Verified Match build, 2026-12-16

The Linux target completed with the frozen Match inputs, reusing the earlier engine compilation. The paired editor cooked 726 LinuxServer packages. The final `Stage` and independent `Verify` passed on 3,416 files totaling 774,254,186 bytes under `D:\MA\Linux59\Archive\LinuxServer`. The binary is x86-64 with a highest direct GLIBC requirement of 2.28. Use only that named subfolder for the container context. The initial staging attempt left a separate copy in the archive parent.

| Local record | SHA-256 |
| --- | --- |
| `ModArena/Binaries/Linux/ModArenaServer` | `D7B5C90DE1813476E2B181CDC60B0D39295301BACB2DAF41E3445D3D84E18E08` |
| `Match/inputs.txt`, `Project/inputs.txt`, `Cook-Match/inputs.txt` and `Archive/stage-complete.txt` | `C48E4D70F599F152F2487F547C5B4151B7ADF01A2A1D3EBEBB7A4330704BDF0A` |

The local job retains `Server-20261216-000600.log`, `Cook-Match/Cook-20261216-000618.log` and `Stage-20261216-001911.log`. To repeat the offline verification without rebuilding, run `.\Tools\LinuxServer.ps1 -Step Verify -Snapshot Match` from the project root.

## Verified Next build, 2026-12-16

The incremental build refreshed 31 inputs and ran three Linux build actions. The isolated Win64 editor cooked 742 packages, including the Rook character and Aegis, Pulse, Tide and Nova meshes. All 335 frozen input files matched the live client project at verification. The second archive passed independent verification with 3,448 files totaling 778,184,802 bytes. The Match executable and archive record retained their previous hashes.

| Local record | SHA-256 |
| --- | --- |
| `ArchiveNext/LinuxServer/ModArena/Binaries/Linux/ModArenaServer` | `FD3C66D42BC9C8186BD5472B396D95759C85AE9F3519DCDDDBADBDAEFE38A89C` |
| `Next/inputs.txt`, `Cook-Next/inputs.txt` and `ArchiveNext/stage-complete.txt` | `FE573A22055F6EBDAA0FADABDEED67925232B5C6207310361CC3E5BD20791C5D` |

The local logs are `Server-20261216-010439.log`, `Cook-Next/Cook-20261216-010513.log` and `Stage-20261216-010950.log`. Use `.\Tools\LinuxServer.ps1 -Step Verify -Snapshot Next -ArchiveName ArchiveNext` to repeat offline verification. Pair the `ArchiveNext\LinuxServer` container context with `Cook-Next\Project\ModArena.uproject` for a fixed-revision client.

## Run a local server

The intended Docker build context for the existing job is `D:\MA\Linux59\Archive\LinuxServer`. The matching editor project is `D:\MA\Linux59\Cook-Match\Project\ModArena.uproject`. Use an ordinary non-root Linux account to run the server binary directly from a writable copy of the staged folder, with executable permissions retained. From that folder on Linux, the following launch binds the game port to loopback. Keep the URL quoted.

```bash
./ModArena/Binaries/Linux/ModArenaServer \
  '/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Profile=Foundry?Front=Room' \
  -server -nullrhi -unattended -nosound -nop4 -NoSteam -stdout -FullStdOutLogOutput \
  -MULTIHOME=127.0.0.1 -port=7777 -ArenaMaxPlayers=2 -HumansOnly -ArenaStats
```

The room waits for two guests and their ready signals. Use Ctrl+C to stop the foreground host. If the paired engine source release has changelist zero and the installed UE 5.9.0 client reports 61469031, the local matching-source test can supply `-networkversionoverride=61469031`. Verify both project revisions and the engine release first.

For the [Docker entry point](../Deploy/Docker/entry.sh), build with the named stage context and publish UDP only to the Docker host loopback. This example assumes Docker Buildx in Linux with the Windows D: drive available at /mnt/d. Run from the repository root.

```bash
docker buildx build --load --build-context stage=/mnt/d/MA/Linux59/Archive/LinuxServer \
  -t modarena:local ./Deploy/Docker
docker run --rm --name modarena-room -p 127.0.0.1:7777:7777/udp modarena:local
```

Use `-e NETWORK_VERSION=61469031` before the image name only for the verified paired-engine case. The image entry point supplies `?Front=Room` and `-HumansOnly` by default. A successful binary check alone does not establish that two players can connect, ready up, finish and return. Record the server log and both client logs for that proof.
