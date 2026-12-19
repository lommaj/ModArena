## Priority

P3 — Enables shareable custom community arenas via tiny safe JSON files.

## Player experience

Community creators can design, share and host original ModArena maps as lightweight JSON files over GitHub without distributing unsafe native binaries or multi-gigabyte cooked packages, using the game's built-in PBR environment kit.

## Behavior

Expose ModArena's primitive map builder (`Surface`, `Panel`, `Pipe`, `Boulder`, jump pads, spawns, flag bases, health/armor/weapon pickups, lighting presets) through a versioned, bounds-checked JSON map schema with strict entity/triangle/light budgets. Auto-generate collision and NavMesh on load, pin map digests in server handshakes, and support downloading/reviewing custom maps alongside rules recipes.

## Acceptance checks

Build and playtest a complete sample JSON custom arena in solo and two-client hosted matches (DM, TDM and CTF). Verify bounds/budget rejection on malformed or oversized maps, bot navigation across all routes, server-client digest pinning and clean unload back to stock maps.
