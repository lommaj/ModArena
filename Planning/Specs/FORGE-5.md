## Priority

P1 — Modern Strike (`SALTRUN`) should look like authentic, crisp modern tactical firearms made from real wood, blued steel, anodized aluminum, polymer, and glass—not monotone filler meshes or hero-shooter guns.

## Player experience

Every CT and T firearm in Modern Strike feels grounded and realistic in first and third person: AWP with OD-green polymer thumbhole stock, fluted blued steel barrel, bipod, and refractive scope glass; AK-47 with warm laminated reddish hardwood furniture, stamped blued steel receiver, and ribbed steel mag; M4A1-S/M4A4 with matte anodized aluminum, ribbed handguard, and suppressor; MP5/MAC-10/TMP SMGs; USP-S/Glock/Deagle/Dual Berettas/Revolver sidearms; and a crisp tactical knife—all with working detachable magazine reloads.

## Scope & technical notes

- Reference: User-supplied realistic CS firearms reference sheet.
- Existing catalog: `Source/ModArena/ArenaCatalog.cpp:57-67` (`Spark`, `Wave`, `SaltPrism`, `Skip`, `Reach`, `Fold`, `Chime`, `Knot`, `Veil`).
- Existing reload pipeline: `Tools/ArmoryForge/ExportReloads.py`, `SplitReloads.py`, `ImportReloads.py` (`Content/Pickups/Armory/Reloads`).
- Coordinates with `STRIKE-2` (CT/T multi-slot loadouts, sidearms, knife, grenades, vest/defuse kit).
- Note: maintain `100%` open-source/redistributable asset policy established in `FORGE-1` (zero non-redistributable Fab/marketplace firearm packs).

## Definition of Done

- [ ] Authentic CT and T firearm set authored/upgraded via `FORGE-1` matching the CS reference sheet's distinct material realism: AWP, AK-47, M4A1-S / M4A4, MP5 / MAC-10 / TMP, USP-S / Glock / Deagle / Dual Berettas / Revolver, shotgun, and tactical knife — replacing mismatched hero-shooter filler weapons (`Chime`/`Veil` style) where mapped to CS roles.
- [ ] Every firearm uses distinct PBR material slots (blued/parkerized steel, anodized aluminum, stamped sheet steel, laminated wood grain, matte stippled polymer, rubber buttpad, refractive scope lens, brass cartridge/shell casing detail) with crisp 2K–4K ORM/normal maps.
- [ ] Detachable receiver + magazine pairs generated and imported cleanly via `ExportReloads.py`/`SplitReloads.py`/`ImportReloads.py` (bounding box delta `<= 0.12 cm`), with calibrated trigger/support grips and optic eye relief for ADS scopes.
- [ ] **Open-source licensing & provenance**: 100% freely redistributable original/CC0 assets logged in `Docs/Art/Armory.csv` (`TestArtInventory -CheckSources` passes).
- [ ] `ModArena.Salt.ReloadMatrix`, `ModArena.Salt.Muzzle`, `TestGearProjection -AllRates`, and `-StrikeDrill` (`-WaveReview`, `-HandlingReview`) pass; player approves 1P/ADS/3P/reload renders.
