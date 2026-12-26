# Base Arena — Quake III Arena Inspired

![Base Arena — Live Combat in Foundry](../Art/Gallery/banner_base_arena.jpg)

> **Launch in-game:** Press **`Enter`** on Play (or **Customize match** → `DM`, `TDM`, `CTF`, `Instagib`, `Freeze Tag`, `InstaFreeze`, `InstaFreeze CTF`).  
> **Quick reference:** [Arena & Surge Rules](../Rules/ArenaAndSurge.md) · [Freeze & Rail Rules](../Rules/FreezeAndRail.md) · [Weapon Forge Pipeline](../Art/WeaponForge151.md)

Base Arena is ModArena's classic fast-paced arena shooter mode — Quake III-style air acceleration, strafe-jumping, rocket-jumping, item pickups, powerups (Quad Damage, Haste, Megahealth), Quake III `g_combat.c` knockback with friction pause, and instant-switch 9-slot gunplay.

---

## Weapon Roster & Render Inspection

Click any weapon render to inspect the full-resolution image (or press **`F8`** on the local Play screen to orbit the live 3D mesh in-engine).

| Slot | Display Name | Internal ID / Mesh | Q3A Inspiration | Status | Mechanics & Notes | Live Render | Concept Art |
| :---: | :--- | :--- | :--- | :---: | :--- | :---: | :---: |
| `1` | **Carbine** | `Pulse` (`SM_Pulse158`) | Machine Gun (Starter) | **Implemented** | Hitscan starter, `100 ms` cadence, `10` dmg, unlimited ammo, 2H `SK_Glove_L` | [![Pulse](../Art/Gallery/q3_pulse.jpg)](../Art/Gallery/q3_pulse.jpg) | [Concept](../Art/Gallery/concept_q3_pulse.jpg) |
| `2` | **Shotgun** | `Tide` (`SM_Tide`) | Shotgun | **Implemented** | 11-pellet 2D circular cone, `950 ms` cadence, heavy close-range knockback | [![Tide](../Art/Gallery/q3_tide.jpg)](../Art/Gallery/q3_tide.jpg) | [Concept](../Art/Gallery/concept_q3_tide.jpg) |
| `3` | **Machine Gun** | `Nova` (`SM_Nova`) | Chaingun / Heavy MG | **Implemented** | Rapid `75 ms` rotary fire, `12` dmg, `80` max ammo, spin-up recoil | [![Nova](../Art/Gallery/q3_nova.jpg)](../Art/Gallery/q3_nova.jpg) | [Concept](../Art/Gallery/concept_q3_nova.jpg) |
| `4` | **Gauntlet** | `Flux` (`SM_Flux158`) | Gauntlet | **Implemented** | `90°` forward melee sweep (`220 cm`), `55` dmg, `360 ms` cadence, melee-no-flash | [![Flux](../Art/Gallery/q3_flux.jpg)](../Art/Gallery/q3_flux.jpg) | [Concept](../Art/Gallery/concept_q3_flux.jpg) |
| `5` | **Grenade Launcher** | `Comet` (`SM_Comet158`) | Grenade Launcher | **Implemented** | Bouncing lobbed arc projectile, splash radius, self-blast jump, explosive gibs | [![Comet](../Art/Gallery/q3_comet.jpg)](../Art/Gallery/q3_comet.jpg) | [Concept](../Art/Gallery/concept_q3_comet.jpg) |
| `6` | **Rocket Launcher** | `Vortex` (`SM_Vortex158`) | Rocket Launcher | **Implemented** | Straight splash rocket, rocket-jumping (`OwnerBlast`), explosive gib shatter | [![Vortex](../Art/Gallery/q3_vortex.jpg)](../Art/Gallery/q3_vortex.jpg) | [Concept](../Art/Gallery/concept_q3_vortex.jpg) |
| `7` | **Lightning Gun** | `Arc` (`SM_Arc158`) | Lightning Gun | **Implemented** | Continuous `50 ms` sustained electric beam (`1966 cm`), shaft knockback | [![Arc](../Art/Gallery/q3_arc.jpg)](../Art/Gallery/q3_arc.jpg) | [Concept](../Art/Gallery/concept_q3_arc.jpg) |
| `8` | **Railgun** | `Prism` (`SM_Prism158`) | Railgun | **Implemented** | Reimagined Q3A railgun, `1450 ms` recharge, dual-helix slug trail, penetration switch, shatter gibs | [![Prism](../Art/Gallery/q3_prism.jpg)](../Art/Gallery/q3_prism.jpg) | [Concept](../Art/Gallery/concept_q3_prism.jpg) |
| `9` | **Plasma Cannon** | `Eclipse` (`SM_Eclipse158`) | Plasma Gun | **Implemented** | Rapid `105 ms` energy bolts, wall climb/splash control | [![Eclipse](../Art/Gallery/q3_eclipse.jpg)](../Art/Gallery/q3_eclipse.jpg) | [Concept](../Art/Gallery/concept_q3_eclipse.jpg) |
| `—` | **Instagib Railgun** | `Lance` (`SM_LanceSleeve`) | Instagib Railgun | **Implemented** | `670 ms` one-hit shatter rail for `Instagib` | [Earlier model](../Art/Gallery/q3_lance.jpg) | *Railgun family* |
| `—` | **InstaFreeze Railgun** | `Glacier` (`SM_Glacier158`) | Instagib Railgun | **Model in review** | `670 ms` freeze rail for `InstaFreeze` and `InstaFreeze CTF` | — | *Railgun family* |
| `—` | **Freeze Rifle** | `Rime` (`SM_Rime`) | Freeze Tag Rifle | **Implemented** | Cryo rifle for `Freeze Tag` (encases opponents in shatterable ice) | [![Rime](../Art/Gallery/q3_rime.jpg)](../Art/Gallery/q3_rime.jpg) | *Railgun family* |
| `—` | **Surge Rifle** | `Surge` (`SM_Surge`) | Mobility Rifle (`Surge`) | **Implemented** | High-mobility scoring-ring rifle on `Conduit` | [![Surge](../Art/Gallery/q3_surge.jpg)](../Art/Gallery/q3_surge.jpg) | *Railgun family* |
| `10` | **BFG10K** | `BFG10K` (`SM_BFG10K`) | BFG10K | **Implemented** | Rapid `200 ms` emerald plasma bolts + `320 cm` LOS plasma tendrils, dedicated slot 10 / super-weapon pickup | [![BFG10K](../Art/Gallery/q3_bfg10k.jpg)](../Art/Gallery/q3_bfg10k.jpg) | *Atelier PBR* |
| `—` | **Nailgun / Prox Launcher** | *Planned* | Team Arena Expansion | **Missing** | Q3: Team Arena expansion weapons (Nailgun, Proximity Mine Launcher, Chaingun belt) | — | — |

---

## Maps — Recreated vs. Classic Wishlist

| Map Name | Inspiration / Style | Status | Modes Supported | Notes |
| :--- | :--- | :---: | :--- | :--- |
| **Foundry** | Classic symmetrical arena reference (Q3DM-style) | **Implemented** | DM, TDM, CTF, Instagib, Freeze, InstaFreeze, InstaFreeze CTF | Original movement, jump-pad, pickup, and combat benchmark arena |
| **Pump House** | Industrial indoor turbine hall (`Q3DM6`-style multi-level control) | **Implemented** | DM, TDM, Instagib, Freeze, InstaFreeze | Turbine aisle, covered service lanes, stairs, upper catwalk loop ([Map Guide](../Maps/PumpHouse.md)) |
| **Spillway** | Outdoor quarry & channel (`Q3DM7`/`Q3Tourney`-style sightlines) | **Implemented** | DM, TDM, Instagib, Freeze, InstaFreeze | Quarry ridge, water channel, covered culvert, overhead crossing ([Map Guide](../Maps/Spillway.md)) |
| **Orbital** | Space void / jump-pad platforms (`Q3DM17` Longest Yard spirit) | **Implemented** | DM, TDM, Instagib, Freeze, InstaFreeze | Low-gravity / space jump-pad verticality, rail sightlines |
| **Sunlock** | Symmetrical dual-base CTF fortress | **Implemented** | CTF, InstaFreeze CTF | Two opposing flag yards, central mid bridge, flank corridors |
| **Cableworks** | Industrial dual-base CTF arena | **Implemented** | CTF, InstaFreeze CTF | Multi-route flag capture layout |
| **Conduit** | Ring-control mobility arena (`Surge` mod) | **Implemented** | Surge | Enclosed circuit with violet launch pads and central 3x lime scoring ring |
| **The Longest Yard (`Q3DM17`)** | Iconic 1:1 open space void bounce-pad duel | **Implemented** | DM, TDM, Duel, Clan Arena, Instagib | Dedicated floating-platform arena + central Rail island + void hazard + BFG bounce-pad (`LongestYard`) |
| **The Camping Grounds (`Q3DM6`)** | Iconic 1v1 / TDM tournament layout (Mega/Red/Rail pillars) | **Implemented** | DM, TDM, Duel, Clan Arena, Instagib | 3-tier competitive duel map with bridge-to-rail jump, teleporter & powerup loop (`CampingGrounds`) |
| **Pro-Q3Tourney4 (`Vertical Vengeance`)** | Tight vertical 1v1 duel shaft | **Missing** | 1v1 Duel | Fast vertical teleporter + rail/RL control arena |
| **Q3CTF4 (`Space CTF`)** | Floating twin-island space CTF | **Implemented** | CTF, InstaFreeze CTF, Circuit CTF | Twin space islands + mid Quad/BFG island + bounce pads & void hazard (`SpaceCTF`) |
| **Blood Run (`ZTN3Tourney1`)** | Competitive tournament duel classic | **Missing** | 1v1 Duel | Tight audio-cue corridors and Mega/RA timing loop |

---

## Features — Implemented vs. Missing

| Category | Feature | Status | Details |
| :--- | :--- | :---: | :--- |
| **Movement** | Quake III air acceleration, strafe-jumping & bunny-hop chaining | **Implemented** | `UArenaMovement::Accelerate` with 820 cm/s base run & sub-stepped ground drag |
| **Movement** | Rocket jumping, double jump, low gravity & offhand grapple | **Implemented** | Toggleable via Gameplay Switches (`G` menu / `?Switches=0..31`) |
| **Combat Physics** | Quake III `g_combat.c` knockback + friction pause (`PMF_TIME_KNOCKBACK`) | **Implemented** | Shipped in v1.5.2 across all Arena modes & snapshot bots |
| **Combat Physics** | Readable living hit reactions, headshots, active ragdoll bracing & gore | **Implemented** | Shared across all modes; 4 gore presets + 4-second interactive aftermath |
| **Modes** | DM, TDM, CTF, Instagib, Freeze Tag, InstaFreeze, InstaFreeze CTF | **Implemented** | Full round timers, overtime, announcer medals (`FIRST BLOOD`, `DOUBLE KILL`, `UNSTOPPABLE`) |
| **Powerups** | Quad Damage, Haste, Overheal decay, Armor pickups | **Implemented** | Replicated timers + visual/audio cues |
| **Multiplayer** | Authoritative server, lag-comp hitscan rewind, listen & Docker hosting | **Implemented** | Single `7777/udp` Docker container + LAN discovery + rematch voting |
| **Modes** | **1v1 Tournament Duel (Queue + Spectator + Match Timer)** | **Implemented** | `DUEL` playlist with 2-player active cap, spectator queue & 10-minute match timer |
| **Modes** | **Clan Arena (Round-based All-Weapons, No Self-Damage)** | **Implemented** | `CLANARENA` playlist: full arsenal, 200 HP / 100 armor spawn, zero self-damage, no world pickups |
| **Powerups** | **Regeneration, Invisibility & Battle Suit** | **Implemented** | Timed Regen (+15 HP/s), Invisibility stealth, and Battle Suit (50% splash/hazard immunity) alongside Quad, Haste & Megahealth |
| **Items** | **Teleporters & Telefragging + Hazard Zones** | **Implemented** | Dedicated teleporter portals with exit-velocity momentum & telefrag kills + void/acid hazards |
| **Weapons** | **Dedicated BFG10K Weapon & Projectile Logic** | **Implemented** | Slot 10 super-weapon (`SM_BFG10K`) with splash plasma orb + `320 cm` LOS plasma tendrils |
| **HUD / Polish** | **CGaz / Strafe-Jump Speedometer HUD Helper & Custom Crosshairs** | **Implemented** | Defrag CGaz strafe-angle alignment bar (`u/s` readout) + 5 crosshair styles & 5 colors in Settings |
