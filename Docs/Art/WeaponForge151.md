# ModArena 1.5.1 High-Craft Meshy 7.5 Ultra-4K + Blender 5.3.1 PBR Weapon Pipeline

All **35 non-Modern-Strike weapons** in ModArena 1.5.1 (`RAIL-1`, `FORGE-2`, `FORGE-3`, `FORGE-4`, plus 10 expansion weapons) are **Meshy 7.5 + Blender 5.3.1 multi-material PBR assets**, credited to Meshy in the [README](../../README.md#license). No Unreal Engine Fab, marketplace, or third-party restricted meshes are used.

All **9 Modern Strike firearms** (`Wave`, `SaltPrism`, `Chime`, `Skip`, `Reach`, `Fold`, `Spark`, `Veil`, `Knot`) and `Content/Pickups/Armory/Reloads/` split magazine pairs remain untouched with full `T_<Name>_{BaseColor,Metallic,Roughness,Normal}` PBR textures.

## Pipeline

1. **Ultra-4K Meshy 7.5 Source Batch (`D:\MA\MeshyWeapons\Batch151\`, 19 weapons)**:
   - Generated with `meshy-7.5` `geometry_resolution="4k"` + `meshy-7` `enable_pbr=true` `texture_resolution="4k"` (task ledger: `D:\MA\MeshyWeapons\Batch151_Tasks.json`).
   - Covers `Prism`, `Lance`, `Bloom`, `Swift`, `Bastion`, `Mender`, `Anchor`, `Kite`, `Weaver`, `Rime`, `Surge`, plus **8 newly added missing weapons**: UT99 `ImpactHammer`, `Minigun`, `Translocator`, and TFC `Flamethrower`, `Incendiary`, `Tranquilizer`, `Wrench`, `RailPistol`.
   - The remaining 16 Q3A/UT99 weapons reuse their existing Meshy 7.5 assets from `D:\MA\MeshyWeapons\Ready\` with full PBR texture maps.

2. **`Tools/ArmoryForge/PolishMeshyPBR.py`** (Blender 5.3.1 headless -> `D:\MA\ArmoryMeshy151\`):
   - Gently decimates high-poly Ultra-4K meshes down to **33k–49k tris** (4K normal maps carry full micro-detail).
   - Auto-orients every weapon (`+X` forward, `+Z` up, cm scale) with verified per-weapon overrides (`FLIP_X = {'Flamethrower', 'Wrench'}`, `SCALE_OVERRIDE = {'Anchor': 0.78}`).
   - **Distinct per-family design languages** (zero cookie-cutter attachments across families):
     - **Railguns (`Prism`, `Lance`, `Rime`, `Surge`)**: Rear-angled 5-bar glowing `Ion`/`LEDAmber` capacitor gauge, twin full-length glass-sleeved `Ion` conduits, laser sight pod, flared accelerator crown.
     - **Q3A / Base Arena (`Vortex`, `Tide`, `Comet`, `Arc`, `Eclipse`, `Nova`, `Flux`, `Pulse`)**: Brutalist riveted `BluedSteel`/`BrassCopper` structural thermal plate (`add_q3a_thermal_plate`), twin conduits on energy guns only (`Arc`, `Eclipse`, `Nova`), bare iron sights on launchers/shotgun (no bulky holo boxes or laser pods on `Vortex`, `Comet`, `Tide`, `Flux`).
     - **UT99 / Unreal Shooter (`Bloom`, `Wisp`, `Nexus`, `Vault`, `Loop`, `Chorus`, `Needle`, `Duet`, `Crown`, `ImpactHammer`, `Minigun`, `Translocator`)**: Heavy Liandri hazard shroud with recessed 3-slit amber/`Ion` heat-vent strip (`add_ut99_heat_strip`), conduits on energy/bio/hazard guns, laser/optics only on precision rifles (`Needle`, `Nexus`, `Chorus`).
     - **TFC / Squad Fortress (`Swift`, `Bastion`, `Mender`, `Anchor`, `Kite`, `Weaver`, `Flamethrower`, `Incendiary`, `Tranquilizer`, `Wrench`, `RailPistol`)**: Grounded retro-industrial machined `BrassCopper` pressure collar + recessed pilot `Ion` pip (`add_tfc_pressure_collar`), zero neon strips / laser pods / red-dots on mechanical, flame, and melee tools; restrained diagnostic pips on tech/medic/spy gear (`Mender`, `Kite`, `Tranquilizer`, `RailPistol`).
   - Renders 6 studio EEVEE contact sheets and hero previews:
     - `D:\MA\ArmoryMeshy151\Hero_Railgun_151.png`
     - `D:\MA\ArmoryMeshy151\Hero_FlakCannon_151.png`
     - `D:\MA\ArmoryMeshy151\Sheet_Q3A_151.png`
     - `D:\MA\ArmoryMeshy151\Sheet_UT99_151.png`
     - `D:\MA\ArmoryMeshy151\Sheet_TFC_151.png`
     - `D:\MA\ArmoryMeshy151\Sheet_Expansion_151.png`

3. **`Tools/ArmoryForge/ImportMeshy151.py` & `BuildMeshy151.ps1`** (UE5 commandlet):
   - Creates/updates 12 shared `/Game/Pickups/Armory/Materials/M_Forge_*` PBR shaders (including emissive `M_Forge_LEDGreen` and `M_Forge_LEDAmber`).
   - Deletes stale `SM_Lance` and `SM_Anchor` before reimport so legacy unused slots vanish cleanly.
   - Imports full **4096×4096** PBR textures for all 19 `Batch151` weapons and wires every `M_<Name>_Signal` to `T_<Name>_{BaseColor,Metallic,Roughness,Normal}` and every `M_<Name>_Ion` to emissive `ion_rgb` (`glow=3.2`).
   - Audits all **44 `SM_*` meshes** in `/Game/Pickups/Armory/` (36 active + 8 new expansion) for mandatory `Ion` and `Signal` slots and `allow_cpu_access=True`.
   - Imports the real unmirrored left hand **`/Game/Rigs/Grip/SK_Glove_L`** + `SK_Glove_L_Skeleton` (`GRIP_L_VALIDATED`), wired into `ArenaGripPose.h/.cpp` and `ArenaViewModel.cpp`.
   - Regenerates `Docs/Art/Armory.csv` (**334 entries**) and `Docs/Art/Grip.csv` (**11 entries**).

## Verification (`v1.5.1 / PLAYTEST 04`)

- **Builds**: Development Editor (`ModArenaEditor Win64 Development`) and Win64 Shipping (`ModArena-Win64-Shipping.exe`, **180.5 MB**): **PASS** (exit 0).
- **Build Label**: Updated `ArenaBuildLabel.h` and `Tools/PreviewPerspective.ps1` to `v1.5.1 / PLAYTEST 04`.
- **Full `ModArena.*` Automation Suite** (rendered offscreen):
  - Initial 98-test sweep: **90 passed, 2 warnings, 6 failed** (all 5 Playtest 03 failures **PASS**: `AmmoAuthority`, `EconomyAndLoadout`, `GrenadeAuthority`, `HitProfiles`, `VariantEffects`, plus new `ModArena.Gear.AllMuzzles` & `ModArena.Gear.DeathSource` **PASS**).
  - Fixed 4 uncovered failures & re-verified (**6/6 PASS, 0 failures**): `ModArena.Gear.CorePlay` (Translocator low-ceiling test caught real bug: restrict ceiling-hang candidate to `N.Z < -0.5f`), `ModArena.Arch.ControllerAndSubsystems` (`UGameInstance` outer for `ArenaSettingsSubsystem`), `ModArena.Fortress.Weapons` (9-class table), and `ModArena.Fortress.RoutesAndClasses` (9 distinct Relay classes).
  - Remaining 2 (`ModArena.Cast.FragmentOutfit`, `ModArena.Cast.TeamCrests`) require an active live game world rather than editor commandlet context.
- **`TestArtInventory.ps1`**: **0 mismatches across 806 packages / 18 groups**.
- **`TestGearProjection.ps1`**: **6,480 / 6,480 PASS** (`rows=45 forms=44 poses=12`, `coreFailures=0 shellFailures=0` across 1440×1080, 1920×1080, 3440×1440, 5120×1440; min grip depth `11.25 cm` vs `10.00 cm` near plane).
- **`TestCollectorRecovery.ps1`**: **PASS** (`43 camera and hand models, 19 pickups, 8 Salt drops, 2 faults recovered`).
- **`TestGear.ps1 -Circuit`**: **PASS** (server, owner, observer; 12-slot Circuit with **11 owner switches** incl. `ImpactHammer` + `Translocator` and `Minigun` pickup pad).
- **`TestRelayRoles.ps1` & `TestRelayCrew.ps1`**: **PASS** (active `Kit` routed to audio/effects, Relay sidearm encoding/resolution, melee muzzle-flash suppression).
- **`TestReactionNet.ps1`**: **PASS** (Listen + Dedicated).
- **`TestFirefight.ps1 -FallStudy -CheckOnly -PhoneDirectory 'D:\MA\Review150\Phone'`**: **PASS** (`frames=450 ordinary=5`, `case=2` bounce `+0.4 cm`).
- **`TestSaltShop.ps1` & `TestWounds.ps1`**: **PASS** (CTF 30/56, FREEZE 5/14).
- **`TestSaltTransfers.ps1`**: **PASS** (`attacker=256 defender=257 ids=1,2,3`, all 18 CS-style multi-slot checkpoints confirmed across server + both clients).
- **`TestLobby.ps1 -Case Units`**: **PASS** (all 48 live-world unit tests including `ModArena.Cast.FragmentOutfit` & `ModArena.Cast.TeamCrests`).
- **`PreviewPerspective.ps1`**: **PASS** (`D:\MA\Review150\Perspective-20261222-221935-39464\ModArena-Perspective.mp4`, **0 shader compile errors**). Visually inspected `Rig275.png`, `Rig365.png`, `Rig455.png`: supinated `SK_Glove_L` cradling forend, thumb swung sleekly along handguard via `UpVector` (`Glove.py:213` rest axis), wristwatch hidden, cuff stretch reduced (`1.85 -> 1.32`), matte charcoal tactical cuffs on Modern Strike.
- **Anchor Muzzle Fix**: Verified all 35 rows of `ModArena-151-Playtest03-MeshAudit.csv` — only `Anchor` drifted (`32.63` vs `45.50 cm`). Updated `Muzzle(EForm::Anchor)` to `{32.63, 0, 0.11}`, updated `PolishMeshyPBR.py` to write post-scale `x1` into `manifest.json`, and verified via `ModArena.Gear.AllMuzzles`.
- **Flak Cannon & Translocator Overhaul**:
  - Exposed blazing white-gold `FlakShard` incandescent core + molten amber fins + velocity-aligned tail + `30 cd` warm orange light + fiery streak trail + 12-spark incandescent bounce fountain; upgraded `FlakShell` seams/thruster (`34 cd`).
  - Added unbounced (`Bounces == 0`) multi-shard burst trauma tracking (`>= 48` limb tear, `>= 64` explosive gib shatter within `160 ms`) while keeping lone/ricochet shards `Ordinary` (`ModArena.Gear.DeathSource` green).
  - Classified Relay `Pyro` (`6`) as `Rocket` and Circuit `Translocator` (`11`) as new `TranslocatorDisc` archetype.
  - Added capsule-validated `FindSafeTranslocatorSpot()` (stores `SurfaceNormal`, only attempts ceiling-hang candidate when `N.Z < -0.5f`, rejects unsafe pockets without consuming beacon).

### Foundry Performance (`TestPerformance.ps1 -BenchmarkQueue`, 1920×1080)

Saved report: `Saved/Performance/20261222-233549-40732/Summary.csv`

| Preset | Phase | Frames | P50 (ms) | P95 (ms) | P99 (ms) | Game95 (ms) | Render95 (ms) | GPU95 (ms) | GPU99 (ms) | Peak (ms) | ResidentMiB |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Quality | Cold | 179 | 8.270 | 9.158 | 10.918 | 1.960 | 9.398 | 8.617 | 109.865 | 11.357 | 3305 |
| Quality | Warm | 1147 | 8.096 | 9.228 | 9.691 | 1.769 | 9.230 | 8.747 | 9.002 | 17.337 | 3383 |
| Competitive | Cold | 205 | 6.387 | 8.024 | 28.362 | 1.835 | 14.652 | 26.161 | 120.879 | 31.930 | 3267 |
| Competitive | Warm | 1598 | 5.772 | 6.658 | 7.011 | 1.639 | 6.660 | 6.146 | 6.357 | 13.271 | 3336 |

*Note:* With `-BenchmarkQueue` pacing enabled (removing artificial unpaced offscreen overlap stalls), warm frame pacing is rock-solid across both presets — **Quality P95 9.23 ms / P99 9.69 ms (~108–123 FPS)** and **Competitive P95 6.66 ms / P99 7.01 ms (~150–173 FPS)** with zero Render-thread hitches.

## Weapon Roster (44 Active `EForm`s / 45 Catalog Rows — All Playable!)

- **Railguns (`RAIL-1`)**: `Prism` (4K), `Lance` (4K)
- **Squad Fortress / TFC / Q3F (`FORGE-2`, 9 roles + secondary slots)**: `Swift` (4K), `Bastion` (4K), `Mender` (4K), `Anchor` (4K), `Kite` (4K), `Weaver` (4K), **`Pyro`** (`Flamethrower` + `Incendiary`, 4K), **`Spy`** (`Tranquilizer` + `Knot` knife/backstab, 4K), **`Engineer`** (`RailPistol` + `Wrench`, 4K) — switchable via `[Q]` / mouse wheel!
- **Base Arena / Q3A (`FORGE-3`, 9 slots)**: `Vortex`, `Tide`, `Comet`, `Arc`, `Eclipse`, `Nova`, `Flux`, `Pulse` (all Meshy 7.5 + brutalist thermal plates)
- **Unreal Shooter / UT99 (`FORGE-4`, 12 slots)**: `Bloom` (4K), `Wisp`, `Nexus`, `Vault`, `Loop`, `Chorus`, `Needle`, `Duet`, `Crown`, **`ImpactHammer`** (4K starter), **`Minigun`** (4K pickup), **`Translocator`** (4K starter)
- **Extra Variant Pairs**: `Rime` (4K), `Surge` (4K)
- **Modern Strike (`FORGE-5`, untouched Meshy meshes & Reloads/)**: `Wave`, `SaltPrism`, `Chime`, `Skip`, `Reach`, `Fold`, `Spark`, `Veil`, `Knot`
