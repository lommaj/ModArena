## Priority

P0 — Across Unreal Shooter (`Circuit`), multiple guns have hilariously wrong audio classes (Pulse Gun plays a pump-shotgun!), zero volumetric muzzle flashes, generic explosions, zero knockback, and imperceptible 0.4 mm camera shake.

## Player experience

Every Unreal Shooter weapon feels heavy, distinct, and explosive: the Pulse Gun buzzes like real plasma (not a 12-gauge shotgun), the Redeemer roars like a tactical nuke, the Ripper fires with metallic clangs and decapitates on headshots, rockets/flak/shock blasts throw scorch/dust/debris and push enemies back, 1P/3P muzzle flashes light up dark rooms, and every gun kicks the camera with appropriate weight.

## Scope & technical notes

- `Source/ModArena/ArenaTimbre.cpp:172-182, 319-327` — `chorus` (Pulse Gun) is classified as `Shotgun` (plays 12-gauge boom + pump rack!), `crown` (Redeemer) and `loop` (Ripper) fall through to weak `Energy`.
- `Source/ModArena/ArenaGearArt.cpp:728-752` — `Wisp`, `Loop` Alt, and `Vault` Alt bypass `SpawnAmmoBurst` (no scorch, dust, or fragments).
- `Source/ModArena/ArenaViewModel.cpp:489-504` & `ArenaActionSound.cpp:171` — all 9 Circuit weapons are absent from `GunFlashScale()` (zero volumetric 1P flash/light) and 3P `Mounted` muzzle flashes.
- `Source/ModArena/ArenaRunner.cpp:649-659, 1112` — every Circuit weapon applies the exact same `AddCameraShake(0.12f)` (`0.12² * 2.8 cm = 0.04 cm` / 0.4 mm) with zero rotational pitch kick.
- `Source/ModArena/ArenaSession.cpp:328-402` — `HurtPlayer` applies zero knockback impulse to living targets.
- `Source/ModArena/ArenaCorePlay.cpp:17-25` — `Loop` (Ripper) headshots return `Ordinary` (no decapitation/gib).

## Definition of Done

- [ ] `chorus` uses an emerald plasma bolt / continuous humming laser voice (zero shotgun pump sound); `crown` uses a deep roaring tactical nuke launch + massive shockwave boom; `loop` uses a mechanical blade launch + metallic ricochet clang on wall bounces; `nexus` uses a crisp, resonant shock beam/core combo boom.
- [ ] `Wisp` rockets/grenades, `Loop` Alt, `Vault` Alt, and `Crown` route through `SpawnAmmoBurst` (fire bloom, scorch decal, dust, fragments, scaled blast light) with `Crown` delivering an unmistakable tactical-nuke visual/audio climax.
- [ ] All 9 Circuit weapons are added to `GunFlashScale()` with weapon-appropriate 1P volumetric flash + dynamic muzzle light and 3P `Mounted` flashes (respecting reduced-effects settings).
- [ ] Per-weapon rotational camera pitch kick and weighted shake trauma replace the uniform `0.12` (0.4 mm) jitter across all Circuit weapons (aim/shot origin stays 100% accurate).
- [ ] `HurtPlayer` applies bounded, deterministic knockback impulses to living targets for Flak blasts, Shock Rifle beams/combos, and rockets/explosions (respecting air control and team immunity).
- [ ] `Loop` (Ripper) headshot kills trigger head-separation/gib feedback matching Gore presets.
- [ ] Automated audio/VFX/combat tests pass (`TestLobby -Case ActionMixer`, `TestGear -Circuit -PulseProof`, `ModArena.Gear.FlightCombat`) and player approves live feel in Unreal Shooter.
