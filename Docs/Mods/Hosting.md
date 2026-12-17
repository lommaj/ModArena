# Local host and mod compatibility

## Scope

The local rehearsal uses the built ModArena editor module, UnrealEditor-Cmd.exe from UE 5.9, and the project's base assets. Use PowerShell 7.4 or newer for the preflight. Keep the ModArena project as the working directory. Close unrelated game instances before rebinding the same port.

The [source server build](../DedicatedServer.md) is separate from the installed Windows editor. Pass `-ServerBinary` to `Tools/StartLocalRotation.ps1` to preflight and launch a staged Win64 server. The host reads profiles from its own Mods folder and checks its own Saved directory for the stop marker.

## Plan a rotation

Edit [local-host.json](../../Mods/local-host.json) against [host.schema.json](../../Mods/host.schema.json). The supplied file uses loopback port 17866, four players and three entries. Each required ID needs an exact version, including inherited profiles. Unused pins are errors. The ordered list produces an operator-controlled rotation. Each entry starts a separate local session.

| Round | Layout | Active profile | Class |
| --- | --- | --- | --- |
| 1 | Pump House | Foundry | ArenaMode |
| 2 | Spillway | Orbit over Foundry | ArenaMode |
| 3 | Conduit | Surge over Foundry | SurgeMode |

```powershell
$rounds = @(.\Tools\TestModsHost.ps1)
$rounds | Format-List
.\Tools\TestModsHostCases.ps1
```

Running those commands opens no ports. To check a second installed profile folder, add `-ClientModsRoot "D:\ModArena\Mods"` to TestModsHost.ps1. This checks exact versions, dependency order and the merged rules digest. Missing profiles, mismatched numeric files, invalid values and unsupported entry kinds stop preflight. The digest detects compatibility mistakes. It is a client-supplied value and does not authenticate players or certify binaries.

## Host Salt Run

Use [salt-host.json](../../Mods/salt-host.json) for Saltworks followed by Pump House. It selects the Salt Run conversion for the first entry, then returns to the standard arena mode. Both entries use Foundry 1.0.0. Salt Run needs at least two slots so the lobby can start, and Surge needs its own Conduit entry.

```powershell
./Tools/TestModsHost.ps1 -Config ./Mods/salt-host.json
./Tools/StartLocalRotation.ps1 -Config ./Mods/salt-host.json -ServerBinary $server -SourceRelease59
```

Use the release option only for the matching 5.9.0 source and installed engine pair described in [the build notes](../DedicatedServer.md). Join with the preflight's JoinURL, which includes the rules digest. The host's rotation limit applies to the entire map session including waiting in the lobby. Keep enough time for multiple rounds. The [lifecycle guide](Lifecycle.md) covers a separate automated session that supplies both players on loopback and verifies the game clock.

## Rehearse one entry

After building the project with the matching host hooks, select one entry and start its server in a dedicated PowerShell window. The options bind the game server to 127.0.0.1. They do not request external access, port forwarding or firewall changes.

```powershell
$round = @(.\Tools\TestModsHost.ps1)[0]
$launch = $round.HostOptions
$exe = "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
& $exe "$PWD\ModArena.uproject" @launch -nullrhi -nosound -nop4 -NoSteam -unattended -stdout
```

From another PowerShell window on the same machine, use the matching entry. Use index 1 for Spillway or 2 for Conduit on both sides. Connect only once the server reports its listening port.

```powershell
$round = @(.\Tools\TestModsHost.ps1)[0]
$exe = "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
& $exe "$PWD\ModArena.uproject" $round.JoinURL -game -windowed -NoSteam -NoSplash
```

For the next round, disconnect clients and shut down the host before using the next entry. Confirm the previous process has exited and its log closed. Repeat preflight after any profile change. This procedure does not provide automatic map travel, a public browser, remote administration, a packaged server or a dedicated host installer.

### Troubleshooting

- **Profile mismatch** — Compare the local MOD active line, required pins and preflight output. Replace mismatched data with the host's approved versions before trying again.
- **Arena full** — Check the active count and configured player limit.
- **Conversion missing** — Conduit needs the compiled Surge classes on both sides. An INI file alone cannot install the source conversion.
- **No process listening** — Confirm the editor module is built and the port is available. A source target definition alone is insufficient for a standalone server.

## Testing a packaged player host

From the project directory, set `$game` to the inner ModArena.exe in the packaged game's ModArena\Binaries\Win64 folder. Use a free port 17866. Each test runs two independent game processes. The first one starts a listen server through the in-game menu and exits after observing two players. The guest checks that it returns to the menu.

```powershell
.\Tools\PlayLocal.ps1 -ClientBinary $game -Test
.\Tools\PlayLocal.ps1 -ClientBinary $game -Arena Spillway -Profile Orbit -Test
```

The December 15 package in ArenaPackages\20261215-191713 passed both after refresh. See Saved\Local-PumpHouse-Foundry-28132 and Saved\Local-Spillway-Orbit-28132 logs. These are two fresh sessions on the same PC. Seamless travel and remote hosting remain unverified.
