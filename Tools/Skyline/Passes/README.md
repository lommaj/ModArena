# Skyline Per-Map Passes (`Tools/Skyline/Passes/`)

Standalone per-map art-pass plugins so parallel agents can author map visuals
without colliding on `Tools/Skyline/Scenes.py`.

## Naming & Auto-Dispatch

Place a module at:

```text
Tools/Skyline/Passes/Pass_<MapName>.py
```

where `<MapName>` matches the exchange CSV stem / `MA_LAYOUT` value (e.g.
`Pass_SpaceCTF.py`, `Pass_LongestYard.py`, `Pass_Deck16.py`, `Pass_DustII.py`).

`Tools/Skyline/Scenes.py` checks for `Passes/Pass_<Layout>.py` before running
its inline procedural builder and loads it via `importlib.util.spec_from_file_location`.
If no matching file exists, `Scenes.py` falls back to its built-in builder.

## Module Contract

Export **one** of:

```python
def build(ctx):
    ...
```

or (alternate 4-argument form):

```python
def build_scene(layout, exchange, atelier, helpers):
    ...
```

### `ctx` Fields (`types.SimpleNamespace`)

| Field | Type | Description |
| --- | --- | --- |
| `layout` / `name` | `str` | Map CSV stem (e.g. `"SpaceCTF"`). |
| `scene` | `bpy.types.Scene` | Active Blender scene for this map. |
| `rows` | `list[list]` | Parsed exchange CSV rows (`[kind, solid, x, y, z, l, b, h, i, j, t, r, red, green, blue, e]`). |
| `csv_path` | `Path` | Path to `<exchange>/<Layout>.csv`. |
| `exchange` | `Path` | `MA_EXCHANGE` directory. |
| `atelier` | `Path` | `MA_ATELIER` output directory. |
| `rng` | `random.Random` | Deterministic RNG seeded with `layout`. |
| `palette` | `dict` | Material palette manifest (`name -> [r, g, b, metal, rough, emit]`). |
| `manifest` | `dict` | `{'palette': ..., 'meshes': ...}`. |
| `space` | `bool` | `True` for `FacingWorlds`, `SpaceCTF`, `LongestYard`, `Morpheus`. |
| `indoor` | `bool` | `True` for `CampingGrounds`, `Deck16`. |
| `bev` | `float` | Default shell bevel width (`0.0` for neon/`DustII`, `0.82` indoor, `0.66` other). |
| `handled_export` | `bool` | Set `True` if your pass called `helpers.mesh('SM_SC_' + ctx.layout, ...)` itself; otherwise `Scenes.py` exports any accumulated geometry automatically. |
| `handled_camera` | `bool` | Set `True` if your pass configured its own review camera/sun/world. |
| `helpers` | `SimpleNamespace` | `bpy`, `bmesh`, `V`, `Q`, `Matrix`, `mirror`, `color`, `scene`, `link`, `mesh`, `clear`, `poly`, `prism`, `box`, `beam`, `tube`, `arc`, `polar`, `dome`, `platform`, `spire`, `camera`, `orbital`, `chamber`, `district`, `frontier`, `row_bounds`, `box_overlaps`, `asteroid_box`, `can_bevel_edge`. |

## Safety & Export Rules

- Keep all mesh names prefixed with `SM_SC_<Layout>` for the primary shell.
- Use `helpers.box`/`tube`/`beam`/`arc`/`poly`/`prism` (which mirror Y for Unreal).
- Do not call `bmesh.ops.bevel` with `clamp_overlap=False`; let `helpers.mesh(...)`
  apply guarded bevels (`clamp_overlap=True`, thin-face checks), sliver cleanup,
  `WallSeams.resolve`, and tangent-space FBX export (`use_tspace=True`).
- For orbital props/asteroids, check `helpers.row_bounds(ctx.rows, pad=600.0)`
  and `helpers.box_overlaps(...)` so nothing clips playable decks, spawns, or bridges.
