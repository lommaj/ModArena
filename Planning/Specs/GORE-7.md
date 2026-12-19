## Priority

P1 — Visceral realism for ModArena's signature dismemberment and impact system.

## Player experience

Bullet impacts and severed limb joints look like believable, ragged anatomical wounds instead of smooth round red dots or flat circles stuck onto a mannequin.

## Behavior

Replace spherical impact markers (`Ball` static mesh dots) and circular flat stump caps in `GoreLab.cpp`, `LabImpacts.cpp`, and `ArenaFall.cpp` with procedurally sculpted jagged wound geometry and multi-layer materials:
- **Impact wounds:** Irregular torn radial/cratered meshes conforming to the hit bone normal and surface tangent, with dark charred/bloodied recessed centers, glossy wet specular edges, and varied orientation/scale per hit seed (no uniform round dots).
- **Dismemberment stumps & detached caps:** Multi-ring jagged anatomical cross-sections featuring an outer frayed cuff/skin edge, irregular crimson muscle/tissue ridges with organic noise displacement, and a protruding/recessed pale bone core in the center matching limb diameter (`head`, `upperarm`, `lowerarm`, `hand`, `thigh`, `calf`, `foot`).

## Acceptance checks

Inspect close-up impacts and all 13 severed regions in the Damage Lab (`TestLabPhotos.ps1` / `PreviewLab.ps1`) and live arena dismemberment (`TestWounds.ps1`). Confirm zero round-dot regression, clean bone attachment during motion/ragdoll, bounded component counts, and clean reset.
