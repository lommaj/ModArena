## Priority

P3 — Unlocks true community gameplay modding without native code risk.

## Player experience

Creators can invent and share genuinely new weapons and arena mutators (such as bouncy rocket arenas, vampire instagib, headshot-only snipers or custom alt-fire kits) through safe, reviewable JSON recipes downloadable directly from GitHub.

## Behavior

Refactor hardcoded weapon behavior out of `ArenaCorePlay.cpp` `switch(Core)` blocks into a versioned, bounds-checked JSON weapon & mutator schema supporting fire mode (hitscan, pellets, projectile, beam, melee, area field), damage, headshot multiplier, spread, projectile speed/gravity/bounces, splash radius, self-knockback, cooldown/charge rules, alt-fire pairing and VFX/SFX preset IDs. Include full schema validation, peer hash pinning, review summary diffing and clean rollback.

## Acceptance checks

Ship at least two distinct sample community weapon-pack recipes, verify strict rejection of out-of-bounds/malformed fields, verify two-client + dedicated-server admission and mismatch refusal, and confirm clean restoration to stock base weapons on unload.
