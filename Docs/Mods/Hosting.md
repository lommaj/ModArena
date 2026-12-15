# Local host and mod compatibility

## Scope

The local rehearsal uses the built ModArena editor module, UnrealEditor-Cmd.exe from UE 5.9, and the project's base assets. Use PowerShell 7.4 or newer for the preflight. Keep the ModArena project as the working directory. Close unrelated game instances before rebinding the same port.

The checked Windows installation has Engine/Build/InstalledBuild.txt. In Engine/Config/BaseEngine.ini the Win64 x64 Development configurations include Editor and Game. A Server configuration is absent. The project has Source/ModArenaServer.Target.cs, but this machine's editor-hosted rehearsal does not establish a separate packaged server. A server-capable engine build, cooked content and a clean-machine launch are still needed.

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
