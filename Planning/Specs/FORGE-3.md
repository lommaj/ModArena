## Priority

P1 — Base Arena (`DM`/`TDM`/`CTF`) weapons should match the crisp industrial multi-material detail of the Quake 3 re-imagination reference sheet—and the roster is missing the BFG10K power weapon.

## Player experience

Every Base Arena weapon—Rocket Launcher (`LAUNCHER 2000`-style armored tube), Grenade Launcher (hazard-striped compact drum/box launcher), Machinegun (tan/steel shrouded MG), Double-Barrel Shotgun (heavy red-heated twin barrel), Lightning Gun (exposed glowing cyan coil/battery), Plasma Gun (olive/brown housing with glowing green cells), Gauntlet, and a brand-new BFG10K (multi-plate armored blue-core cannon)—reads with sharp silhouette and rich multi-material PBR realism.

## Scope & technical notes

- Reference: User-supplied Quake 3 Arena re-imagination sheet (Launcher, GL, MG, twin-barrel Shotgun, Plasma Gun, Lightning Gun, Railgun handled by `RAIL-1`, BFG).
- Existing catalog: `Source/ModArena/ArenaCatalog.cpp:21-31` (`Pulse`, `Tide`, `Nova`, `Flux`, `Comet`, `Vortex`, `Arc`, `Prism`, `Eclipse`).
- Existing gallery: `Docs/Art/Gallery/q3_*.jpg` (note `Prism` covered separately by `RAIL-1`).
- Note: maintain `100%` open-source/redistributable asset policy established in `FORGE-1`.

## Definition of Done

- [ ] All Base Arena weapons (`Vortex`, `Comet`, `Nova`, `Tide`, `Arc`, `Eclipse`, `Flux`, `Pulse`) upgraded to multi-piece, multi-material PBR meshes via `FORGE-1` matching the Q3A re-imagination reference sheet's material richness (painted steel, hazard stripes, heat-tinted barrels, exposed glowing energy cells, brushed copper/brass coils, textured grips).
- [ ] BFG10K power weapon added as a scarce high-control pickup with armored multi-plate shell, glowing blue core, distinct rapid plasma-bfg projectile/splash VFX, heavy audio, recoil, and catalog/bot/HUD support (placed on Arena/Orbital maps as appropriate without breaking existing DM/CTF balance).
- [ ] Calibrated 1P/3P grips, support hands, muzzle points, and charge gauges verified across `4:3`, `16:9`, and `21:9` (`TestGearProjection -AllRates`).
- [ ] **Open-source licensing & provenance**: 100% freely redistributable original/CC0 assets logged in `Docs/Art/Armory.csv` (`TestArtInventory -CheckSources` passes).
- [ ] `TestGear -PulseProof`, `ModArena.Gear.FlightCombat`, and `TestLobby -Case Units` pass; player approves 1P/3P/pickup gallery review.
