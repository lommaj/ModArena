# ModArena v1.5.4 — The Complete Classic Mod Expansion

ModArena **v1.5.4** ships all **12 Mod Roadmap milestones (`#363`–`#374`)** across every core mode and total conversion — adding **14 iconic classic arena, tactical, and fortress maps**, **3 new 100% open-source Blender 5.3 PBR weapons** (bringing the verified open-source armory to **47 weapons** / **979 SHA-256 verified packages**), **6 new playlists**, and authentic late-90s gameplay mechanics from Quake III Arena, Unreal Tournament '99, Counter-Strike 1.6, and Quake III Fortress / TFC.

---

## Visual Evidence — New Open-Source PBR Weapons (UE 5.9 Studio Captures)

All 3 new weapons were modeled in Blender 5.3 via the open-source Atelier pipeline, calibrated to `< 0.12 cm` muzzle tolerance (`ModArena.Gear.AllMuzzles` + `ModArena.Salt.Muzzle`), and verified in `Docs/Art/Armory.csv`:

| Base Arena — BFG10K (`SM_BFG10K`) | Modern Strike — M4A1-S (`SM_M4A1S`) | Modern Strike — Desert Eagle (`SM_Deagle`) |
| :---: | :---: | :---: |
| ![BFG10K](Art/Gallery/q3_bfg10k.jpg) | ![M4A1-S](Art/Gallery/cs_m4a1s.jpg) | ![Desert Eagle](Art/Gallery/cs_deagle.jpg) |
| Slot 10 super-weapon: copper windings, emerald plasma core, splash orb + 320 cm LOS plasma tendrils | Defenders-only `$2,900` carbine: long baffled QD suppressor (`RMB` toggle), radar stealth, detachable mag | `$700` `.50 AE` hand cannon: brushed-steel triangular barrel shroud, `140` headshot, heavy wallbangs, flush pistol mag |

---

## Visual Evidence — New Classic Maps (Live UE 5.9 Captures)

| Base Arena — `LongestYard` (Q3DM17) | Unreal Shooter — `FacingWorlds` (CTF-Face) |
| :---: | :---: |
| ![Longest Yard](Art/Gallery/map_154_longestyard.jpg) | ![Facing Worlds](Art/Gallery/map_154_facingworlds.jpg) |
| Floating space-void bounce-pad platforms, central Rail island, BFG pad & void hazard | Twin red/blue asteroid sniper spires, central land bridge, tower teleporters & starfield |

| Modern Strike — `DustII` (`de_dust2`) | Squad Fortress — `Dustbowl` (3-Stage Attack/Defend) |
| :---: | :---: |
| ![Dust II](Art/Gallery/map_154_dustii.jpg) | ![Dustbowl](Art/Gallery/map_154_dustbowl.jpg) |
| Long A ramp, Catwalk, elevated A-Site, wallbangable green Wood Mid/B Doors & impenetrable Brick outer walls | 3-stage desert canyon fortress (`Gully` → `Minehouse` → `Silo`) for Attack/Defend (`MODE=RELAY_AD`) |

---

## Highlights by Mod

### Base Arena (`#363`, `#364`, `#365`)
- **3 Iconic Classic Maps:** `LongestYard` (Q3DM17 floating space void + bounce pads + Rail/BFG islands), `CampingGrounds` (Q3DM6 3-tier duel arena with bridge-to-rail jump & teleporter), and `SpaceCTF` (Q3CTF4 twin void islands + mid Quad/BFG platform).
- **2 New Competitive Modes:** **`1v1 Duel` (`DUEL`)** with 2-player active cap, spectator queue & 10-minute timer, and **`Clan Arena` (`CLANARENA`)** with round-based elimination, full arsenal, 200 HP / 100 armor spawns, zero self-damage, and no world pickups.
- **BFG10K Super-Weapon (Slot 10):** New Blender 5.3 PBR [`SM_BFG10K`](Art/Gallery/q3_bfg10k.jpg) launching emerald plasma orbs with `320 cm` line-of-sight plasma tendrils.
- **Teleporters, Hazards & Powerups:** Momentum-preserving teleporter portals with telefragging, void/acid hazard zones, and timed **Regeneration**, **Invisibility**, and **Battle Suit** (50% splash + hazard immunity) pickups.
- **Defrag CGaz HUD & Custom Crosshairs:** Optional Quake III Defrag strafe-angle alignment bar (`u/s` speedometer) plus 5 crosshair styles (`Cross`, `Dot`, `Circle+Dot`, `T-Cross`, `Chevron`) and 5 colors in Settings.

### Unreal Shooter (`Circuit`) (`#366`, `#367`, `#368`)
- **3 Iconic UT99 Maps:** `Deck16` (acid slime pit, multi-tier catwalks, Redeemer alcove), `FacingWorlds` (twin asteroid sniper spires + tower teleporters), and `Morpheus` (three low-gravity skyscraper rooftops + launch pads).
- **UT99 Double-Tap Dodging & Wall Dodge:** Client-predicted, server-validated double-tap `W/A/S/D` ground dodges and mid-air wall dodges.
- **Unreal CTF & Unreal Domination (`DOM`):** Full Circuit CTF (Translocator automatically drops carried flags!) plus 3-point Domination (`A`, `B`, `C`) with world beacons and bot AI.
- **Guided Redeemer & Shoot-Down Intercept:** Pilotable fly-by-wire Redeemer camera (`RMB` launch, `LMB` early detonation) that opponents can shoot down mid-flight (`REDEEMER INTERCEPT`).
- **Dual Enforcers & UT99 Multi-Kill Announcer:** Eliminated players drop spinning Enforcers for `0.55x` akimbo dual-wielding, paired with full UT99 multi-kill (`DOUBLE` → `MULTI` → `MEGA` → `ULTRA` → `MONSTER KILL`) and spree (`KILLING SPREE` → `GODLIKE`) escalation.

### Modern Strike (`SaltRun`) (`#369`, `#370`, `#371`)
- **4 Counter-Strike Tactical Maps + Material-Calibrated Wallbangs:** `DustII`, `Inferno`, `Nuke` (stacked Upper A directly over Lower B), and `Office` (snow courtyard + corporate interior) built to tactical CS spec with explicit ballistic surface tagging — **solid Brick / masonry (`SaltMat_Brick`) is strictly impenetrable**, while **Wood (`0.45x`)**, **Drywall/Plaster (`0.55x`)**, **Sheet Metal (`0.85x`)**, and **thin Sandstone (`1.10x`)** permit calibrated wallbangs scaled by weapon caliber and exit thickness.
- **3 New Arsenal Additions:** Defender-only **[`M4A1-S`](Art/Gallery/cs_m4a1s.jpg)** (`$2,900`, toggleable `RMB` suppressor with radar stealth), **[`Desert Eagle .50 AE`](Art/Gallery/cs_deagle.jpg)** (`$700`, `140` headshot, high penetration), and **Molotov** (`$400`, 7s area-denial fire extinguished on contact by Smoke grenades).
- **Tactical Gunplay & Movement:** Deterministic recoil spray patterns + velocity/airborne/crouch inaccuracy bloom, **`Shift` silent walk**, and **`Ctrl` crouch**.
- **Hostage Rescue (`Office`), Tactical Minimap Radar, MR12 Halftime & Teammate Spectating:** 2 hostages with `[E]` carry + CT courtyard rescue zone, top-left radar with smoke occlusion, MR6/MR12 halftime side swap + `$800` reset, and `LMB`/`RMB`/`Space` 1P/3P teammate spectating.

### Squad Fortress (`Relay`) (`#372`, `#373`, `#374`)
- **4 Classic Fortress Maps + Attack/Defend (`AD`):** `2Fort`, `Well`, `Badlands` (CTF) and 3-stage `Dustbowl` (`AD` sequential Control Points: `Gully`, `Minehouse`, `Silo`) authored as validated JSON maps under `Mods/Fortress/`.
- **Engineer Buildables:** `200` Metal pool, `Z/X/V/N` deployment of **Sentry Guns** (Wrench-upgradeable `Lv1 → Lv2 twin rotary → Lv3 quad rockets`), **Dispensers** (team heal + metal refill), and linked **Entrance/Exit Teleporters** (with telefragging).
- **Spy Disguise (`Z`) & Feign Death (`X`):** Replicated enemy team outfit swap (fools Sentries, breaks on attack), Feign Death collapse, and Tranquilizer movement slow.
- **Demoman Remote Sticky Detpipes (`RMB` / `Z`):** Stick up to 8 remote-detonated sticky traps for doorway ambushes and sticky-jumping.
- **Medic Contagion, 4s Primeable Class Grenades (`G` Hold) & Shared Shotgun (`Q`):** Spreading enemy bio-infection cured by Medic heals, authentic 4-second primeable Conc (handheld Conc-Jumping!), MIRV, EMP (`180` building damage), Napalm & Frag grenades, plus shared backup Shotgun sidearm.

---

## Verification & Release Checksums

- **Automated Tests:** `133 / 133` automation tests passing (`101/101` Editor-context + `32/32` Game/Client-context including `ModArena.154.{BaseArena,UnrealShooter,ModernStrike,SquadFortress}`, `ModArena.Gear.AllMuzzles`, `ModArena.Salt.Muzzle`, `ModArena.Gear.ActionAudio` [96 unique clips], and `ModArena.Salt.GrenadeAuthority`).
- **100% Open-Source Art Inventory:** `Tools/TestArtInventory.ps1 -CheckSources` verified **`979 / 979` packages** with `0` mismatches and zero proprietary assets.
- **Docker / Unraid Dedicated Server:** `modarena-server:1.5.4` (`linux/amd64`, single `7777/udp` port, `NETWORK_VERSION=61469031`) smoke-tested live on `MODE=RELAY_AD ARENA=Dustbowl` (`healthy` on UDP `7777` in `0.62s`).

| Artifact | Size | SHA-256 |
| :--- | :---: | :--- |
| `ModArena-Windows.zip` | 1,486 MiB | `adaa2d73ce6b7140ba1759297aa9ab057473d64587047b366bf6d72f84306095` |
| `modarena-server-linux-amd64.tar.gz` | 525 MiB | `d7060abfb8a64ac9a1d75d96a722f3d4e9d0a1a8ff8d4f16338eeebd8fa90e78` |
