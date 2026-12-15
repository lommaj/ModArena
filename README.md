# QuankFree Arena (MIT)

**Engine development** · [Four-pillar work plan](docs/ENGINE_PLAN.md) · [Epics and starting issues](https://github.com/lommaj/QuankFree/issues/3) · [Browser comparison clips and timings](docs/benchmarks/engine/README.md)

A modern **Quake 3-inspired multiplayer arena FPS** built with **Godot 4** (**Forward+ Vulkan / Metal PBR**, built-in **Jolt Physics 3D**, `PhysicalBoneSimulator3D`, **128Hz** fixed simulation tick). All starter geometry, PBR materials, weapons, humanoid rigs, blood splatter textures, and sound effects are generated procedurally (with exported `.glb` base character rigs) so the project opens and runs immediately with zero proprietary assets and zero GPL code.

> ### **[Modding, Skins & Content Architecture Spec → `docs/MODDING_ARCHITECTURE.md`](docs/MODDING_ARCHITECTURE.md)**
> Read the canonical blueprint for `.qfpak` content packs, custom player skins, Blender/TrenchBroom `.glb` maps, data-driven weapons, stackable mutators, competitive brightskins, and safe server auto-downloads.

**Weapon authoring tools:** [Validate JSON, load custom GLB weapons, and render previews](docs/WEAPON_MODDING.md). Includes a runnable example mod and machine-readable diagnostics for AI-assisted modding.

**[Combat effects](docs/WEAPON_EFFECTS.md)** include pooled rail trails and explosions. Weapon JSON controls their appearance. Client graphics budgets cap active effects and lights.

**[WebGPU character and movement prototype](web/README.md)** — Run `npm ci --prefix web` once, then `tools/qf preview-web`. Open [Turbine Hall](http://127.0.0.1:5174/) to inspect the recon soldier, test modular damage and switch between arena and tactical movement. Open [Squad](http://127.0.0.1:5174/?squad) to compare three characters at once, or [Hall run](http://127.0.0.1:5174/?drill) for a timed course with moving characters and an inspection view at the finish. Try [Chase](http://127.0.0.1:5174/?chase) to evade the crew on the night shift. Press N to switch lighting before starting, M for sound and Enter to begin. Use the solo character picker to compare [Vega](http://127.0.0.1:5174/?character=vega) and [Kestrel](http://127.0.0.1:5174/?character=kestrel), or [import a rigged GLB](web/README.md#import-a-rigged-glb). Open [Impact study](http://127.0.0.1:5174/?study=contact&squad&night) to compare the same events across three rigs and share a paused frame. Use [the rig checker](web/README.md#check-a-rig) to test a character without a browser. See the [Close Quarters epic](docs/CLOSE_QUARTERS.md) for scope and acceptance checks. This standalone browser experiment shares movement settings with Godot. The Godot game keeps its existing assets and multiplayer code.

[Compare three shockwave sizes on Alpine Ridge](http://127.0.0.1:5174/?ridge&study=shockwave&character=vega&tick=83&size=medium). Press **1**, **2** or **3** to compare the same frame and **R** to replay. In the [three-character barrier test](http://127.0.0.1:5174/?ridge&study=barrier&character=vega&size=large&tick=85), **C** toggles the divider and **D** shows frame intervals and physics counts. See the [engine roadmap](docs/ENGINE.md) and the [local movement server](web/README.md#local-movement-server).

---

## Core Highlights

| System | Implementation | Key Files |
| :--- | :--- | :--- |
| **128Hz Clean-Room Movement** | Strafe-jumping, circle-jumping, jump queueing, air control, ramp sliding/launching, curb step-up, and high-apex ballistic jump pads running identically on server and client prediction. | [q3_movement.gd](src/movement/q3_movement.gd), [jump_pad.gd](src/arena/jump_pad.gd), [movement.json](mods/core/movement.json) |
| **Data-Driven Weapons** | **Instagib Railgun** (piercing, lag-compensated, limb severing & torso instagib explosions, procedural 4-rail PBR viewmodel/worldmodel with sequential 6-coil charge wave) & **Rocket Launcher** (swept 128Hz projectile, radial splash + rocket-jumping self-knockback, overkill gibs, procedural 8-round rotating drum & heat-blued exhaust nozzle). | [railgun.json](mods/core/weapons/railgun.json), [rocket_launcher.json](mods/core/weapons/rocket_launcher.json), [railgun_mesh_builder.gd](src/weapons/railgun_mesh_builder.gd), [rocket_launcher_mesh_builder.gd](src/weapons/rocket_launcher_mesh_builder.gd), [projectile_rocket.gd](src/weapons/projectile_rocket.gd) |
| **Standardized Rig, Ragdolls & Gore** | JSON-driven 12-bone `Skeleton3D` (`humanoid_combat_base`) with **Armored Gladiator** & **Commando** variants, shared `team_accent_mat`, per-bone `Area3D` hitboxes, linked `HingeJoint3D` severed limbs, `PhysicalBoneSimulator3D` ragdolls, full-body overkill gibs, and organic `CPUParticles3D` blood spray + `Decal` wall/floor splatters simulated 100% client-side from minimal server event packets. | [humanoid_combat_base.json](mods/core/rigs/humanoid_combat_base.json), [humanoid_rig.gd](src/character/humanoid_rig.gd), [armor_mesh_builder.gd](src/character/armor_mesh_builder.gd), [ragdoll_system.gd](src/character/ragdoll_system.gd), [weapon_effects.gd](src/weapons/weapon_effects.gd) |
| **Authoritative Netcode** | ENet authoritative dedicated/listen server, 128Hz client-side prediction & reconciliation with input replay, 64Hz snapshots, remote entity interpolation, and a 500ms server-side per-bone hitbox rewind ring buffer. | [match_manager.gd](src/net/match_manager.gd), [lag_compensation.gd](src/net/lag_compensation.gd), [player_character.gd](src/character/player_character.gd) |
| **Bots & Hot-Reload Modding** | Collider-baked `NavigationRegion3D` (headless-safe) + `NavigationLink3D` off-mesh jump links feeding bots through the exact same `PlayerInput` pipeline as humans. Live 0.5s file-watching + `F5` JSON hot-reload synced from server to clients. | [bot_controller.gd](src/bots/bot_controller.gd), [arena_builder.gd](src/arena/arena_builder.gd), [mod_config_loader.gd](src/modding/mod_config_loader.gd), [mods/core/bots/](mods/core/bots/) |
| **FPS Viewmodel & HUD** | Dedicated `56°` FOV transparent `SubViewport` viewmodel overlay (zero wide-FOV stretch, zero wall clipping), smooth RMB hold-to-zoom (`42°`) with scaled mouse sensitivity, top match bar, styled HP/AP bars, UPS speedometer, killfeed, Tab scoreboard, and `F3` netcode/hitbox telemetry. | [viewmodel.gd](src/character/viewmodel.gd), [hud.gd](src/ui/hud.gd), [main_menu.gd](src/ui/main_menu.gd) |

---

## Quickstart (Godot 4.4+ / Verified on Godot 4.7.2)

### 1. Play Immediately (Listen Server + Bots)
1. Open [project.godot](project.godot) in **Godot 4.4+** (or launch directly from terminal):
   ```bash
   # macOS (with Godot installed in /Applications)
   /Applications/Godot.app/Contents/MacOS/Godot --path .
   ```
2. Choose your **Callsign**, **Model** (`Armored Gladiator` or `Commando`), and **Bot Count**, then click **Launch Arena**.

### 2. Dedicated Headless Server + Clients
Start a headless 128Hz dedicated server:
```bash
/Applications/Godot.app/Contents/MacOS/Godot --headless --path . -- --server --port=7777 --bots=3
```

Connect clients via CLI (or via the in-game Join panel):
```bash
/Applications/Godot.app/Contents/MacOS/Godot --path . -- --connect=127.0.0.1 --port=7777 --name=Ranger --variant=armored
/Applications/Godot.app/Contents/MacOS/Godot --path . -- --connect=127.0.0.1 --port=7777 --name=Sarge --variant=commando
```

### 3. Headless Verification & Base `.glb` Rig Export
Run the automated subsystem self-test (movement math, JSON mods, both character variants, `Area3D` hitboxes, `PhysicalBoneSimulator3D`, piercing lag-comp rewind, NavMesh, weapon meshes, blood decals, HUD):
```bash
/Applications/Godot.app/Contents/MacOS/Godot --headless --path . -- --selftest
```

Re-export the canonical A-pose base character `.glb` templates ([humanoid_combat.glb](mods/core/models/humanoid_combat.glb) & [humanoid_commando.glb](mods/core/models/humanoid_commando.glb)) for Blender skinning:
```bash
/Applications/Godot.app/Contents/MacOS/Godot --headless --path . -- --export-rig-glb
```

---

## Controls

| Input | Action |
| :--- | :--- |
| `W A S D` | Move / Strafe-jump |
| `Space` | Jump (hold before touchdown to queue jump & preserve horizontal speed) |
| `Ctrl` / `C` | Crouch |
| `Left Click` | Fire active weapon |
| `Right Click` (Hold) | Zoom (`42°` FOV with scaled mouse sensitivity & precision reticle) |
| `1` / `2` / `Mouse Wheel` | Switch between Railgun and Rocket Launcher |
| `Tab` (Hold) | Live Scoreboard |
| `F3` | Toggle Netcode/Movement Telemetry & Per-Bone Hitbox Overlay |
| `F5` | Force hot-reload JSON mod configs |
| `Esc` | Pause / Sensitivity / FOV / Live Bot Spawner / Disconnect |

---

## Live Modding & Configuration

See **[docs/MODDING_ARCHITECTURE.md](docs/MODDING_ARCHITECTURE.md)** for the full modding, skin, map, and `.qfpak` architecture specification.

You can edit any JSON file in `mods/core/` (or drop overrides into `user://mods/`) while a match is running — changes hot-reload automatically within 0.5 seconds (or immediately with `F5`) and sync from the server to all connected clients:

- [mods/core/weapons/railgun.json](mods/core/weapons/railgun.json) — `instagib`, damage, cooldown, piercing, rewind cap, sever thresholds, bone multipliers, beam colors.
- [mods/core/weapons/rocket_launcher.json](mods/core/weapons/rocket_launcher.json) — direct/splash damage, splash radius, rocket-jump self-knockback, joint-break radius, overkill gib threshold.
- [mods/core/rigs/humanoid_combat_base.json](mods/core/rigs/humanoid_combat_base.json) — canonical 12-bone skeleton, per-bone hitboxes, sever thresholds, `lethal_on_sever`, `cascade_children`, ragdoll masses & joint limits.
- [mods/core/bots/](mods/core/bots/) — `visor.json`, `sarge.json`, `anarki.json` (variant, accent color, aim/strafe-jump skill, weapon ranges, rocket-jump chance).
- [mods/core/movement.json](mods/core/movement.json) — gravity, jump velocity, acceleration, friction, air control, ramp-slide thresholds.

---

## Repository Layout

```text
quankfree/
├── docs/
│   └── MODDING_ARCHITECTURE.md       # Canonical modding, skins, maps & .qfpak spec
├── mods/core/
│   ├── movement.json                 # 128Hz movement constants
│   ├── weapons/                      # railgun.json, rocket_launcher.json
│   ├── bots/                         # visor.json, sarge.json, anarki.json
│   ├── rigs/                         # humanoid_combat_base.json
│   └── models/                       # Exported humanoid_combat.glb & humanoid_commando.glb
├── scenes/main.tscn                  # Entry scene
└── src/
    ├── arena/                        # ArenaBuilder, JumpPad, PickupItem
    ├── bots/                         # BotController (NavMesh + off-mesh jump links)
    ├── character/                    # PlayerCharacter, HumanoidRig, ArmorMeshBuilder, RagdollSystem, Viewmodel, HitboxProfile
    ├── core/                         # GameConstants, PlayerInput, AudioSynth, SelfTest
    ├── modding/                      # ModConfigLoader (hot-reload + server sync)
    ├── movement/                     # Clean-room Q3Movement solver
    ├── net/                          # MatchManager, LagCompensation
    ├── ui/                           # HudController, MainMenu
    └── weapons/                      # RailgunMesh, RocketLauncherMesh, ProjectileRocket, WeaponEffects
```

## License

MIT — see [LICENSE](LICENSE).
