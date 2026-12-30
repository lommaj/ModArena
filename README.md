# ModArena

**Late-90s LAN-party DNA, rebuilt from scratch in Unreal Engine 5.9 — 100% open-source, mod-first, and brutally fast.**

[![Latest Release](https://img.shields.io/github/v/release/lommaj/ModArena?style=for-the-badge&color=00d4aa)](https://github.com/lommaj/ModArena/releases/latest)
[![Engine](https://img.shields.io/badge/Unreal%20Engine-5.9-0e1128?style=for-the-badge&logo=unrealengine)](https://github.com/lommaj/ModArena/releases/latest)
[![License](https://img.shields.io/badge/License-MIT-blue?style=for-the-badge)](LICENSE)
[![Dedicated Server](https://img.shields.io/badge/Docker%20Server-linux%2Famd64-2496ed?style=for-the-badge&logo=docker)](Docs/UnraidServer.md)

![ModArena — Live Unreal Engine 5.9 Arena Combat in Pump House](Docs/Art/Gallery/hero_pumphouse_combat.jpg)

---

## Remember When Shooters Were Fast, Loud, and Yours?

Before battle passes, 180 GB launchers, and locked-down servers, PC shooters peaked in a single golden window: **Quake III Arena**, **Unreal Tournament '99**, **Counter-Strike 1.6**, and **Team Fortress Classic**. You launched in two seconds, strafe-jumped across a map at 800 units/sec, blew someone into gibs with a Flak Cannon, swapped into a totally different game via a mod menu, and hosted a server on a box in your closet.

**ModArena brings that entire era back on modern iron** — DirectX 12, Lumen, Virtual Shadow Maps, Chaos physics, and uncapped frame rates — with **zero DRM, zero marketplace lock-in, zero microtransactions, and every line of C++, every mod schema, and every 47-weapon PBR pipeline open-source under MIT.**

### Download & Play in 60 Seconds (Windows 64-bit)

No Unreal Engine install required. Update the Windows client and Linux server together for multiplayer ([v1.5.9 Release Notes](Docs/Release159.md) · [v1.5.7 Release Notes](Docs/Release157.md) · [v1.5.6 Release Notes](Docs/Release156.md) · [v1.5.5 Release Notes](Docs/Release155.md) · [v1.5.4 Release Notes](Docs/Release154.md) · [v1.5.3 Release Notes](Docs/Release153.md) · [v1.5.2 Release Notes](Docs/Release152.md) · [v1.5.1 Release Notes](Docs/Release151.md)).

- **Windows 64-bit Client:** three files, all needed: **[`ModArena-Windows.zip`](https://github.com/lommaj/ModArena/releases/latest/download/ModArena-Windows.zip)** · **[`part2`](https://github.com/lommaj/ModArena/releases/latest/download/ModArena-Windows-part2.zip)** · **[`part3`](https://github.com/lommaj/ModArena/releases/latest/download/ModArena-Windows-part3.zip)**
- **Linux / Unraid Dedicated Server:** **[Download `modarena-server-linux-amd64.tar.gz`](https://github.com/lommaj/ModArena/releases/latest/download/modarena-server-linux-amd64.tar.gz)** · **[Unraid & Docker Guide](Docs/UnraidServer.md)**
- **All Releases & SHA-256 Checksums:** **[GitHub Releases](https://github.com/lommaj/ModArena/releases/latest)**

> **Quick Start:** Extract all three Windows zips into the same folder → open `Windows` → double-click **`Play ModArena.cmd`** *(on SmartScreen, click **More info → Run anyway**)*. Press **`Enter`** to jump straight into a match, **`M`** to swap mods, **`G`** for gameplay switches (`Low gravity`, `Double jump`, `Rocket jump`, `Penetration`, `Offhand grapple`), **`F2`** for the **Damage Lab**, or **`F8`** for the in-game **Asset Browser**.

---

## Everything Is a Mod — The Base Game Is the Rails

ModArena is architected around one core principle: **all gameplay should live in mods and total conversions, while the base game provides the rock-solid rails underneath them.**

Instead of hardcoding one shooter and bolting modes on top, the ModArena core owns the heavy engine infrastructure every FPS needs:

| Core Engine Rails (Shared by Every Mod) | What Mods & Total Conversions Own |
| :--- | :--- |
| Authoritative UE 5.9 networking, lag-comp hitscan rewind & server clock | Game modes, win conditions, round timers, overtime & class roles |
| Quake-style air acceleration, strafe-jumping, rocket-jumping & offhand grapple | Movement speed, gravity, friction, double-jump & physics profiles |
| Base hit physics, procedural living reactions, Chaos dismemberment & gore | Weapon rosters, alt-fire mechanics, damage, ammo & economy/buy menus |
| Unified 1P/3P weapon rig, left support hand (`SK_Glove_L`) & recoil solver | Custom weapon packs, material finishes, HUD overlays & announcer cues |
| Schema-validated mod loader (`Mods/*.schema.json`), exact version pins & digest checks | Data-only JSON rule profiles, custom maps & GitHub-installable packs |
| Runtime arena geometry, nav/bot AI, lobby, rematch votes & JSONL stats stream | Mode-specific arenas, objectives, flags, bomb sites & bot loadouts |

### Four Full Total Conversions + Classic Arena Modes Out of the Box

Press **`M`** in-game to switch conversions on the fly, or browse/install/upgrade/rollback community recipes directly from GitHub in the in-game **Mods Browser** ([Modding & Creator Guide](Docs/Mods/CreatorGuide.md) · [Mode Rules](Docs/Rules/README.md)). Click any mod below for its **full weapon table, clickable render gallery, recreated vs. missing classic maps, and feature roadmap**:

<table>
  <tr>
    <td width="50%" valign="top">
      <a href="Docs/Mods/BaseArena.md"><img src="Docs/Art/Gallery/banner_base_arena.jpg" alt="Base Arena — Live Combat in Foundry" /></a>
      <h4><a href="Docs/Mods/BaseArena.md">Base Arena — Quake III Arena Inspired</a></h4>
      <p>Pure high-speed arena combat: strafe-jumping, rocket-jumping, offhand grapple, Quad/Haste powerups, Quake III knockback, and 9 iconic weapons across <strong>DM, TDM, CTF, Instagib, Freeze Tag, InstaFreeze &amp; InstaFreeze CTF</strong>.</p>
      <p><strong>9+3 weapons · 7 arenas</strong><br/>
      <a href="Docs/Mods/BaseArena.md"><strong>Inspect Full Weapon Table, Renders, Maps &amp; Roadmap &rarr;</strong></a></p>
    </td>
    <td width="50%" valign="top">
      <a href="Docs/Mods/UnrealShooter.md"><img src="Docs/Art/Gallery/hero_pumphouse_combat.jpg" alt="Unreal Shooter — Live Pump House Flak &amp; Shock Combat" /></a>
      <h4><a href="Docs/Mods/UnrealShooter.md">Unreal Shooter (<code>Circuit</code>) — UT '99 Inspired</a></h4>
      <p>All <strong>12 alternate-fire classics</strong>: incandescent bouncing Flak Cannon shrapnel, ASMD Shock combos, Ripper discs, Bio-Rifle globs, Eightball multi-rockets, Redeemer, Impact Hammer, Minigun &amp; safe Translocator.</p>
      <p><strong>12 weapons w/ alt-fire · 3 arenas</strong><br/>
      <a href="Docs/Mods/UnrealShooter.md"><strong>Inspect Full Weapon Table, Renders, Maps &amp; Roadmap &rarr;</strong></a></p>
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <a href="Docs/Mods/ModernStrike.md"><img src="Docs/Art/Gallery/banner_modern_strike.jpg" alt="Modern Strike — Live Combat in Saltworks" /></a>
      <h4><a href="Docs/Mods/ModernStrike.md">Modern Strike (<code>SaltRun</code>) — Counter-Strike 1.6 Inspired</a></h4>
      <p>Round-based <strong>A/B Defusal</strong> with a real Counter-Strike dollar economy, <code>B</code> buy menu (auto-close, kevlar/helmet/defuse kit/HE/smoke/flash), CS multi-slot loadouts &amp; weapon drops, <strong>hit tagging</strong>, and 9 realistic firearms.</p>
      <p><strong>9 firearms + gear/nades · Saltworks A/B</strong><br/>
      <a href="Docs/Mods/ModernStrike.md"><strong>Inspect Full Weapon Table, Renders, Maps &amp; Roadmap &rarr;</strong></a></p>
    </td>
    <td width="50%" valign="top">
      <a href="Docs/Mods/SquadFortress.md"><img src="Docs/Art/Gallery/banner_squad_fortress.jpg" alt="Squad Fortress — Live CTF" /></a>
      <h4><a href="Docs/Mods/SquadFortress.md">Squad Fortress (<code>Relay</code>) — Q3F &amp; TFC Inspired</a></h4>
      <p><strong>9 distinct CTF classes</strong> (Courier, Warden, Medic, Keeper, Recon, Heavy, Pyro, Spy, Engineer) with class speeds, Flamethrower + Incendiary Cannon, Tranquilizer + backstab Knife, and Rail Pistol + Wrench.</p>
      <p><strong>9 classes · 11 class weapons · 2 fortress maps</strong><br/>
      <a href="Docs/Mods/SquadFortress.md"><strong>Inspect Full Weapon Table, Renders, Maps &amp; Roadmap &rarr;</strong></a></p>
    </td>
  </tr>
</table>

> **Plus `Surge` & Zero-C++ Custom Data Mods:** High-flying scoring-ring combat on **Conduit**, plus schema-validated JSON profiles ([`Mods/profile.schema.json`](Mods/profile.schema.json)), weapon packs ([`Mods/weaponpack.schema.json`](Mods/weaponpack.schema.json)), and custom maps ([`Mods/custommap.schema.json`](Mods/custommap.schema.json)) — **zero C++ required** to build and share new gameplay rules.

### 44 Open-Source Multi-Material PBR Weapons

The weapons are made in Blender, many of them from [Meshy](https://www.meshy.ai) models that ModArena reworked ([how they are made](Docs/Art/WeaponForge151.md)). Meshy-made art is credited and shared under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); see [License](#license). No Fab or closed marketplace assets are used.

| Pump House (Indoor Turbine Hall) | Spillway (Outdoor Quarry) | Damage Lab (Physics & Dismemberment) |
| :---: | :---: | :---: |
| ![Pump House](Docs/Art/PumpHouse/Final0.png) | ![Spillway](Docs/Art/Spillway/Final0.png) | ![Damage Lab — PBR Gore Gibs](Docs/Art/Gallery/gore_lab_pbr_gibs.jpg) |

<details>
<summary><strong>Live Weapon Arsenal Gallery — All 44 Current UE 5.9 Multi-Material PBR Weapons (Click to Expand)</strong></summary>

#### Base Arena — Quake III Arena Inspired (12 Weapons)
| 1 · Carbine (`Pulse`) | 2 · Combat Shotgun (`Tide`) | 3 · Rotary Chaingun (`Nova`) |
| :---: | :---: | :---: |
| ![Carbine — Pulse](Docs/Art/Gallery/q3_pulse.jpg) | ![Shotgun — Tide](Docs/Art/Gallery/q3_tide.jpg) | ![Chaingun — Nova](Docs/Art/Gallery/q3_nova.jpg) |
| **4 · Buzzsaw Gauntlet (`Flux`)** | **5 · Grenade Launcher (`Comet`)** | **6 · Rocket Launcher (`Vortex`)** |
| ![Gauntlet — Flux](Docs/Art/Gallery/q3_flux.jpg) | ![Grenade Launcher — Comet](Docs/Art/Gallery/q3_comet.jpg) | ![Rocket Launcher — Vortex](Docs/Art/Gallery/q3_vortex.jpg) |
| **7 · Lightning Gun (`Arc`)** | **8 · Magnetic Railgun (`Prism`)** | **9 · Heavy Plasma Cannon (`Eclipse`)** |
| ![Lightning Gun — Arc](Docs/Art/Gallery/q3_arc.jpg) | ![Railgun — Prism](Docs/Art/Gallery/q3_prism.jpg) | ![Plasma Cannon — Eclipse](Docs/Art/Gallery/q3_eclipse.jpg) |
| **Instagib Railgun (`Lance`)** | **Freeze Rifle (`Rime`)** | **Surge Rifle (`Surge`)** |
| ![Instagib Railgun — Lance](Docs/Art/Gallery/q3_lance.jpg) | ![Freeze Rifle — Rime](Docs/Art/Gallery/q3_rime.jpg) | ![Surge Rifle — Surge](Docs/Art/Gallery/q3_surge.jpg) |

#### Unreal Shooter (`Circuit`) — Unreal Tournament '99 Inspired (12 Weapons)
| 1 · Enforcer (`Duet`) | 2 · Ripper Disc (`Loop`) | 3 · GES Bio-Rifle (`Vault`) |
| :---: | :---: | :---: |
| ![Enforcer — Duet](Docs/Art/Gallery/ut99_duet.jpg) | ![Ripper — Loop](Docs/Art/Gallery/ut99_loop.jpg) | ![Bio-Rifle — Vault](Docs/Art/Gallery/ut99_vault.jpg) |
| **4 · Pulse Gun (`Chorus`)** | **5 · Sniper Rifle (`Needle`)** | **6 · ASMD Shock Rifle (`Nexus`)** |
| ![Pulse Gun — Chorus](Docs/Art/Gallery/ut99_chorus.jpg) | ![Sniper Rifle — Needle](Docs/Art/Gallery/ut99_needle.jpg) | ![ASMD Shock Rifle — Nexus](Docs/Art/Gallery/ut99_nexus.jpg) |
| **7 · Flak Cannon (`Bloom`)** | **8 · Eightball Launcher (`Wisp`)** | **9 · Redeemer (`Crown`)** |
| ![Flak Cannon — Bloom](Docs/Art/Gallery/ut99_bloom.jpg) | ![Eightball — Wisp](Docs/Art/Gallery/ut99_wisp.jpg) | ![Redeemer — Crown](Docs/Art/Gallery/ut99_crown.jpg) |
| **0 · Impact Hammer (`ImpactHammer`)** | **- · Minigun (`Minigun`)** | **= · Translocator (`Translocator`)** |
| ![Impact Hammer](Docs/Art/Gallery/ut99_impacthammer.jpg) | ![Minigun](Docs/Art/Gallery/ut99_minigun.jpg) | ![Translocator](Docs/Art/Gallery/ut99_translocator.jpg) |

#### Modern Strike (`SaltRun`) — Counter-Strike 1.6 Inspired (9 Weapons)
| 1 · Tactical Pistol (`Spark`) | 2 · Assault Rifle (`Wave`) | 3 · Heavy Sniper (`SaltPrism`) |
| :---: | :---: | :---: |
| ![Pistol — Spark](Docs/Art/Gallery/cs_spark.jpg) | ![Assault Rifle — Wave](Docs/Art/Gallery/cs_wave.jpg) | ![Sniper Rifle — SaltPrism](Docs/Art/Gallery/cs_saltprism.jpg) |
| **4 · Submachine Gun (`Skip`)** | **5 · Marksman DMR (`Reach`)** | **6 · Tactical Shotgun (`Fold`)** |
| ![SMG — Skip](Docs/Art/Gallery/cs_skip.jpg) | ![Marksman DMR — Reach](Docs/Art/Gallery/cs_reach.jpg) | ![Shotgun — Fold](Docs/Art/Gallery/cs_fold.jpg) |
| **7 · Medic Carbine (`Chime`)** | **9 · M9 Bayonet (`Knot`)** | **8 · Silenced Pistol (`Veil`)** |
| ![Medic Carbine — Chime](Docs/Art/Gallery/cs_chime.jpg) | ![Knife — Knot](Docs/Art/Gallery/cs_knot.jpg) | ![Silenced Pistol — Veil](Docs/Art/Gallery/cs_veil.jpg) |

#### Squad Fortress (`Relay`) — Q3F / TFC Inspired (11 Class Weapons)
| 1 · Courier Nailgun (`Swift`) | 2 · Warden Pipebomb (`Bastion`) | 3 · Medic Super-Nail (`Mender`) |
| :---: | :---: | :---: |
| ![Courier — Swift](Docs/Art/Gallery/q3f_swift.jpg) | ![Warden — Bastion](Docs/Art/Gallery/q3f_bastion.jpg) | ![Medic — Mender](Docs/Art/Gallery/q3f_mender.jpg) |
| **4 · Keeper Rockets (`Anchor`)** | **5 · Recon Laser Rifle (`Kite`)** | **6 · Heavy Assault Cannon (`Weaver`)** |
| ![Keeper — Anchor](Docs/Art/Gallery/q3f_anchor.jpg) | ![Recon — Kite](Docs/Art/Gallery/q3f_kite.jpg) | ![Heavy — Weaver](Docs/Art/Gallery/q3f_weaver.jpg) |
| **7 · Pyro Flamethrower (`Flamethrower`)** | **7 · Pyro Incendiary (`Incendiary`)** | **8 · Spy Tranquilizer (`Tranquilizer`)** |
| ![Flamethrower](Docs/Art/Gallery/q3f_flamethrower.jpg) | ![Incendiary Cannon](Docs/Art/Gallery/q3f_incendiary.jpg) | ![Tranquilizer Gun](Docs/Art/Gallery/q3f_tranquilizer.jpg) |
| **9 · Engineer Rail Pistol (`RailPistol`)** | **9 · Engineer Wrench (`Wrench`)** | **8 · Spy Backstab Knife (`Knot`)** |
| ![Rail Pistol](Docs/Art/Gallery/q3f_railpistol.jpg) | ![Engineer Wrench](Docs/Art/Gallery/q3f_wrench.jpg) | ![Backstab Knife](Docs/Art/Gallery/cs_knot.jpg) |

</details>

<details>
<summary><strong>Studio Concept Art Gallery (41 Weapon Concepts — Click to Expand)</strong></summary>

| Carbine (`Pulse`) | Combat Shotgun (`Tide`) | Rotary Chaingun (`Nova`) |
| :---: | :---: | :---: |
| ![Pulse Concept](Docs/Art/Gallery/concept_q3_pulse.jpg) | ![Tide Concept](Docs/Art/Gallery/concept_q3_tide.jpg) | ![Nova Concept](Docs/Art/Gallery/concept_q3_nova.jpg) |
| **Buzzsaw Gauntlet (`Flux`)** | **Grenade Launcher (`Comet`)** | **Rocket Launcher (`Vortex`)** |
| ![Flux Concept](Docs/Art/Gallery/concept_q3_flux.jpg) | ![Comet Concept](Docs/Art/Gallery/concept_q3_comet.jpg) | ![Vortex Concept](Docs/Art/Gallery/concept_q3_vortex.jpg) |
| **Lightning Gun (`Arc`)** | **Railgun (`Prism`)** | **Plasma Cannon (`Eclipse`)** |
| ![Arc Concept](Docs/Art/Gallery/concept_q3_arc.jpg) | ![Prism Concept](Docs/Art/Gallery/concept_q3_prism.jpg) | ![Eclipse Concept](Docs/Art/Gallery/concept_q3_eclipse.jpg) |
| **Enforcer (`Duet`)** | **Ripper (`Loop`)** | **Bio-Rifle (`Vault`)** |
| ![Duet Concept](Docs/Art/Gallery/concept_ut99_duet.jpg) | ![Loop Concept](Docs/Art/Gallery/concept_ut99_loop.jpg) | ![Vault Concept](Docs/Art/Gallery/concept_ut99_vault.jpg) |
| **Pulse Gun (`Chorus`)** | **Sniper Rifle (`Needle`)** | **ASMD Shock Rifle (`Nexus`)** |
| ![Chorus Concept](Docs/Art/Gallery/concept_ut99_chorus.jpg) | ![Needle Concept](Docs/Art/Gallery/concept_ut99_needle.jpg) | ![Nexus Concept](Docs/Art/Gallery/concept_ut99_nexus.jpg) |
| **Flak Cannon (`Bloom`)** | **Eightball (`Wisp`)** | **Redeemer (`Crown`)** |
| ![Bloom Concept](Docs/Art/Gallery/concept_ut99_bloom.jpg) | ![Wisp Concept](Docs/Art/Gallery/concept_ut99_wisp.jpg) | ![Crown Concept](Docs/Art/Gallery/concept_ut99_crown.jpg) |
| **Impact Hammer (`ImpactHammer`)** | **Minigun (`Minigun`)** | **Translocator (`Translocator`)** |
| ![Impact Hammer Concept](Docs/Art/Gallery/concept_ut99_impacthammer.jpg) | ![Minigun Concept](Docs/Art/Gallery/concept_ut99_minigun.jpg) | ![Translocator Concept](Docs/Art/Gallery/concept_ut99_translocator.jpg) |
| **Tactical Pistol (`Spark`)** | **Assault Rifle (`Wave`)** | **Heavy Sniper (`SaltPrism`)** |
| ![Spark Concept](Docs/Art/Gallery/concept_cs_spark.jpg) | ![Wave Concept](Docs/Art/Gallery/concept_cs_wave.jpg) | ![SaltPrism Concept](Docs/Art/Gallery/concept_cs_saltprism.jpg) |
| **SMG (`Skip`)** | **Marksman DMR (`Reach`)** | **Shotgun (`Fold`)** |
| ![Skip Concept](Docs/Art/Gallery/concept_cs_skip.jpg) | ![Reach Concept](Docs/Art/Gallery/concept_cs_reach.jpg) | ![Fold Concept](Docs/Art/Gallery/concept_cs_fold.jpg) |
| **Medic Carbine (`Chime`)** | **Bayonet (`Knot`)** | **Silenced Pistol (`Veil`)** |
| ![Chime Concept](Docs/Art/Gallery/concept_cs_chime.jpg) | ![Knot Concept](Docs/Art/Gallery/concept_cs_knot.jpg) | ![Veil Concept](Docs/Art/Gallery/concept_cs_veil.jpg) |
| **Scout Nailgun (`Swift`)** | **Pipebomb Launcher (`Bastion`)** | **Medic Super-Nail (`Mender`)** |
| ![Swift Concept](Docs/Art/Gallery/concept_q3f_swift.jpg) | ![Bastion Concept](Docs/Art/Gallery/concept_q3f_bastion.jpg) | ![Mender Concept](Docs/Art/Gallery/concept_q3f_mender.jpg) |
| **Soldier Rockets (`Anchor`)** | **Recon Laser Rifle (`Kite`)** | **Heavy Assault Cannon (`Weaver`)** |
| ![Anchor Concept](Docs/Art/Gallery/concept_q3f_anchor.jpg) | ![Kite Concept](Docs/Art/Gallery/concept_q3f_kite.jpg) | ![Weaver Concept](Docs/Art/Gallery/concept_q3f_weaver.jpg) |
| **Pyro Flamethrower (`Flamethrower`)** | **Pyro Incendiary (`Incendiary`)** | **Spy Tranquilizer (`Tranquilizer`)** |
| ![Flamethrower Concept](Docs/Art/Gallery/concept_q3f_flamethrower.jpg) | ![Incendiary Concept](Docs/Art/Gallery/concept_q3f_incendiary.jpg) | ![Tranquilizer Concept](Docs/Art/Gallery/concept_q3f_tranquilizer.jpg) |
| **Engineer Rail Pistol (`RailPistol`)** | **Engineer Wrench (`Wrench`)** | **Spy Backstab Knife (`Knot`)** |
| ![Rail Pistol Concept](Docs/Art/Gallery/concept_q3f_railpistol.jpg) | ![Wrench Concept](Docs/Art/Gallery/concept_q3f_wrench.jpg) | ![Knot Concept](Docs/Art/Gallery/concept_cs_knot.jpg) |

</details>

---

## Gore, Dismemberment & The Damage Lab

Remember *Soldier of Fortune* and *Quake III* gib showers? ModArena treats impact feedback and physical trauma as first-class base-game systems — available in every arena and inspectable frame-by-frame in the built-in **Damage Lab** (press **`F2`** anytime, **`T`** for 1/5th slow-mo, **`Z`** to zoom).

| Torn Muscle (`SM_GibFlesh`) | Fractured Bone (`SM_GibBone`) | Sheared Armor (`SM_GibArmor`) |
| :---: | :---: | :---: |
| ![Flesh Gib](Docs/Art/Gallery/concept_gore_flesh.jpg) | ![Bone Gib](Docs/Art/Gallery/concept_gore_bone.jpg) | ![Armor Gib](Docs/Art/Gallery/concept_gore_armor.jpg) |

| Chaos Limb Dismemberment | Shockwave & Blast Physics | Destructible Glass & Timber Cover |
| :---: | :---: | :---: |
| ![Fragments](Docs/Lab/Lab_Fragments.png) | ![Shockwave](Docs/Lab/Lab_Shockwave.png) | ![Glass](Docs/Lab/Lab_Glass.png) |

- **13 Severable Skeletal Branches:** Heads, upper/lower arms, hands, thighs, calves, and feet can be cleanly detached into live **Chaos rigid bodies** that tumble across the floor, bounce off walls, and can be shot again to kick them or shatter them into smaller PBR gib chunks.
- **Weapon-Aware Fatality Rules (`EArenaFatalSource`):** Ordinary gunfire triggers physical ragdoll falls — while rockets, grenades, railguns, and **point-blank unbounced Flak Cannon blasts** (`>= 64` multi-shard trauma within `160 ms`) detonate opponents into muscle, bone, and sheared armor gibs with radial blood sprays and persistent floor/wall stains.
- **4-Second Post-Death Interactive Aftermath:** For 4 seconds after a kill (even after the victim respawns), follow-up bullets and projectiles intersect the falling body's individual Chaos bones — jolting torsos, spinning limbs, and severing appendages on the fly without blocking live shots or granting duplicate frags.
- **Sensible Living-Trauma Rules & 4 Presets:** Living hits can sever arms under heavy trauma without creating floating legless runners; legs detach on lethal blows and post-death impacts. Tune gore anytime from **`Off`** → **`Reduced`** → **`Default`** → **`Excessive`**. ([Gore Lab Guide](Docs/GoreLab.md) · [Impact Blood](Docs/ImpactBlood.md))

---

## Procedural Hit Reactions, Ballistic Physics & Player Animation

Every bullet you land in **any** mode is backed by a shared, deterministic procedural animation and Chaos physics stack — built to feel visceral at full match speed while keeping server hitboxes authoritative and lag-free ([Physical Reactions Spec](Docs/PhysicalReactions.md) · [v1.5.2 Physics Overhaul](Docs/Release152.md)):

- **Snappy Living Hit Reactions (All 6 Modes):** Underdamped component-space joint springs (`1.95 Hz`, `Damping 0.56`) snap to peak in ~90 ms and recover visibly over ~360 ms across torso (`30°`), shoulders (`28°`), elbows (`32°`), hips (`20°`), shins (`30°`), and a dedicated **neck whip (`32°`)** on headshots. Running and airborne targets take full pelvis recoil travel (`15–22 cm`), and leg hits while sprinting trigger an unmistakable **stride stumble hitch** instead of robotic gliding.
- **Quake III Knockback & Counter-Strike Tagging:**
  - **Arena / Circuit / Relay:** Authoritative `g_combat.c`-style ballistic knockback on every contact (`Δv = dir × 5 u/s × min(dmg, 200)` scaled to `820 cm/s`) with a replicated `50–200 ms` friction pause (`PMF_TIME_KNOCKBACK`) so pushes carry cleanly across the floor and straight into fatal ragdolls.
  - **Modern Strike:** Zero pushback — hits apply replicated **Counter-Strike tagging** (`30–65%` immediate speed cut recovering over `0.45 s`) so catching a runner out of cover actually stops them.
- **Active Ragdoll Bracing (`ArenaFallControl`):** Dying bodies never just crumple into a crouch. Chaos ragdolls inherit exact last-frame bone velocities + lethal shot momentum, orient their spine along the impact heading, and use **Unreal Physics Control** parent-space drives so dying characters naturally **reach their hands toward nearby floors and walls to catch their fall** — while severing one limb releases only that branch's drives, keeping unaffected limbs bracing.
- **Persistent Wounds & Locomotion Polish:** Surviving hits leave behind a 5–8 second limp (reading real boot height per stride), eased arm guard, and visible chest breathing, layered over 8-directional locomotion cross-fades, slope/stair ground IK, and directional acceleration lean.
- **Two-Handed 1P & 3P Weapon Handling:** Dedicated unmirrored first-person left support hand (`SK_Glove_L`) across all 29 two-handed heavy weapons, calibrated 3P `Contacts()` for all 44 active weapon forms, mechanical barrel/bolt/breech recoil animations, and independent first-person camera stability.

---

## Self-Hosted Docker Server & Multiplayer

Spin up a dedicated Linux server on **Unraid, a home lab, or any VPS** in under a minute — single UDP port, non-root container, zero external master-server dependency.

```bash
mkdir -p /mnt/user/appdata/modarena-server
chown -R 19001:19001 /mnt/user/appdata/modarena-server
curl -fL https://github.com/lommaj/ModArena/releases/latest/download/modarena-server-linux-amd64.tar.gz | docker load

docker run -d \
  --name modarena-server \
  --restart unless-stopped \
  -p 7777:7777/udp \
  -v /mnt/user/appdata/modarena-server:/opt/modarena/ModArena/Saved \
  -e MODE=DM \
  -e ARENA=Orbital \
  -e SWITCHES=16 \
  -e BOT_SLOTS=4 \
  -e GOAL=15 \
  modarena-server:1.5.9
```

- **One Port, Zero Headaches:** Single `7777/udp` port, non-root `UID 19001`, built-in UDP socket `HEALTHCHECK`, and automatic `NETWORK_VERSION=61469031` matching the official Windows Shipping client.
- **Play With Friends Anywhere:** Forward `7777/udp` on your router **or expose via Tailscale with zero port-forwarding** — friends simply open **Multiplayer → Type server address** (`host:7777`) and click **Join external server**.
- **Unraid Ready Out of the Box:** Drop in [`Deploy/Unraid/docker-compose.yml`](Deploy/Unraid/docker-compose.yml) or [`Deploy/Unraid/modarena-server.xml`](Deploy/Unraid/modarena-server.xml) — see the full **[Unraid & Docker Hosting Guide](Docs/UnraidServer.md)**.
- **Every Mode & Bot Backfill Configurable via Env Vars:** Switch `MODE` between `DM`, `TDM`, `CTF`, `DUEL`, `CLANARENA`, `DOM`, `INSTAGIB`, `FREEZE`, `INSTAFREEZE`, `INSTAFREEZECTF`, `SALTRUN`, `SURGE`, `RELAY`, `RELAY_AD`, `CIRCUIT`, `CIRCUIT_CTF`, or `CIRCUIT_DOM`. Set `BOT_SLOTS=1..4` so a single human can jump in and start shooting while friends connect, or `BOT_SLOTS=0` for pure humans-only PvP.
- **Listen-Server & LAN Rooms Too:** Host directly from the Windows client (**Host local room**) with automatic LAN discovery, live host setting changes, and 15-second ready-up/rematch voting ([Party Flow](Docs/PartyFlow.md) · [P2P & Internet Hosting](Docs/NetworkingP2P.md)).
- **Built-In Match Telemetry (`ENABLE_STATS=1`):** Streams structured JSONL events (`round.open`, `participant.spawn`, `participant.fall`, `objective.*`, `round.close`) to `/opt/modarena/ModArena/Saved/Stats/*.jsonl` — ready to mount read-only into Vector, Promtail, or a custom leaderboard dashboard.

---

## Contributing With AI Agents

ModArena is built from the ground up to be **AI-agent-friendly**: clean modular C++, strict JSON mod schemas, documented specs, and headless/visual verification scripts so your agent (Claude Code, Codex, Antigravity/Gemini, Cursor, etc.) can **build, film, measure, and prove** every change instead of guessing.

### 1. Fresh Checkout & Baseline Check (Windows + UE 5.9 + PowerShell 7.4+)

```powershell
git clone https://github.com/lommaj/ModArena.git
Set-Location ModArena
.\Tools\LargeArt.ps1 -Fetch   # two large Inferno files from the release page
.\Tools\TestArtInventory.ps1 -RestoreTemplate -CheckSources
.\BuildLab.ps1 -Test
```

*(Pass `-EngineRoot` if UE 5.9 isn't in `$HOME\Epic Games\UE_5.9`. Epic's mannequin template files stay gitignored and are restored locally from your engine install.)*

### 2. Pick a Track for Your AI Session

| Track | Start Here | What Your Agent Can Build & Verify |
| :--- | :--- | :--- |
| **Data Mods (Zero C++)** | [`Mods/README.md`](Mods/README.md), [`Mods/*.schema.json`](Mods/manifest.schema.json), [`Docs/Mods/CreatorGuide.md`](Docs/Mods/CreatorGuide.md) | Draft JSON rule profiles, custom weapon packs, or custom maps; validate with `.\Tools\New-ModProfile.ps1` and `.\Tools\TestMods.ps1 -Runtime`. |
| **Core Engine / Total Conversions** | [`Planning/BACKLOG.md`](Planning/BACKLOG.md), `.\Tools\Backlog.ps1`, [`Docs/Mods/Conversions.md`](Docs/Mods/Conversions.md) | New gameplay mechanics, weapons, HUD features, netcode, or full conversions under `Source/ModArena/Conversion/`. |
| **3D Weapons & Art Pipeline** | [`Docs/Art/WeaponForge151.md`](Docs/Art/WeaponForge151.md), `Tools/ArmoryForge/` | Meshy + Blender multi-material PBR weapons (credits under [License](#license)), verified across 6,480 framing checks by `.\Tools\TestGearProjection.ps1` and `.\Tools\TestArtInventory.ps1`. |

### 3. Make Your Agent Prove It With Real Captures & Automated Tests

Read [`AGENTS.md`](AGENTS.md) before starting a session. Don't accept "it compiles" — ModArena ships repeatable headless and rendered proofs for almost every subsystem:

```powershell
# Core combat, reactions, fall physics & network sync
.\Tools\TestFirefight.ps1 -FallStudy -CheckOnly -PhoneDirectory C:\MA-Work\Phone
.\Tools\TestFirefight.ps1 -Aftermath -CheckOnly -PhoneDirectory C:\MA-Work\Phone
.\Tools\TestReactionNet.ps1
.\Tools\TestWounds.ps1

# Real-match dual-camera video reels (First-Person + Side Camera) across all 6 modes
.\Tools\FilmReactions.ps1 -Seconds 30 -Tag my-branch -Modes ArenaDM,Circuit,Relay,Salt

# Conversion, economy, weapon framing & inventory verification
.\Tools\TestSaltShop.ps1
.\Tools\TestSaltTransfers.ps1
.\Tools\TestGear.ps1 -Circuit
.\Tools\TestGearProjection.ps1
.\Tools\TestLobby.ps1 -Case Units
```

### 4. Contribution Rules
- **100% Redistributable Only:** MIT code, CC0 textures, project-made 3D assets, and credited CC BY 4.0 art only — never commit Fab/Unreal Marketplace assets, engine binaries, `Saved/`, `Intermediate/`, or bulky review captures to Git.
- **Test Across Modes:** Base-game physics, animation, and networking changes apply to **every** conversion — verify against Arena, Circuit, Relay, and Modern Strike before opening a PR.
- **Visual Proof for Visual Changes:** For weapons, animations, gore, or HUD work, attach compact MP4 evidence (use `.\Tools\ExportPhonePreview.ps1` or `.\Tools\FilmReactions.ps1`) and confirm clean shader compiles.

---

## Controls, Arenas & Reference

### Arenas
All arenas are built deterministically at runtime on `Entry`: **Orbital** (space arena), **Pump House** ([guide](Docs/Maps/PumpHouse.md)), **Spillway** ([guide](Docs/Maps/Spillway.md)), **Foundry** (movement & combat reference), **2Fort**, **Well**, **Badlands** & **Dustbowl** (Squad Fortress), **Saltworks** (Modern Strike Defusal), and **Conduit** (Surge).

<details>
<summary><strong>Full Controls &amp; Damage Lab Keybindings (Click to Expand)</strong></summary>

#### Combat & Menu Controls
| Control | Action |
| :--- | :--- |
| `Esc` or `F10` | Open/close menu (`Play`, `Mods`, `Damage Lab`, `Settings`, `Quit`) |
| `WASD` + Mouse | Move & look |
| Hold `Space` | Chain jumps; turn into strafe to air-accelerate |
| `Left Click` | Primary fire |
| `Right Click` | Zoom (Base Arena), Toggle ADS (Modern Strike), Alt-fire (Unreal Shooter), Class action (Squad Fortress) |
| `1–9`, `0`, `-`, `=` / Wheel / `Q` | Select weapon slots / cycle / previous weapon (or offhand grapple when switch `16` is active) |
| `B` / `V` | Open Buy Menu / Heal or Recall kit (Modern Strike) |
| `Tab` | Scoreboard & standings |
| `M` / `G` / `J` | Mods menu / Gameplay switches / Join server |
| `F2` / `F1` | Open Damage Lab / return to match |
| `F3` / `F4` / `F5` | Swap Standard & Orbit rules / cycle maps / toggle Free Run |
| `F6` / `F7` / `F8` | Field vs. Clear camera / hide HUD / Asset Browser (Play screen) or View Debug (in-match) |
| `[` `]` / `-` `=` / `I` / `Backspace` | Horizontal FOV / mouse sensitivity / invert Y / reset view |
| `R` | Restart round |

#### Damage Lab (`F2`) Controls
| Input | Result |
| :--- | :--- |
| `Left Click` / `Right Click` | Local hit mark & spray / sever head or limb branch |
| Click loose limb | Kick it (`Left`) or shatter into gibs (`Right`) |
| Click glass | Crack (`Left`), punch hole (`Left` again), full shatter (`Right`) |
| `C` / `H` / `G` / `V` | Toggle movable cargo cases / destructible timber cover / break glass / move glass |
| `J` / `M` / `Tab` | Toggle Relay armor / cycle animation clips / swap Manny & Quinn |
| `T` / `Z` | Toggle 1/5th slow-motion / toggle cursor zoom |
| `1` `2` `3` + `B` (`Shift+B`) | Select shockwave size + trigger blast (at cursor with `Shift`) |
| `R` | Reset mannequin, health, glass, and effects |

#### Display & Performance Options
- **Render Scale (`Settings → Render scale`):** `Auto`, `TSR 50%` (1080p scene + native 4K HUD), or `Native 100%` with uncapped frame pacing ([Performance Data](Docs/Performance.md)).
- **NVIDIA Reflex (`Esc → NVIDIA Reflex → On`):** Low-latency mode on supported Windows GPUs ([NVIDIA Notes](Docs/NVIDIA.md)).

</details>

---

## License

ModArena's source code, tooling, mod definitions, documentation, and original project assets are released under the **[MIT License](LICENSE)**, except for the art listed here.

- Environment surface textures sourced from Poly Haven ([`Docs/Art/SurfaceSources.md`](Docs/Art/SurfaceSources.md)) are dedicated under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
- **Meshy:** many weapons, characters, pickups, projectiles and gore pieces were made with [Meshy](https://www.meshy.ai) and changed by ModArena. They are licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The files are named in [Armory.csv](Docs/Art/Armory.csv), [Gore.csv](Docs/Art/Gore.csv) and [Release131.csv](Docs/Art/Release131.csv).
- **MakeHuman:** the Rook character uses three MakeHuman source files under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) ([`Docs/Rook.md`](Docs/Rook.md)).
- **OpenAI image generator:** four surface pictures used on the 1.5.8 weapons and gloves were generated ([`Docs/Art/Inventory.md`](Docs/Art/Inventory.md)).
- Unreal Engine runtime components and gitignored engine template assets (`Content/Characters` restored from a local UE 5.9 install) remain subject to the Epic Games Unreal Engine EULA.
