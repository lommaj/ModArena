# ModArena rules, conversions and local hosting

From the project root use PowerShell 7.4 or later. For the existing desktop demo, F3 switches the built-in profiles and F4 changes layouts. No profile installs or runs native code.

## Try Surge

Surge adds **Conduit**, an enclosed circuit with two violet launch pads and a lime scoring ring. One elimination from the perimeter awards one point. From inside the ring it awards three, even while airborne. Reach 16 points to win. Tap Space twice for a double jump. R restarts this mode. F4 returns to one of the base maps.

Run this from the ModArena project root after the editor target has been built. The launch is a separate session and leaves the default shortcut alone.

```powershell
$game = "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
& $game "$PWD\ModArena.uproject" "/Engine/Maps/Entry?game=/Script/ModArena.SurgeMode?Profile=Surge" -game -windowed -ResX=1440 -ResY=810 -NoSplash
```

**Rules only** — Append ` -ArenaMod=Surge` to a copy of the desktop shortcut. This layers Surge's speed, target and bot delay over Foundry without selecting the Conduit game mode.

## Create a rules profile

Use the [offline recipe workflow](../Docs/Mods/Profiles.md) for an editable JSON template, validation, and export. Run the example below to preview inherited settings without installing or changing files.

```powershell
.\Tools\New-ModProfile.ps1 -Recipe .\Mods\Fixtures\Drift.profile.json -Json
```

### Manual editing

1. Copy [Surge.mod.json](Surge.mod.json) and [Surge.ini](Surge.ini) to Sprint.mod.json and Sprint.ini.
2. Set the descriptor ID to `Sprint`, entry to `Sprint.ini`, and fill in your author and rights information. Keep the Foundry dependency for inherited defaults.
3. Edit the [Arena] section. For example, set `Speed=985`. Test with `-ArenaMod=Sprint` on the command line or `?Profile=Sprint` in the map URL.
4. Check the log for `MOD active`. A rejected profile emits `MOD rejected` with a reason. The built-in mode falls back to Foundry. Change the version whenever you distribute changed rules.

A standalone INI without a manifest still works as a legacy root profile. Hosts and dependencies require a versioned descriptor. See [the API, examples and acceptance tests](../Docs/Mods/CreatorGuide.md) and [the local hosting guide](../Docs/Mods/Hosting.md).

## Verify

```powershell
.\Tools\TestMods.ps1
.\Tools\TestMods.ps1 -Runtime
.\Tools\TestModsHostCases.ps1
```

The runtime check launches the game headlessly, checks 13 resolver cases, scores a round in Conduit, and passes R through player input to verify restart. These tests do not measure rendering quality, network stability or packaged distribution.
