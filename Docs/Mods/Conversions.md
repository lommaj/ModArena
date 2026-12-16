# Wavelength · generating an independent conversion

Wavelength is an opt-in source example for the ModArena project. A blue bay at negative Y and an amber bay at positive Y alternate every eight match seconds. Stand inside the active square to earn two points for a frag and gain a 15% jump boost. The HUD names the active color. Entering a charged bay triggers a different tone on each side.

The [reviewed example](../../Tools/ModSamples/Wavelength/review.json) sits outside the live project module. It has no runtime effect until its source is deliberately added to a separate project copy and compiled. The generator never downloads assets, executes recipe text, edits existing game files or installs native code during a join.

## Generate and compare

From the project root or a clean extraction of the creator kit, run PowerShell 7.4 or later.

```powershell
$recipe = 'Mods/Fixtures/Wavelength.profile.json'
.\Tools\New-ModConversion.ps1 -Recipe $recipe -OutputDirectory .\FirstBuild -Switches 3
.\Tools\Test-ModConversion.ps1 -Bundle .\FirstBuild
.\Tools\Test-ModConversion.ps1 -Bundle .\FirstBuild -ClientBundle .\Tools\ModSamples\Wavelength
```

Choose a new destination each time. The seven outputs consist of the original recipe, a generated INI and manifest, three source files and a review record. Read `review.json` for exact paths, byte hashes, dependency order, switch mask, numeric rules digest and the Unreal map URL. The folder verifier independently regenerates the expected output and rejects changed, missing, linked or additional files.

For another variant, start with [the profile generator](Profiles.md). A conversion ID begins with a capital ASCII letter, followed by 2–31 ASCII letters or digits. The ID is the only input substituted into C++. Authors, rights and settings stay in data files. The generator checks the three bundled template digests before rendering. One reviewed template is supported. A different native design needs a separate review and template version.

## Entry points

| Area | Where to start | What the example does |
| --- | --- | --- |
| Rules | [Wavelength profile](../../Mods/Fixtures/Wavelength.profile.json) and [rules header](../../Tools/ModSamples/Wavelength/Source/ModArena/Conversion/Wavelength/FieldWavelengthRules.h) | Foundry 1.0.0 supplies defaults. The profile sets Speed 925, Goal 14 and JumpSpeed 670. The header defines bay dimensions, phase, point multiplier and jump factor. |
| Mode | [Mode implementation](../../Tools/ModSamples/Wavelength/Source/ModArena/Conversion/Wavelength/FieldWavelengthMode.cpp) | The constructor chooses custom state, HUD and runner classes. ConfigureMatch selects DM. PointsForFrag uses the authority's elapsed time and pawn position. |
| Map and assets | AFieldWavelengthState::BuildGeometry | Builds a new room using the existing Panel helper, two illuminated squares, cover, a health pickup and four opponents. The project supplies panel meshes, materials and character assets. No copied textures, meshes or sound files ship with the example. |
| Pawn | AFieldWavelengthRunner::Tick | Calls the existing runner first, then applies the bay multiplier to JumpZVelocity. The multiplier uses the original configured jump speed, so it never compounds. |
| Audio | AFieldWavelengthRunner::Tick | Plays a short procedurally generated 440 or 660 Hz local cue on entry. Uses the player's volume and skips sound on a silent world. |
| UI | AFieldWavelengthHUD::DrawHUD | Retains the base HUD and overlays the bay name and bonus. The label is readable without a color cue. |
| Declarations | [Mode header](../../Tools/ModSamples/Wavelength/Source/ModArena/Conversion/Wavelength/FieldWavelengthMode.h) | Declares the four independent classes. The generated include path assumes the exact directory structure in the bundle. |

## Optional Unreal integration

1. Review the generated source and files in a separate copy of a compatible ModArena project. Keep the declared dependency versions in the copy's Mods directory. The kit alone lacks Unreal, the full game module and the base content.
2. Add the new `Source/ModArena/Conversion/Wavelength` folder and the two Wavelength files under `Mods`. Preserve the relative paths. Leave existing source and project files unchanged. Rebuild the editor target in that copy using the normal project build command.
3. Launch the copy with the `mapUrl` in the review record. It selects the generated game mode using the engine's existing Entry map. The synthetic room is built by that mode. The map selector does not need a new built-in entry.
4. Check blue before eight seconds, amber at eight seconds, and blue again at sixteen. Compare scores inside and outside the active bay. Confirm the entry cue, jump boost, HUD and restart. Check client movement and audio separately before considering network use.

After the separate source build, launch the copy from its project root.

```powershell
$game = "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
$review = Get-Content .\FirstBuild\review.json -Raw | ConvertFrom-Json
& $game "$PWD\ModArena.uproject" $review.mapUrl -game -windowed -ResX=1440 -ResY=810
```

## Composition and upgrades

The four independent switch bits are low gravity (1), double jump (2), rocket jump (4) and the fictional penetration effect (8). Add enabled bits to get the mask from 0 through 15. The example uses 3. These are startup options, outside the numeric INI.

Run `Test-ModConversion.ps1` with `-ModsRoot` and `-ClientModsRoot` pointing to the two local dependency folders when comparing two builds. An exact version and order match, the resolved numeric digest, the switch mask and the generated template fingerprint are all required. The conversion SHA-256 is an offline comparison. It does not change the game's built-in join check, establish publisher identity or validate a compiled binary. Only install reviewed source from a trusted creator.

**Supported migration** converts an unversioned, manifest-free `.ini` profile to a standalone API 1 recipe. It keeps the filename ID and preserves numeric spellings. There are no inherited pins in a legacy file.

```powershell
.\Tools\ConvertTo-ModRecipe.ps1 -LegacyIni Mods\Examples\Legacy.ini -Author ModArena -Rights 'Example only.' -Version 1.0.0 | Set-Content -LiteralPath .\Legacy.profile.json -NoClobber
.\Tools\New-ModProfile.ps1 -Recipe .\Legacy.profile.json -Json
```

The converter rejects existing manifests, repeated settings, unsupported fields, values outside recipe limits and non-JSON decimal spellings such as `.9`. Review the compatibility impact of renaming a key or changing a number's spelling before converting. For an API 1 release change, keep the API at 1, set the new profile version, update every dependent pin and host required list, and regenerate both installations. Unknown API versions have no automatic migration.

## Offline acceptance

```powershell
.\Tools\TestModsConversions.ps1
.\Tools\TestModsConversions.ps1 -CheckCpp
```

The default suite generates a fresh conversion, migrates legacy fixtures, verifies matching and mismatched installs and checks the existing host preflight. Drift and Arc share Foundry. The composed root sets Goal 17 while inheriting Speed 970, Gravity 1.55 and JumpSpeed 760. Its expected numeric digest is `d368eb04ab84b885500e33461dc1a98b`. A coordinated version upgrade from 1.0.0 to 1.1.0 preserves that numeric digest while changing the conversion fingerprint. Fifteen rejection cases include a different switch mask, stale dependencies, extra executable content, modified source and unsupported versions.

The optional Windows check uses the installed Visual Studio x64 compiler in syntax-only mode. Six compile-time assertions exercise phase changes, inclusive zone boundaries, scoring, lift and tone selection in the exact generated rules header. No executable is produced. The Unreal adapter classes have not been built or played in this offline check. The engine steps above remain the integration acceptance test.

## Unreal integration result

The separate `.\Tools\TestCreatorRuntime.ps1` rehearsal generated Wavelength into a clean project copy, refused to replace pre-existing files, compiled its UE 5.9 module and launched the new mode. The headless run selected the Wavelength profile and all four opponents, then completed sixteen scripted encounters without duplicate scores. Local evidence is in the dated Creator job under ArenaPackages. This test uses the null renderer and disables audio. It cannot establish visual quality or subjective cue clarity.
