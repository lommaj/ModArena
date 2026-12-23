# ModArena 1.5.3

This release delivers **mass-weighted finishing hits across every mode**, the **Atelier hard-surface rebuild of all 44 weapons with rigid moving mechanical actions**, a **real translucent combustion flame stream + afterburn system for Squad Fortress Pyro**, **synchronized 3P/bot aim-pitch**, and **refreshed live renders & studio concept art across the entire arsenal**. Update both the Windows client and Linux dedicated server together (`NETWORK_VERSION=61469031`, replicated `ARelayRunner::BurningUntil` and snapshot `AimPitch`).

---

## Highlights

### 1. Mass-Weighted Finishing Hits ([REACT-19](https://github.com/lommaj/ModArena/issues/360))
The final hit now determines how a character falls and which body part absorbs the impact across every game mode. Weapon damage, living knockback, and scoring stay unchanged.

- **Limb hits:** With full gore enabled, a lethal hit to an attached hand or foot detaches it; forearms and calves detach more readily than upper arms and thighs. The detached piece takes the direct impulse, so lighter parts launch faster for equal impacts.
- **Close-range chest spreads:** A single pistol round leaves the body intact, while a lethal close-range chest spread (`<= 3 m`, `>= 4` projectiles — Shotgun and primary Flak Cannon) cleanly separates shoulders and hips, driving the torso along the shot direction while arms and legs fall closer to the point of impact.
- **Momentum preservation:** Runners carry pre-impact momentum smoothly into their fall without extra multi-pellet shove on the same movement step; follow-up post-death hits still move remains.

### 2. Atelier 44-Weapon Rebuild & Moving Mechanical Actions
- **All 44 weapons rebuilt in Blender (`Tools/ArmoryForge/Atelier/`)** with clean hard-surface geometry, multi-material Atelier finishes (`Content/Pickups/Armory/Atelier/MI_AF_*.uasset`), calibrated muzzle anchors, and refreshed reload splits (`Reloads/SM_*_{Mag,Open}.uasset`).
- **44 independent rigid mechanical action assemblies (`Actions/SM_*_Action.uasset`, `ArenaMechanism.h/.cpp`):** Local-only sliding bolts/sleeves, rotating Gatling/drum clusters, cutting wheels, hinged jaws, and synchronized `Ion` light pulses driven cleanly by elapsed seconds and reload progress independent of frame rate.
- **3P & Bot Aim-Pitch Parity:** Replicated `AimPitch` on bot snapshots (`ArenaMode.cpp`, `ArenaSession.cpp`) and unified `AArenaRunner` body aim-pitch tracking so both players and bots visibly pitch their upper torso and held weapon toward their real line of fire.

### 3. Squad Fortress (`Relay`) Pyro Flamethrower & Combustion (`RelayFlame.cpp`)
- **Muzzle-anchored translucent combustion flipbook (`/Game/Effects/Pyro/M_RelayFlame`, `T_RelayFlame`):** 8×8 atlas combining flame sequences, smoke, fuel jet, embers, halo falloffs, and cosmetic ground flares rendered without replicated particle spam.
- **Authoritative 7-lane cone + afterburn:** Server resolves 7 lag-compensated lanes within one rewind (`12 m`, `85 ms`, `14` direct damage), deduplicating contacts and refreshing a replicated `2.4 s` burn (`BurningUntil` — 4 ticks × 3 damage respecting spawn protection, friendly fire, and scoring).

### 4. Updated Documentation, Live Renders & Concept Art
- Re-rendered all **44** live UE 5.9 Atelier weapons (with mounted mechanical actions) into `Docs/Art/Gallery/` and updated `README.md` + all four mod status pages ([Base Arena](Mods/BaseArena.md), [Unreal Shooter](Mods/UnrealShooter.md), [Modern Strike](Mods/ModernStrike.md), [Squad Fortress](Mods/SquadFortress.md)).
- Replaced all mismatched Q3F, Railgun, and Flak studio concept art and added missing Q3F/UT99 concepts.

---

## Verification

### Finishing-Hit Measurements ([REACT-19](https://github.com/lommaj/ModArena/issues/360))
Foundry comparison (`8 HP` target, lethal `16`-damage contact at `2 m`, horizontal displacement `2 s` after impact):

| Hit | Body or torso | Detached pieces |
| :--- | ---: | :--- |
| Single round to chest | 0.6 m | None |
| Hand | 1.2 m | Hand 8.5 m |
| Forearm | 1.1 m | Forearm 4.1 m |
| Calf | 0.5 m | Calf 3.0 m |
| Close chest spread | 6.4 m | Arms 1.1–2.4 m, legs ~0.5 m |

### Automated & Packaging Verification

| Check | Result |
| :--- | :--- |
| `TestArtInventory.ps1 -CheckSources` | **PASS** (`963` packages across `18` groups verified, including `Effects/Pyro` and `Pickups/Armory/{Actions,Atelier}`) |
| `BuildLab.ps1 -Test` (`ModArenaEditor Win64 Development`) | **PASS** (0 errors, `LAB test complete`) |
| Editor Automation (`9/9`) | **PASS** (`Fortress.Weapons`, `Gear.HandsAndGrips`, `Gear.WeaponHandling`, `Reaction.Aftermath`, `Salt.Reload{Clock,Matrix,Motion,Sound}`, `Salt.WeaponRecoil`) |
| Client Automation (`7/7`) | **PASS** (`Fortress.FlameTravel`, `Gear.AllMuzzles`, `Gear.MechanicalActions`, `Reaction.Finisher`, `Reaction.FinishingShot`, `Reaction.DeathSource`, `Salt.Muzzle`) |
| `TestCollectorRecovery.ps1` | **PASS** (`43` camera/hand models, `19` pickups, `8` Salt drops, fault recovery verified) |
| `TestSaltShop.ps1` & `TestSaltTransfers.ps1` | **PASS** (shop purchases/denials/rebinds + `18/18` multiplayer drop/pickup checkpoints) |
| `TestLocalSession.ps1 -Mode CTF -Arena Sunlock -Relay -RelayCrew` | **PASS** (2-client Pyro burn, refresh, expiry, protection, airblast & weapon switching) |
| `TestGearClearance.ps1 -Maps PumpHouse -Widths 960 -Items All` | **PASS** (`36` cases, `108` rendered frames, min clearance `1.12 cm` near / `0.87 cm` wall) |
| `TestFirefight.ps1 -FallStudy -CheckOnly` | **PASS** (`450` frames, `5/5` ordinary falls, wall `closestWrist=5.3 cm`) |
| `TestWounds.ps1` & `TestReactionNet.ps1` | **PASS** (`30` CTF + `5` Freeze checks; `24` synced reaction events/role under lag & packet loss) |
| Windows Shipping (`ModArena-Win64-Shipping.exe`) | **PASS** (`D:\MA\ArenaPackages\Shipping\20261223-172347`, all `Actions`/`Atelier`/`Pyro`/`Reloads` cooked & verified) |
| Linux Docker Server (`modarena-server:1.5.3`) | **PASS** (`ldd` clean, smoke-tested `running healthy` on UDP `7777`) |

---

## Release Artifacts

| Artifact | SHA-256 |
| :--- | :--- |
| Windows Shipping executable (`ModArena-Win64-Shipping.exe`) | `CD350FEDA515EAB91CDD822C7BA2EA1E3472430E8FB41F0B558505CBA01271CC` |
| Windows client archive (`ModArena-Windows.zip`) | `55F57249AD9ED523517B625585C733F6B9775D55C36FE561B6D35DFC2A4BD673` |
| Linux x86-64 server (`ModArenaServer`) | `42334489979BA0890EAE5224EB3105CEA27F79503DDEF8C67D739A64B2C9759F` |
| Linux Docker tarball (`modarena-server-linux-amd64.tar.gz`) | `3D3C710271F196D6E3F694E7F933B42DBACC6798BF4C77A43777DFAE42893A20` |

## Dedicated Hosting

Load **`modarena-server-linux-amd64.tar.gz`** with Docker (`modarena-server:1.5.3`, `NETWORK_VERSION=61469031`). See [UnraidServer.md](UnraidServer.md).
