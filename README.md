# ModArena

![ModArena — Live Unreal Engine 5.9 Arena Combat in Pump House](Docs/Art/Gallery/hero_pumphouse_combat.jpg)

## Download & Play (Windows 64-bit)

Download and extract the Windows build to play without installing Unreal Engine. For multiplayer, update the client and server together. [Version 1.4.1](Docs/Release141.md) updates seven character models, fixes knife and reload presentation in Modern Strike, and replaces conventional explosion rings with debris and dust. Press **F8** on the local **Play** screen to open the asset browser.

- **Direct Download (Latest Win64 Shipping Build):** **[Download `ModArena-Windows.zip`](https://github.com/lommaj/ModArena/releases/latest/download/ModArena-Windows.zip)**
- **Self-Hosted Linux / Unraid Docker Server (Remote Play):** **[Download `modarena-server-linux-amd64.tar.gz`](https://github.com/lommaj/ModArena/releases/latest/download/modarena-server-linux-amd64.tar.gz)** · **[Unraid & Docker Setup Guide](Docs/UnraidServer.md)** (`7777/udp`, port-forward or Tailscale)
- **All Releases, Changelog & SHA-256 Checksums:** **[GitHub Releases](https://github.com/lommaj/ModArena/releases/latest)**

The [1.5.0 review notes](Docs/Release150.md) cover physical hit reactions, Damage Lab controls, first-person weapon views and the multiplayer performance comparison.

**Quick Start**
1. Download and extract **`ModArena-Windows.zip`**.
2. Open the extracted **`Windows`** folder and double-click **`Play ModArena.cmd`** (or **`ModArena.exe`**).
   *(If Windows SmartScreen warns about an unsigned indie executable on first launch, click **More info → Run anyway**.)*
3. Pick any built-in mode or loaded mod directly from the **Play** screen (`Deathmatch`, `Team Deathmatch`, `Capture the Flag`, `Instagib`, `Freeze Tag`, `InstaFreeze`, `InstaFreeze CTF`, `Modern Strike`, `Surge`, `Squad Fortress`, `Unreal Shooter`) across 6 arenas including **Orbital (Space)** — or press **`G`** for Gameplay Switches (`Low gravity`, `Double jump`, `Rocket jump`, `Bullet penetration`, `Offhand grapple` on `Q` / `Mouse4`).

[Mode rules and map guide](Docs/Rules/README.md) · [Parallel work plan](Planning/ROADMAP.md) · [Development backlog](Planning/BACKLOG.md) · Run `.\Tools\Backlog.ps1` for ready tasks.

## Visual Showcase

### Arenas & Damage Lab

| Pump House (Indoor Turbine Hall) | Spillway (Outdoor Quarry) | Damage Lab (Physics & Dismemberment) |
| :---: | :---: | :---: |
| ![Pump House](Docs/Art/PumpHouse/Final0.png) | ![Spillway](Docs/Art/Spillway/Final0.png) | ![Damage Lab — 2K PBR Gore Gibs](Docs/Art/Gallery/gore_lab_pbr_gibs.jpg) |

### Base Arena Arsenal — Quake III Arena Inspired (Live UE 5.9 · 2K PBR)

| 1 · Carbine (`Pulse`) | 2 · Combat Shotgun (`Tide`) | 3 · Rotary Chaingun (`Nova`) |
| :---: | :---: | :---: |
| ![Carbine — Pulse](Docs/Art/Gallery/q3_pulse.jpg) | ![Shotgun — Tide](Docs/Art/Gallery/q3_tide.jpg) | ![Chaingun — Nova](Docs/Art/Gallery/q3_nova.jpg) |
| **4 · Buzzsaw Gauntlet (`Flux`)** | **5 · Revolving Grenade Launcher (`Comet`)** | **6 · Rocket Launcher (`Vortex`)** |
| ![Gauntlet — Flux](Docs/Art/Gallery/q3_flux.jpg) | ![Grenade Launcher — Comet](Docs/Art/Gallery/q3_comet.jpg) | ![Rocket Launcher — Vortex](Docs/Art/Gallery/q3_vortex.jpg) |
| **7 · Tesla Lightning Gun (`Arc`)** | **8 · Magnetic Railgun (`Prism`)** | **9 · Heavy Plasma Cannon (`Eclipse`)** |
| ![Lightning Gun — Arc](Docs/Art/Gallery/q3_arc.jpg) | ![Railgun — Prism](Docs/Art/Gallery/q3_prism.jpg) | ![Plasma Cannon — Eclipse](Docs/Art/Gallery/q3_eclipse.jpg) |

### Unreal Shooter (`Circuit` Mod) Arsenal — Unreal Tournament 99 Inspired (Live UE 5.9 · 2K PBR)

| 1 · Enforcer (`Duet`) | 2 · Ripper Disc Launcher (`Loop`) | 3 · GES Bio-Rifle (`Vault`) |
| :---: | :---: | :---: |
| ![Enforcer — Duet](Docs/Art/Gallery/ut99_duet.jpg) | ![Ripper — Loop](Docs/Art/Gallery/ut99_loop.jpg) | ![Bio-Rifle — Vault](Docs/Art/Gallery/ut99_vault.jpg) |
| **4 · Pulse Gun (`Chorus`)** | **5 · Anti-Materiel Sniper (`Needle`)** | **6 · ASMD Shock Rifle (`Nexus`)** |
| ![Pulse Gun — Chorus](Docs/Art/Gallery/ut99_chorus.jpg) | ![Sniper Rifle — Needle](Docs/Art/Gallery/ut99_needle.jpg) | ![ASMD Shock Rifle — Nexus](Docs/Art/Gallery/ut99_nexus.jpg) |
| **7 · Industrial Flak Cannon (`Bloom`)** | **8 · Eightball Multi-Rocket (`Wisp`)** | **9 · Redeemer Warhead Launcher (`Crown`)** |
| ![Flak Cannon — Bloom](Docs/Art/Gallery/ut99_bloom.jpg) | ![Eightball — Wisp](Docs/Art/Gallery/ut99_wisp.jpg) | ![Redeemer — Crown](Docs/Art/Gallery/ut99_crown.jpg) |

### Modern Strike (`SaltRun` Mod) Arsenal — Counter-Strike Inspired (Live UE 5.9 · 2K PBR)

| 1 · Tactical Pistol (`Spark`) | 2 · Assault Rifle (`Wave`) | 3 · Heavy Sniper (`SaltPrism`) |
| :---: | :---: | :---: |
| ![Pistol — Spark](Docs/Art/Gallery/cs_spark.jpg) | ![Assault Rifle — Wave](Docs/Art/Gallery/cs_wave.jpg) | ![Sniper Rifle — SaltPrism](Docs/Art/Gallery/cs_saltprism.jpg) |
| **5 · Submachine Gun (`Skip`)** | **6 · Marksman DMR (`Reach`)** | **7 · Tactical Shotgun (`Fold`)** |
| ![SMG — Skip](Docs/Art/Gallery/cs_skip.jpg) | ![Marksman DMR — Reach](Docs/Art/Gallery/cs_reach.jpg) | ![Shotgun — Fold](Docs/Art/Gallery/cs_fold.jpg) |
| **8 · Medic Carbine (`Chime`)** | **9 · M9 Bayonet Knife (`Knot`)** | **0 · Silenced Recall Pistol (`Veil`)** |
| ![Medic Carbine — Chime](Docs/Art/Gallery/cs_chime.jpg) | ![Knife — Knot](Docs/Art/Gallery/cs_knot.jpg) | ![Silenced Pistol — Veil](Docs/Art/Gallery/cs_veil.jpg) |

### Squad Fortress (`Relay` Mod) Arsenal — Quake III Fortress Inspired (Live UE 5.9 · 2K PBR)

| 1 · Courier Carbine (`Swift`) | 2 · Warden Autocannon (`Bastion`) | 3 · Medic Bio-Carbine (`Mender`) |
| :---: | :---: | :---: |
| ![Courier — Swift](Docs/Art/Gallery/q3f_swift.jpg) | ![Warden — Bastion](Docs/Art/Gallery/q3f_bastion.jpg) | ![Medic — Mender](Docs/Art/Gallery/q3f_mender.jpg) |
| **4 · Keeper Siege Launcher (`Anchor`)** | **5 · Recon Flechette PDW (`Kite`)** | **6 · Engineer Plasma-Arc (`Weaver`)** |
| ![Keeper — Anchor](Docs/Art/Gallery/q3f_anchor.jpg) | ![Recon — Kite](Docs/Art/Gallery/q3f_kite.jpg) | ![Engineer — Weaver](Docs/Art/Gallery/q3f_weaver.jpg) |

<details>
<summary><strong>Studio Concept Art Gallery (36 High-Res Renders — Click to Expand)</strong></summary>

#### Base Arena Concepts (Quake III Arena Inspired)

| Carbine (`Pulse`) | Combat Shotgun (`Tide`) | Rotary Chaingun (`Nova`) |
| :---: | :---: | :---: |
| ![Pulse Concept](Docs/Art/Gallery/concept_q3_pulse.jpg) | ![Tide Concept](Docs/Art/Gallery/concept_q3_tide.jpg) | ![Nova Concept](Docs/Art/Gallery/concept_q3_nova.jpg) |
| **Buzzsaw Gauntlet (`Flux`)** | **Grenade Launcher (`Comet`)** | **Rocket Launcher (`Vortex`)** |
| ![Flux Concept](Docs/Art/Gallery/concept_q3_flux.jpg) | ![Comet Concept](Docs/Art/Gallery/concept_q3_comet.jpg) | ![Vortex Concept](Docs/Art/Gallery/concept_q3_vortex.jpg) |
| **Lightning Gun (`Arc`)** | **Railgun (`Prism`)** | **Plasma Cannon (`Eclipse`)** |
| ![Arc Concept](Docs/Art/Gallery/concept_q3_arc.jpg) | ![Prism Concept](Docs/Art/Gallery/concept_q3_prism.jpg) | ![Eclipse Concept](Docs/Art/Gallery/concept_q3_eclipse.jpg) |

#### Unreal Shooter (`Circuit` Mod) Concepts (Unreal Tournament 99 Inspired)

| Enforcer (`Duet`) | Ripper (`Loop`) | Bio-Rifle (`Vault`) |
| :---: | :---: | :---: |
| ![Duet Concept](Docs/Art/Gallery/concept_ut99_duet.jpg) | ![Loop Concept](Docs/Art/Gallery/concept_ut99_loop.jpg) | ![Vault Concept](Docs/Art/Gallery/concept_ut99_vault.jpg) |
| **Pulse Gun (`Chorus`)** | **Sniper Rifle (`Needle`)** | **ASMD Shock Rifle (`Nexus`)** |
| ![Chorus Concept](Docs/Art/Gallery/concept_ut99_chorus.jpg) | ![Needle Concept](Docs/Art/Gallery/concept_ut99_needle.jpg) | ![Nexus Concept](Docs/Art/Gallery/concept_ut99_nexus.jpg) |
| **Flak Cannon (`Bloom`)** | **Eightball Launcher (`Wisp`)** | **Redeemer (`Crown`)** |
| ![Bloom Concept](Docs/Art/Gallery/concept_ut99_bloom.jpg) | ![Wisp Concept](Docs/Art/Gallery/concept_ut99_wisp.jpg) | ![Crown Concept](Docs/Art/Gallery/concept_ut99_crown.jpg) |

#### Modern Strike (`SaltRun` Mod) Concepts (Counter-Strike Inspired)

| Tactical Pistol (`Spark`) | Assault Rifle (`Wave`) | Heavy Sniper (`SaltPrism`) |
| :---: | :---: | :---: |
| ![Spark Concept](Docs/Art/Gallery/concept_cs_spark.jpg) | ![Wave Concept](Docs/Art/Gallery/concept_cs_wave.jpg) | ![SaltPrism Concept](Docs/Art/Gallery/concept_cs_saltprism.jpg) |
| **Submachine Gun (`Skip`)** | **Marksman DMR (`Reach`)** | **Tactical Shotgun (`Fold`)** |
| ![Skip Concept](Docs/Art/Gallery/concept_cs_skip.jpg) | ![Reach Concept](Docs/Art/Gallery/concept_cs_reach.jpg) | ![Fold Concept](Docs/Art/Gallery/concept_cs_fold.jpg) |
| **Medic Carbine (`Chime`)** | **M9 Bayonet Knife (`Knot`)** | **Silenced Pistol (`Veil`)** |
| ![Chime Concept](Docs/Art/Gallery/concept_cs_chime.jpg) | ![Knot Concept](Docs/Art/Gallery/concept_cs_knot.jpg) | ![Veil Concept](Docs/Art/Gallery/concept_cs_veil.jpg) |

#### Squad Fortress (`Relay` Mod) & Photoreal Gore Gib Concepts

| Courier (`Swift`) | Warden (`Bastion`) | Medic (`Mender`) |
| :---: | :---: | :---: |
| ![Swift Concept](Docs/Art/Gallery/concept_q3f_swift.jpg) | ![Bastion Concept](Docs/Art/Gallery/concept_q3f_bastion.jpg) | ![Mender Concept](Docs/Art/Gallery/concept_q3f_mender.jpg) |
| **Keeper (`Anchor`)** | **Recon (`Kite`)** | **Engineer (`Weaver`)** |
| ![Anchor Concept](Docs/Art/Gallery/concept_q3f_anchor.jpg) | ![Kite Concept](Docs/Art/Gallery/concept_q3f_kite.jpg) | ![Weaver Concept](Docs/Art/Gallery/concept_q3f_weaver.jpg) |
| **Torn Muscle Gib (`SM_GibFlesh`)** | **Fractured Bone Gib (`SM_GibBone`)** | **Sheared Armor Gib (`SM_GibArmor`)** |
| ![Flesh Gib Concept](Docs/Art/Gallery/concept_gore_flesh.jpg) | ![Bone Gib Concept](Docs/Art/Gallery/concept_gore_bone.jpg) | ![Armor Gib Concept](Docs/Art/Gallery/concept_gore_armor.jpg) |

</details>

---

On the build PC, open **ModArena Demo** for the latest editor playtest. Press **Enter** for a solo match. **G** opens gameplay switches and **J** opens Join server. Change your display name, team preference and Rook outfit in Settings → Player profile.

On the local **Play** screen, click **Asset browser** or press **F8**. Press **Ctrl+F** to search names and paths, filter by folder and type, then step through results with the arrow keys. Drag a model to orbit it, scroll to zoom, or select **Spin**. Use **Play** for audio and **Copy path** to identify an asset when reporting a problem. Press **Esc** to return. The browser lists the installed game's Unreal assets and loose announcer WAVs. Blueprint entries use labeled reference rigs. Packaged games can only list content included in that build.

**To play a mod**, press **M**, browse with **Left** and **Right**, then press **Enter** or click **Play now**. Try **Instagib** for one-hit railgun matches, [Modern Strike](Docs/SaltRun.md) for round-based combat, [Squad Fortress](Docs/Relay.md) for class-based CTF or [Unreal Shooter](Docs/Circuit.md) for nine weapons with alternate fire. To pick a map or host, choose **Customize match** instead. **Mods → Restore base game** clears the active mod.

**ModArena** and the December 16 Windows ZIP run the older 1.0.6 release. On that menu, browse to the mod, press **Down → Enter** for **Use selected mod**, then press **Enter** again from setup to start. Use matching packaged clients for the Docker room.

For a two-player room, open **ModArena Server** and follow the prompts. Press Enter at Connection to stay on this PC. For another PC on your private network choose LAN and supply the host and invited guest addresses. Choose Y at Customize for the clock, profile and gameplay switches. Keep the host window open. On the host, select **Join server → Join Docker server**. On the other PC extract the matching ZIP, start **Play Private.cmd**, then paste the host address and port in Join server. Both players choose **Ready up**. Close the server with Ctrl+C. Only loopback has been tested. This setup does not configure firewall rules.

For a listen game on this PC, choose **Host local room**. Other windows use **Join server → Join local room**. The host can apply new settings, set bot slots in Deathmatch, Team Deathmatch, Capture the Flag or Instagib, and reopen the room during play or at results. Guests can request a return with Escape. All humans have 15 seconds to agree. Docker rooms reopen automatically after 15 seconds. Both players must choose **Ready up** again. See [room controls and tests](Docs/PartyFlow.md).

[Windows package and second PC instructions](Docs/PlayerBuild.md) · [Internet & P2P hosting](Docs/NetworkingP2P.md) · [Docker verification](Docs/ShippingPair.md) · [Private issues](https://github.com/lommaj/ModArena/issues?q=label%3AModArena)

[Match feedback](Docs/MatchFeed.md) · [Timing and overtime](Docs/MatchDeadline.md)

## Fresh Unreal checkout

The default branch, `main`, contains the Unreal project. On Windows with Unreal Engine 5.9, the High Characters template, C++ build tools and PowerShell 7.4 or later installed, start in a short local path with room for build output.

```powershell
git clone https://github.com/lommaj/ModArena.git
Set-Location ModArena
.\Tools\TestArtInventory.ps1 -RestoreTemplate -CheckSources
.\BuildLab.ps1 -Test
```

If Unreal is installed elsewhere, pass `-EngineRoot` to both scripts. Git contains the original assets including Courier. The first check restores the Epic dependencies from the local engine install and verifies the [art inventory](Docs/Art/Inventory.md). Keep packaged games, derived data, local credentials, intermediates and review captures outside Git. See [Windows packaging](Docs/Packaging.md) for build output locations.

## Choose an arena

Start Deathmatch or Team Deathmatch on **Pump House**, **Spillway** or **Foundry**. Capture the Flag uses **Sunlock** and **Cableworks**. Select Free practice to learn a route without bots. All layouts are built at runtime on Entry.

- [Pump House](Docs/Maps/PumpHouse.md) has a turbine aisle, covered service lanes, stairs and an upper loop.
- [Spillway](Docs/Maps/Spillway.md) has a quarry ridge, channel, covered culvert and overhead crossing.
- Foundry remains the original movement and combat reference.

[First arena review and route times](Docs/ArenaReview.md) · [Environment sources and licenses](Docs/Art/SurfaceSources.md)

Use **1–9** to select a weapon, scroll to cycle or press **Q** for the previous weapon. The editor HUD labels the nine base slots **Carbine, Shotgun, Machine Gun, Gauntlet, Grenade Launcher, Rocket Launcher, Lightning Gun, Railgun** and **Plasma Cannon**. The older ZIP labels them Pulse, Tide, Nova, Flux, Comet, Vortex, Arc, Prism and Eclipse, in that order. The carbine is always available. Collect the others at shared pickups. Watch the HUD for ammo, armor and objectives. Hold **Tab** for standings.

| Control | Action |
| --- | --- |
| Esc or F10 | Open or close the menu. Choose Play, Free run, Damage lab, settings or Quit. |
| WASD and mouse | Move and look |
| Hold Space | Chain jumps. Turn into a strafe to accelerate in the air |
| Left mouse | Primary fire |
| Right mouse | Hold to zoom in stock modes. Toggle aim in Modern Strike. Use alternate fire in Unreal Shooter or a class action in Squad Fortress. |
| V | Heal or recall with the corresponding Modern Strike kit. |

| F3 | Swap Standard and Orbit rules on the current map |
| F4 | Cycle maps |
| F5 | Toggle free run |
| F6 | Switch between Field and Clear camera treatments |
| F7 | Hide or restore the full HUD for clean views |
| F8 | Open the asset browser on the local Play screen. During a match, show view controls and current values. |
| [ and ] | Change horizontal field of view |
| - and = | Change mouse sensitivity |
| I | Invert vertical mouse input |
| Backspace | Reset look settings and use the active profile's FOV |
| R | Restart the round |
| F2 | Open the damage lab |
| F1 in the lab | Return to your previous map and rules |
| Enter at solo results | Play again |

[Controls, bot tracking and Freeze Tag team scoring](Docs/AimingAndFreeze.md)

Field adds fine grain, a vignette, subtle color fringing and a cooler grade. Clear uses the original treatment. Both keep the same aiming axis and disable motion blur. Camera preferences persist locally. Hiding the HUD lasts until you toggle it again or restart the map.

### Practice and display options

Open **Escape → Practice bots** to change between Normal and Hard during a solo round. The choice lasts through map changes and lab visits. F5 starts Free Run without bots. Select **Reticle → Contrast** for a yellow center on bright backgrounds. A miss appears near the reticle, a frag near the score and health changes above your vitals.

**Settings → Render scale** cycles between Auto, TSR 50% and Native 100% on supported Windows clients. Auto leaves the decision to Unreal. At 3840 × 2160, TSR 50% renders the scene at 1920 × 1080 and keeps the HUD at 3840 × 2160. Native 100% renders both at the output resolution. The choice persists across sessions and leaves frame timing uncapped. [View the measured performance](Docs/Performance.md).

On a compatible Windows client, select **Escape → NVIDIA Reflex → On**. The preference is saved and normal rendering stays uncapped. [NVIDIA settings and measurements](Docs/NVIDIA.md) cover supported hardware, fallback behavior and the planned 1080p to 4K DLSS test. This build does not include DLSS.

## Build and verify

From PowerShell at the project root, run `.\BuildLab.ps1 -Test` to compile the editor target and check the damage lab. Then run `.\Tools\TestArena.ps1` for both rule sets across all three maps. Run `.\Tools\TestRoutes.ps1` for fixed-step course tests or add `-Photos` to capture the new environments. For [movement measurements](Docs/ArenaReview.md), use `-Map Foundry -Render -Rates 60,120` to test actual offscreen frame caps or `-Map Foundry -Rates 60,120,240,360,600,1000` to simulate fast updates without rendering. Only the test processes use those limits. Run `.\Tools\InstallLobbyShortcut.ps1` to recreate the Windows desktop shortcut. Add `-Render` to `TestArena.ps1` to request screenshots and check Nanite data. Build with the editor closed. See [modding and hosting](Mods/README.md) for architecture and limitations.

Tools/Foundry.py and Tools/Environment.py build the shared assets. The latter imports the CC0 maps in Tools/SurfaceSources into Content/Environment/Common. The generated panel and alloy material are tracked under Content/Foundry. The project targets DirectX 12 and shader model 6 with Lumen and virtual shadow maps. Nanite is enabled on the architectural panel mesh. Characters use ordinary skeletal animation.

## Damage lab

Press **F2** in the demo and **F1** to return. See the [lab controls and rendered previews](Docs/GoreLab.md). You can also run PlayLab.cmd on this machine, or open ModArena.uproject and press Play. The room appears at runtime in the engine Entry map. The editor viewport before Play is empty. First launch can take several minutes to compile shaders.

| Input | Result |
| --- | --- |
| Left click | Local hit mark and spray on the model |
| Right click | Remove a head or limb branch, or mark the torso |
| Left / right click a loose part | Kick it or break it down into gibs |
| Left / right click glass | Left click to crack, click again for a hole, right click for full release |
| C | Reset with or without three movable cargo cases. Click a case to push it. |
| H | Toggle the timber cover. Click a board to chip it and right-click to break it. |
| J / M | Toggle the Relay armor and cycle motion clips. |
| G | Break the pane and watch glass contacts and HP |
| V | Reset and move the pane to compare hits and misses |
| T / Z | Toggle one-fifth speed or toggle zoom at the cursor |
| 1 / 2 / 3 | Select small, medium or large waves |
| B | Trigger the selected wave. Left Shift + B places the center at the cursor |
| R | Reset the mannequin, health, glass and effects |
| Tab | Swap Manny and Quinn and reset |

The lab accepts up to 32 ordinary mannequin hits per reset. Another blast is available after the pulse fades, within the lab effect budget. A lost head, thigh or calf initiates ragdoll. The torso stays intact. Joint selection walks up the skeleton from the collision bone. There are thirteen supported branches, including hands and feet. Individual clickable areas depend on the physics asset.

### Engine location and lab checks

Use PowerShell from the project folder with the editor closed. Run `.\BuildLab.ps1 -Test`. Pass -EngineRoot for another UE 5.9 installation. Set UE_ROOT for PlayLab.cmd if the engine lives outside the default location. The script restores the ignored Content/Characters directory from the installed UE 5.9 High Characters template on a fresh checkout. Keep third-party or custom characters in separate folders. The engine template assets remain subject to Epic's terms.

The -LabTest game option tests impacts, branch removal, loose parts, shard damage, blasts and cleanup on both mannequins. Run `.\Tools\TestLabPhotos.ps1` for a rendered single-model pass. -LabShots additionally requests screenshots during a rendered test. The headless test cannot assess materials or deformation.

## Prototype boundaries

The damage lab remains local. The two armored template characters use the UE mannequin skeleton. Detached pieces use a frozen pose with unrelated bones collapsed to the joint. Chaos simulates loose pieces in the lab and arenas. Relay adds mechanical sleeves and coupling faces to the template skeleton. Triangles can stretch near cuts, and the collision capsules only approximate the visible pose. The character uses Chaos ragdoll physics. Wound caps, droplets and stains use tinted geometry. There are no authored anatomical interiors or texture masks. The lab demonstrates impacts separately from arena scoring. Loopback testing covers independent clients, scoring, respawns and reconnects. The installed editor distribution cannot produce the dedicated server binary. Glass in the lab uses Chaos rigid bodies with generated convex hulls.

## License

ModArena's source code, tooling, mod definitions, documentation, and original project assets are released under the [MIT License](LICENSE).

- Environment surface textures sourced from Poly Haven ([Docs/Art/SurfaceSources.md](Docs/Art/SurfaceSources.md)) are dedicated under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
- Unreal Engine runtime components and template assets (such as the gitignored `Content/Characters` mannequin templates restored from a local UE 5.9 installation) remain subject to the Epic Games Unreal Engine EULA.

