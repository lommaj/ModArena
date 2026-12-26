# Modern Strike (`SaltRun`) — Counter-Strike 1.6 Inspired

![Modern Strike — Live Combat in Saltworks](../Art/Gallery/banner_modern_strike.jpg)

> **Launch in-game:** Press **`M`** → select **Modern Strike** → **Play now** (or Docker `MODE=SALTRUN ARENA=Saltworks`).  
> **Quick reference:** [SaltRun Design Doc](../SaltRun.md) · [Buy Menu & Economy](../SaltShop.md) · [Modern Strike Rules](../Rules/ModernStrike.md)

Modern Strike (`SaltRun`) is a tactical, round-based **Defusal** total conversion inspired by **Counter-Strike 1.6**: full dollar economy and round accounting ledger, **`B` buy menu** with auto-close on buy, kevlar/helmet/defuse kit/grenades, CS-style multi-slot inventory with floor drops and pickups, **Counter-Strike hit tagging** (no arcade knockback), and 9 realistic multi-material firearms with detachable magazines.

---

## Weapon Roster & Render Inspection

Click any weapon render to inspect the full-resolution image (or press **`F8`** on the local Play screen to orbit the live 3D mesh in-engine).

| Slot / Buy # | Display Name | Internal ID / Mesh | CS 1.6 Inspiration | Cost | Kill Reward | Status | Notes & Mechanics | Live Render | Concept Art |
| :---: | :--- | :--- | :--- | :---: | :---: | :---: | :--- | :---: | :---: |
| Sidearm (`1`) | **Pistol** | `Spark` (`SM_Spark`) | Glock / USP Starter | Free | `$300` | **Implemented** | Semi-auto tactical starter sidearm, detachable magazine, CS tagging | [![Spark](../Art/Gallery/cs_spark.jpg)](../Art/Gallery/cs_spark.jpg) | [Concept](../Art/Gallery/concept_cs_spark.jpg) |
| Primary (`2`) | **Assault Rifle** | `Wave` (`SM_Wave`) | AK-47 / M4A1 | `$2,700` | `$300` | **Implemented** | Main tactical rifle, `110 ms` cadence, `36` dmg, ADS toggle, magazine reload | [![Wave](../Art/Gallery/cs_wave.jpg)](../Art/Gallery/cs_wave.jpg) | [Concept](../Art/Gallery/concept_cs_wave.jpg) |
| Primary (`3`) | **Sniper Rifle** | `SaltPrism` (`SM_SaltPrism`) | AWP | `$4,750` | `$100` | **Implemented** | High-impact bolt-action sniper (`115` dmg), scope zoom, heavy penetration | [![SaltPrism](../Art/Gallery/cs_saltprism.jpg)](../Art/Gallery/cs_saltprism.jpg) | [Concept](../Art/Gallery/concept_cs_saltprism.jpg) |
| Primary (`4`) | **SMG** | `Skip` (`SM_Skip158`) | MP5 / MAC-10 | `$1,250` | `$600` | **Implemented** | Fast `85 ms` eco-round submachine gun, high mobility, `$600` kill bonus | [![Skip](../Art/Gallery/cs_skip.jpg)](../Art/Gallery/cs_skip.jpg) | [Concept](../Art/Gallery/concept_cs_skip.jpg) |
| Primary (`5`) | **Marksman Rifle** | `Reach` (`SM_Reach158`) | Scout / SG550 / AUG | `$3,300` | `$300` | **Implemented** | Semi-auto precision DMR (`53` dmg), scoped mid-to-long lane control | [![Reach](../Art/Gallery/cs_reach.jpg)](../Art/Gallery/cs_reach.jpg) | [Concept](../Art/Gallery/concept_cs_reach.jpg) |
| Primary (`6`) | **Shotgun** | `Fold` (`SM_Fold158`) | M3 / XM1014 | `$1,800` | `$900` | **Implemented** | 8-pellet 2D circular buckshot cone, `$900` close-quarters kill reward | [![Fold](../Art/Gallery/cs_fold.jpg)](../Art/Gallery/cs_fold.jpg) | [Concept](../Art/Gallery/concept_cs_fold.jpg) |
| Primary (`7`) | **Medic Rifle** *(Defenders)* | `Chime` (`SM_Chime158`) | Defender Support Carbine | `$3,100` | `$300` | **Implemented** | Defenders-only rifle + **`V`** heal utility | [![Chime](../Art/Gallery/cs_chime.jpg)](../Art/Gallery/cs_chime.jpg) | [Concept](../Art/Gallery/concept_cs_chime.jpg) |
| Melee (`3` / `9`) | **Knife** | `Knot` (`SM_Knot158`) | M9 Bayonet Knife | Free | `$1,500` | **Implemented** | Always owned in knife slot, fast thrust animation, `$1,500` kill bonus | [![Knot](../Art/Gallery/cs_knot.jpg)](../Art/Gallery/cs_knot.jpg) | [Concept](../Art/Gallery/concept_cs_knot.jpg) |
| Sidearm (`8`) | **Recall Pistol** *(Attackers)* | `Veil` (`SM_Veil158`) | Silenced Tactical Pistol | `$700` | `$300` | **Implemented** | Attackers-only suppressed sidearm + **`V`** recall utility | [![Veil](../Art/Gallery/cs_veil.jpg)](../Art/Gallery/cs_veil.jpg) | [Concept](../Art/Gallery/concept_cs_veil.jpg) |
| Utility | **HE / Smoke / Flashbang** | `SaltGrenades` | HE / Smoke / Flash | `$300` / `$300` / `$200` | — | **Implemented** | Replicated physics throws, explosive fragmentation, vision-blocking smoke, flash blind | *In-game grenade rigs* | — |
| Gear | **Kevlar / Vest+Helmet / Defuse Kit** | `SaltShop` | CS Tactical Gear | `$650` / `$1,000` / `$400` | — | **Implemented** | Armor absorption, helmet headshot protection (`$350` upgrade), faster bomb defusal | *Buy Menu cards* | — |
| Sidearm (`[X]`) | **Desert Eagle (.50 AE)** | `Deagle` (`SM_Deagle158`) | Desert Eagle (.50 AE) | `$700` | `$300` | **Implemented** | Heavy hand cannon (`140` headshot, high penetration, detachable mag) | [![Deagle](../Art/Gallery/cs_deagle.jpg)](../Art/Gallery/cs_deagle.jpg) | *Atelier PBR* |
| Primary (`[M]`) | **M4A1-S Carbine** *(Defenders)* | `M4A1S` (`SM_M4A1S158`) | M4A1-S Silenced Rifle | `$2,900` | `$300` | **Implemented** | Defenders-only rifle with **toggleable suppressor (`RMB`)**, stealth radar suppression, detachable mag | [![M4A1-S](../Art/Gallery/cs_m4a1s.jpg)](../Art/Gallery/cs_m4a1s.jpg) | *Atelier PBR* |
| Utility (`[V]`) | **Molotov / Incendiary Grenade** | `SaltGrenades` | Area-Denial Fire | `$400` | — | **Implemented** | Shatters into 7s floor fire zone (`12` dmg/0.35s); **extinguished on contact by Smoke grenades** | *In-game fire rig* | — |

---

## Maps — Recreated vs. Classic Wishlist

| Map Name | Inspiration / Style | Status | Sites / Layout | Notes |
| :--- | :--- | :---: | :--- | :--- |
| **Saltworks** | Classic desert industrial 3-lane defusal (`de_dust2` spirit) | **Implemented** | **A & B Bomb Sites** | Sunlit concrete/shipping-container lanes, mid control, A/B plant zones ([Map Guide](../Maps/Saltworks.md)) |
| **Dust II (`de_dust2`)** | Iconic Long A / Catwalk / Mid Doors / B Tunnels | **Implemented** | A & B Sites | Elevated T-Spawn, Suicide, wallbangable Wood Mid/Long/B Doors, Xbox, Catwalk, elevated A Site & Goose (`DustII`) |
| **Inferno (`de_inferno`)** | Banana choke, Apartments, Arch & tight Courtyard | **Implemented** | A & B Sites | Banana Half-Wall & Car, stone Fountain B Site, wallbangable Drywall Apartments balcony & Boiler (`Inferno`) |
| **Nuke (`de_nuke`)** | Stacked upper/lower industrial reactor sites | **Implemented** | Stacked A / B | Vertical stacked Upper A over Lower B, wallbangable Hut/Squeaky/grate Sheet Metal, Heaven & Yard (`Nuke`) |
| **Mirage (`de_mirage`)** | Mid Window, Connector, Palace & B Apartments | **Missing** | A & B Sites | High-skill smoke execute and mid-split layout |
| **Office (`cs_office`)** | Classic indoor hostage rescue | **Implemented** | Hostage Rescue | Snow courtyard CT Rescue Zone, impenetrable Brick facade, wallbangable Drywall cubicles/Paper/Projector (`Office`) |
| **Aztec (`de_aztec`)** | Rain-soaked stone bridge & double doors | **Missing** | A & B Sites | Nostalgic CS 1.6 visual showcase |

---

## Features — Implemented vs. Missing

| Category | Feature | Status | Details |
| :--- | :--- | :---: | :--- |
| **Economy** | CS Dollar Economy, Loss-Streak Bonus, Kill Rewards & Plant/Defuse Cash | **Implemented** | `$800` start, `$300` plant/defuse, `$800` plant-loss bonus, per-weapon kill payouts |
| **Buy Menu** | **`B` Toggle Buy Menu, Auto-Close on Buy, Left/Right Nav, Shift-Click Multi-Buy** | **Implemented** | Replicated shop RPCs, buy-zone & buy-timer enforcement, team gear restrictions |
| **Inventory** | True CS Multi-Slot Loadout (`Primary + Sidearm + Knife + Grenades`) + Floor Drops | **Implemented** | `SaveActiveSlotAmmo()` preserves exact per-weapon ammo across drops/pickups (`18/18` transfer checkpoints verified) |
| **Objective** | Replicated Bomb Plant, Countdown, Defusal & Overtime Series | **Implemented** | Full A/B site defusal loop exposed in lobby & Docker (`MODE=SALTRUN`) |
| **Combat Physics** | **Counter-Strike Hit Tagging** (`30–65%` slowdown, `0.45 s` recovery, zero knockback) | **Implemented** | Shipped in v1.5.2 — plus readable running leg-hit stride hitch & backward death falls |
| **Presentation** | Dedicated 1P Left Hand (`SK_Glove_L`), Matte Tactical Cuffs & Detachable Mag Reloads | **Implemented** | Clean two-handed rifle/pistol holds across all 9 firearms |
| **Gunplay** | **Recoil Spray Patterns, Movement Inaccuracy & Material Wallbangs** | **Implemented** | Deterministic per-weapon recoil + velocity/jump/crouch spread + **material-calibrated wallbangs** (Wood/Drywall/Metal/Sandstone penetrable; solid Brick impenetrable) |
| **Movement** | **Silent Walk (`Shift`) & Crouch (`Ctrl`)** | **Implemented** | Silent walk mutes footsteps (`0.56x` speed); crouch tightens spray & accuracy (`0.48x` speed) |
| **Objective** | **Hostage Rescue (`cs_office`) Game Mode** | **Implemented** | 2 hostages with `[E]` carry (`0.80x` speed, `+$300`), CT Courtyard Rescue Zone (`+$1000` + round win) & bot AI |
| **HUD / UI** | **Tactical Minimap Radar (Spotted Enemies, Bomb/Hostages, Smoke Cover)** | **Implemented** | Top-left radar showing teammates, spotted/unsilenced enemies (occluded by Smoke), bomb/hostages & sites |
| **Economy** | **Half-Time Side Swap (MR6 / MR12) & Pistol-Round Economy Reset** | **Implemented** | Automatic Attacker/Defender swap & `$800` reset at halftime (`Target=7` or `13`) |
| **Spectator** | **1P / 3P Teammate Spectating (`LMB`/`RMB` Cycle, `Space` Toggle)** | **Implemented** | Seamless dead-teammate camera cycling with public-only HUD card |
