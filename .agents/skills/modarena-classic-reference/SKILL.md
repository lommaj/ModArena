---
name: modarena-classic-reference
description: >-
  Authoritative classic game reference workflow for ModArena using D:\MA\ModReference\.
  Use whenever designing, fixing, rebuilding, tuning, or auditing ModArena classic maps,
  geometry and elevation tiers, bullet penetration and wallbang surfaces, weapon damage,
  splash, recoil, classes, loadouts, grenades, Engineer buildables, economy, movement
  physics, or game-mode rules across Base Arena (Quake III Arena v1.32), Unreal Shooter /
  Circuit (UT99 GOTY v436), Modern Strike / SaltRun (Counter-Strike 1.6), and Squad
  Fortress / Relay (TFC 1999 & Q3F 2.2), or when extracting additional YouTube walkthrough
  reference frames into D:\MA\ModReference\.
---

# ModArena Classic Reference Library

## Core Rule

**Never guess classic map layouts, wallbang surfaces, weapon numbers, or class stats from memory or newer sequels** (TF2, CS:GO/CS2, UT2004/UT3/UT4). Always consult **`D:\MA\ModReference\`** first before modifying gameplay rules, ballistics, classes, map geometry, or collision tags in ModArena.

- **Keep external reference media out of Git:** `D:\MA\ModReference\` lives outside the MIT-licensed ModArena repository (`C:\Users\John\Documents\Unreal Projects\ModArena`). Never copy copyrighted YouTube screenshots or extracted reference frames into `ModArena`.
- **Master index:** [`D:\MA\ModReference\README.md`](file:///D:/MA/ModReference/README.md) (`38` valid JSONs, `1,269` curated 720p frames, `99` labeled contact sheets, `23` `MAP_SPEC.md` audits).

## Reference Directory Map

Every mod folder contains `README.md`, `RULES_AND_MECHANICS.md`, `WEAPONS_AND_STATS.md`, `CLASSES_AND_LOADOUTS.md`, machine-readable `data\*.json`, and `maps\<map_id>\`.

Every `<map_id>\` folder contains:
- `MAP_SPEC.md` — native-unit and UE cm dimensions, elevation tiers, route graph, pickups/spawns/objectives, penetrable/wallbang/detpack surfaces, timestamped frame catalog, and (for recreated maps) a line-by-line **ModArena Reconstruction Audit**.
- `contact_sheet_*.jpg` — 4×5 labeled thumbnail grids (`filename | MM:SS`) for fast visual screening.
- `frames\*.jpg` — curated full-resolution 720p reference frames from YouTube walkthroughs, flythroughs, and wallbang guides.
- `sources.json` — YouTube URLs, channels, durations, timestamps, and frame manifest.

### 1. Base Arena — Quake III Arena v1.32 (`D:\MA\ModReference\01_BaseArena_Quake3\`)
- **JSON data:** `data\weapons.json`, `data\rules.json`, `data\items.json`
- **Recreated → Audit (3):** `q3dm17_longest_yard`, `q3dm6_camping_grounds`, `q3ctf4_space_ctf`
- **Wishlist (2):** `pro_q3tourney4_vertical_vengeance`, `ztn3tourney1_blood_run`

### 2. Unreal Shooter / Circuit — UT99 GOTY v436 (`D:\MA\ModReference\02_UnrealShooter_UT99\`)
- **JSON data:** `data\weapons.json`, `data\rules.json`, `data\items.json`
- **Recreated → Audit (3):** `dm_deck16`, `ctf_face_facing_worlds`, `dm_morpheus`
- **Wishlist (3):** `dm_phobos`, `ctf_lavagiant`, `dm_curse`

### 3. Modern Strike / SaltRun — Counter-Strike 1.6 (`D:\MA\ModReference\03_ModernStrike_CS16\`)
- **JSON data:** `data\weapons.json`, `data\penetration_surfaces.json`, `data\rules.json`, `data\economy.json`
- **Recreated → Audit + Wallbangs (4):** `de_dust2`, `de_inferno`, `de_nuke`, `cs_office` *(note: `cs_office` `wb1` is a labeled CS:GO `sv_showimpacts` supplement for drywall angles; `tour` is authentic CS 1.6)*
- **Wishlist + Wallbangs (2):** `de_mirage` (`de_cpl_strike`), `de_aztec`

### 4. Squad Fortress / Relay — TFC 1999 & Q3F 2.2 (`D:\MA\ModReference\04_SquadFortress_TFC_Q3F\`)
- **JSON data:** `data\classes.json`, `data\weapons.json`, `data\grenades.json`, `data\buildables.json`, `data\rules.json`
- **Recreated → Audit (4):** `2fort`, `well`, `badlands`, `dustbowl` *(all 3 stages)*
- **Wishlist (2):** `rock2`, `canalzone2` *(8 CP + `crossover2`/`crossfire` notes)*

## Step-by-Step Usage Workflow

### A. For Rules, Weapons, Classes, Economy, or Penetration Work
1. Read the relevant mod's `RULES_AND_MECHANICS.md`, `WEAPONS_AND_STATS.md`, and `CLASSES_AND_LOADOUTS.md` (and `data\*.json` for exact numbers).
2. Verify **native-unit → Unreal cm conversions** and compare directly against ModArena's current implementation (`ArenaCatalog.cpp`, `ArenaClassicMaps.cpp`, `SaltClassicMaps.cpp`, `SaltBallistics.h`, `SaltRun.cpp`, `SaltShop.h`, `RelayMode.cpp`, `RelayKit.cpp`, `RelayGrenades.cpp`, `RelayBuildables.cpp`) before editing.
3. Explicitly note intentional ModArena departures (e.g., player-approved overrides or balance choices) vs. unintended bugs.

### B. For Map Fixes or New Classic Map Builds
1. Read `<map_id>\MAP_SPEC.md` first — pay special attention to dimensions, elevation tiers, route connectivity, pickups/objectives, the **Penetrable / Wallbang / Detpack Matrix**, and any existing **ModArena Reconstruction Audit**.
2. Visually inspect the map's `contact_sheet_*.jpg` files with `read_file` to internalize authentic silhouettes, proportions, lighting, materials, and verticality.
3. Open key full-resolution `frames\*.jpg` referenced in `MAP_SPEC.md` (e.g., aerial flyovers, `dev_overview` radars, wallbang firing angles, teleporter/lift shafts, detpack grates) with `read_file` **before** editing `ArenaClassicMaps.cpp`, `SaltClassicMaps.cpp`, `FacingWorlds.h`, `Mods\Fortress\*.map.json`, or Blender Skyline scripts (`Tools\Skyline\`).
4. Cross-check material/collision tags match visual surfaces (e.g., penetrable wood/drywall/thin sheet metal vs. impenetrable masonry/brick, open plank/door gaps).

### C. Era-Contamination Guardrails (Known Traps Already Caught)
- **TFC vs. TF2:** Never import TF2 layouts into Squad Fortress. ModArena's `Well.map.json` mistakenly copied TF2's freight/rail-yard Well instead of TFC's night-desert concrete fortress with twin green water moats and underwater detpackable pipe tunnels; `Badlands.map.json` borrowed TF2's `spire_ridge` instead of TFC's deep canyon CTF layout; `Dustbowl.map.json` reversed attacker/defender colors (in TFC, **Blue attacks and Red defends** across 3 sequential stages with 30s rising steel grate setup gates).
- **CS 1.6 vs. CS:GO/CS2:** Do not add CS:GO/CS2 props to CS 1.6 maps (`de_inferno` B Stone Fountain & Banana Car did not exist in CS 1.6; `cs_office` is upstairs above the snow courtyard/APC, not flat on `Z=0`). Preserve GoldSrc `FireBullets3` rules: `iPenetration=1` (pistols except Deagle, all SMGs) stops on hit 1; `ESaltMat::Metal` must not allow shooting through solid steel blocks.
- **UT99 vs. UT2004/UT3/UT4:** Mid-air **Wall Dodge** is UT2003/UT2004, not UT99. `DM-Morpheus` has 3 asymmetric staggered towers in a triangle at 3 different heights with global low gravity and zero rooftop jump pads — not 3 identical linear boxes with 6 bounce pads. `DM-Deck16][` has zero bounce pads.
- **Q3A v1.32:** `Q3CTF4` has zero solid flank bridges (floating vertical boost-ring pads) and no center Quad Damage; `Q3DM17` has no BFG10K; `Q3A` `fire_bfg` has no traveling tendrils; Railgun caps at `MAX_RAIL_HITS = 4`.

### D. Post-Edit Verification Handoff
After implementing map, weapon, material, or physics edits using this reference library, run the **`modarena-3d-qa`** skill (`.agents\skills\modarena-3d-qa\SKILL.md`) for an independent adversarial Blender, Unreal Engine, automated test, and real-gameplay QA pass.

## Expanding the Reference Library

Use the shared extractor script `D:\MA\ModReference\_tools\extract_map_frames.py` when adding new classic maps (e.g., `de_train`, `dm_turbine`, `ctf_coret`) or extra walkthrough angles:

```powershell
# 1. Search YouTube without downloading (ALWAYS include strict era qualifiers)
C:\Users\John\.local\bin\uv.exe run --with pillow D:\MA\ModReference\_tools\extract_map_frames.py search --query "CS 1.6 de_train wallbang spots" --limit 8

# 2. Extract curated 720p frames + contact sheets + sources.json (auto-cleans temp MP4)
C:\Users\John\.local\bin\uv.exe run --with pillow D:\MA\ModReference\_tools\extract_map_frames.py extract --url "https://www.youtube.com/watch?v=..." --out-dir "D:\MA\ModReference\03_ModernStrike_CS16\maps\de_train" --tag "wb1" --interval 6 --max-frames 28 --max-seconds 420

# 3. Rebuild contact sheets after deleting bad/flash/intro/wrong-game frames from frames\
C:\Users\John\.local\bin\uv.exe run --with pillow D:\MA\ModReference\_tools\extract_map_frames.py rebuild-sheets --map-dir "D:\MA\ModReference\03_ModernStrike_CS16\maps\de_train"

# 4. Verify all JPGs and JSONs are intact
C:\Users\John\.local\bin\uv.exe run --with pillow D:\MA\ModReference\_tools\extract_map_frames.py verify --root D:\MA\ModReference
```

Tooling & hygiene rules when expanding:
- **Never call bare `python`** on Windows (Windows Store stub) — always invoke via `C:\Users\John\.local\bin\uv.exe run --with pillow`.
- FFmpeg lives at `C:\Program Files\Virtual Desktop Streamer\ffmpeg.exe` (not on PATH; default inside `extract_map_frames.py`).
- Downloads are automatically serialized via `D:\MA\_yt_tmp\ytdlp.lock` using HLS (`m3u8`) streams `<=720p`. Do not bypass CAPTCHAs or bot-gates — pick another search result instead.
- Always include strict era qualifiers (`"Quake 3"` / `"Q3A"`, `"UT99"` / `"Unreal Tournament 1999"`, `"CS 1.6"`, `"Team Fortress Classic"` / `"TFC"` / `"Q3F"`) and visually inspect **every** new `contact_sheet_*.jpg` with `read_file`.
- Confirm `D:\MA\_yt_tmp\` has no leftover `.mp4` files after finishing.
