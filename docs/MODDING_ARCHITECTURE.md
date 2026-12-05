# QuankFree Modding, Skins & Content Architecture

This document defines the canonical content and modding contract for **QuankFree Arena**. Every core gameplay feature (weapons, skins, maps, game modes, mutators, audio, HUD) must be built against these exact interfaces so core content and community mods run through the same pipeline with zero special-casing.

> **Implementation Status:** Core JSON hot-reloading (`movement`, `weapons`, `bots`, `rigs`), standardized 12-bone `.glb` rigs, server-to-client config sync, and character variants are **implemented today** in [mod_config_loader.gd](../src/modding/mod_config_loader.gd). `.qfpak` archive mounting, external `.glb` map/skin loaders, gamemode/mutator stacking, `AudioRegistry`, and HTTP auto-downloads are **target architecture** specified here so upcoming milestones align with them from day one.

---

## 1. Layered Virtual Filesystem (`.qfpak` Override Model)

Inspired by Quake 3's `baseq3` / `.pk3` / `fs_game` hierarchy, all content resolves through a single **`ContentRegistry`** in deterministic override order (later layers override earlier layers):

```text
Priority 1 (Lowest):  res://mods/core/               # Built-in base game ("baseqf", read-only)
Priority 2:           user://mods/packs/*.qfpak      # Installed community packs (sorted alphabetically; zz_* wins)
Priority 3:           user://mods/<active_mod>/      # Server-selected total conversion or gamemode mod (--mod=<id>)
Priority 4:           user://downloads/<hash>.qfpak  # Server auto-downloaded maps/assets (sandboxed, pure data only)
Priority 5 (Highest): user://mods/local/             # Client-only cosmetics (crosshairs, HUD, sound packs, brightskins)
```

### Core Rule
Engine code never hardcodes weapon lists, skin names, map paths, or sound keys. UI dropdowns, bot loadouts, weapon switching, and map voting all query `ContentRegistry`.

### Pack Manifest (`mod.json`)
Every loose mod folder and `.qfpak` (plain `.zip` archive) includes a root `mod.json`:

```json
{
  "schema_version": "1.0",
  "id": "promode_arena_pack",
  "name": "ProMode Arena Pack",
  "version": "1.0.0",
  "author": "CommunityAuthor",
  "license": "MIT",
  "scope": "gameplay",
  "depends_on": ["core"],
  "client_only": false,
  "server_required": true
}
```

Valid `scope` values: `gameplay`, `map`, `skin`, `weapon_skin`, `soundpack`, `hud`, `mutator`, `gamemode`.

---

## 2. Three-Tier Authority & Anti-Cheat Split

Multiplayer integrity requires strict separation between server-authoritative simulation data and client-local personalization:

| Tier | Content | Authority & Network Policy |
| :--- | :--- | :--- |
| **A. Gameplay Simulation** | `movement.json`, `weapons/*.json`, `rigs/*.json`, `gamemodes/*.json`, `mutators/*.json`, `maps/<id>/` | **Server-authoritative.** Clients cannot override physics constants, weapon stats, or per-bone hitboxes. Server syncs active JSON payloads on connect and validates map SHA-256. |
| **B. Server-Only** | `bots/*.json`, `server.json`, map rotations, vote rules | **Server-only.** Never transmitted to clients; hot-reloadable on dedicated headless servers. |
| **C. Client Cosmetics** | `skins/*`, `weapon_skins/*`, `sounds/*`, `crosshairs/*`, `hud/*` | **Client-local.** Players freely customize visuals, audio, HUD, and competitive brightskins. Servers may enable `sv_pure` to restrict cosmetics to verified packs. |

---

## 3. Security Model: Safe Auto-Downloads vs. Opt-In Scripts

Because Godot `.tscn` and `.tres` files can embed arbitrary GDScript, QuankFree splits mods into two explicit security tiers:

### Tier 1: Pure Data & Raw Assets (`.qfpak` ZIP, Safe for Auto-Download)
Allowed file extensions inside `.qfpak` packs and server HTTP downloads (`sv_dlURL`):
- `.json` (declarative configs for weapons, rigs, skins, maps, mutators, gamemodes, HUDs, sound maps)
- `.glb` (3D meshes & skeletons loaded exclusively via Godot's `GLTFDocument`, zero script execution)
- `.png`, `.webp`, `.svg` (textures, decals, crosshairs, UI icons)
- `.ogg`, `.wav` (weapon audio, hitsounds, announcer voice lines)

Server-downloaded `.qfpak` archives are verified by SHA-256, stored inside `user://downloads/`, and never execute code or overwrite `user://mods/`.

### Tier 2: Opt-In Scripted Mods (`.pck` with GDScript)
Mods requiring custom weapon physics, custom movement rules, or custom game logic beyond JSON are packaged as Godot `.pck` plugins and **must be installed locally by the player or server operator**. Clients never auto-download or execute `.pck` scripts from remote servers.

---

## 4. Standardized Content Contracts

### 4.1 Player Skins & Character Models (`skins/<skin_id>/`)
All character skins target a registered `rig_id` (default: [humanoid_combat_base.json](../mods/core/rigs/humanoid_combat_base.json)):

```text
skins/cyber_commando/
├── skin.json
└── model.glb
```

```json
{
  "schema_version": "1.0",
  "id": "cyber_commando",
  "display_name": "Commando",
  "rig_id": "humanoid_combat_base",
  "model": "model.glb",
  "stump_style": "organic",
  "default_accent_color": "#00E5FF"
}
```

**Asset Contract:**
- `model.glb` must contain `Skeleton3D` with the 12 canonical bone names: `Pelvis`, `Abdomen`, `Chest`, `Head`, `UpperArm_L`, `Forearm_L`, `UpperArm_R`, `Forearm_R`, `Thigh_L`, `Shin_L`, `Thigh_R`, `Shin_R`.
- Rigid armor/body sub-meshes bind 100% to their parent bone (`Armor_Pelvis`, `Armor_Helmet`, etc.) so zero skin-weight blending is required and dismemberment works cleanly.
- Expose a shared emissive material named `team_accent_mat` for visors, chest cores, and pack lights.
- **Automatic Inheritance:** Any compliant `.glb` skin automatically inherits canonical `Area3D` hitboxes, server lag-compensation rewind, procedural locomotion animations, linked `HingeJoint3D` severed limbs, `PhysicalBoneSimulator3D` ragdolls, and full-body gibs.
- **Missing Skin Fallback:** If a remote player selects a skin the local client does not have installed, the client falls back to `humanoid_combat_base` tinted with that player's `accent_color`.

**First-Class Competitive Client Options (Quake 3 Style):**
- `Force Enemy Model` (`cg_forceModel`): Render all opponents using the local client's preferred standardized skin (e.g., Armored Gladiator) while keeping hitboxes 100% identical.
- `Enemy Brightskin Color` (`cg_enemyColor`): Override `team_accent_mat` (and optional high-visibility tint) on enemies for high-contrast competitive readability.
- Custom hitsound pitch curve & custom crosshair (`user://mods/local/crosshairs/`).

---

### 4.2 Weapons (`weapons/<weapon_id>.json`)
Weapons are defined declaratively so new arena weapons (Shotgun, Plasma Gun, Lightning Gun, Grenade Launcher) require only JSON + optional `.glb` models:

```json
{
  "id": "shotgun",
  "slot": 3,
  "display_name": "SHOTGUN",
  "fire_mode": "pellet_spread",
  "pellet_count": 11,
  "spread_deg": 4.2,
  "damage_per_pellet": 10.0,
  "fire_cooldown": 0.95,
  "range": 90.0,
  "lag_compensated": true,
  "viewmodel_glb": "res://mods/core/models/weapons/shotgun_vm.glb",
  "worldmodel_glb": "res://mods/core/models/weapons/shotgun_wm.glb",
  "sound_fire": "shotgun_fire"
}
```

**Implemented `fire_mode` Archetypes:**
- `hitscan` (implemented: Railgun — piercing, lag-compensated, severing, optional `instagib`)
- `projectile` (implemented: Rocket Launcher — swept collision, splash falloff, self-knockback rocket jumping, overkill gibs)
- `pellet_spread` (Shotgun — multi-ray deterministic spread pattern, lag-compensated)
- `grenade_bounce` (Grenade Launcher — gravity + elastic bounces + fuse timer)

`beam` remains planned and is rejected by the current weapon schema.

Weapon GLB viewmodels and world models, transforms, a named muzzle socket, and
idle/fire animation clips are implemented. Missing art falls back to procedural
weapon builders. See [Weapon Modding](WEAPON_MODDING.md) for the implemented
contract, shared [JSON Schema](../schemas/weapon.schema.json), validation CLI,
preview command, and example mod. Named charge/drum behavior and external audio
packs remain planned; the runtime does not infer them from socket names.

Rail trails and explosion bodies now use bounded client-side pools. Their optional
`effects` profile is validated with weapon data and can be rendered with
`tools/qf preview-effects`. See [Combat Effects](WEAPON_EFFECTS.md) for the current
contract and the scope of the client graphics budgets.

---

### 4.3 Maps (`maps/<map_id>/`)
Supports both built-in procedural maps and external **Blender** or **TrenchBroom** (`.map` -> `.glb`) authoring:

```text
maps/dm_foundry/
├── map.json
└── geometry.glb
```

```json
{
  "schema_version": "1.0",
  "id": "dm_foundry",
  "name": "The Foundry",
  "author": "QuankFree",
  "supported_modes": ["ffa", "duel", "tdm", "instagib"],
  "procedural": false,
  "geometry": "geometry.glb",
  "gravity_override": null,
  "spawn_points": [
    { "pos": [-19.0, 0.1, -15.0], "yaw_deg": -135.0 }
  ],
  "jump_pads": [
    { "pos": [0.0, 0.0, -7.4], "target": [0.0, 4.6, -15.6], "clearance": 2.6 }
  ],
  "pickups": [
    { "pos": [0.0, 4.42, 0.0], "kind": "mega_health" }
  ],
  "off_mesh_links": [
    { "start": [0.0, 4.45, -12.4], "end": [0.0, 0.1, -7.5], "bidirectional": false }
  ]
}
```

**Map Mesh Conventions (`geometry.glb`):**
- `*_col`: Generates static Jolt Physics 3D colliders on `LAYER_WORLD`.
- `*_nocol`: Visual-only trim, skybox structures, and decals (no physics cost).
- Optional GLTF Empty node prefixes (`spawn_`, `jumppad_`, `pickup_mh_`, `pickup_ra_`) can auto-populate entities alongside `map.json`.
- `MapLoader` automatically bakes `NavigationMesh` from static colliders (`PARSED_GEOMETRY_STATIC_COLLIDERS`) on load so bots and off-mesh `NavigationLink3D` jump pads work identically on dedicated headless servers and clients.

---

### 4.4 Gamemodes & Stackable Mutators (`gamemodes/`, `mutators/`)
Separate match rules and rule overrides from base weapon files so default FFA and variants like Instagib coexist cleanly:

```json
// mods/core/gamemodes/ffa.json
{
  "id": "ffa",
  "display_name": "Free For All",
  "teams": false,
  "frag_limit": 25,
  "time_limit_sec": 600,
  "respawn_delay_sec": 2.4,
  "spawn_health": 100,
  "spawn_armor": 25,
  "spawn_weapons": ["railgun", "rocket_launcher"]
}
```

```json
// mods/core/mutators/instagib.json
{
  "id": "instagib",
  "display_name": "Rail Instagib",
  "disable_pickups": true,
  "spawn_weapons": ["railgun"],
  "weapon_overrides": {
    "railgun": {
      "instagib": true,
      "instagib_torso_explode": true,
      "damage": 350.0,
      "fire_cooldown": 1.25
    }
  }
}
```

CLI / server invocation target:
```bash
godot --headless -- --server --map=dm_foundry --gamemode=ffa --mutators=instagib --bots=4
```

---

### 4.5 Audio, Announcer & HUD Themes
- **Audio (`sounds/sound_map.json` + `.ogg`/`.wav`):** Every game audio cue (`rail_fire`, `rocket_fire`, `rocket_explode`, `hit_beep`, `hit_crit`, `sever`, `gib`, `jump_pad`, `frag`, `announcer_impressive`) resolves through `AudioRegistry`, falling back seamlessly to procedural [audio_synth.gd](../src/core/audio_synth.gd) when no custom audio file overrides that key.
- **Crosshairs & HUD (`crosshairs/*.png|svg`, `hud/*.json`):** Client-local overrides allow swapping crosshair graphics, colors, scale, and HUD widget positions/visibility without touching gameplay logic.

---

## 5. Server Handshake & Content Negotiation

When a client connects to a server:
1. Server sends `MatchManifest`:
   - `protocol_version`, `active_mod_id`, `map_id`, `map_sha256`, `gamemode_id`, `mutators[]`, `sv_pure`, `download_base_url` (optional HTTP mirror), and the resolved `movement` / `weapons` / `rigs` JSON payloads.
2. Client verifies it has `map_id` matching `map_sha256` (and any server-required `.qfpak` hashes).
3. If missing and `download_base_url` is configured, client downloads and SHA-256 verifies the Tier-1 `.qfpak` into `user://downloads/`.
4. Client sends `PlayerProfile`: `{ callsign, skin_id, accent_color }`.
5. Server spawns the player and broadcasts the profile; every client renders the requested skin if present locally (or falls back to the standardized base rig) and applies any local `Force Enemy Model` / brightskin preferences.

---

## 6. Golden Rules for Ongoing Development

1. **Data before code:** Before adding a new weapon, bot, skin, map, or rule tweak in GDScript, check whether it belongs as a JSON field in `mods/core/`.
2. **Never bypass `humanoid_combat_base`:** All playable characters and bots share the canonical 12-bone skeleton and hitbox contract so skins never create pay-to-win or broken hitboxes.
3. **Headless parity:** Every gameplay asset loader (maps, rigs, navmeshes, weapons) must run cleanly under `--headless` without requiring a GPU or `MeshInstance3D`.
4. **Hot-reload friendliness:** Subsystems should listen to `ModConfigLoader` reload signals so tweaking JSON mid-match updates live without restarting the server.
5. **Safe defaults & graceful fallbacks:** Missing custom skins, sounds, or weapon `.glb`s must always fall back cleanly to built-in procedural assets rather than failing to load.
