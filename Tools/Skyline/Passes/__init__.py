"""Per-map Skyline art-pass plugin modules.

Drop a `Pass_<Layout>.py` file in this directory exporting `build(ctx)` (or
`build_scene(layout, exchange, atelier, helpers)`). `Tools/Skyline/Scenes.py`
auto-dispatches matching modules via `importlib` before falling back to its
inline procedural builder.
"""
