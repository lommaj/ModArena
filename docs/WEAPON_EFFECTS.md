# Combat effects

Rail trails and explosions use preallocated effect pools. Rail cores, halos, and
spirals share a tube mesh. Each explosion reuses fire and smoke billboards, a
surface-aligned shockwave, and a MultiMesh spark burst. Materials belong to a pool
slot so simultaneous effects can use different colors without affecting each
other. No mesh, material, light, tween, or scene node is created by these pooled
effects after initialization.

These effects are client cosmetics. Their sizes and lifetimes do not change
damage, hit detection, projectile motion, or server timing. Headless servers do
not allocate the render objects.

## Author in weapon JSON

Add an optional `effects` object to a weapon definition:

```json
"effects": {
  "beam_width": 0.018,
  "beam_turns_per_meter": 0.65,
  "explosion_size": 2.7,
  "explosion_lifetime": 0.9,
  "spark_count": 24,
  "smoke": true
}
```

| Field | Meaning | Default | Allowed values |
| --- | --- | --- | --- |
| `beam_width` | Rail core radius, meters | `0.022` | `0.005`–`0.08` |
| `beam_turns_per_meter` | Spiral density | `0.65` | `0`–`2` |
| `explosion_size` | Fire sprite's maximum half-width, meters | splash radius × `0.65`, clamped | `0.5`–`8` |
| `explosion_lifetime` | Spark/smoke duration, seconds | `0.9` | `0.2`–`1.5` |
| `spark_count` | Sparks in each burst | `24` | Integer `0`–`32` |
| `smoke` | Enable the smoke layer | `true` | Boolean |

Fire and shockwaves finish during the first 44% of the explosion lifetime; smoke
and sparks decay over the remaining time. Fire/smoke edges soften against scene
depth. Sparks are cosmetic ballistic streaks and do not collide with geometry.

Existing `beam_color`, `beam_core_color`, `beam_lifetime`, `beam_spiral_radius`,
and `explosion_color` fields remain supported. Rail lifetime is clamped locally
to 0.05–1.5 seconds and spiral radius to 0–0.4 meters. Unsupported or out-of-range
fields inside `effects` reject a reload or server sync, with diagnostics such as
`effects.spark_count`.

Run `tools/qf validate-weapons` as described in [Weapon Modding](WEAPON_MODDING.md).
JSON hot reload and server sync apply the new profile on the next shot. Active
effects finish using the profile they started with.

## Client budgets

The existing graphics toggle also selects the combat effect budget. A full pool
reuses its oldest active slot. Far-away events are skipped; rail distance uses
the nearest point on the shot segment so a long beam crossing the camera stays
visible.

| Budget | Full / Ultra | Competitive / lower graphics |
| --- | ---: | ---: |
| Active rail trails | 16 | 8 |
| Active explosion/rail-impact bursts | 12 | 6 |
| Transient combat lights | 6 | 2 |
| Sparks per burst | Up to 32 | Up to 10 |
| Cosmetic distance cutoff | 180 m | 120 m |
| Rail halo and spiral | Yes | No |
| Smoke | Weapon setting | No |

Lights do not cast shadows and expire after 0.18 seconds. Switching graphics
quality clears transient combat effects and applies the new limits immediately.
Both presets reuse the same fixed allocation: 16 rail slots, 12 burst slots,
and 6 lights. Weapon data cannot increase these limits.

The pool covers rail trails, their impact flashes, and rocket/grenade explosion
bodies. Scorch and blood decals keep their existing separate caps. Gore, pellet
tracers, flying projectile trails/lights, and concussion waves still use their
existing systems; the light limit above is not a limit on every light in a match.

## Render and inspect

```bash
tools/qf preview-effects mods/core --weapon=railgun --time=0.08 --output=/tmp/rail.png
tools/qf preview-effects mods/core --weapon=rocket_launcher --time=0.08 --output=/tmp/blast.png
tools/qf preview-effects mods/core --weapon=rocket_launcher --time=0.5 --output=/tmp/smoke.png
tools/qf preview-effects mods/core --weapon=rocket_launcher --quality=competitive --output=/tmp/competitive.png
tools/qf preview-effects mods/core --weapon=rocket_launcher --events=1000 --output=/tmp/stress.png
```

The command requires a graphical session. It renders a fixed 960×640 stage using
the runtime pool, samples the effect at an exact age, writes a PNG, prints one
JSON report to stdout, and exits. Use an absolute PNG output path with an existing
parent directory. Engine/import diagnostics use stderr. Exit codes are `0` for
success, `1` for content/rendering failure, and `2` for invalid arguments.

Pass layer directories in the same order as `validate-weapons`. No GLB assets are
needed for this preview. `--time` accepts 0–2 seconds, `--events` accepts 1–2000,
and `--quality` accepts `full` or `competitive`. Effect type is inferred from the
weapon's fire mode. For weapons that use other systems, `--effect=rail` or
`--effect=explosion` explicitly previews one of these effects with that profile.

The JSON report includes the winning definition source, active counts, allocated
`rail_capacity` / `blast_capacity` / `light_capacity`, and the current
`rail_limit` / `blast_limit` / `light_limit`. Competitive mode reports capacities
of 16/12/6 and active limits of 8/6/2; headless pools report zero limits.
Request, recycled, and culled counters exclude warm-up events. The report also
includes the renderer, draw calls, and `dispatch_cpu_usec`. The latter
measures only the request loop after a warm-up render; it excludes GPU rendering
and is **not** a frame-time or FPS benchmark. Compare the images at several ages
and both qualities before playtesting a mod.

## Verify

```bash
godot --headless --path . --editor --import
godot --headless --path . res://tests/combat_effects_test.tscn
godot --path . res://tests/combat_effects_test.tscn
python3 -m unittest discover -s tests -p 'test_*.py'
```

The graphical suite exercises 2,200 burst requests, checks that node/resource
identities remain fixed, verifies expiry, reuse, per-slot colors, culling, quality
changes, runtime clamps, and synced profiles through the firing/detonation RPC
handlers. The headless suite checks schema/sync rejection and zero render objects.
