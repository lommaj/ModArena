# Windows Shipping and Linux server pairing

## GearRooms desktop review

Windows Shipping job `20261216-113016` and the Linux Development server share 390 frozen inputs from `e46d0b5`. See [player instructions](PlayerBuild.md) for the ZIP and rollback commands. The later Fixed meshes and HUD updates need a new pair. Use PowerShell 7.4 or later and a free loopback UDP port 7777. Run the room checks sequentially.

```powershell
$package = "$HOME\ArenaPackages\Shipping\20261216-113016"
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot $package -Snapshot GearRooms -CheckOnly
.\Tools\TestCookedArt.ps1 -PackageRoot $package -GearRooms
$pair = @{PackageRoot=$package;Snapshot='GearRooms';ArchiveName='ArchiveGearRooms';ImageTag='qa-gearrooms'}
.\Tools\TestShippingRoom.ps1 @pair -Replacement
.\Tools\TestShippingConversion.ps1 @pair -Mode SALTRUN
.\Tools\TestShippingConversion.ps1 @pair -Mode RELAY
.\Tools\TestShippingConversion.ps1 @pair -Mode RELAY -Arena Cableworks
.\Tools\TestShippingConversion.ps1 @pair -Mode SURGE
```

The DM test recorded a capacity refusal, same-process recovery, two winners and a return to the ready room. The additional conversion checks used real Windows Shipping input in isolated desktops. Each verified two separate votes, countdown, expected equipment used on the server, orderly departures, stats flush and release of port 7777. They cover the start and live actions only. The clients were automated on one PC.

| Mode and map | Evidence under Saved/ShippingConversion | Server observations |
| --- | --- | --- |
| Salt Run on Saltworks | `20261216-113937-27956` | 19 events. Buy lasted 20.004 seconds. Wave and Prism cost two and four credits respectively. Both were used after Buy. |
| Relay on Sunlock | `20261216-114347-8308` | 12 events. Both Courier and Warden acted. |
| Relay on Cableworks | `20261216-114502-46704` | 12 events. Both roles acted again. |
| Surge on Conduit | `20261216-114617-40036` | 12 events. Both players used Surge. Double jump was enabled. |

The desktop host checks the image label before offering additional modes. Both PowerShell 5.1 and 7 passed 19 host configuration cases each. The shell launcher passed 12 valid and 10 rejected combinations. The non-root image passed 12 offline checks across nine modes and rejected five invalid combinations.

- Windows binary SHA-256 `34A0494E4735319BB60C7E1A55206109655BC3CF5AC7391EC5FCB3FEC0609647`.
- Linux inputs in `D:\MA\Linux59\GearRooms` have manifest SHA-256 `5A1840702428D0120A2287E3B093E5FC4473D4742291E72B6333CA1991D9BFD2`.
- Linux cooked 769 packages without errors or warnings. The archive contains 3,502 files totaling 787,697,881 bytes. The server in the archive and container has SHA-256 `08C83BE3A675E62B30D639EDEF3DD4C5CF341DDE3AB35F84FE0A1A77C942B6D5`.
- Image tags `qa-gearrooms` and `player-5a1840702428` refer to `sha256:f35723bf5cebb071ff4fe3cb4981a4d7085df8f8f9366dc6af1d3305034144bc`. The container user is 19001.

## Previous CrestRooms desktop release

Windows Shipping job `20261216-105032` and the Linux Development server share 379 frozen inputs from `bee0c6a`. Read the [player instructions](PlayerBuild.md) for the ZIP and launch options. GearRooms includes the subsequent equipment catalog changes.

```powershell
$package = "$HOME\ArenaPackages\Shipping\20261216-105032"
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot $package -Snapshot CrestRooms -CheckOnly
.\Tools\TestShippingProfile.ps1 -PackageRoot $package
.\Tools\TestShippingJourney.ps1 -PackageRoot $package
.\Tools\TestShippingRoom.ps1 -PackageRoot $package -Snapshot CrestRooms -ArchiveName ArchiveCrestRooms -ImageTag qa-crestrooms -Replacement
```

The room test needs UDP 7777 free. The replacement run recorded ordered participant, damage and scoring events and hashes of the server log and stats files. Both winners scored after three uses. The server had three sessions, two completed rounds and seven joins including rematches.

- Windows binary SHA-256 `4ACF8F27CC2BB2A280458C643F2D64B756E996964737ECA2851F9016C5B13D49`.
- Linux source manifest at `D:\MA\Linux59\CrestRooms` has SHA-256 `BA6DE4FE4A43D9599B9AF67B474A3A333A53AC6AB584AFEB4C93AF2C82B506AA`.
- The Linux cook processed 760 packages without errors or warnings. The archive contains 3,484 files totaling 784,079,970 bytes. Both the archive and the container have server SHA-256 `FF50F74E5195E45FAF90EA0EEC22D47E0ED8E1C73CA2FB2F76E1F4A4265F3D31`.
- Local image tags `qa-crestrooms` and `player-ba6de4fe4a43` share image ID `sha256:129dc7589de0c1cc3fb48928dfc71b72cec47d701dd4f440bce3d12c893c847a`. The previous pair remains available.

## Previous TeamRooms release

The previous desktop package was Windows Shipping job `20261216-101038` and the matching Linux Development server for UE 5.9. See [player instructions](PlayerBuild.md). Recheck the existing release from the repository root in PowerShell 7.4 or later.

```powershell
$package = "$HOME\ArenaPackages\Shipping\20261216-101038"
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot $package -Snapshot TeamRooms -CheckOnly
.\Tools\TestShippingRoom.ps1 -PackageRoot $package -Snapshot TeamRooms -ArchiveName ArchiveTeamRooms -ImageTag qa-teamrooms -Replacement
```

The room test requires free loopback UDP 7777. It starts three clients on isolated desktops and stops the temporary server. It verifies two occupied seats, a failed join, reuse of the rejected process and window, a new player ID, two winners, normal exits and complete stats. It does not open a LAN or public endpoint.

- The Linux snapshot manifest under `D:\MA\Linux59\TeamRooms` is `1c2a04d35bb045114939f0f061c66deb2cb64cc7a652648863d60aa7e8377637`. All 373 inputs and 36 Windows archive files matched.
- The Linux cook processed 760 packages with no errors or warnings. The archive contains 3,484 files totaling 784,026,722 bytes. The Linux server SHA-256 is `4BDE08F052BA725C70C997F31CD6F87DD549245F286B80CDCAD722A56BB87ADB`.
- The local tags `qa-teamrooms` and `player-1c2a04d35bb0` share image ID `sha256:519f7d508eedada1503352021e74fca4d4f81ec857c1c4aefa4d7aaf0afb68b0`. The candidate build verifies the debugger is off and the room is human-only before promotion. Existing tags remain available.
- The Windows binary SHA-256 is `F7C1CA507A9C19C2DCF30D830A627FFCC993A7F1CBFBA7D929BEA57FB4C6558F`. Runtime sources are frozen. The editor capture test subsequently changed two frame timings.

## Previous ShippingPair release

### Verify the earlier pair offline

From the repository root in PowerShell 7.4 or later, select the matching Windows package and frozen Linux source directory. The same pairing check also runs in Windows PowerShell 5.1.

```powershell
$package = 'C:\Users\John\ArenaPackages\Shipping\20261216-093257'
$server = 'D:\MA\Linux59\ShippingPair'
.\Tools\TestPartyPair.ps1 -PackageRoot $package -ServerRoot $server -CheckArchive
.\Tools\TestShippingPair.ps1
```

The verifier re-hashes each input under `Config`, `Source`, `Content` and `Mods`, together with `ModArena.uproject`. It checks both manifests for missing, duplicate, altered or unlisted files, then compares the two trees by case-sensitive relative path and content. The source trees and game assets must match byte for byte. The only permitted differences are exact suffixes appended by `PackageWindows.ps1`.

- `Config/DefaultGame.ini` adds the five named dynamic cook paths and the Rigs path when present.
- A Shipping job also appends the ArenaMode default and Pump House setup options in `Config/DefaultEngine.ini`. Stock Shipping ignores map URLs on the command line.

The archive check verifies the packaged files against SHA-256, requires the right executable, bootstrap, cooked content and eight mod files, and compares the staged profiles and layouts with the frozen server copies. The manifests record build identity and integrity for local testing. They do not authenticate a publisher.

The offline fixture test accepts a matching Shipping pair, then checks that edits to source, content, a mod digest, a cook path and the setup options are each refused. Pairing the original `Party` snapshot with Shipping job `20261216-092107` was rejected at `Source/ModArena/ArenaDeadline.cpp`. The previous Development job `20261216-090818` passed against its 363 original inputs and 64 archive files.

## Run an isolated pair on loopback

```powershell
$pair = @{
    Snapshot='ShippingPair'
    ArchiveName='ArchiveShippingPair'
    ImageTag='qa-shipping'
    PackageRoot=$package
    Port=7777
}
.\Tools\DockerArena.ps1 @pair -Step Build
.\Tools\DockerArena.ps1 @pair -Step Play
```

QA tags must start with `qa-`. This build reuses the local runtime in `modarena-server:5.9`, disables network access for build steps and stages the tested server in a separate directory, `/opt/shipping`. The original image stays in place. The QA container has its own name and temporary save data. The bridge and Docker publish only on `127.0.0.1`. Only one process can own UDP 7777 at once.

Choose **Join server** then **Join Docker server** in two matching packaged clients. Both players must ready up. Press Ctrl+C in the server shell to stop. An automated test can pass an absolute `-StopFile` path and a fresh `-ServerLog` path to Play. Creating the stop file shuts down the bridge. Docker captures the server log after stopping and copies the authoritative JSONL streams into the adjacent `.stats` folder before removing the container. The `Proof` command uses development-only hooks and refuses Shipping executables.

## Player releases

A player tag takes the form `player-<12 lowercase hexadecimal digits>`. These digits must match the beginning of the SHA-256 digest of the Linux input manifest. For this pair that would be `player-d77cb5b62847`. Selecting a tag does not create one. Promotion is a separate action after acceptance.

Player launch requires `-PackageRoot` and checks all frozen inputs, every archived Windows file, the full image label `io.modarena.inputs` and the `/opt/shipping` working directory. It uses the normal Game scenario, keeps `modarena-save-<Port>` at `/opt/shipping/ModArena/Saved` and accepts the existing explicit LAN invitation options. Local Play also accepts a stop file. QA scenarios, test log export and building directly into player tags are disabled.

## Build evidence, 2026-12-16

| Artifact | Value |
| --- | --- |
| Windows Shipping executable SHA-256 | `04DBC468C95735BFA2C6777C70649A259324FB2520A6E92F54AE480649E6127A` |
| Windows archive manifest SHA-256 | `9FDEBEC01765B83FFC385DE1AC5290DA2F731C30C06A943B36B4C1292E6BFD54` |
| Linux frozen manifest SHA-256 | `D77CB5B62847B0C171A214EA92F018E3EABE9379E38810AAE422988E5741A15A` |
| Linux server executable SHA-256 | `738A79ECC0B61F3A41EA1AB4F68EF378DCDEBE00C3D6197B5CE56EE1AA0557F7` |
| QA image manifest list | `sha256:3c4958249fac3181293cd50c7ce4d5f9111d862f54764e4579708f9a32ff66d4` |
| Docker build log | `Saved/ServerContainerShippingPairBuild.log` |

Both PowerShell editions verified 368 paired inputs and 36 archived Windows files. Linux used a dedicated Development server with the release changelist override for the matching 5.9.0 client. The cook processed 750 packages with zero errors or warnings. Stage verification covered the x86-64 server, Entry, Rook, Aegis, all nine collectible models, three profiles and both fortress layouts. The Linux archive at `D:\MA\Linux59\ArchiveShippingPair\LinuxServer` contains 3,484 files totaling 783,985,762 bytes. The image build confirmed the desktop image ID was unchanged.

## Shipping acceptance on loopback

With the QA server stopped and the image available, run the room test from PowerShell 7.4 or later. It starts and stops its own server.

```powershell
.\Tools\TestShippingRoom.ps1 -PackageRoot $package -Snapshot ShippingPair -ArchiveName ArchiveShippingPair
```

The initial test in `Saved/ShippingRoom/20261216-094046-39124` passed. Two Windows Shipping processes joined the Docker room from the menu and readied up. The first JSONL stream recorded two gear pickups, three damage events and a win by player 256 at 3,244 ms. The second stream recorded two arrivals in a fresh room after server travel. Both clients exited normally. Sampling showed loopback UDP only and no firewall event IDs.

This first server log recorded four failed actor channels for Unreal’s `GameplayDebuggerCategoryReplicator`. The dedicated Development server attempted to replicate a debugger actor absent from Shipping clients on each connection. The gameplay and score checks succeeded despite those messages. These checks used one PC and do not establish connectivity between two PCs.

A second run in `Saved/ShippingRoom/20261216-094416-28072` also passed the rematch. The first client scored in 3,245 ms and the second client won the next round in 4,048 ms. Both clients returned to the waiting room a second time. The three JSONL streams contained 23, 23 and 10 events. The log recorded six debugger channel failures, one per connection.

## Suppress the Development debugger on a Shipping pair

`qa-nodebug` derives from the locally verified `qa-shipping` image and inherits its server binary, game files and full input label. Build and compare the two entry commands offline, then run the same two-client test.

```powershell
$pair.ImageTag = 'qa-nodebug'
.\Tools\DockerArena.ps1 @pair -Step Build
.\Tools\TestShippingRoom.ps1 -PackageRoot $package -Snapshot ShippingPair -ArchiveName ArchiveShippingPair -ImageTag qa-nodebug
```

The build verifies the original image ID is unchanged and requires exactly one new argument, `-ini:Engine:[ConsoleVariables]:GameplayDebugger.AutoCreateGameplayDebuggerManager=0`. In UE 5.9, `GameplayDebuggerModule.cpp` tests this variable when initializing a world. Disabling automatic manager creation prevents its debugger actor from being sent to Shipping clients. The tested derived image digest is `sha256:1cc9fe4581a4bd8c74984d0d39e07d87492edcd4b278c04096feaff6088d352e`. See `Saved/ServerContainerNoDebugBuild.log` for the build record.

The first derived run in `Saved/ShippingRoom/20261216-094732-16260` logged `Set CVar [[GameplayDebugger.AutoCreateGameplayDebuggerManager:0]]`, six successful connections and zero actor channel failures. Both rounds produced winners. All three telemetry streams closed with zero drops. The run was marked incomplete when the second client closed before the harness finished sending the quit keystroke.

**Passed on repeat.** See `Saved/ShippingRoom/20261216-095050-36632/report.json`. After the quit input check was corrected, both clients exited normally. Both rounds began with two ready players, the first client won at 3,679 ms and the second at 3,411 ms. Each results screen lasted 15 seconds before both clients returned to a fresh room. The server accepted all six connections across three rooms with zero actor channel failures. The event streams recorded 23, 23 and 10 events with no drops, and the client monitor reported no firewall event IDs. This test used loopback on one PC.
