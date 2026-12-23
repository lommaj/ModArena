# ModArena 1.5.1

This release delivers the complete [1.5.1 milestone](https://github.com/lommaj/ModArena/milestone/3) — 100% open-source, project-owned multi-material PBR weapons, natural two-handed 1P/3P weapon handling, physical hit reactions and dismemberment continuity, upgraded Flak Cannon / Circuit / Squad Fortress arsenals, Modern Strike economy & buy-menu polish, and full Windows + Linux dedicated server packages. Update both the Windows client and Linux dedicated server together (`NETWORK_VERSION=61469031`).

## Highlights

- **44 active weapon forms / 45 catalog rows (100% redistributable Meshy 7.5 + Blender 5.3.1 PBR)**
  - Distinct per-family silhouettes & material palettes across Railguns (`Prism`, `Lance`, `Rime`, `Surge`), Base Arena (`Vortex`, `Tide`, `Comet`, `Arc`, `Eclipse`, `Nova`, `Flux`, `Pulse`), Unreal Shooter / Circuit (**9→12 slots**: added `ImpactHammer`, `Minigun`, `Translocator`), Squad Fortress / Relay (**6→9 roles**: added `Pyro` w/ `Flamethrower` + `Incendiary`, `Spy` w/ `Tranquilizer` + `Knot` backstab, `Engineer` w/ `RailPistol` + `Wrench`), and Modern Strike (9 untouched multi-material firearms + detachable `Reloads/` magazine pairs).
  - Zero Fab or marketplace assets; full pipeline documented in [WeaponForge151.md](Art/WeaponForge151.md).
- **1P & 3P Two-Handed Weapon Handling**
  - Added unmirrored left support hand **`SK_Glove_L`** across all 29 two-handed non-Modern-Strike weapons plus calibrated 3P `Contacts()` across all 44 active `EForm`s.
  - Fixed the flared left thumb (`UpVector` swing matching `Glove.py:213` rest axis), supinated palm cradle (`Roll -88..-96`), reduced cuff stretch (`1.85 -> 1.32`), and muted Modern Strike wrist cuffs to matte tactical charcoal.
  - Added subtle mechanical recoil animations (`Minigun`/`Weaver` spin jitter, `ImpactHammer` lunge, `Bloom` breech kick, rifle bolt snap) and fixed `Muzzle(EForm::Anchor)` (`45.50 -> 32.63 cm`, verified across all collector meshes by `ModArena.Gear.AllMuzzles`).
- **Flak Cannon & Projectile Overhaul**
  - Exposed blazing white-gold `FlakShard` incandescent core + molten amber fins + velocity-aligned tail + `30 cd` warm orange point light + fiery streak trails + 12-spark incandescent bounce fountain; upgraded `FlakShell` seams/thruster (`34 cd`).
  - Point-blank unbounced multi-shard trauma (`>= 48` limb tear, `>= 64` explosive gib shatter within `160 ms`) while lone and ricochet shards remain ordinary physical falls (`ModArena.Gear.DeathSource` green).
  - Added `TranslocatorDisc` cyan beacon archetype and capsule-validated `FindSafeTranslocatorSpot()` (saves `SurfaceNormal`, only tries ceiling-hang drop when `N.Z < -0.5f`, rejects unsafe pockets without consuming the beacon).
  - Fixed Relay sidearm encoding/audio (`Incendiary`, `Wrench`, `Knot`), classified Pyro `Incendiary` as fiery `Rocket`, and suppressed gun muzzle flashes on melee tools.
- **Physical Reactions & Death Continuity**
  - Branch-scoped ragdoll bracing (`ReleaseFallControlForBranch`) keeps unaffected limbs bracing during follow-up fire.
  - Interrupted fall bounce reduced from `+16.8 cm` to **`+0.4 cm`** (`TestFirefight -FallStudy`).
- **Modern Strike Economy, Transfers & Tests**
  - Unified `SaveActiveSlotAmmo()` across `EquipSlot`, `ServerPurchase`, and `SaltTransfers::Publish`, syncing `StowedStarter` for `SidearmKit == 0`.
  - Replicated `PreviousSlot` (`COND_OwnerOnly`), expanded `SlotHint()` to 12 keys (`1..9, 0, -, =`), and updated `SaltTransferProof.cpp` to match CS-style multi-slot inventory.
  - Resolved all 5 Playtest 03 automation failures (`AmmoAuthority`, `EconomyAndLoadout`, `GrenadeAuthority`, `HitProfiles`, `VariantEffects`) plus 4 uncovered sweep tests (`CorePlay`, `ControllerAndSubsystems`, `Fortress.Weapons`, `Fortress.RoutesAndClasses`).

## Verification

| Check | Result |
|---|---|
| `ModArenaEditor Win64 Development` | **PASS** (0 errors) |
| `ModArena-Win64-Shipping.exe` (packaged) | **PASS** (`D:\MA\ArenaPackages\Shipping\20261222-234050`, `44/44` Armory meshes + `SK_Glove_L` cooked, `52/52` ZIP SHA-256 verified) |
| `ModArena.*` automation suite (98 tests + live-world Units) | **PASS** (`CorePlay`, `AllMuzzles`, `DeathSource`, `AmmoAuthority`, `EconomyAndLoadout`, `GrenadeAuthority`, `HitProfiles`, `VariantEffects`, `ControllerAndSubsystems`, `Fortress.Weapons`, `Fortress.RoutesAndClasses`) |
| `TestArtInventory.ps1` | **PASS** (`806` packages / `18` groups, `0` mismatches) |
| `TestGearProjection.ps1` | **PASS** (`6,480 / 6,480`, `coreFailures=0`, `shellFailures=0`, min grip depth `11.25 cm` vs `10.00 cm`) |
| `TestCollectorRecovery.ps1` | **PASS** (`43` camera/hand models, `19` pickups, `8` Salt drops, `2` faults recovered) |
| `TestGear.ps1 -Circuit` | **PASS** (`server`, `owner` w/ 11 switches incl. `ImpactHammer` + `Translocator`, `observer`) |
| `TestRelayRoles.ps1` / `TestRelayCrew.ps1` | **PASS** |
| `TestReactionNet.ps1` | **PASS** |
| `TestSaltShop.ps1` / `TestWounds.ps1` | **PASS** (CTF 30/56, FREEZE 5/14) |
| `TestSaltTransfers.ps1` | **PASS** (all 18 CS-style multi-slot checkpoints across server + both clients) |
| `TestLobby.ps1 -Case Units` | **PASS** (all 48 live-world unit checks incl. `FragmentOutfit` & `TeamCrests`) |
| `TestFirefight.ps1 -FallStudy -CheckOnly` | **PASS** (`frames=450 ordinary=5`, `case=2` bounce `+0.4 cm`) |
| `PreviewPerspective.ps1` | **PASS** (`0` shader compile errors; inspected `Rig275`, `Rig365`, `Rig455`) |

## Foundry Performance (`-BenchmarkQueue`, 1920×1080)

Report: `Saved/Performance/20261222-233549-40732/Summary.csv`

| Preset | Phase | Frames | P50 (ms) | P95 (ms) | P99 (ms) | Game95 (ms) | Render95 (ms) | GPU95 (ms) | GPU99 (ms) | Peak (ms) | ResidentMiB |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Quality | Cold | 179 | 8.270 | 9.158 | 10.918 | 1.960 | 9.398 | 8.617 | 109.865 | 11.357 | 3305 |
| Quality | Warm | 1147 | 8.096 | 9.228 | 9.691 | 1.769 | 9.230 | 8.747 | 9.002 | 17.337 | 3383 |
| Competitive | Cold | 205 | 6.387 | 8.024 | 28.362 | 1.835 | 14.652 | 26.161 | 120.879 | 31.930 | 3267 |
| Competitive | Warm | 1598 | 5.772 | 6.658 | 7.011 | 1.639 | 6.660 | 6.146 | 6.357 | 13.271 | 3336 |

Warm frame pacing is flat and hitch-free: **Quality P95 9.23 ms / P99 9.69 ms (~108–123 FPS)** and **Competitive P95 6.66 ms / P99 7.01 ms (~150–173 FPS)**.

## Release Artifacts

| Artifact | SHA-256 |
| --- | --- |
| Windows Shipping executable (`ModArena-Win64-Shipping.exe`) | `67B82BBC23261A5BE2483A9E87DFDB00F667522A8B2A0D5EA44BA57441BD97C2` |
| Windows client archive (`ModArena-Windows.zip`) | `4CC1CAA7EF82303D5585B532EB60DC6E0AFB91D89A2C309F17A393BD282C95B0` |
| Linux x86-64 server (`ModArenaServer`) | `9500E068601D1F3917903DFB643072D35CE47B59174D4E0D01D5DBFCBBE9ED10` |
| Linux Docker tarball (`modarena-server-linux-amd64.tar.gz`) | `8B4C9DA659866E2F60F8B54A1839AF81BDD826F8D38A66F170CB026315EC20AB` |

## Dedicated Hosting

Load **`modarena-server-linux-amd64.tar.gz`** with Docker (`modarena-server:1.5.1`, `NETWORK_VERSION=61469031`). See [UnraidServer.md](UnraidServer.md).
