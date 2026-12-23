## Priority

P0 — The Flak Cannon (`Bloom`) is Unreal Shooter's signature power weapon, yet currently sounds like a light high-pitched rifle chirp, shoots faint smoke-puff chunks, never gibs, and omits metallic ricochet clangs.

## Player experience

Firing the Flak Cannon delivers an unmistakable UT99 punch: a heavy industrial hydraulic THUNK + roaring pneumatic blast + showering shrapnel hiss, white-hot molten shards streaking through the air that bounce off walls with metallic clangs and bright spark showers, a scorching explosive alt-fire shell with blast dust and debris, and brutal close-range gibbing.

## Scope & technical notes

- `Source/ModArena/ArenaTimbre.cpp:156-158, 179-180, 314-318` — `bloom` is misclassified as `EWeaponArchetype::Ballistic` with base voice starting at `1,241 Hz` and replies at `1,597–2,480 Hz` (light chirp).
- `Source/ModArena/ArenaGearArt.cpp:702-715` — ricochet contacts explicitly skip blast/audio (`// A ricochet has no blast, shockwave, muzzle flash or explosion audio.`), leaving wall bounces silent with tiny `0.195` impact puffs.
- `Source/ModArena/ArenaProjectileArt.cpp:358-368, 569-572` — `FlakShard` is a low-poly box emitting plain `M_ProjectileVapor` smoke billboards (`Scale=0.52`) instead of fiery glowing streaks.
- `Source/ModArena/ArenaGearArt.cpp:728-752` — `SpawnAmmoBurst` (fire bloom + `StampScorch` + `SpawnBlastDust` + `Pulses->Fragments`) is restricted to Base Arena `Comet`/`Vortex`/`Eclipse`, skipping `Bloom` Alt Shell.
- `Source/ModArena/ArenaCorePlay.cpp:17-25` — `Bloom` primary and split shrapnel return `EArenaFatalSource::Ordinary`, so even a point-blank 144-dmg 9-shard blast never gibs.

## Definition of Done

- [ ] `bloom` uses a dedicated heavy industrial Flak Cannon timbre (sub-bass hydraulic THUNK, pressurized blast transient, broad metallic shrapnel hiss, and heavy breech-cycle clack on both primary and alt-fire).
- [ ] Flak shard and shrapnel wall ricochets play velocity-scaled metallic clang/ping audio and emit bright hot-metal spark showers + brief point flash (bounded voice/particle pool).
- [ ] `FlakShard` projectiles emit crisp white-hot/orange fiery streak trails (no plain grey smoke billboards) and read unmistakably in dark and bright arenas.
- [ ] `Bloom` Alt Shell triggers `SpawnAmmoBurst` with multi-layer fire bloom, wall/floor scorch decal, blast dust, and flying metal fragments before splitting into 6 glowing shrapnel shards.
- [ ] Close-range `Bloom` primary kills (e.g., high shard count / lethal point-blank burst) and shrapnel overkill trigger authentic gib/shatter reactions matching Gore preset settings.
- [ ] `ModArena.Gear.FlightCombat`, `TestGear -Circuit -PulseProof`, and `TestEffectRates` (30/60/144/480 Hz) pass; side-by-side Pump House/Foundry combat capture reviewed and approved by the player.
