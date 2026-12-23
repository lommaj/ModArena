# FORGE-6 · Fix Modern Strike & global 1P/3P two-handed weapon holds and articulated fingers

## Priority
P0 — Directly visible player quality bug flagged during playtest/visual review (Modern Strike two-handed gun holds and finger poses look unnatural/broken in both 1P and 3P).

## Player experience
Holding a rifle, SMG, shotgun, sniper, or launcher in first-person or third-person shows natural, anatomically plausible two-handed grips: the trigger hand wraps the pistol grip with the index finger on the trigger guard/trigger, the left support hand naturally cups or cradles the handguard/foregrip with curled fingers and no clipping or stretched wrist cuffs, and third-person characters never dangle flat splayed mannequin hands beside rifles.

## Scope & technical notes
- **1P support hand (`Source/ModArena/ArenaViewModel.cpp:1158-1190`)**: Currently duplicates `SK_Glove_R`, poses it in `EArenaGripStyle::OneHanded` (a vertical pistol grip with trigger finger sticking out), stretches `cuff` bone `2.25×`, mirrors Y with `FVector(1,-1,1)`, and places it at a hardcoded `FRotator(25, 18, -10)` under horizontal handguards—jamming trigger-posed fingers through rifles.
- **3P weapon contacts (`Source/ModArena/ArenaGripPose.cpp:288-304`)**: `Contacts()` has zero entries for Modern Strike (`salt`), Unreal Shooter (`circuit`), or Squad Fortress (`relay`) weapons (only the 9 Base Arena weapons).
- **3P finger articulation**: Roster/Rook hands have flat splayed mannequin fingers with no finger-curl driving for rifle grips or forend wraps.
- **Open-source policy**: All authored rigs, glove meshes, and animation poses are 100% original / freely redistributable (Blender + UE5). No non-redistributable marketplace assets.

## Definition of Done
- [ ] Replace the mirrored pistol-grip `SK_Glove_R` + `2.25×` cuff stretch hack in `ArenaViewModel.cpp` with a dedicated left support hand palm-cradle / forend-cup pose (relaxed curled fingers cradling the handguard/foregrip, zero trigger-finger extension, properly scaled wrist/forearm, zero barrel/handguard clipping).
- [ ] Add calibrated 3P `Contacts()` entries in `ArenaGripPose.cpp` for all Modern Strike (`salt`), Unreal Shooter (`circuit`), and Squad Fortress (`relay`) weapons so both hands anchor accurately on pistol grip and forend.
- [ ] Drive 3P finger-curl bones (`index`, `middle`, `ring`, `pinky`, `thumb`) on trigger hand and support hand across rifle, SMG, shotgun, heavy launcher, and pistol grip styles.
- [ ] Capture and inspect fresh 1P (`PreviewPerspective.ps1`) and 3P (`Docs/Art/Gallery` / live Unreal capture) renders via `read_file` covering M4, AK, AWP, SMG, Pistol, and Base Arena weapons, confirming clean finger wrapping and zero clipping.
- [ ] Present rendered before/after previews to the user for playtest approval before closing.
