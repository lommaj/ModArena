# Squad Fortress (`Relay`) — Quake III Fortress & TFC Inspired

![Squad Fortress — Live CTF Action on Sunlock](../Art/Gallery/banner_squad_fortress.jpg)

> **Launch in-game:** Press **`M`** → select **Squad Fortress** → **Play now** (or Docker `MODE=RELAY ARENA=Sunlock`).  
> **Quick reference:** [Class controls and stats](../FortressClasses.md) · [Relay Design Doc](../Relay.md) · [Role Selection Menu](../RelayMenu.md) · [Squad Fortress Rules](../Rules/SquadFortress.md)

Squad Fortress (`Relay`) brings classic 9-class **Quake III Fortress / Team Fortress Classic** Capture the Flag into Unreal Engine 5.9: distinct class speeds, health/armor profiles, dedicated primaries and sidearms (`Pyro` Flamethrower + Incendiary Cannon, `Spy` Tranquilizer + backstab Knife, `Engineer` Rail Pistol + Wrench), Quake-style knockback, and armored fortress soldiers battling across dual-base CTF maps.

---

## Class & Weapon Roster — Render Inspection

The gallery includes earlier weapon designs. Click any weapon render to inspect the full-resolution image (or press **`F8`** on the local Play screen to orbit all live 3D class weapons in-engine).

| Role # | Class Name | Primary Weapon | Secondary / Tool | Q3F / TFC Inspiration | Status | Notes & Mechanics | Live Render | Concept Art |
| :---: | :--- | :--- | :--- | :--- | :---: | :--- | :---: | :---: |
| `1` | **Courier** | **Scout Nailgun** (`SM_Swift158`) | Shotgun | Scout | **Implemented** | Fastest class, nailgun, haste and Spy detection | [![Swift](../Art/Gallery/q3f_swift.jpg)](../Art/Gallery/q3f_swift.jpg) | [Concept](../Art/Gallery/concept_q3f_swift.jpg) |
| `2` | **Warden** | **Pipebomb Launcher** (`SM_Bastion158`) | Shotgun | Demoman | **Implemented** | Heavy `85` dmg explosive grenades/pipes, area denial & doorway traps | [![Bastion](../Art/Gallery/q3f_bastion.jpg)](../Art/Gallery/q3f_bastion.jpg) | [Concept](../Art/Gallery/concept_q3f_bastion.jpg) |
| `3` | **Medic** | **Medic Super-Nail** (`SM_Mender158`) | Injector | Medic | **Implemented** | Rapid `115 ms` bio-nailgun + teammate healing / infection counter | [![Mender](../Art/Gallery/q3f_mender.jpg)](../Art/Gallery/q3f_mender.jpg) | [Concept](../Art/Gallery/concept_q3f_mender.jpg) |
| `4` | **Soldier / Anchor** | **Soldier Rockets** (`SM_Anchor158`) | Shotgun | Soldier | **Implemented** | Heavy `95` dmg rocket launcher (`32.63 cm` calibrated muzzle), rocket-jump mobility | [![Anchor](../Art/Gallery/q3f_anchor.jpg)](../Art/Gallery/q3f_anchor.jpg) | [Concept](../Art/Gallery/concept_q3f_anchor.jpg) |
| `5` | **Sniper / Kite** | **Recon Laser Rifle** (`SM_Kite158`) | — | Sniper | **Implemented** | Hold right click to focus, hold left click to fire, Z for piercing fire | [![Kite](../Art/Gallery/q3f_kite.jpg)](../Art/Gallery/q3f_kite.jpg) | [Concept](../Art/Gallery/concept_q3f_kite.jpg) |
| `6` | **Heavy / Weaver** | **Assault Cannon** (`SM_Weaver158`) | Shotgun | Heavy Weapons Guy | **Implemented** | Hold primary for a `480 ms` spin-up, then fire every `75 ms`. Eight violet sectors show full spin. Counter fire briefly lights all eight. | [![Weaver](../Art/Gallery/q3f_weaver.jpg)](../Art/Gallery/q3f_weaver.jpg) | [Concept](../Art/Gallery/concept_q3f_weaver.jpg) |
| `7` | **Pyro** | **Flamethrower** (`SM_Flamethrower158`) | **Incendiary Cannon** (`SM_Incendiary158`) | Pyro | **Implemented** | Close-range continuous fire stream + `72` dmg fiery incendiary rocket sidearm + airblast shove | [![Flamethrower](../Art/Gallery/q3f_flamethrower.jpg)](../Art/Gallery/q3f_flamethrower.jpg) [![Incendiary](../Art/Gallery/q3f_incendiary.jpg)](../Art/Gallery/q3f_incendiary.jpg) | [Flamethrower](../Art/Gallery/concept_q3f_flamethrower.jpg) · [Incendiary](../Art/Gallery/concept_q3f_incendiary.jpg) |
| `8` | **Spy** | **Tranquilizer Gun** (`SM_Tranquilizer158`) | **Backstab Knife** (`SM_Knot158`) | Spy | **Implemented** | Slowing tranquilizer darts + **`300` dmg backstab melee knife** | [![Tranquilizer](../Art/Gallery/q3f_tranquilizer.jpg)](../Art/Gallery/q3f_tranquilizer.jpg) [![Knot](../Art/Gallery/cs_knot.jpg)](../Art/Gallery/cs_knot.jpg) | [Tranquilizer](../Art/Gallery/concept_q3f_tranquilizer.jpg) · [Knife](../Art/Gallery/concept_cs_knot.jpg) |
| `9` | **Engineer** | **Rail Pistol** (`SM_RailPistol158`) | **Engineer Wrench** (`SM_Wrench158`) | Engineer | **Implemented** | Accurate `32` dmg rail pistol + melee wrench (`48` dmg) for repair/combat | [![RailPistol](../Art/Gallery/q3f_railpistol.jpg)](../Art/Gallery/q3f_railpistol.jpg) [![Wrench](../Art/Gallery/q3f_wrench.jpg)](../Art/Gallery/q3f_wrench.jpg) | [Rail Pistol](../Art/Gallery/concept_q3f_railpistol.jpg) · [Wrench](../Art/Gallery/concept_q3f_wrench.jpg) |
| `G` (Hold) | **Class Grenades (Conc / MIRV / EMP / Napalm / Frag)** | `ARelayGrenade` | 4s Primeable Class Grenades | TFC / Q3F Grenades | **Implemented** | Hold `G` to prime (4s fuse): Scout/Medic handheld Conc-Jump, Demo/Heavy MIRV, Engineer EMP (`180` building dmg), Pyro Napalm | *Replicated grenade rigs* | — |
| `Q` / Scroll | **Shared Backup Shotgun Sidearm** | `Tide` (`SM_Tide`) | TFC Shared Shotgun | TFC Classic | **Implemented** | Available as slot 2 sidearm on Courier, Warden, Anchor & Heavy | [![Tide](../Art/Gallery/q3_tide.jpg)](../Art/Gallery/q3_tide.jpg) | *Shared sidearm* |

---

## Maps — Recreated vs. Classic Wishlist

| Map Name | Inspiration / Style | Status | Modes Supported | Notes |
| :--- | :--- | :---: | :--- | :--- |
| **Sunlock** | Bright symmetrical two-fortress CTF (`2Fort` / `Well` spirit) | **Implemented** | Relay CTF | Dual armored bases, exterior bridge/yard, interior flank hallways ([Map Guide](../Maps/Fortress.md)) |
| **Cableworks** | Industrial dual-base CTF fortress | **Implemented** | Relay CTF | Multi-elevation industrial lanes for heavy defense & fast Courier runs |
| **2Fort (`2fort` / `q3f_2fort`)** | Iconic moat, covered bridge, sniper battlements, sewers & flag vaults | **Implemented** | Relay CTF | Classic twin battlements, center bridge ramp & north/south sewer routes (`Mods/Fortress/2Fort.map.json`) |
| **Well (`well`)** | Massive rail-yard, freight cars & multi-route overpass | **Implemented** | Relay CTF | Wide industrial rail yard with twin water towers & central overpass (`Mods/Fortress/Well.map.json`) |
| **Badlands (`badlands`)** | Red-rock canyon bridge, spiral ramps & central spire | **Implemented** | Relay CTF | Elevated central spire ridge + canyon gullies (`Mods/Fortress/Badlands.map.json`) |
| **Dustbowl (`dustbowl`)** | 3-stage Attack/Defend asymmetric Capture Points | **Implemented** | Attack / Defend (`AD`) | Sequential 3-stage Control Points (`Gully`, `Minehouse`, `Silo`) — Red attacks, Blue defends (`Mods/Fortress/Dustbowl.map.json`) |
| **Rock2 (`rock2`)** | Prison yard, gas-chamber objective & underwater pipe infiltration | **Missing** | Objective CTF | Unique TFC keycard-to-gas-chamber infiltration classic |
| **Crossfire / Canalzone** | Classic TFC territory control | **Missing** | Territorial Control | Multi-point control-point tug-of-war |

---

## Features — Implemented vs. Missing

| Category | Feature | Status | Details |
| :--- | :--- | :---: | :--- |
| **Classes** | All **9 Core Fortress Classes** (`Courier` through `Engineer`) | **Implemented** | Distinct class speed scaling (`MovementScale`), weapons, role menu & replicated caps |
| **Sidearms** | Weapon switching for every class except Sniper | **Implemented** | Independent firing audio, melee suppression, and `Incendiary` rocket classification |
| **Combat** | Spy Backstab (`300` dmg), Pyro Airblast Shove, Recon Charged Headshots | **Implemented** | Strike from behind with the knife, use alternate fire to push or extinguish, or hold the scope to build rifle focus |
| **Physics** | Quake III knockback, readable living reactions & active ragdoll bracing | **Implemented** | Shipped in v1.5.2 across all 9 classes |
| **Team CTF** | Flag capture/return, team crests, class-change spawn rules & bots | **Implemented** | Full `RelayRoles` + `RelayCrew` multiplayer verification |
| **Engineer** | **Buildable Sentry Gun (Levels 1–3), Dispenser & Teleporters** | **Implemented** | Metal pool (`200`), `Z/X/V/N` deployment, Wrench repair/upgrade (`Lv1 → Lv2 twin rotary → Lv3 rockets with splash`), linked Teleporters w/ telefragging |
| **Spy** | **Enemy Team Disguise (`Z`) & Feign Death (`X`)** | **Implemented** | Replicated enemy outfit swap (fools Sentries, breaks on attack) + Feign Death collapse + Tranquilizer slow |
| **Demoman** | **Remote-Detonated Sticky Pipebomb Traps (`RMB` / `Z`)** | **Implemented** | Stick up to 8 armed `ARelayDetpipe` traps on floors/walls & detonate remotely (`Z`), including sticky-jumping |
| **Grenades** | **Primeable Class Grenades (`G` Hold: Conc, MIRV, EMP, Napalm, Frag)** | **Implemented** | Authentic 4-second prime timer + handheld Scout/Medic Conc-Jumping & EMP building damage |
| **Medic** | **Bio-Infection Contagion & Team Heal Cure** | **Implemented** | Injecting an enemy applies spreading 10s bio-infection (contagious within `140 cm`), cured by Medic heal pulse |
| **Modes** | **Attack/Defend Control Points (`Dustbowl` / `AD`)** | **Implemented** | Sequential 3-stage asymmetric Capture Points in Lobby & Docker (`MODE=RELAY_AD ARENA=Dustbowl`) |
