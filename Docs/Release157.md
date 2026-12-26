# ModArena v1.5.7 — Classic Mod Parity, 9-Class Squad Fortress & Skyline PBR

ModArena **v1.5.7** ships three major waves of classic-mod parity, AAA 3D asset rebuilds, and UE 5.9 Nanite/PBR architectural overhauls across **Unreal Shooter**, **Modern Strike**, and **Squad Fortress**:

- **9-Class Squad Fortress & Engineer Workshop (`FORT-9`, `FORGE-7`, `FORGE-8`):** Complete 9-class loadout/kit overhaul (`SM_Crew_*` equipment incl. updated `SM_Crew_EngineerPack` Bronze holster w/ Copper strap & Nickel trim), Demoman `Detpack` (5/20/50s + Scout disarm + destructible grates), Engineer Workshop (`SM_Rig_*` Lv1–Lv3 Sentry, Dispenser, Teleporter), and active Mender pulse/status-cure parity.
- **Classic Map Rebuilds & Blender 5.3 Skyline PBR Shells:** Full P0/P1 layout rebuilds across **TFC** (`Well`, `Badlands`, 3-stage `Dustbowl`, Nightshift `2Fort`), **UT99 / Q3A** (`Morpheus`, `SpaceCTF`, `Deck16`, `LongestYard`, `CampingGrounds`, `FacingWorlds`), and **CS 1.6 Modern Strike** (`Inferno`, `Nuke`, `Office` w/ BearCat SWAT APC & windowed winter skyline, `Dust II`). Fixed the `Skyline.cpp:272` `HealthItem` null-guard bug so all Wave-3 Blender PBR shells render unoccluded, rebuilt `SM_SC_Launch` (zero Z-fighting), added desert bounce fill lighting (`Badlands` `black%` `33.1% → 7.8%`, `Well` `29.7% → 17.4%`, `2Fort` `26.2% → 17.0%`), and grounded `Dustbowl`'s elevated midground deck on 4 `Iron`/`Zinc` footings.
- **CS 1.6 `SaltProps157`, Hero Weapons & Niagara VFX:** 2K PBR tactical props (`HE`, `Smoke`, `Flash`, Fresnel green-glass `Molotov`, `C4` w/ `00:35` LCD, `DefuseKit`), 6 rebuilt hero weapons (`cs_knot` `0.007 cm` muzzle error, `q3f_wrench`, `ut99_bloom`, `q3_prism`, `q3_lance`, `q3_bfg10k`), wallbang calibration, `REACT-2..5` + `REACT-14` living hit reactions, and pooled Niagara muzzle/tracer/relay VFX.

All **1,299 art packages across 19 groups** are SHA-256 verified open-source (`Tools/TestArtInventory.ps1 -CheckSources` → `0` issues).

---

## Visual Highlights (UE5 D3D12 — Wave 1–3)

- **Highlight Reel (`1.83 MB`, `21.3s`, H.264 720p `+faststart`):** [ModArena_v1.5.7_Wave1_3_Highlights.mp4](https://github.com/lommaj/ModArena/releases/download/v1.5.7/ModArena_v1.5.7_Wave1_3_Highlights.mp4)

| Hero Weapons (Wave 1–2) | Squad Fortress Crew & EngineerPack (Wave 3 R2) |
| :---: | :---: |
| ![Hero Weapons](https://github.com/lommaj/ModArena/releases/download/v1.5.7/01_HeroWeapons_UE5.png) | ![Relay Crew](https://github.com/lommaj/ModArena/releases/download/v1.5.7/02_RelayCrew_Decals_UE5.png) |

| Engineer Workshop on 2Fort | Classic Space Maps (Morpheus, Face, SpaceCTF) |
| :---: | :---: |
| ![Relay Workshop](https://github.com/lommaj/ModArena/releases/download/v1.5.7/03_RelayWorkshop_UE5.png) | ![Classic Space Maps](https://github.com/lommaj/ModArena/releases/download/v1.5.7/04_ClassicMaps_Space_UE5.png) |

| Classic Fortress Maps (2Fort, Well, Badlands, Dustbowl) | CS 1.6 Modern Strike Props (`SaltProps157`) |
| :---: | :---: |
| ![Desert Fortress Maps](https://github.com/lommaj/ModArena/releases/download/v1.5.7/05_ClassicMaps_Desert_UE5.png) | ![Salt Props](https://github.com/lommaj/ModArena/releases/download/v1.5.7/06_SaltProps_UE5.png) |

| Classic Arena P1 (`SM_SC_Launch`, LongestYard, SpaceCTF, Morpheus) | CS 1.6 Modern Strike P1 (`Dust II`, `Inferno`, `Nuke`, `Office`) |
| :---: | :---: |
| ![Arena P1 Maps](https://github.com/lommaj/ModArena/releases/download/v1.5.7/07_ClassicMaps_ArenaP1_UE5.png) | ![Salt P1 Maps](https://github.com/lommaj/ModArena/releases/download/v1.5.7/08_ClassicMaps_SaltP1_UE5.png) |

---

## Known Polish Notes Queued for v1.5.8

Independent adversarial UE5 D3D12 visual QA returned **`PASS_WITH_NOTES` (`0 critical`, `0 high`, `3 medium`, `7 cosmetic`)**. Two map shots were intentionally held out of release highlights pending shared concrete texture work in v1.5.8:

- `CampingGrounds` & `Deck16`: repeating `Rainstone` concrete wall motif (plus floor mottling on `Inferno`, `Nuke`, and `Deck16`).
- `Office`: BearCat APC tire rubber/rim albedo contrast, snow micro-detail, and two minor curved plinth arcs behind the back wall.
- `Nuke` / `Inferno` / `Deck16` / `Molotov`: minor strata band dithering, single stucco inset, acid vat ripple shader upgrade, and deeper translucent amber fuel shader.

---

## Verification & Release Checksums

- **Art Inventory:** `Tools/TestArtInventory.ps1 -CheckSources` — **`1,299 / 1,299` packages across 19 groups (`0` issues)**.
- **Automated Tests:** Wave 3 full baseline **`28 / 28` C++ automation** (`23` Editor + `5` Client), **`11 / 11` PowerShell suites** (`TestGearProjection` `7,056/7,056`, `TestSaltShop`, `TestSaltTransfers` `18/18` checkpoints, `TestGear -Circuit`, `TestWorkshop`, `TestRelayRoles -Engineer -Jitter`, `TestRelayCrew`, `TestReactionNet`, `TestFortress -SelfTest`, `TestTeamBots`), plus `BuildLab.ps1 -Test` (`LAB test complete` at `ProjectVersion=1.5.7`).
- **Windows Shipping Cook Guard:** `Tools/PackageWindows.ps1` statically verified all runtime folders cooked into `ModArena-Windows.zip`, including `Foundry/Skyline`, `Pickups/Salt/Props`, `Pickups/Relay/Crew`, and `Pickups/Relay/Workshop` (`56 / 56` archive SHA-256 hashes verified).
- **Docker / Unraid Dedicated Server:** `modarena-server:1.5.7` (`linux/amd64`, single `7777/udp` port, `NETWORK_VERSION=61469031`) smoke-tested live on `MODE=SALTRUN ARENA=Office GOAL=13 BOT_SLOTS=2` (`healthy`, `22.5s`, engine init `2.18s`).

| Artifact | Size | SHA-256 |
| :--- | :---: | :--- |
| `ModArena-Windows.zip` | 2,162.3 MiB | `6069ed422dfeaaf4512d0f69f4982fb023289aff4fd18ddcc20829edc9d2f542` |
| `modarena-server-linux-amd64.tar.gz` | 618.5 MiB | `cc8f1c07e97c1653167418f29c382abae4773bced30b1f08c39fefdbbb3e5cd4` |
