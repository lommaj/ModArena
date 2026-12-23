## Priority

P1 — Unreal Shooter (`Circuit`) weapon meshes currently look washed-out and monolithic compared to the bold industrial multi-material silhouettes on the UT weapon reference sheet (and Impact Hammer / Minigun meshes are missing).

## Player experience

The Unreal Shooter arsenal pops with crisp industrial character: a chunky hazard-yellow Flak Cannon with glowing molten breech drum, sliding metal pistons, and wide flared chute; a multi-barrel Eightball launcher with hazard rings; a sleek steel Shock Rifle with glowing violet core; an olive Bio-Rifle with translucent lime sludge tank; distinct Pulse Gun, Ripper, Enforcer, Sniper, Redeemer, plus brand-new Impact Hammer and Minigun hardware.

## Scope & technical notes

- Reference: User-supplied Unreal Tournament weapon sheet.
- Existing catalog: `Source/ModArena/ArenaCatalog.cpp:40-50` (`Duet`, `Loop`, `Vault`, `Chorus`, `Needle`, `Nexus`, `Bloom`, `Wisp`, `Crown`).
- Coordinates with `UNREAL-1..3` (audio/VFX/mechanics/new weapon roles).
- Existing gallery: `Docs/Art/Gallery/ut99_*.jpg` (note `ut99_bloom.jpg` shows current flat faded yellow mesh vs crisp steel/molten-core contrast desired).
- Note: maintain `100%` open-source/redistributable asset policy established in `FORGE-1`.

## Definition of Done

- [ ] All 9 existing Circuit weapon models (`Duet`, `Loop`, `Vault`, `Chorus`, `Needle`, `Nexus`, `Bloom`, `Wisp`, `Crown`) segmented/re-authored into AAA-quality multi-material PBR hardware via `FORGE-1` with crisp wear, hazard stripes, gunmetal/steel barrels, glass/translucent tanks, and vivid emissive cores.
- [ ] `Bloom` (Flak Cannon) includes a visible glowing molten shell/drum, separated piston rods, and wide industrial muzzle chute; `Wisp` (Eightball) features clean multi-barrel rotating cluster with hazard muzzle collars; `Vault` (Bio-Rifle) features a translucent glowing lime reservoir; `Nexus` (Shock Rifle) features an exposed violet energy core.
- [ ] New multi-material open-source meshes authored for Impact Hammer and Minigun (plus Translocator beacon if enabled in `UNREAL-3`).
- [ ] Calibrated 1P/3P grips, support hands, muzzle coordinates, and framing verified via `TestGearProjection -AllRates` across `4:3`, `16:9`, and `21:9`.
- [ ] **Open-source licensing & provenance**: 100% freely redistributable original/CC0 assets logged in `Docs/Art/Armory.csv` (`TestArtInventory -CheckSources` passes).
- [ ] `TestGear -Circuit -PulseProof` and `TestLoadout -Pack Circuit` / `CircuitAlt` pass; player approves 1P/3P/pickup renders.
