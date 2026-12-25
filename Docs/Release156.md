# ModArena v1.5.6 — Medina Dust II, Interactive Market Props & Nightshift 2Fort / Facing Worlds

ModArena **v1.5.6** transforms three flagship classic arenas into full **UE 5.9 Lumen & Nanite showpieces** while upgrading tactical wallbang ballistics, destructible street props, and team bot navigation:

- **Modern Strike · Dust II (Medina / Riad Overhaul):** Photorealistic Moroccan Medina architecture (`SM_SC_Riad` + Nanite `SM_SC_DustII`), 8 Poly Haven CC0 4-map PBR texture sets with custom parallax occlusion relief (`Relief.ush`), street weathering (`Wash.ush`), skylit Long Doors volumetric god-rays (`M_Riad_Dust`), **multi-layer timber wallbang ballistics** (`PassCover`), rotated tactical radar lanes, and **41 shootable, shattering & splitting street-market props** (`StreetMarket.cpp`).
- **Unreal Shooter · Facing Worlds (Nightshift & Rotating Orbital Sky):** Re-surveyed split-path rock ascent & tapered twin spires (`FacingWorlds.h`) tuned for a `7,620 cm` sniper sightline, four teleporter pairs, central flag-hall pillars, and a new **8192×4096 rotating planetary orbital sky (`T_SC_OrbitalSky` + `M_SC_Precession` + `Orbit.ush`)** precessing smoothly around the play axis on a 120-second cycle.
- **Squad Fortress · 2Fort (Nightshift Canal Fortress):** Full multi-level re-survey (`FortSurvey.py` → `Mods/Fortress/2Fort.map.json`) featuring a cyberpunk night-city skyline, level crossing bridge (`360 cm`), illuminated water canal (`M_SC_Brine` ripples at `0 cm`), twin entry halls (`448 cm`), exposed flank balconies, and elevated capture room (`850 cm`).

All **198 Skyline `.uasset` packages** (158 newly added + 4 upgraded) are 100% open-source (Blender 5.3 MIT + Poly Haven CC0), bringing the SHA-256 verified open-source art inventory to **1,177 packages across 19 groups** (`0` mismatches).

---

## Visual Evidence — Modern Strike: Dust II (Medina / Riad & Interactive Bazaar)

| Long Doors Barrel Vault & Timber Wallbang Leaves | Medina Street, String Lights & Weathered Plaster |
| :---: | :---: |
| ![Dust II Long Doors Vault](Art/Gallery/v156_dustii_longdoors.jpg) | ![Dust II Medina Street](Art/Gallery/v156_dustii_street.jpg) |
| Skylit stone vault, hanging lanterns, rolled kilim rugs, glazed ceramics & dual penetrable timber leaves | Sun-drenched street with string lights, top-down weathering (`Wash.ush`), awnings & slatted timber cover |

| Interactive Bazaar Cart, Woven Wool Rugs & Citrus | Star-Tile Gateway Arch & Double Timber Doors |
| :---: | :---: |
| ![Dust II Bazaar Cart](Art/Gallery/v156_dustii_bazaar.jpg) | ![Dust II Star-Tile Archway](Art/Gallery/v156_dustii_archway.jpg) |
| 4K woven wool carpets (`T_SC_Wool`), parasol handcart & shootable pottery/fruit that shatter & split | Carved Moroccan archway with parallax-relief ashlar masonry & penetrable timber door leaves |

| A-Site Scooter Cover & Hand-Painted Ceramics | Courtyard Mosaic Fountain & Cobblestone Ramp |
| :---: | :---: |
| ![Dust II Scooter & Ceramics](Art/Gallery/v156_dustii_scooter.jpg) | ![Dust II Courtyard Fountain](Art/Gallery/v156_dustii_fountain.jpg) |
| Red scooter body (metal ballistic profile), `A->` wayfinding, faience planters & loose fruit crates | Moroccan tile fountain, brass lanterns, weathered plaster & Poly Haven CC0 cobblestone relief |

---

## Visual Evidence — Nightshift: Facing Worlds & 2Fort

| Unreal Shooter — `FacingWorlds` Over Rotating Orbital Earth | `FacingWorlds` — Spire, Black-Hole Ring & Planetary Limb |
| :---: | :---: |
| ![FacingWorlds Orbital Earth](Art/Gallery/v156_facingworlds_planet.jpg) | ![FacingWorlds Horizon](Art/Gallery/v156_facingworlds_horizon.jpg) |
| Eleven surveyed convex rock sections, split dual-path ascent & tapered twin spires above `T_SC_OrbitalSky` | 7,620 cm sniper span framed against the black-hole photon ring and precessing planetary horizon |

| Squad Fortress — `2Fort` Night-City Canal Fortress | `2Fort` — Illuminated Brine Water Channel & Grates |
| :---: | :---: |
| ![2Fort Night-City Bridge](Art/Gallery/v156_2fort_bridge.jpg) | ![2Fort Water Canal](Art/Gallery/v156_2fort_canal.jpg) |
| Re-surveyed level crossing bridge (`360 cm`), twin fortified entries & neon skyline backdrop | Lower canal bed (`0 cm`) with `M_SC_Brine` ripples, under-bridge grates & directional route markers |

---

## Key Engineering & Gameplay Upgrades

### Modern Strike · Dust II Spec, Multi-Layer Wallbangs & Street Market
- **Multi-Layer Timber Wallbang Engine (`PassCover` in `SaltRun.cpp`, [DustIICover.md](Maps/DustIICover.md)):** Bullet penetration now defaults to **On** on Dust II (`bCisternPenetration=true`, host-toggleable via Gameplay switches). Shots trace through up to **4 stacked tagged wooden crates or door leaves** sharing one caliber depth budget (`0.45x` wood density, two `7 cm` crate skins, `20 cm` gate board capped at `40 cm` oblique travel), while solid brick/masonry (`SaltMat_Brick`) strictly blocks follow-through.
- **Overhead-Surveyed Tactical Layout & Radar (`SaltClassicMaps.cpp`):** Built to `13.5 cm/px` spec with `212 cm` A/B plant radii, elevation-aware bomb-site zone detection (`Abs(Feet.Z - Site.Z) < 180`), and rotated Dust II radar overlay drawing live route corridors.
- **Interactive Destructible Street Market (`StreetMarket.{h,cpp}`, `MarketLayout.inl`, 41 `SM_SC_Loose*` meshes):** Shoot ceramic pots and jugs to shatter them into 6 glazed clay sectors across 3 bands (`Kiln.py` / `T_SC_Faience`), split apples, oranges, lemons, and limes into halves (`T_SC_Peel`), and topple tea sets, tables, and baskets. Runs 100% client-side with zero server/collision cost and restocks automatically on round reset.
- **Photorealistic PBR Parallax Relief & Seam Stability:** Eight Poly Haven CC0 4-map texture sets (`Ashlar`, `Calcine`, `Cobbles`, `Indigo`, `Pavers`, `Planks`, `Rosewash`, `Terra` in `Tools/Skyline/Riad.json`), custom parallax height relief (`Relief.ush`), top-down street wear (`T_Riad_Street` + `Wash.ush`), Long Doors volumetric shafts (`M_Riad_Dust`), 4K woven wool carpets (`T_SC_Wool` / `T_SC_Wool_N`), and zero coplanar wall overlaps (`WallSeams.py`).

### Nightshift · 2Fort & Facing Worlds (`FORT-9`)
- **2Fort Complete Layout Rebuild (`FortSurvey.py` → `Mods/Fortress/2Fort.map.json`):** Re-authored multi-elevation fortress geometry with `0 cm` canal bed, `360 cm` level bridge, `448 cm` entry floor, `850 cm` upper capture room with dual exposed flanks, upgraded `SM_SC_2Fort` Nanite shell (`6.1 MB`), and custom `Keel`, `Ceramica`, `Brine`, and `Rainstone` finishes.
- **Facing Worlds Split Ascent & Precessing Orbital Sky (`FacingWorlds.h`, `OrbitalSky.py`, `Orbit.ush`):** Eleven convex ground segments with split rock paths, tapered towers, central flag-hall pillars, four teleporter pairs, `Regolith` / `Talus` stonework, and `M_SC_Precession` rolling the `8192×4096` planetary orbital sky around the play axis every 120 seconds.
- **Team Bots, Objectives & Lobby Polish:** Improved CTF/TDM route-graph traversal, forced canal/void respawn recovery (`ArenaTeamBots.cpp`, `ArenaObjectives.cpp`, `Fortress.cpp`, `TestTeamBots.ps1`), lobby switch propagation (`LobbySwitches()` in `ArenaLobby.cpp`), and weapon gear refinements (`ArenaGear.cpp`, `ArenaGearArt.cpp`).

---

## Verification & Release Checksums

- **Automated Tests:** **`106 / 106`** Editor-context automation tests passing — including `ModArena.Maps.Cistern` (full Dust II route sweeps, 12 spawns, door gaps, multi-layer timber wallbangs & brick backing), `ModArena.Maps.Market` (interactive prop impacts & round reset), `ModArena.Maps.Exchange` (all dressed maps + 30 aimed ballistic jump-pad routes), `ModArena.Maps.Camera`, and all `ModArena.154.*` suites.
- **Visual Camera Tours (`ModArena.Maps.Camera`):** **`28 / 28`** 1280×720 offscreen renders passed across `-NightTour` (`2Fort` + `FacingWorlds`), `-MedinaTour` (`DustII` street, Long Doors & shader checks), and `-GardenTour` (`DustII` gardens, bazaar, scooters & fountain).
- **100% Open-Source Art Inventory:** `Tools/TestArtInventory.ps1 -CheckSources` verified **`1,177 / 1,177` packages across 19 groups** (`0` mismatches, zero proprietary assets).
- **Windows Shipping Cook Guard:** `Tools/PackageWindows.ps1` statically verifies all 198 `Foundry/Skyline` assets are cooked into the Shipping pak/utoc manifest.
- **Docker / Unraid Dedicated Server:** `modarena-server:1.5.6` (`linux/amd64`, single `7777/udp` port, `NETWORK_VERSION=61469031`) smoke-tested live on `MODE=SALTRUN ARENA=DustII GOAL=13` (`healthy` on UDP `7777`, engine init `2.31s`, visual Medina/Riad & loose street props automatically skipped on server).

| Artifact | Size | SHA-256 |
| :--- | :---: | :--- |
| `ModArena-Windows.zip` | 1,922 MiB | `f28c2228772ce27be9b29dbd94f76e875769100c97a0428d47bf9282cc29c8b3` |
| `modarena-server-linux-amd64.tar.gz` | 583 MiB | `2b117546c65d5bca4b3ba7012213c90c6bba7fccc172e5baab02f217584d6dac` |
