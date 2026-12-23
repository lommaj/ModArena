# Squad Fortress (`Relay`) — Quake III Fortress & TFC Inspired

![Squad Fortress — Live CTF Action on Sunlock](../Art/Gallery/banner_squad_fortress.jpg)

> **Launch in-game:** Press **`M`** → select **Squad Fortress** → **Play now** (or Docker `MODE=RELAY ARENA=Sunlock`).  
> **Quick reference:** [Relay Design Doc](../Relay.md) · [Role Selection Menu](../RelayMenu.md) · [Squad Fortress Rules](../Rules/SquadFortress.md)

Squad Fortress (`Relay`) brings classic 9-class **Quake III Fortress / Team Fortress Classic** Capture the Flag into Unreal Engine 5.9: distinct class speeds, health/armor profiles, dedicated primaries and sidearms (`Pyro` Flamethrower + Incendiary Cannon, `Spy` Tranquilizer + backstab Knife, `Engineer` Rail Pistol + Wrench), Quake-style knockback, and armored fortress soldiers battling across dual-base CTF maps.

---

## Class & Weapon Roster — Render Inspection

Click any weapon render to inspect the full-resolution image (or press **`F8`** on the local Play screen to orbit all live 3D class weapons in-engine).

| Role # | Class Name | Primary Weapon | Secondary / Tool | Q3F / TFC Inspiration | Status | Notes & Mechanics | Live Render | Concept Art |
| :---: | :--- | :--- | :--- | :--- | :---: | :--- | :---: | :---: |
| `1` | **Courier** | **Scout Nailgun** (`SM_Swift`) | — | Scout | **Implemented** | Fastest class (`MovementScale`), rapid `95 ms` nailgun, speed-boost support action | [![Swift](../Art/Gallery/q3f_swift.jpg)](../Art/Gallery/q3f_swift.jpg) | [Concept](../Art/Gallery/concept_q3f_swift.jpg) |
| `2` | **Warden** | **Pipebomb Launcher** (`SM_Bastion`) | — | Demoman | **Implemented** | Heavy `85` dmg explosive grenades/pipes, area denial & doorway traps | [![Bastion](../Art/Gallery/q3f_bastion.jpg)](../Art/Gallery/q3f_bastion.jpg) | [Concept](../Art/Gallery/concept_q3f_bastion.jpg) |
| `3` | **Medic** | **Medic Super-Nail** (`SM_Mender`) | Team Heal | Medic | **Implemented** | Rapid `115 ms` bio-nailgun + teammate healing / infection counter | [![Mender](../Art/Gallery/q3f_mender.jpg)](../Art/Gallery/q3f_mender.jpg) | [Concept](../Art/Gallery/concept_q3f_mender.jpg) |
| `4` | **Keeper** | **Soldier Rockets** (`SM_Anchor`) | — | Soldier | **Implemented** | Heavy `95` dmg rocket launcher (`32.63 cm` calibrated muzzle), rocket-jump mobility | [![Anchor](../Art/Gallery/q3f_anchor.jpg)](../Art/Gallery/q3f_anchor.jpg) | [Concept](../Art/Gallery/concept_q3f_anchor.jpg) |
| `5` | **Recon** | **Recon Laser Rifle** (`SM_Kite`) | — | Sniper | **Implemented** | Charged precision rifle (`KiteHeadDamage` headshots + armor-piercing alt trace) | [![Kite](../Art/Gallery/q3f_kite.jpg)](../Art/Gallery/q3f_kite.jpg) | [Concept](../Art/Gallery/concept_q3f_kite.jpg) |
| `6` | **Heavy / Weaver** | **Assault Cannon** (`SM_Weaver`) | — | Heavy Weapons Guy | **Implemented** | High-rate `75 ms` rotary autocannon with barrel spin-up recoil | [![Weaver](../Art/Gallery/q3f_weaver.jpg)](../Art/Gallery/q3f_weaver.jpg) | [Concept](../Art/Gallery/concept_q3f_weaver.jpg) |
| `7` | **Pyro** | **Flamethrower** (`SM_Flamethrower`) | **Incendiary Cannon** (`SM_Incendiary`) | Pyro | **Implemented** | Close-range continuous fire stream + `72` dmg fiery incendiary rocket sidearm + airblast shove | [![Flamethrower](../Art/Gallery/q3f_flamethrower.jpg)](../Art/Gallery/q3f_flamethrower.jpg) [![Incendiary](../Art/Gallery/q3f_incendiary.jpg)](../Art/Gallery/q3f_incendiary.jpg) | [Flamethrower](../Art/Gallery/concept_q3f_flamethrower.jpg) · [Incendiary](../Art/Gallery/concept_q3f_incendiary.jpg) |
| `8` | **Spy** | **Tranquilizer Gun** (`SM_Tranquilizer`) | **Backstab Knife** (`SM_Knot`) | Spy | **Implemented** | Slowing tranquilizer darts + **`115` dmg backstab melee knife** | [![Tranquilizer](../Art/Gallery/q3f_tranquilizer.jpg)](../Art/Gallery/q3f_tranquilizer.jpg) [![Knot](../Art/Gallery/cs_knot.jpg)](../Art/Gallery/cs_knot.jpg) | [Tranquilizer](../Art/Gallery/concept_q3f_tranquilizer.jpg) · [Knife](../Art/Gallery/concept_cs_knot.jpg) |
| `9` | **Engineer** | **Rail Pistol** (`SM_RailPistol`) | **Engineer Wrench** (`SM_Wrench`) | Engineer | **Implemented** | Accurate `32` dmg rail pistol + melee wrench (`48` dmg) for repair/combat | [![RailPistol](../Art/Gallery/q3f_railpistol.jpg)](../Art/Gallery/q3f_railpistol.jpg) [![Wrench](../Art/Gallery/q3f_wrench.jpg)](../Art/Gallery/q3f_wrench.jpg) | [Rail Pistol](../Art/Gallery/concept_q3f_railpistol.jpg) · [Wrench](../Art/Gallery/concept_q3f_wrench.jpg) |
| `—` | **Class Grenades (Conc / EMP / Nail / Mirv / Napalm)** | *Planned* | Class-Specific Hand Grenades | TFC / Q3F Grenades | **Missing** | Concussion-jumping (Scout/Medic), MIRV cluster (Heavy/Demo), EMP (Engineer), Hallucination (Spy) | — | — |
| `—` | **Single / Super Shotgun Shared Sidearms** | *Planned* | TFC Shared Shotguns | TFC Classic | **Missing** | Classic shared backup shotguns across Soldier, Medic, Heavy, Pyro, Engineer | — | — |

---

## Maps — Recreated vs. Classic Wishlist

| Map Name | Inspiration / Style | Status | Modes Supported | Notes |
| :--- | :--- | :---: | :--- | :--- |
| **Sunlock** | Bright symmetrical two-fortress CTF (`2Fort` / `Well` spirit) | **Implemented** | Relay CTF | Dual armored bases, exterior bridge/yard, interior flank hallways ([Map Guide](../Maps/Fortress.md)) |
| **Cableworks** | Industrial dual-base CTF fortress | **Implemented** | Relay CTF | Multi-elevation industrial lanes for heavy defense & fast Courier runs |
| **2Fort (`2fort` / `q3f_2fort`)** | Iconic moat, covered bridge, sniper battlements, sewers & spiral basement | **Missing** | Fortress CTF | The #1 most recognizable TFC/Q3F map in history |
| **Well (`well`)** | Massive train-yard yard, water tunnels & multi-story flag tower | **Missing** | Fortress CTF | Classic large-scale team offense/defense map |
| **Badlands (`badlands`)** | Red-rock canyon bridge, spiral ramps & central control | **Missing** | Fortress CTF / CP | Fast Soldier/Scout vertical canyon play |
| **Dustbowl (`dustbowl`)** | 3-stage Attack/Defend asymmetric Capture Points | **Missing** | Attack / Defend CP | Needs multi-stage CP mode (Blue attacks, Red defends) |
| **Rock2 (`rock2`)** | Prison yard, gas-chamber objective & underwater pipe infiltration | **Missing** | Objective CTF | Unique TFC keycard-to-gas-chamber infiltration classic |
| **Crossfire / Canalzone** | Classic TFC territory control | **Missing** | Territorial Control | Multi-point control-point tug-of-war |

---

## Features — Implemented vs. Missing

| Category | Feature | Status | Details |
| :--- | :--- | :---: | :--- |
| **Classes** | All **9 Core Fortress Classes** (`Courier` through `Engineer`) | **Implemented** | Distinct class speed scaling (`MovementScale`), weapons, role menu & replicated caps |
| **Sidearms** | Multi-weapon switching for `Pyro`, `Spy` & `Engineer` | **Implemented** | Independent firing audio, melee suppression, and `Incendiary` rocket classification |
| **Combat** | Spy Backstab (`115` dmg), Pyro Airblast Shove, Recon Charged Headshots | **Implemented** | Verified in `ModArena.Fortress.Weapons` & `ModArena.Fortress.RoutesAndClasses` |
| **Physics** | Quake III knockback, readable living reactions & active ragdoll bracing | **Implemented** | Shipped in v1.5.2 across all 9 classes |
| **Team CTF** | Flag capture/return, team crests, class-change spawn rules & bots | **Implemented** | Full `RelayRoles` + `RelayCrew` multiplayer verification |
| **Engineer** | **Buildable Sentry Gun (Levels 1–3), Dispenser & Teleporters** | **Missing** | Wrench upgrade/repair loop + metal resource management |
| **Spy** | **Enemy Team Disguise & Feign Death (Fake Ragdoll)** | **Missing** | Core TFC Spy infiltration mechanics |
| **Demoman** | **Remote-Detonated Sticky Pipebomb Traps (`Detpipe` / `Detpack`)** | **Missing** | Placing armed sticky pipes and detonating them remotely on command |
| **Grenades** | **Primeable Class Grenades (Concussion Jump, MIRV, EMP, Napalm)** | **Missing** | Iconic 4-second prime timer + Scout/Medic conc-jumping across bridges |
| **Medic** | **Medkit Contagion / Bio-Infection & Super-Heal Overbuff** | **Missing** | Classic TFC enemy infection spreading on contact |
| **Modes** | **Attack/Defend Control Points (`Dustbowl`) & Payload** | **Missing** | Asymmetric offense/defense modes beyond CTF |
