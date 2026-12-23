## Priority

P0 — Current Meshy weapon imports often bake the whole gun into one single-material clay-like mesh, making them look dated next to AAA/Fab hard-surface weapons. ModArena is open source, so every asset must be 100% freely redistributable.

## Player experience

Every weapon across ModArena looks like real, manufactured multi-piece hardware—crisp beveled receivers, separate blued steel barrels, real wood/polymer/rubber/copper/glass contrast, glowing energy cells, and moving action parts—while keeping the entire repository 100% open source and freely redistributable.

## Scope & technical notes

- Current pipeline lives under `Tools/ArmoryForge/` (`Armory.py`, `Build.ps1`, `ExportReloads.py`, `SplitReloads.py`, `ImportReloads.py`, `README.md`) and `Docs/Art/Armory.csv`.
- **Strict licensing policy**: Unreal Engine Fab AAA weapon packs are our **visual quality benchmark only**. Zero non-redistributable marketplace/Standard-license assets may enter the repository or builds. Every model/texture/material must be: (a) original Blender geometry, (b) Meshy geometry retopologized, segmented into real sub-pieces, and re-textured in Blender as original work, or (c) verified CC0 / MIT / permissive open-license with recorded URL and license text.
- Material slot standard targets: blued/parkerized steel, anodized aluminum, stamped sheet steel, laminated hardwood, matte textured polymer/rubber grip, brushed brass/copper coils, painted/weathered hazard shroud, refractive/tinted optic glass, emissive plasma/vial/LED indicators.

## Definition of Done

- [ ] Open-source asset policy and multi-material PBR specification documented in `Tools/ArmoryForge/README.md` (material slot naming, roughness/metallic ranges, texel density, 2K–4K ORM/normal standards, LODs, triangle budgets, and explicit ban on non-redistributable Fab/marketplace packs).
- [ ] Repeatable Blender script/workflow (`Tools/ArmoryForge/`) converts monolithic Meshy or ArmoryForge meshes into clean hard-surface, multi-piece assets with separated material slots, clean UVs/normals, optional bevel/retopology polish, and exported movable sub-parts (bolts, rotary drums, pistons, detachable magazines) sharing one grip origin.
- [ ] Shared open-source UE5 PBR master material library (blued steel, anodized aluminum, polymer, laminated wood, copper/brass, hazard enamel, optic glass, emissive plasma/molten core) created in `Content/` with zero external proprietary dependencies.
- [ ] One reference hero weapon completed end-to-end through the pipeline, verified with 1P/3P/pickup renders against AAA/Fab visual quality standards, with full provenance recorded in `Docs/Art/Armory.csv`.
- [ ] `TestArtInventory -CheckSources` and `TestGearProjection -AllRates` pass cleanly, and the player approves the reference weapon's material realism before rolling out across `FORGE-2`..`FORGE-5`.
