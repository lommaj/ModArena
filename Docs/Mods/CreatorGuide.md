# Creator guide · API 1

This source kit targets the ModArena UE 5.9 project. It provides data profiles and a source-level sample that needs a compatible build of the base game. The build already includes the example if its mode files exist under Source/ModArena/Conversion. An isolated pack is not a standalone game or binary SDK.

Start with the [offline profile recipe](Profiles.md) to generate a pair of validated data files. The same workflow is available from a clean extraction of this kit. A JSON recipe can be drafted by hand or with an AI assistant.

Open [Examples and local files](LocalFiles.md) in Mods to try the included recipes, rescan your own files or review a new version. GitHub installations also have a manual update check.

To customize equipment, start from [a slot selection](CatalogRecipe.md), [item artwork](GlyphDuel.md), [resource rules](TempoDuel.md) or [primary and alternate timing](CadenceDuel.md). These data profiles can be reviewed and installed through the in-game Mods browser.

For a mod with a lobby, shop, round timer or rematch vote, see [match lifecycle hooks](Lifecycle.md).

## Resolution and trust

[The schema](../../Mods/manifest.schema.json) covers the eight descriptor fields. Each ID has 1–40 ASCII letters, digits, hyphens or underscores. Provide an exact three-part version, an author, rights information, an entry, an integer API version of 1 and an ordered dependencies array. IDs compare case-insensitively. Avoid ambiguous case variants on disk. The root selection is a profile ID, never an external file path.

| Kind | Entry | Handling |
| --- | --- | --- |
| rules | A local file named exactly like the declared ID with .ini appended | The resolver accepts numeric rules only. |
| content | Content pack reference | Informational only. The resolver rejects this kind and mounts nothing. |
| native | Explicitly installed code reference | Informational only. Using compiled code requires a deliberate, trusted source build. |

Dependencies use exact version pins, with no version ranges. The loader walks them depth first, left to right, visiting a shared dependency once. Later settings override earlier ones. The root wins. It rejects cycles, conflicting versions, duplicate dependencies, invalid IDs and unsupported API versions. Limits are 16 dependencies per descriptor, 16 levels, 64 total profiles and 64 KiB per file. Keep profiles local and trusted. The loader provides no code sandbox or digital signature verification.

[Diamond](../../Mods/Examples/Diamond.mod.json) loads Base, Left, Right, then Diamond. The result has Speed 1000, Gravity 2.05 and Goal 21. [Future](../../Mods/Examples/Future.mod.json) uses an unsupported API. [Missing](../../Mods/Examples/Missing.mod.json) pins a missing dependency. The examples directory is isolated from the active profile directory.

## Numeric controls

Use a single [Arena] section, one setting per line, with unsigned decimal notation. Whole-line comments start with # or a semicolon. Repeated settings within one file, unknown settings and extra sections are rejected. Unspecified settings inherit or retain the game defaults. The game clamps values to the ranges below.

| Setting | Range | Unit or effect |
| --- | --- | --- |
| Speed | 350–1600 | Ground speed in cm/s |
| JumpSpeed | 300–1100 | Takeoff speed in cm/s |
| Gravity | 0.5–4 | Gravity multiplier |
| GroundAccel | 3–25 | Ground acceleration |
| AirAccel | 0.2–6 | Air acceleration |
| Friction | 1–12 | Ground drag |
| Fov | 80–125 | Field of view in degrees, subject to local view settings |
| Spray | 0.1–3 | Effect intensity |
| Goal | 1–99 | Point limit rounded to a whole number |
| BotDelay | 0.7–8 | Base seconds between opponent volleys |

The host log reports the dependency order and a rules digest. It hashes the normalized INI before game clamps. Different numeric spellings can produce different digests. Use identical profile files for a session.

## Generate an independent conversion

Follow [Wavelength](Conversions.md) for a separate generated map, objective, pawn, HUD, audio cues and explicit asset hooks. The guide also covers legacy INI migration, switch combinations, profile composition and offline host/client compatibility tests.

## Extend the sample

Start from [SurgeMode.h](../../Source/ModArena/Conversion/SurgeMode.h) and [SurgeMode.cpp](../../Source/ModArena/Conversion/SurgeMode.cpp). The game mode selects the replacement pawn, HUD and game state. The game state builds the same geometry on the authority and on joining clients through BuildGeometry. PointsForFrag checks the scoring player's position on the authority. Surge overrides `DefaultSwitches()` to enable one extra air jump through the base movement code. Host URL `?Switches=0` disables it and `?Switches=2` enables it. Combine low gravity and the extra jump with `?Switches=3`. The default applies only when the host omits the mask. The HUD reports the scoring multiplier and points. Game mode selection is an explicit map option and cannot come from a numeric INI.

To experiment in a separate branch, rename the source files, generated header include, class names and Surge namespace consistently. Provide a new profile, rebuild the project and launch with the new class path. The self-test is specific to the provided Surge defaults. Preserve that sample or adapt the test expectations for your fork.

The example contains original source and numeric settings. No engine templates, marketplace assets, character files, native binaries or external textures are provided in the source kit. A recipient needs the base game source, matching Unreal installation and their own rights to build and use its dependencies. Review project licensing before public distribution.
