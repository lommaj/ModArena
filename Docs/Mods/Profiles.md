# Make a numeric profile · recipe API 1

Run these commands from the project root or extracted creator kit with PowerShell 7.4 or later. The workflow works offline without Unreal. A recipe controls match and movement settings. A new game mode, map, class or asset needs a separate workflow.

## Start with a template

```powershell
$recipe = '.\Drift.profile.json'
.\Tools\New-ModProfile.ps1 -Id Drift -Author 'ModArena' -Rights 'Original numeric settings for local testing.' | Set-Content -LiteralPath $recipe -NoClobber
```

This recreates the [Drift example](../../Mods/Fixtures/Drift.profile.json). For your own profile, choose a distinct ID and supply your own attribution and rights information. The template reads its format version, sample settings and Foundry pin from the [recipe schema](../../Mods/profile.schema.json). `api` describes the format. `version` identifies a particular release of your profile. Use `-Version 1.1.0` for a different starting version. Bump the profile version whenever you share changed settings.

Edit the `rules` object. Use at least one of the ten settings in the [creator guide](CreatorGuide.md#numeric-controls) with the exact capitalization from the schema. Enter numbers as plain unsigned decimals with up to 24 characters. Enter Goal as a whole number. The recipe rejects out-of-range values before export. Existing game profiles still load through the original resolver and retain runtime clamping.

## Check and export

```powershell
.\Tools\New-ModProfile.ps1 -Recipe $recipe -Json
.\Tools\New-ModProfile.ps1 -Recipe $recipe -OutputDirectory .\DriftExport -Json
```

The first command only validates. It resolves all dependency pins against the local Mods directory. Pass `-ModsRoot` to use another local folder. Set `dependencies` to an empty array for a standalone profile. Omitted settings then retain the game's defaults. When dependencies exist, later settings override earlier ones, with the root applied last.

The second command writes only [Drift.mod.json](../../Mods/Fixtures/Drift.mod.json) and [Drift.ini](../../Mods/Fixtures/Drift.ini). An existing file with either name stops export. Dependencies stay in their original location. The recipe and example folder remain separate from installed profiles. To play, place both exported files beside the pinned dependencies in the game's Mods directory, then start ArenaMode with `?Profile=Drift` in the map URL. A command-line `-ArenaMod=Drift` also works when the map URL has no explicit profile. A packaged game uses `Windows\ModArena\Mods`. Check its log for `MOD active foundry@1.0.0 -> drift@1.0.0`.

## AI and automation

A prompt for an assistant working in the project can be as short as this.

> Read Mods/profile.schema.json and Mods/Fixtures/Drift.profile.json. Return only a valid API 1 JSON recipe named FloatRush with Speed 1000, Gravity 1.25 and Goal 10. Keep the Foundry pin. Use the author and rights text I supply. Ask for missing attribution. Leave all other settings inherited.

Use the generated JSON only as data. Validate the saved file before exporting. Keep unsupported properties such as code, file paths and launch options out of recipes.

With `-Json`, a successful recipe check returns `ok`, `id`, `api`, `version`, `order`, `rulesHash`, `resolvedIni`, `files` and `option`. A failed check returns `ok=false`, a field or file diagnostic in `error`, and exit code 1. A speed of 2400 yields `/rules/Speed requires a number between 350 and 1600.` Correct the indicated value and validate again. Missing pins require the exact dependency version in your local folder. The digest is a compatibility check for matching clients. It does not establish authorship.

## Reproduce the fixture

```powershell
.\Tools\TestModsCreator.ps1
```

This generates Drift in a clean temporary directory, compares both files byte-for-byte, checks invalid cases and overwrite protection, and runs the exported pair through offline host preflight. Drift inherits Foundry and sets Goal 15, Gravity 1.55 and Speed 970. The expected digest is `e4ad4a6a14fae7eef7f7aa248d407af7`.
