## Priority

P1 — Visceral realism for explosive overkill and gib physics.

## Player experience

Explosions, heavy hits, and breaking apart loose limbs scatter genuinely jagged, gruesome chunks of bone, torn flesh, sinew, and armor scraps—not uniform round red balls.

## Behavior

Replace spherical/box primitive gibs (`AImpactRig::Gibs` in `GoreLab.cpp` / `LabImpacts.cpp` and `LabSoftPieces.cpp`) with a variety of procedurally generated or authored irregular multi-material gib meshes:
- **Flesh / muscle chunks:** Displaced asymmetrical organic chunks with jagged facets, dark wet sheen, and varied aspect ratios.
- **Bone shards & rib fragments:** Pale ivory fractured bone splinters with bloody broken ends.
- **Torn armor/cloth scraps:** Bent metallic/fabric fragments matching the victim's outfit/team tint.
- **Organic sinew/entrails:** Tapered, segmented wet strands with irregular thickness instead of uniform tubes.
Ensure angular tumbling, first-landing blood smears, bounded pools, and clean eviction/reset.

## Acceptance checks

Trigger small/medium/large shockwaves and loose-limb gibbing in the Damage Lab (`BuildLab.ps1 -Test`, `PreviewLab.ps1`) and live explosive kills in arena matches (`TestWounds.ps1`). Confirm unmistakable irregular bone/flesh silhouettes, bounded memory/pool limits, and zero performance regression.
