# ModArena

[Parallel work plan](Planning/ROADMAP.md) · [Development backlog](Planning/BACKLOG.md) · Run `.\Tools\Backlog.ps1` for ready tasks.

Double-click **ModArena Demo** on the Windows desktop. The shortcut runs the latest locally built game through Unreal Engine 5.9. Allow time for shaders on the first launch. The shortcut opens the solo arena. Press Escape for arenas and match types, then G for rule switches. The [private issue tracker](https://github.com/lommaj/ModArena/issues?q=label%3AModArena) tracks UE5 work separately from the Godot history. See [room selection, controls and the two-client proof](Docs/Session.md) for the local network rehearsal.

## Choose an arena

The desktop demo starts inside **Pump House**. Press **F4** to cycle through **Spillway**, **Foundry**, then **Pump House**. Press **F5** to toggle a bot-free run. Both actions restart the round. F3 changes rules independently. All three layouts are built at runtime on Entry.

- [Pump House](Docs/Maps/PumpHouse.md) has a turbine aisle, covered service lanes, stairs and an upper loop.
- [Spillway](Docs/Maps/Spillway.md) has a quarry ridge, channel, covered culvert and overhead crossing.
- Foundry remains the original movement and combat reference.

[First arena review and route times](Docs/ArenaReview.md) · [Environment sources and licenses](Docs/Art/SurfaceSources.md)

Reach 12 frags on Standard or 8 on Orbit. Dodge orange projectiles, cross the green center pickup for health and use the glowing arrows to reach the two upper lanes. The timer stops at the frag limit.

| Control | Action |
| --- | --- |
| Esc or F10 | Open or close the menu. Choose Play, Free run, Damage lab, settings or Quit. |
| WASD and mouse | Move and look |
| Hold Space | Chain jumps. Turn into a strafe to accelerate in the air |
| Left mouse | Repeat pulse |
| Right mouse | Heavy burst |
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
| Esc in the arena | Quit standalone play |

Field adds fine grain, a vignette, subtle color fringing and a cooler grade. Clear uses the original treatment. Both keep the same aiming axis and disable motion blur. Camera preferences persist locally. Hiding the HUD lasts until you toggle it again or restart the map.

### Practice and display options

Open **Escape → Practice bots** to change between Normal and Hard during a solo round. The choice lasts through map changes and lab visits. F5 starts Free Run without bots. Select **Reticle → Contrast** for a yellow center on bright backgrounds. A miss appears near the reticle, a frag near the score and health changes above your vitals.

**Escape → Render scale** cycles between Auto, TSR 50% and Native 100% on supported Windows clients. Auto leaves the decision to Unreal. At 3840 × 2160, TSR 50% renders the scene at 1920 × 1080 and keeps the HUD at 3840 × 2160. Native 100% renders both at the output resolution. The choice persists across sessions and leaves frame timing uncapped. [View the measured performance](Docs/Performance.md).

On a compatible Windows client, select **Escape → NVIDIA Reflex → On**. The preference is saved and normal rendering stays uncapped. [NVIDIA settings and measurements](Docs/NVIDIA.md) cover supported hardware, fallback behavior and the planned 1080p to 4K DLSS test. This build does not include DLSS.

## Build and verify

From PowerShell at the project root, run `.\BuildLab.ps1 -Test` to compile the editor target and check the damage lab. Then run `.\Tools\TestArena.ps1` for both rule sets across all three maps. Run `.\Tools\TestRoutes.ps1` for fixed-step course tests or add `-Photos` to capture the new environments. For [movement measurements](Docs/ArenaReview.md), use `-Map Foundry -Render -Rates 60,120` to test actual offscreen frame caps or `-Map Foundry -Rates 60,120,240,360,600,1000` to simulate fast updates without rendering. Only the test processes use those limits. Run `.\Tools\InstallShortcut.ps1` to recreate the Windows desktop shortcut. Add `-Render` to `TestArena.ps1` to request screenshots and check Nanite data. Build with the editor closed. See [modding and hosting](Mods/README.md) for architecture and limitations.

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
