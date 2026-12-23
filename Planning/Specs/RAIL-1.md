## Priority

P0 — The current Railgun (`SM_Prism` is a melted grey tactical AR-15 sniper rifle; `SM_Lance`/`Glacier` is an old boxed-nose procedural mesh) looks nothing like an iconic electromagnetic railgun and fails the open-source multi-material quality bar.

## Player experience

Wielding the Railgun feels unmistakable in both 1P and 3P: a heavy, asymmetrical industrial electromagnetic accelerator with bulky rear capacitors, an exposed glowing plasma-slug core visible right in first person, open parallel rails ringed with chamfered copper/tungsten induction coils, crisp hard-surface PBR finishes across multiple materials, and clean muzzle geometry with no floating cylinder or glued-on box gauge.

## Scope & technical notes

- `SM_Prism` (`Content/Pickups/Armory/SM_Prism`) is a lumpy silver-grey Meshy conversion of an AR-15 sniper (`Docs/Art/Gallery/q3_prism.jpg`) with only 2 material slots (`M_Prism_Signal`, weak `M_Prism_Ion`).
- `SM_Lance` (shared by `Lance` and `Glacier`) still uses crude `Tools/ArmoryForge/Armory.py:1018-1035` boxes and caps its front muzzle with a solid enamel block (`L1035`).
- `Source/ModArena/ArenaViewModel.cpp:406-445, 1327, 1341-1351` — attaches a floating dark procedural `Orbit.Barrel()` cylinder in front of the muzzle and glues a blocky 3-segment box gauge onto the back.
- Policy: 100% open-source, freely redistributable original geometry (Blender/Meshy-finished or CC0 only—zero non-redistributable Fab/marketplace packs), held to AAA/Fab visual quality.

## Definition of Done

- [ ] Original Quake 3-inspired open-rail electromagnetic accelerator authored in Blender (no AR-15 stock, curved rifle mag, hunting scope, or capped muzzle box) with crisp hard-surface bevels and zero melted/clay geometry.
- [ ] Distinct physical sub-pieces and UE5 PBR material slots (parkerized/gunmetal receiver, brushed steel open rails, chamfered copper/brass induction coils, textured rubber grip, painted accent shroud, translucent glass core tube, glowing emissive slug/capacitor core) using 2K–4K ORM/normal maps.
- [ ] Distinct emissive/accent variants delivered for `Prism` (Base Arena), `Lance` (Instagib), and `Glacier` (InstaFreeze) — retiring the old procedural `SM_Lance` mesh completely.
- [ ] Floating `Orbit.Barrel()` muzzle disc and blocky glued procedural `Orbit.Gauge` are removed for the new Railgun meshes; charge state drives the integrated exposed core and rail inner faces directly.
- [ ] Calibrated `PrecomputedWeaponGrip`, `Contacts`, `Muzzle()`, and `Framing()` verified in both 1P and 3P across `4:3`, `16:9`, and `21:9` aspect ratios (`TestGearProjection -AllRates`).
- [ ] **Open-source licensing & provenance**: 100% freely redistributable original/CC0 assets only (zero non-redistributable Fab/marketplace assets); source `.blend`, textures, and material slots logged in `Docs/Art/Armory.csv` and verified via `TestArtInventory -CheckSources`.
- [ ] Rendered 1P/3P/pickup screenshots inspected and approved by the player.
