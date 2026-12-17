# ModArena

[Mode rules and map guide](Docs/Rules/README.md) · [Parallel work plan](Planning/ROADMAP.md) · [Development backlog](Planning/BACKLOG.md) · Run `.\Tools\Backlog.ps1` for ready tasks.

On the build PC, open **ModArena Demo** for the latest editor playtest. Press **Enter** for a solo match. **G** opens gameplay switches and **J** opens Join server. Change your display name, team preference and Rook outfit in Settings → Player profile.

**To play a mod**, press **M**, browse with **Left** and **Right**, then press **Enter** or click **Play now**. Try **Instagib** for one-hit railgun matches, [Modern Strike](Docs/SaltRun.md) for round-based combat, [Squad Fortress](Docs/Relay.md) for class-based CTF or [Unreal Shooter](Docs/Circuit.md) for nine weapons with alternate fire. To pick a map or host, choose **Customize match** instead. **Mods → Restore base game** clears the active mod.

**ModArena** and the December 16 Windows ZIP run the older 1.0.6 release. On that menu, browse to the mod, press **Down → Enter** for **Use selected mod**, then press **Enter** again from setup to start. Use matching packaged clients for the Docker room.

For a two-player room, open **ModArena Server** and follow the prompts. Press Enter at Connection to stay on this PC. For another PC on your private network choose LAN and supply the host and invited guest addresses. Choose Y at Customize for the clock, profile and gameplay switches. Keep the host window open. On the host, select **Join server → Join Docker server**. On the other PC extract the matching ZIP, start **Play Private.cmd**, then paste the host address and port in Join server. Both players choose **Ready up**. Close the server with Ctrl+C. Only loopback has been tested. This setup does not configure firewall rules.

For a listen game on this PC, choose **Host local room**. Other windows use **Join server → Join local room**. The host can apply new settings, set bot slots in Deathmatch, Team Deathmatch, Capture the Flag or Instagib, and reopen the room during play or at results. Guests can request a return with Escape. All humans have 15 seconds to agree. Docker rooms reopen automatically after 15 seconds. Both players must choose **Ready up** again. See [room controls and tests](Docs/PartyFlow.md).

[Windows package and second PC instructions](Docs/PlayerBuild.md) · [Docker verification](Docs/ShippingPair.md) · [Private issues](https://github.com/lommaj/ModArena/issues?q=label%3AModArena)

[Match feedback](Docs/MatchFeed.md) · [Timing and overtime](Docs/MatchDeadline.md)

## Fresh Unreal checkout

This Unreal project lives on the [ue5 branch](https://github.com/lommaj/ModArena/tree/ue5). On Windows with Unreal Engine 5.9, the High Characters template, C++ build tools and PowerShell 7.4 or later installed, start in a short local path with room for build output.

```powershell
git clone --branch ue5 --single-branch https://github.com/lommaj/ModArena.git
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
| F8 | Show view controls and current values |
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
