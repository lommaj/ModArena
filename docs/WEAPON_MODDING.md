# Weapon modding for humans and AI tools

Weapon stats and presentation use the same JSON definition. The runtime and CLI
read [weapon.schema.json](../schemas/weapon.schema.json). Use that schema as the
field reference: unknown fields, unsupported fire modes, incorrect types, and
invalid ranges are errors. Optional fields retain the existing gameplay defaults.
Custom metadata belongs in `extensions`.

Rail and explosion styling is also editable through a validated `effects` object.
See [Combat Effects](WEAPON_EFFECTS.md) for the fields, client budgets, and the
`tools/qf preview-effects` PNG/JSON inspection command.

This is a weapon authoring workflow. It does not validate every mod subsystem,
generate production art, bake LODs, or measure in-game frame time.

## Try the complete example

[Weapon Lab](../examples/weapon_lab/) adds `pulse_carbine` without engine changes.
Its small demonstration GLB includes a named muzzle and a firing animation; its
FFA loadout includes the new weapon and the two base weapons. All example assets
are MIT licensed. The mesh source is [build_example_weapon.gd](../tools/build_example_weapon.gd).

From the repository root:

```bash
./tools/qf validate-weapons mods/core examples/weapon_lab --json
./tools/qf preview-weapon examples/weapon_lab --weapon=pulse_carbine --output=/tmp/pulse.png

# Install the example into the game's mod discovery directory.
cp -R examples/weapon_lab mods/weapon_lab
# Launch Godot normally, select Weapon Lab, then launch a match.
```

`GODOT_BIN` can point to your Godot executable. The wrapper otherwise finds
`godot` or `godot4` on PATH, then the standard macOS Godot.app location.
The tools have been tested with Godot 4.7.2.

## Validation and feedback

```bash
./tools/qf validate-weapons mods/core mods/my_mod --json
```

Directories are layers, ordered from lowest to highest priority. A matching ID in
a later layer replaces the entire earlier definition; fields are not merged.
Duplicate IDs inside one layer fail. Every supplied weapon file is validated,
including overridden files. Pass each applicable layer explicitly; the command
does not read `depends_on` or include local user overrides automatically.

The command exits `0` on success, `1` for invalid content, and `2` for usage errors.
With `--json`, stdout contains one JSON report; engine diagnostics use stderr.
The report contains `ok`, `files_checked`, `weapon_count`, `sources`, `assets`, and
`errors`. Each error has `file`, `field`, and `message`. `sources` identifies the
winning file for every weapon. `assets` reports mesh surfaces, base triangle
counts, and animation names per model reference. These counts are content costs,
not measured frame-time estimates.

Validation opens referenced GLBs, checks for visible mesh surfaces, and verifies
the requested muzzle socket and animations. A missing or corrupt GLB fails the
CLI even though the running game has a procedural fallback.

On runtime reload, weapon JSON is validated before any config collections are
changed. An invalid weapon file rejects that reload and keeps the last working
configuration. Correcting the file lets the next watcher pass or F5 retry it.
Rejection emits a local toast, without broadcasting a successful config update.
Changing to a mod with invalid weapons retains the previous active mod and its
file watch list. Incoming server weapon definitions receive the same schema
validation; invalid definitions or model paths reject the entire sync update.

Runtime validation checks definitions and model paths, without opening every
GLB. Dedicated servers can run without cosmetic assets. Models in a player's
loadout are prepared at spawn, cached across instances, and reused when switching
weapons. Inactive model processing is disabled.
Missing models fall back locally. Multiplayer peers need their own copies of a
mod's assets; automatic content downloading remains future work.

## Model contract

```json
{
  "schema_version": "1.0",
  "id": "my_carbine",
  "display_name": "MY CARBINE",
  "fire_mode": "hitscan",
  "damage": 25,
  "fire_cooldown": 0.25,
  "range": 100,
  "viewmodel_glb": "../models/carbine.glb",
  "worldmodel_glb": "../models/carbine.glb",
  "viewmodel_scale": [0.75, 0.75, 0.75],
  "worldmodel_scale": [0.85, 0.85, 0.85],
  "muzzle_socket": "Muzzle",
  "fire_animation": "fire",
  "sound_fire": "rail_fire"
}
```

- Paths are relative to the weapon JSON file and must remain within that mod's
  directory; `../models/carbine.glb` is supported. Explicit `res://` / `user://`
  paths must have no `.` or `..` components, empty components, or backslashes.
  Models must be `.glb`; symbolic links and operating-system absolute paths in
  definitions are rejected. Server-synced paths must already use `res://` or
  `user://`. Only the local preview tool can load absolute model paths resolved
  beneath its explicitly supplied mod directory.
- Author in meters, with +Y up and -Z forward. Keep the origin near the grip.
  The first-person parent supplies camera placement, sway, and recoil; the world
  parent supplies the character's chest attachment transform and scale.
- `viewmodel_offset`, `viewmodel_rotation_deg`, and `viewmodel_scale` adjust the
  imported root. The matching `worldmodel_*` fields adjust the third-person root.
  Offsets are local units, rotations are XYZ degrees, and scales are positive XYZ
  multipliers. Fields replace the root's existing value; omitted fields preserve it.
- `muzzle_socket` names exactly one Node3D in the viewmodel. Its position drives
  the first-person muzzle light. Gameplay aim and projectile spawning stay under
  the authoritative simulation.
- `fire_animation` and `idle_animation` name clips in the imported AnimationPlayer.
  Each configured GLB must contain those clips. A shot restarts `fire_animation`;
  when it finishes, `idle_animation` resumes if configured. Author idle looping in
  the asset. Keep firing clips non-looping. Switching away resets the current
  clip to its first frame, so a weapon without an idle clip returns at rest.
- `hide_viewmodel_hands: true` hides the built-in hands when the asset includes its
  own. Otherwise the base hands remain visible.
- GLB materials retain their authored transparency and culling. Weapon visuals
  use the existing first-person render layer and do not cast first-person shadows.
- Omitted or unavailable models use `visual_style` / projectile archetype to
  select the procedural fallback, including for newly named weapons.

`sound_fire` currently names a built-in AudioSynth cue. Custom audio files and
custom effect graphs are not part of this contract yet. Supported fire modes are
`hitscan`, `pellet_spread`, `projectile`, and `grenade_bounce`; `beam` is not implemented.

## Preview loop

```bash
./tools/qf preview-weapon mods/core mods/my_mod --weapon=my_carbine --output=/tmp/carbine.png
./tools/qf preview-weapon mods/core mods/my_mod --weapon=my_carbine --world-model --output=/tmp/carbine-world.png
```

The preview validates the definitions, loads the same WeaponModel used by the
game, frames its geometry in a fixed studio view, saves a 960×640 PNG, and exits.
Use an absolute output path with an existing parent directory. This is a model
inspection image, not a first-person composition or gameplay benchmark. It
requires a graphical session; validation works headlessly. Each preview imports
the project first to register newly added Godot script classes and assets.

For agents: validate, inspect the JSON diagnostics, fix the specific fields,
render both model views, inspect the images, then playtest the loadout. Use F5
after replacing a GLB; automatic watching currently covers JSON edits only.

## Regression checks

```bash
godot --headless --path . --editor --import
godot --headless --path . res://tests/weapon_modding_test.tscn
python3 -m unittest discover -s tests -p 'test_*.py'
godot --headless --path . -- --selftest
```

The focused tests cover invalid edits and server syncs, failed mod switching,
duplicate IDs, layer resolution, model paths, sockets, interrupted animations,
procedural fallback, and cache reuse. They create
temporary fixtures under `.godot` and remove them after completion.
Run the same test scene without `--headless` to also exercise a real player's
viewmodel, world model, render layers, authored hands, and firing animation.
The Python tests check the CLI's JSON output, exit codes, and path handling.
