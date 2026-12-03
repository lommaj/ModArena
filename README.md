# QuankFree Arena (MIT)

A modern Quake 3-inspired multiplayer arena FPS vertical slice built for **Godot 4.4+** (**Forward+ Vulkan PBR**, built-in **Jolt Physics 3D**, `PhysicalBoneSimulator3D`, **128Hz** fixed simulation tick). All geometry, PBR materials, humanoid skeletons, weapons, and sound effects are generated procedurally so the project opens and runs out of the box with zero external binary assets.

## Vertical Slice Architecture

| Milestone | Key Files | Highlights |
| :--- | :--- | :--- |
| **1. Movement (128Hz)** | [q3_movement.gd](src/movement/q3_movement.gd), [jump_pad.gd](src/arena/jump_pad.gd), [movement.json](mods/core/movement.json) | Clean-room vector projection solver (`accelerate`, `apply_ground_friction`, `apply_air_control`), strafe-jumping, circle-jumping, jump queueing, ramp sliding/launching, step-up, deterministic ballistic jump pads. |
| **2. Data-Driven Weapons** | [railgun.json](mods/core/weapons/railgun.json), [rocket_launcher.json](mods/core/weapons/rocket_launcher.json), [projectile_rocket.gd](src/weapons/projectile_rocket.gd), [weapon_effects.gd](src/weapons/weapon_effects.gd) | **Railgun**: piercing hitscan, lag-compensated per-bone OBB tests, limb severing on lethal/threshold hit, spiral beam VFX. **Rocket Launcher**: swept 128Hz projectile, radial splash + rocket-jumping self-knockback, full-body overkill gibs. |
| **3. Ragdolls & Dismemberment** | [hitbox_profile.gd](src/character/hitbox_profile.gd), [humanoid_rig.gd](src/character/humanoid_rig.gd), [ragdoll_system.gd](src/character/ragdoll_system.gd) | Standardized 12-bone `Skeleton3D`, per-bone hitboxes, bone-scaling + stump caps + severed `RigidBody3D` limb spawning, `PhysicalBoneSimulator3D` ragdolls with explosion joint-breaking, simulated 100% client-side from minimal server event packets. |
| **4. Authoritative Netcode** | [match_manager.gd](src/net/match_manager.gd), [lag_compensation.gd](src/net/lag_compensation.gd), [player_character.gd](src/character/player_character.gd) | ENet authoritative server, 128Hz client-side prediction & reconciliation with input replay, 64Hz snapshots, remote entity interpolation, server-side 500ms per-bone hitbox rewind ring buffer. |
| **5. Bots & Modding** | [bot_controller.gd](src/bots/bot_controller.gd), [arena_builder.gd](src/arena/arena_builder.gd), [mod_config_loader.gd](src/modding/mod_config_loader.gd), [mods/core/bots/](mods/core/bots/) | `NavigationRegion3D` (baked from static colliders for headless support) + `NavigationLink3D` off-mesh jump links feeding standard `PlayerInput` frames; live file-watching + `F5` JSON hot-reload synced to clients. |

## Running the Project (Godot 4.4+)

### Quickplay (Listen Server + Bots)
1. Open `project.godot` in **Godot 4.4+**.
2. Press **F5** (Run Project).
3. In the launcher, click **Launch Arena** to host a local listen server with bots immediately.

### Dedicated Headless Server + Clients
Start a headless dedicated server from your terminal (on macOS with Godot installed in `/Applications`):
```bash
/Applications/Godot.app/Contents/MacOS/Godot --headless --path . -- --server --port=7777 --bots=3
```

Connect one or more clients directly via CLI (or via the in-game Join menu):
```bash
/Applications/Godot.app/Contents/MacOS/Godot --path . -- --connect=127.0.0.1 --port=7777 --name=Ranger
/Applications/Godot.app/Contents/MacOS/Godot --path . -- --connect=127.0.0.1 --port=7777 --name=Klesk
```

### Automated Headless Self-Test
Verify 128Hz movement math, JSON mods, `PhysicalBoneSimulator3D` ragdoll/dismemberment, piercing lag-compensation rewind, NavMesh + off-mesh links, and UI construction:
```bash
/Applications/Godot.app/Contents/MacOS/Godot --headless --path . -- --selftest
```

## Controls
- **WASD**: Move / Strafe-jump
- **Space**: Jump (hold/queue before touchdown to preserve horizontal momentum)
- **Ctrl / C**: Crouch
- **Left Click**: Fire active weapon
- **1 / 2 / Mouse Wheel**: Switch between Railgun and Rocket Launcher
- **Tab**: Hold for live Scoreboard
- **F3**: Toggle Netcode & Movement Telemetry + Per-Bone Hitbox overlay
- **F5**: Force hot-reload JSON mod configs
- **Esc**: Pause / Sensitivity / FOV / Live Bot Spawner / Disconnect

## Live Modding & Hot-Reload
Edit any JSON file in `res://mods/core/` (or place override files at `user://mods/weapons/`, `user://mods/bots/`, `user://mods/movement.json`) while the match is running:
- [mods/core/weapons/railgun.json](mods/core/weapons/railgun.json): damage, cooldown, piercing, rewind cap, sever threshold, bone multipliers, beam color.
- [mods/core/weapons/rocket_launcher.json](mods/core/weapons/rocket_launcher.json): direct/splash damage, splash radius, rocket-jump self-knockback, joint-break radius, overkill gib threshold.
- [mods/core/bots/](mods/core/bots/): `visor.json`, `sarge.json`, `anarki.json` (`aim_skill`, `strafe_jump_skill`, `rocket_jump_chance`, weapon preferences, colors).
- [mods/core/movement.json](mods/core/movement.json): gravity, jump velocity, acceleration, friction, air control, ramp slide thresholds.

Changes are detected automatically within 0.5 seconds (or immediately with **F5**), applied live, and synced from the server to all connected clients.

## License
MIT — see [LICENSE](LICENSE).
