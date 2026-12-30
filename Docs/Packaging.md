# Local Windows packaging

Run from the project root in PowerShell 7.4 or later, with the installed UE 5.9 engine, its Win64 build tools, and the original project content. Both template mannequins under `Content\Characters` must be present, even when they are ignored by version control. Save your work first. Packaging reads files on disk.

```powershell
.\Tools\PackageWindows.ps1
```

The default command builds Development and exits without launching the game. For unattended play checks use the [Shipping workflow](LocalShipping.md). To run the Development diagnostics automatically after building, explicitly add `-RunDevelopmentProbes`. Windows may ask for firewall approval for each new Development executable path.

The default engine location is `$HOME\Epic Games\UE_5.9`. Use `-EngineRoot` to select another installation. Fresh Windows packages, server content cooks and creator rehearsals default to `C:\MA-Work\ArenaPackages`. Pass `-OutputRoot` to select a different local folder outside the project. Resuming or refreshing an existing job uses its original folder. Keep the path short and allow space for intermediate build files and debug symbols. The initial shader cook can occupy most CPU cores for several minutes.

## Local storage

Development and Shipping builds each keep gigabytes of compiler, shader, cook and staging output in the dated job. Reuse a matching job with `-Refresh` when appropriate. Check space on the output drive before starting a series of new builds. The December 15–16 jobs originally created under `$HOME\ArenaPackages` were archived at `D:\MA\ModArena-LegacyPackages-20261217`. Their generated intermediates require a rebuild. The standalone games in `Archive\Windows` work independently of the compiler cache.

On this workstation `%USERPROFILE%\ArenaPackages` is now a directory junction to that D drive archive. Both paths refer to the same files. Five older install tests from the project’s Saved folder are under `D:\MA\ModArena-TestCopies-20261217`. The current standalone build stays in `D:\MA\ArenaPackages\Shipping`. Run `Tools/TestPackageStorage.ps1` to check the three default output locations without compiling.

## What the job contains

- `Project\` holds a separate copy of the descriptor, Config, Source, Mods and Content. Only this copy receives extra cook paths for the scanned surfaces, unarmed motion clips, the optional `Content\Rigs` tree and runtime-loaded engine assets. The template models come from the local project. `arena-snapshot.txt` records the build inputs and their SHA-256 hashes before compilation.
- `EditorBuild.log` records the editor module build required by the cook commandlet. `BuildCookRun.log` records the Win64 Development game build, cook, stage, package and archive. The built-in Entry map starts each game mode. Pak and IoStore containers hold the cooked assets.
- `Archive\Windows\` is the standalone build. Keep the entire directory together. The job's `archive-sha256.txt` records the packaged files before first play. `ModArena\Mods\` contains only the Foundry, Orbit and Surge numeric rule files and their manifests. The sample conversion's native code is compiled into the game. The test fixtures and the creator kit stay out of the package.
- `Verify-*\` holds one log per test and a list of completed checks when diagnostics are requested. The default diagnostic run is headless. Eight passes cover the lab, three layouts with two rulesets each, and the Surge conversion including restart. An exit code of zero alone is insufficient. When the Courier mesh is present, the lab must load it alongside Manny and Quinn and complete its rig profile. The rendered test checks its expected 30,752 triangles and seven mesh sections. Verification checks the staged mod files against the job snapshot and reads runtime markers from a fresh log per case.

## Play locally

In `Archive\Windows\`, double-click **Play ModArena.cmd** for PumpHouse with Foundry rules, **Play Spillway.cmd** for Spillway with Orbit rules, **Play Surge.cmd** for Conduit, or **Open Lab.cmd** for the damage lab. Use **Play 2Fort.cmd** or **Play Well.cmd** for Relay CTF, with Courier and Warden roles available at spawn. **Play Salt Run.cmd** opens the Saltworks conversion. The full Salt Run team and economy checks use multiple clients, as described in [Session](Session.md). These shortcuts launch the standalone build in a 1440 × 810 window. No editor or server is started. The desktop shortcut stays unchanged.

## Repeat and diagnose

Set `$job` to your specific dated job. A resume reuses the copied inputs and rebuilds its archive. Use `-Refresh` instead to recopy the current project while retaining the staged build intermediates. It saves the previous inputs and archive under `Prior\` first. If a source or content file has been removed, use a fresh job to avoid stale files.

```powershell
$job = 'C:\MA-Work\ArenaPackages\YYYYMMDD-HHMMSS'
.\Tools\PackageWindows.ps1 -Resume $job
.\Tools\PackageWindows.ps1 -Refresh $job
.\Tools\PackageVerify.ps1 -JobRoot $job
.\Tools\PackageVerify.ps1 -JobRoot $job -Render -TimeoutSeconds 240
```

Existing build commands with `-SkipTests` still work. This flag conflicts with `-RunDevelopmentProbes`. Neither switch is needed for a build by itself. The separate verifier launches the nested Win64 executable directly, so it checks the actual game process. The optional rendered pass runs offscreen and additionally checks Nanite availability and mesh data in each arena. Rendered arena tests use a fixed 120 Hz simulation step to keep screenshot stalls from advancing the jump timer. Headless checks and normal play use the regular game clock. It verifies three 1440 × 810 PNG captures per arena and profile in the case's `Saved\` folder. Run it separately from performance tests. A headless pass cannot establish image quality or frame rate.

Pass `-Case Spillway-Foundry` or `-Case Lab,Surge` to the verifier to repeat specific tests after a failure. A filtered run only reports those cases.

For a build failure, inspect the first compiler or cook error. For a runtime failure, use the failing test log in the named verification folder. If a profile file was manually changed, restore its exact contents from the same job's `Project\Mods` directory before repeating verification. Keep earlier jobs intact to return to a previously tested local build. This is a Development rehearsal on the build machine. Clean-machine prerequisites, distribution rights, installer signing, Shipping builds and dedicated-server packaging are separate checks.

## Refresh regression and rollback check

On December 15 a Windows build copied the latest source and reused an older executable. Its Pump House match still hit the old pane at X 615.482 and failed one of 84 geometry checks. The pane had moved in the source file during the earlier compile. Preserving the source timestamp made the previous object file look current.

`PackageWindows.ps1 -Refresh` now sets fresh timestamps on the copied project source after preserving the old archive and inputs under Prior. The server refresh updates timestamps only for files it actually replaces. Neither step changes the original project files. The verification script checks the expected runtime markers and fails on a blocked route. Earlier archives retain their own launch expectations.

The refreshed 20261215-203654 job compiled 46 game actions. All eight headless and eight rendered launch cases passed. Pump House reported all 84 checks and three gallery sweeps with the pane intact, broken and restored. Spillway passed all 156 checks. Both profiles on the three maps returned to spawn after a fall. This candidate includes the practice controls and HUD outlines. The later changes to overlapping feedback, the separate armor survey and fortress scenery are in the editor build.

## Review build 20261215-205845

Launch **Play ModArena.cmd** from `$HOME\ArenaPackages\20261215-205845\Archive\Windows`. The same folder contains Play Sunlock, Play Cableworks, Play Salt Run, Play Surge, Play Spillway and Open Lab. The desktop shortcut still opens the editor project. This is a separate Development build.

The eight launch cases passed headlessly and again rendered. Both fortress studies reported the new instance batches and captured all six reference positions. The menu switched difficulty, traveled to the other map, returned from the lab and entered Free Run without opponents. All six arena and profile combinations exercised the simultaneous cue check and verified seven distinct generated sounds. See the [native 4K report](NVIDIA.md) for the separate GPU measurements.

The client was packaged from 5b290d2. Benchmark metadata records the checkout at collection time and the tested executable hash. The only source change between the archived client and e6de66a is the identifier of the 24 kHz audio constant. The server compiler combines source files, so it required this unique name. The value, generated samples and network messages are identical.

## Optional 4K client review

Open `$HOME\ArenaPackages\20261215-213001\Play ModArena 4K.cmd` to request a 3840 × 2160 window on a suitable display. Keep the launcher beside the Archive folder. The ordinary launcher inside Archive remains 1440 × 810. Choose **Escape → Render scale** to compare Auto, TSR 50% and Native 100%. The choice persists across launches, so return to Auto to restore Unreal's selection.

This client passed eight headless launches, the practice menu check, [nine scaling cases](Performance.md#saved-render-scale) and [Reflex on both arenas](NVIDIA.md#render-scale-regression-check). The companion launch command was checked against the ordinary launcher. The 4K measurements used automated sessions. The previous multiplayer package and server remain in place.

## Multiplayer lifecycle review

The new Windows job is `$HOME\ArenaPackages\20261215-214823`. Run **Play Salt Run Multiplayer.cmd** in its top folder to try the multiplayer lobby on this machine. The helper launches a local dedicated server and supplies an idle second player. Use **1**, **2** or **3** during Buy. Exit the visible game to end the session. The ordinary standalone Salt Run launcher in Archive opens the map alone and waits for the other side.

All eight headless checks passed in Verify-20261215-215105-37148 and all eight rendered checks passed in Verify-20261215-215252-37824. The menu passed the lab return, difficulty, travel and practice checks. Nine scaling checks passed on the same build. The source server matched all 279 snapshot inputs and every one of the 63 original Windows archive hashes was rechecked. The new local host plan and schema ship with the review tools alongside the archive.

The [release pair](DedicatedServer.md#lifecycle-release-pair) passed all thirteen loopback scenarios. The interactive wrapper entered Live with the game window open during the first check. The initial check command wrote its offscreen flag on a separate line. After correction the automatic wrapper rendered through D3D12, measured 19.984 seconds in Buy, completed disconnect and replacement and exited. The release folder keeps the failed run in SaltReview-FirstCheck. The [camera timings](Performance.md#lifecycle-review-client-at-1440--810) cover both presets. These are review candidates. The existing desktop shortcut, prior archives and player approval status remain unchanged.

## Combat feedback review

The 8bdd6f1 fix is in `$HOME\ArenaPackages\20261215-221508`. **Archive\Windows\Play ModArena.cmd** opens Pump House with Foundry rules. **Archive\Windows\Play Spillway.cmd** opens Spillway with Orbit. **Play Salt Run Multiplayer.cmd** at the top level opens a practice session with the matched dedicated server. All three launchers are separate from the desktop demo.

The input manifest matched 281 server files and the live source and content trees. The verifier rechecked all 63 archived Windows files by SHA-256. Eight headless cases passed in Verify-20261215-221750-5416 and eight rendered cases passed in Verify-20261215-221938-23256. All twelve runs that used a base arena logged the new immediate miss assertion and the existing overlapping notification check. The practice menu passed focus, difficulty, travel, return from the lab and Free Run. The [eight-second review](Session.md#rapid-hit-and-miss-review) is an editor-only recording from the same source revision. The package includes the gameplay fix without the scripted recording harness.

The stable release still awaits player approval. The previous 20261215-214823 client and Server-20261215-215339 remain available as a matched rollback pair.

The [paired dedicated server](DedicatedServer.md#combat-feedback-release-pair) passed all thirteen local cases. The nine scale checks in `Saved/ScaleChecks/20261215-222158-13572` passed on this client. The benchmark matched its executable hash against the release report. After multiplayer tests stopped, the RTX 3090 ran the standard uncapped 1440 × 810 camera pans. The table uses warm median frame time for the FPS conversion. These runs have no opponents and no capture writes. See `Saved/Performance/20261215-222435-39200` for CPU, GPU, memory and cold-start data.

| Arena | Preset | Median FPS | Frame p95 ms | Frame p99 ms |
| --- | --- | ---: | ---: | ---: |
| Pump House | Quality | 160.6 | 6.938 | 7.616 |
| Pump House | Competitive | 168.4 | 6.538 | 7.123 |
| Spillway | Quality | 163.9 | 7.068 | 7.759 |
| Spillway | Competitive | 169.2 | 6.825 | 7.562 |
