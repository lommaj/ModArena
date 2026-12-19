## Priority

P1 — Authentic visual identity for every bundled total conversion.

## Player experience

Switching into **Modern Strike**, **Unreal Shooter**, or **Squad Fortress** gives you weapons that actually look and feel like they belong to Counter-Strike, Unreal Tournament, and Quake 3 Fortress—distinct, crisp, grounded silhouettes rather than ugly abstract placeholders.

## Behavior

Replace the abstract/placeholder models across all conversion weapon catalogs with cohesive, genre-authentic original weapon models:
- **Modern Strike (CS-inspired):** Tactical sidearm (`SM_Spark`), compact submachine gun (`SM_Skip`), classic carbine/assault rifle (`SM_Wave`), precision marksman rifle (`SM_Reach`), heavy bolt-action scoped sniper (`SM_SaltPrism`), tactical pump shotgun (`SM_Fold`), combat knife (`SM_Knot`), and readable medic/recall tools (`SM_Chime`, `SM_Veil`).
- **Unreal Shooter (UT99-inspired):** Paired sidearms (`SM_Duet`), industrial ripper/disc launcher (`SM_Loop`), bouncy grenade/bio launcher (`SM_Vault`), tri-burst pulse rifle (`SM_Chorus`), scoped heavy sniper (`SM_Needle`), sleek energy shock rifle (`SM_Nexus`), heavy industrial flak cannon (`SM_Bloom`), multi-tube guided rocket launcher (`SM_Wisp`), and heavy redeemer/siege launcher (`SM_Crown`).
- **Squad Fortress (Q3F-inspired):** Distinct class-role silhouettes for Scout SMG, Scout Carbine, Heavy Assault Cannon, Guard Rifle, Medic Rifle, and Engineer Rifle, plus dedicated Railgun (`SM_Lance`) and Freeze/Surge rifles.

## Acceptance checks

Audit every conversion catalog in `TestArtInventory.ps1`, verify 1P framing/clearance (`TestGearProjection.ps1`) and 3P observer attachments across all conversions, and review rendered captures per conversion with the player.
