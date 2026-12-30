# Win64 dedicated server

ModArena uses the installed editor for development and cooking. Its installed distribution returned exit 6 for the Server target. The source distribution supplies the missing target support. Both use UE 5.9.0. See [Epic's dedicated server setup](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-dedicated-servers-in-unreal-engine).

## Build and cook

Use a prepared source checkout with the Win64 prerequisites downloaded by Setup.bat, Visual Studio C++ and a Windows SDK. The first successful build used Epic's 5.9.0-release checkout, MSVC 14.52.37032 and Windows SDK 10.0.26100.0. Unreal flagged the compiler as newer than preferred.

Run in PowerShell 7.4 from the project directory. The build takes an isolated snapshot. Keep the same snapshot for all steps. Use the cook root printed by the third command.

```powershell
$snapshot = .\Tools\BuildSourceServer.ps1 -SnapshotOnly
.\Tools\BuildSourceServer.ps1 -Resume $snapshot
.\Tools\CookServerContent.ps1 -Snapshot $snapshot
.\Tools\StageSourceServer.ps1 -Snapshot $snapshot -CookRoot $cookRoot
```

The target command is `C:\MA-Work\UE59\Engine\Build\BatchFiles\Build.bat ModArenaServer Win64 Development -Project=<snapshot>\ModArena.uproject -WaitMutex -NoHotReloadFromIDE`. The cook uses WindowsServer and loose files with SkipZenStore. Do not mix inputs from different game revisions. The development rehearsal binds game traffic to 127.0.0.1.

## Local build record

On December 15 the compiler produced `D:\MA\261215-183950\Binaries\Win64\ModArenaServer.exe` and the target receipt. The log is `ServerBuild-20261215-191347.log` inside that snapshot. The game source was 4eefee6 with a private menu symbol renamed to avoid a compiler error in unity builds. The adjustment is recorded in BuildAdjustments.txt. The first server predates later gameplay changes. Its matching editor client lives in `ArenaPackages\CookServer-20261215-185103\Project` under the user's home.

## First successful standalone session

The first executable failed during startup in the renderer's empty policy base layout. The server calculated offset 256 while the compiler had placed the empty base at 255. The isolated source checkout now uses Unreal's PLATFORM_EMPTY_BASES attribute for the seven FMeshMaterialShader templates that inherit a light map policy in BasePassRendering.h, MobileBasePassRendering.h and LightMapDensityRendering.h. The conditional is limited to Windows server builds with MSVC 19.52 or later. The original headers remain in OriginalShaders under the job folder. The engine's layout assertions are still active. See [Microsoft's description of the attribute](https://learn.microsoft.com/en-us/cpp/cpp/empty-bases?view=msvc-170). This change is local to D:\UE59. A fresh checkout on the same toolchain needs the same adjustment or a verified compatible compiler.

The second executable passed startup. See `ServerBuild-20261215-192247.log` and `Server-20261215-192859\Stage.log`. The staged binary rotated through Pump House, Spillway and Surge's Conduit, then started a fresh Foundry match with zero players. Two independent matching editor clients joined by address and each recorded one frag and one death. The host checked ordered finish, received both departures and unlisted. All 22 events were written with zero drops in session 9D3CDAC848C482B27753FD863014F835.

### Connecting this release pair

The source tag's Build.version has changelist zero. The installed UE 5.9.0 client has 61469031. Test switch `-SourceRelease59` supplies that net changelist on the development server only. Both peers reported network protocol 44 and checksum 875192603. Use only with matching UE 5.9.0 and project revisions. The test does not establish cross-version support. The server still advertises source build 5.9.0-0. Direct connection was tested on loopback.

```powershell
$server = 'D:\MA\261215-183950\Server-20261215-192859\WindowsServer\ModArena\Binaries\Win64\ModArenaServer.exe'
$client = "$HOME\ArenaPackages\CookServer-20261215-185103\Project\ModArena.uproject"
.\Tools\StartLocalRotation.ps1 -ServerBinary $server -RoundSeconds 5
.\Tools\TestLocalSession.ps1 -ServerBinary $server -ClientProject $client -SourceRelease59 -Stats -Directory -Port 17880
```

## Packaged host and guest rehearsal

The archived Windows package in `ArenaPackages\20261215-191713` passed all eight headless checks after correcting the Surge jump default. The refresh step verified the 267 input hashes, kept the earlier cook and source inputs in `Prior\20261215-193443` and reused the engine objects. It rebuilt the game module, recooked WindowsServer content from the packaged project and staged a separate server. This pair predates the later Deathmatch scoreboard.

```powershell
$package = "$HOME\ArenaPackages\20261215-191713"
$game = "$package\Archive\Windows\ModArena\Binaries\Win64\ModArena.exe"
$server = 'D:\MA\261215-183950\Server-20261215-193648\WindowsServer\ModArena\Binaries\Win64\ModArenaServer.exe'
.\Tools\TestModsAdmission.ps1 -ServerBinary $server -ClientBinary $game -SourceRelease59 -Surge
.\Tools\StartLocalRotation.ps1 -ServerBinary $server -RoundSeconds 4 -Cycles 2
$pair = @{ServerBinary=$server; ClientBinary=$game; SourceRelease59=$true; Stats=$true; Directory=$true}
.\Tools\TestLocalSession.ps1 @pair -Stress -Port 17880 -Switches 3
.\Tools\TestLocalSession.ps1 @pair -Mode CTF -Arena 2Fort -Handoff -Port 17881
.\Tools\TestLocalSession.ps1 @pair -Mode SALTRUN -Arena Saltworks -Switches 8 -Port 17882
```

* Two complete cycles of Pump House, Spillway and Conduit ended gracefully. The host plan pinned all three versions. `TestModsHostCases.ps1` rejected invalid configurations.
* Base and Surge each accepted one matching client, rejected the incompatible digest and gave a full-server message to a third connection. The packaged Surge guest loaded Conduit with four opponents. See Saved/ModAdmission-20892 and 34096 log sets.
* Foundry DM verified reconnection with lag, jitter, 2% loss and differing effects settings. The server recorded 24 ordered events. Cableworks CTF recorded 23 through carrier replacement and overtime. Salt Run recorded 23 with a 2–0 result. No drops were reported. The hosts listed locally and unlisted on exit.
* The [player-host rehearsal](Mods/Hosting.md) ran a fresh guest on each of two maps. Tests used independent packaged directories on one Windows PC. Another machine, internet discovery and public deployment have not been tested.

For a later refresh use `Tools/RefreshSourceServer.ps1 -Snapshot D:\MA\261215-183950 -PackageRoot $package` with a newly verified Windows job. Use the new staged path printed at completion. Keep compatible clients and servers together.

## Paired release check

Run `Tools/TestReleasePair.ps1` after packaging both sides. Supply the Windows job directory and the inner Win64 server executable. Use `-SourceRelease59` only for the matching source release and installed engine described above. This option applies to local connection tests. It does not change the engine or the packaged executable.

```powershell
$package = "$HOME\ArenaPackages\20261215-200125"
$server = "D:\MA\261215-183950\Server-20261215-200610\WindowsServer\ModArena\Binaries\Win64\ModArenaServer.exe"
.\Tools\TestReleasePair.ps1 -PackageRoot $package -ServerBinary $server -SourceRelease59
```

The script records binary hashes, verifies the two installed fortress files match, checks the two host plans and runs the cases in sequence on loopback. Results and logs go to a new folder under `Saved/ReleasePairs`. A failure in one session leaves the remaining cases available. Use `-Case Sunlock,Cableworks` or other case names from the results file to reproduce specific sessions. The unfiltered suite checks admission for two profiles, reconnection under delay, Deathmatch rematches in both arenas, both Relay matches, a flag-carrier handoff, two Salt Run scenarios including spectator rejoin and return to base rules, and the two-map rotation.

The December 15 release pair above passed all eleven cases. The results are in `Saved/ReleasePairs/20261215-200804-13672`. Each Relay session recorded 34 ordered events. The carrier handoff recorded 23, the stressed reconnect recorded 24 and the Salt Run sessions recorded 25 and 41. Both Deathmatch rematches finished 2–0 with independent client effects. The host completed both rotation entries. The two eight-case Windows verification runs also passed, first headless and then rendered. The archive snapshot contains 272 inputs including its four configuration files. All 268 other files matched the live source, content, project and mods by SHA-256 after the run. These results cover one-machine loopback with the local compiler adjustment and release-specific network version setting described above.

## Windows refresh pairing

The refreshed Windows candidate 20261215-203654 paired with the D: archive Server-20261215-205146. All 11 loopback scenarios passed in Saved/ReleasePairs/20261215-205335-5908, including admission, Surge, reconnect, both base arenas, Sunlock, Cableworks, carrier recovery, Salt Run, rejoin and rotation. The local source-release network version override remains necessary for this test. These tests exercise processes on the same machine. They leave external hosting, operator installation and public deployment unverified.

## Landmark review pairing

The 20261215-205845 Windows client and D: Server-20261215-210634 passed all 11 cases in Saved/ReleasePairs/20261215-210808-34304. This includes reconnect, both fortress layouts, the flag carrier case, Salt Run, rejoin and rotation. The source-release version pin was enabled for the loopback suite. The server uses e6de66a's unique name for the audio sample rate to avoid a declaration conflict in a combined source file. The [client notes](Packaging.md) identify the matching executable and source change. The earlier verified archives remain separate.

## Lifecycle release pair

Client 20261215-214823 and D: archive `D:\MA\261215-183950\Server-20261215-215339` passed all thirteen loopback cases in `Saved/ReleasePairs/20261215-215548-16424`. Both are Development builds with the lifecycle code at 48ecc8c. The source build reused the existing 5.9 engine on D: and retained the prior inputs and cooked files in `Prior/20261215-215118`. The installed-client and source-server net version adjustment remains in effect for this pair.

The suite recorded executable hashes and checked the host plans against the two staged Mods folders. In addition to the original eleven checks, Lifecycle started a server with the Saltworks profile digest, waited for one client on each side, measured 19.989 seconds in Buy, removed one side during Live, then verified a fresh Buy on the remaining and replacement clients. SaltRotation confirmed the lobby opened in Saltworks and that the operator's time limit cleanly moved the server to Pump House. The separate accelerated Salt Run tests checked 27 and 43 ordered events including a spectator rejoin, side swap and exit to the base playlist.

```powershell
$package = "$HOME\ArenaPackages\20261215-214823"
$server = "D:\MA\261215-183950\Server-20261215-215339\WindowsServer\ModArena\Binaries\Win64\ModArenaServer.exe"
.\Tools\TestReleasePair.ps1 -PackageRoot $package -ServerBinary $server -SourceRelease59
```

These checks use the loopback interface on one PC. They do not establish internet hosting or compatibility with older builds.

## Combat feedback release pair

Windows 20261215-221508 and `D:\MA\261215-183950\Server-20261215-221941` use 8bdd6f1. The thirteen tests in `Saved/ReleasePairs/20261215-222139-1976` passed with the same release-specific server override. They include both rematches, both Relay maps, admission, Surge, reconnect, the carrier and spectator handoffs, the original rounds and both rotations. The Saltworks lobby on the source server opened buying for 19.986 s on the real-time check. The remaining player returned to Lobby when the other side emptied, then saw a fresh Buy with the replacement. The accelerated scenarios recorded 27 and 43 ordered Salt Run events. The separate offscreen launcher test also passed. All sessions used loopback.

To repeat with the command in the previous section, set `$package` to `$HOME\ArenaPackages\20261215-221508` and `$server` to `D:\MA\261215-183950\Server-20261215-221941\WindowsServer\ModArena\Binaries\Win64\ModArenaServer.exe`.
