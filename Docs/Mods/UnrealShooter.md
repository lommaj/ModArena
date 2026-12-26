# Unreal Shooter (`Circuit`) — Unreal Tournament '99 Inspired

![Unreal Shooter — Live Pump House Flak & Shock Combat](../Art/Gallery/hero_pumphouse_combat.jpg)

> **Launch in-game:** Press **`M`** → select **Unreal Shooter** → **Play now** (or Docker `MODE=CIRCUIT ARENA=PumpHouse`).  
> **Quick reference:** [Circuit Design Doc](../Circuit.md) · [Unreal Shooter Rules](../Rules/UnrealShooter.md) · [Weapon Forge Pipeline](../Art/WeaponForge151.md)

Unreal Shooter (`Circuit`) brings back the crunchy, over-the-top alternate-fire arsenal of **Unreal Tournament '99**: all **12 weapons** with distinct primary and secondary fire modes, incandescent bouncing Flak Cannon shrapnel that tears targets apart up close, ASMD Shock Rifle combos, Eightball multi-rocket barrages, Impact Hammer melee launches, and capsule-validated Translocator teleportation.

---

## Weapon Roster & Render Inspection

Click any weapon render to inspect the full-resolution image (or press **`F8`** on the local Play screen to orbit all 12 live 3D meshes in-engine).

| Slot | Display Name | Internal ID / Mesh | UT99 Inspiration | Status | Primary / Alternate Fire & Notes | Live Render | Concept Art |
| :---: | :--- | :--- | :--- | :---: | :--- | :---: | :---: |
| `1` | **Enforcer** | `Duet` (`SM_Duet158`) | Enforcer | **Implemented** | Accurate single shot / faster gangster-tilted rapid alt-fire | [![Duet](../Art/Gallery/ut99_duet.jpg)](../Art/Gallery/ut99_duet.jpg) | [Concept](../Art/Gallery/concept_ut99_duet.jpg) |
| `2` | **Ripper** | `Loop` (`SM_Loop`) | Ripper | **Implemented** | Ricocheting razor discs (decapitation headshots) / explosive alt disc | [![Loop](../Art/Gallery/ut99_loop.jpg)](../Art/Gallery/ut99_loop.jpg) | [Concept](../Art/Gallery/concept_ut99_loop.jpg) |
| `3` | **GES Bio-Rifle** | `Vault` (`SM_Vault158`) | GES Bio-Rifle | **Implemented** | Rapid toxic gel blobs / charged massive cluster glob alt-fire | [![Vault](../Art/Gallery/ut99_vault.jpg)](../Art/Gallery/ut99_vault.jpg) | [Concept](../Art/Gallery/concept_ut99_vault.jpg) |
| `4` | **Pulse Gun** | `Chorus` (`SM_Chorus158`) | Pulse Gun | **Implemented** | Rapid plasma projectiles / sustained close-range plasma link beam | [![Chorus](../Art/Gallery/ut99_chorus.jpg)](../Art/Gallery/ut99_chorus.jpg) | [Concept](../Art/Gallery/concept_ut99_chorus.jpg) |
| `5` | **Sniper Rifle** | `Needle` (`SM_Needle`) | Sniper Rifle | **Implemented** | High-caliber hitscan headshots / variable optical zoom scope | [![Needle](../Art/Gallery/ut99_needle.jpg)](../Art/Gallery/ut99_needle.jpg) | [Concept](../Art/Gallery/concept_ut99_needle.jpg) |
| `6` | **Shock Rifle** | `Nexus` (`SM_Nexus`) | ASMD Shock Rifle | **Implemented** | Instant violet shock beam / slow shock core orb + **Shock Combo detonation** | [![Nexus](../Art/Gallery/ut99_nexus.jpg)](../Art/Gallery/ut99_nexus.jpg) | [Concept](../Art/Gallery/concept_ut99_nexus.jpg) |
| `7` | **Flak Cannon** | `Bloom` (`SM_Bloom`) | Flak Cannon | **Implemented** | Glowing white-gold bouncing shrapnel fan (point-blank gib trauma) / lobbed Flak Shell | [![Bloom](../Art/Gallery/ut99_bloom.jpg)](../Art/Gallery/ut99_bloom.jpg) | [Concept](../Art/Gallery/concept_ut99_bloom.jpg) |
| `8` | **Eightball Rockets** | `Wisp` (`SM_Wisp158`) | Rocket Launcher (Eightball) | **Implemented** | Charged multi-rocket fan (hold to load up to 6) / bouncing grenade cluster alt-fire | [![Wisp](../Art/Gallery/ut99_wisp.jpg)](../Art/Gallery/ut99_wisp.jpg) | [Concept](../Art/Gallery/concept_ut99_wisp.jpg) |
| `9` | **Redeemer** | `Crown` (`SM_Crown`) | Redeemer | **Implemented** | Massive thermonuclear warhead blast / guided missile alt-fire | [![Crown](../Art/Gallery/ut99_crown.jpg)](../Art/Gallery/ut99_crown.jpg) | [Concept](../Art/Gallery/concept_ut99_crown.jpg) |
| `0` | **Impact Hammer** | `ImpactHammer` (`SM_ImpactHammer158`) | Impact Hammer | **Implemented** | Charged piston melee blast + hammer-jump / projectile-deflecting EMP alt | [![ImpactHammer](../Art/Gallery/ut99_impacthammer.jpg)](../Art/Gallery/ut99_impacthammer.jpg) | [Concept](../Art/Gallery/concept_ut99_impacthammer.jpg) |
| `-` | **Minigun** | `Minigun` (`SM_Minigun158`) | Minigun | **Implemented** | Steady rotary hitscan barrel / high-RPM wide-spread bullet hose alt-fire | [![Minigun](../Art/Gallery/ut99_minigun.jpg)](../Art/Gallery/ut99_minigun.jpg) | [Concept](../Art/Gallery/concept_ut99_minigun.jpg) |
| `=` | **Translocator** | `Translocator` (`SM_Translocator158`) | Translocator | **Implemented** | Throws cyan beacon disc / capsule-validated safe teleport (`FindSafeTranslocatorSpot`) | [![Translocator](../Art/Gallery/ut99_translocator.jpg)](../Art/Gallery/ut99_translocator.jpg) | [Concept](../Art/Gallery/concept_ut99_translocator.jpg) |
| `1` (x2) | **Dual Enforcers (Akimbo)** | `Duet` (`bDualDuet`) | Akimbo Enforcers | **Implemented** | Dropped on elimination in Circuit; picking up a second Enforcer enables `0.55x` rapid akimbo cadence | [![Duet](../Art/Gallery/ut99_duet.jpg)](../Art/Gallery/ut99_duet.jpg) | *Akimbo Enforcers* |
| `—` | **Chainsaw** | *Planned* | UT99 Chainsaw Mutator | **Missing** | Optional melee mutator weapon replacing Impact Hammer | — | — |

---

## Maps — Recreated vs. Classic Wishlist

| Map Name | Inspiration / Style | Status | Modes Supported | Notes |
| :--- | :--- | :---: | :--- | :--- |
| **Pump House** | Industrial multi-level turbine hall (`DM-Deck16` / `DM-Turbine` feel) | **Implemented** | Circuit DM | Primary Unreal Shooter showcase arena with tight Flak halls & upper balconies |
| **Spillway** | Outdoor quarry, ledges & water channel | **Implemented** | Circuit DM | Long Sniper/Shock sightlines plus enclosed culvert Flak brawls |
| **Foundry** | Compact fast-paced arena pit | **Implemented** | Circuit DM | High-tempo weapon control & close-quarters combat |
| **Deck 16 (`DM-Deck16][`)** | Iconic multi-tier acid-pit deathmatch temple | **Implemented** | Circuit DM, DOM, Arena DM/TDM | Vertical catwalks, acid slime pit hazard, Redeemer alcove & teleporters (`Deck16`) |
| **Facing Worlds (`CTF-Face`)** | Iconic twin-tower asteroid CTF sniper/Translocator classic | **Implemented** | Circuit CTF, Arena CTF | Twin space spires, central bridge, sniper-tower teleporters & void hazard (`FacingWorlds`) |
| **Morpheus (`DM-Morpheus`)** | Three low-gravity skyscraper rooftops | **Implemented** | Circuit DM, DOM, Arena DM/TDM | Three skyscraper roofs connected by launch pads over void drop (`Morpheus`) |
| **Phobos Moon (`DM-Phobos`)** | Orbital space station with narrow outer catwalks | **Missing** | DM | Circular space station with central skylight drop |
| **Lava Giant (`CTF-LavaGiant`)** | Massive canyon bridge CTF | **Missing** | CTF | Wide outdoor flag runs & ridge sniping |
| **Curse (`DM-Curse][`)** | Medieval gothic stone corridors | **Missing** | DM / TDM | Tight Flak/Bio corners and classic UT99 duel rhythm |

---

## Features — Implemented vs. Missing

| Category | Feature | Status | Details |
| :--- | :--- | :---: | :--- |
| **Arsenal** | All 12 core UT99 weapon archetypes with distinct primary & alt-fire | **Implemented** | 12-slot keybind bar (`1..9, 0, -, =`) + dedicated 4K Meshy/Blender PBR models |
| **Flak Cannon** | Molten glowing shrapnel, bounce spark fountains & point-blank gibs | **Implemented** | Point-blank unbounced trauma gibs; lone & ricochet shards stay physical falls |
| **Translocator** | Cyan disc projectile + capsule-validated teleport safety | **Implemented** | Rejects unsafe pockets without consuming beacon; saves surface normal |
| **Combat Physics** | Quake/UT knockback + snapshot-bot friction pause & living reactions | **Implemented** | Shipped in v1.5.2 — snapshot bots get real knockback & hit reactions |
| **Presentation** | Mechanical recoil (Minigun spin, ImpactHammer lunge, Flak breech kick) | **Implemented** | Plus 2H `SK_Glove_L` support hand across heavy UT weapons |
| **Movement** | **Double-Tap Directional Dodging & Wall Dodge** | **Implemented** | Authentic UT99 double-tap `W/A/S/D` ground dodge + mid-air wall dodge with client prediction & server authority |
| **Modes** | **Circuit CTF & Domination (`DOM`)** | **Implemented** | Full `Unreal CTF` (Translocator automatically drops carried flag!) & 3-point `Unreal Domination` (`A`/`B`/`C`) with bot AI |
| **Weapons** | **True First-Person Guided Redeemer Camera & Shoot-Down Intercept** | **Implemented** | Pilotable fly-by-wire Redeemer warhead (`CalcCamera` + `LMB` early detonation) that enemies can shoot out of the air (`REDEEMER INTERCEPT`) |
| **Weapons** | **Dual Enforcers (Akimbo Pickup)** | **Implemented** | Spinning Enforcer drop on death; picking up a second Enforcer grants `0.55x` fire interval & `DUAL ENFORCERS` HUD readout |
| **Audio** | **UT99-Style Multi-Kill Escalation (`ULTRA KILL`, `M-M-MONSTER KILL`)** | **Implemented** | Full UT99 multi-kill (`DOUBLE` → `MULTI` → `MEGA` → `ULTRA` → `MONSTER`) & spree (`KILLING SPREE` → `RAMPAGE` → `DOMINATING` → `UNSTOPPABLE` → `GODLIKE`) escalation |
