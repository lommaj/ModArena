## Priority

P0 — Even with a great mesh, the Railgun currently has a broken `0.67s` recharge timer (dead flat for the first 0.78s on `Prism`), opaque shrinking corkscrew-wire beams, a 3-way color clash, musical-fifth beep audio, no scorch/light on `Prism`, and 0.4 mm camera shake.

## Player experience

Pulling the trigger unleashes an electric thunderclap, a crisp rotational recoil kick, a dynamic muzzle discharge, and a blazing white-hot inner slug beam surrounded by a dissipating translucent plasma helix and glowing wall scorch/light—followed by an unmistakable 1.45-second rising capacitor whine, animated glowing core ramp-up, subtle idle electromagnetic hum, and crisp "charged" chime.

## Scope & technical notes

- `Source/ModArena/ArenaViewModel.cpp:1371, 1608` — hardcodes `0.67f` recharge period instead of `Prism`'s actual `1.45s` (`1450ms`) cooldown.
- Color contradiction: cyan (`ArenaCatalog.cpp:29`), pale lavender (`ArenaViewModel.cpp:75`), and cyan+purple (`ArenaBeamTrails.cpp:21`).
- `Source/ModArena/ArenaBeamTrails.cpp:145-147` — `Prism` and `Lance` bind opaque metallic `State->Alloy` instead of an additive/translucent glowing plasma shader (only `Glacier` loads `M_PlasmaShell`).
- `Source/ModArena/ArenaGearArt.cpp:575-577` — `Prism` never stamps a wall scorch decal, blast light, or impact sound (unlike `Lance`).
- `Source/ModArena/ArenaTimbre.cpp:56-59, 121-131, 333-338` — `focus` is a 368 ms `"ringing fifth"` beep with no recharge whine, idle hum, or ready chime.
- `Source/ModArena/ArenaRunner.cpp:649-659, 1112` — `AddCameraShake(0.12f)` = `0.04 cm` (0.4 mm) shake with zero pitch kick.

## Definition of Done

- [ ] Viewmodel core/coil emissive ramp and integrated charge display derive dynamically from actual `LocalPulsePeriod` (`1.45s` for `Prism`, `0.67s` for `Lance`/`Glacier`) with zero dead flat gap after firing.
- [ ] Palette unified cleanly per variant across catalog, viewmodel emissive, muzzle flash, beam trail, and impact light (consistent distinct identities for `Prism`, `Lance`, and `Glacier`).
- [ ] `Prism` and `Lance` beam trails render using translucent/additive plasma materials: blazing white-hot inner slug + expanding/dissipating helical plasma vapor + crisp impact ring, wall scorch decal, dynamic blast light, and surface impact crack.
- [ ] Procedural/layered audio delivers a heavy sub-bass electromagnetic crack, rising capacitor recharge whine matched to cooldown (`1.45s` / `0.67s`), subtle looping idle hum while equipped, and a crisp ready chime when charged (respecting Mute/Volume and owner-vs-observer attenuation).
- [ ] Firing produces a sharp rotational pitch kick, weighty 1P viewmodel recoil/recovery, volumetric 1P rail-arc discharge, dynamic 1P muzzle light, and heat-vent smoke wisp (disabled under reduced-effects/StableView).
- [ ] `ModArena.Gear.BeamTrails`, `TestGear -PulseProof`, and `TestLobby -Case ActionMixer` pass; rendered Pump House/Orbital firing clip reviewed and approved by the player.
