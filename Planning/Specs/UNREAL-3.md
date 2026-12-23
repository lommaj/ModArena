## Priority

P1 — Signature UT99 dual-fire mechanics are either dead code (Eightball 1–6 multi-rocket loading), actively bugged (Sniper RMB auto-fires while zooming), or missing (Bio charge, Impact Hammer, Minigun, Translocator).

## Player experience

Holding LMB on Eightball (`Wisp`) loads 1–6 rockets with audible/HUD load pips and releases them in a spread (or tight spiral with RMB held); holding RMB on Sniper (`Needle`) zooms smoothly without wasting ammo; Bio-Rifle (`Vault`) charges larger globs; all Circuit weapons have calibrated 1P/3P grips and support hands; and the full UT99 arsenal includes Impact Hammer, Minigun, and optional Translocator.

## Scope & technical notes

- `Source/ModArena/Conversion/CircuitPlay.h:304-441` — `CircuitPlay::FTriggerState` already implements 1–6 rocket charge-load (`RocketLoadIntervalSec=0.45f`), LMB+RMB tight volley, zero-ammo scope toggle, and swap cancel — but is never wired into `ArenaRunner.cpp` or `ArenaCorePlay.cpp` (only called in `CircuitPlayProof.cpp:198`).
- `Source/ModArena/ArenaRunner.cpp:1009-1013, 1086-1120` — holding RMB on `Needle` activates zoom AND sends `Secondary=true`, auto-firing every `820 ms`.
- `Source/ModArena/ArenaGripPose.cpp:121-143, 288-304` & `ArenaViewModel.cpp:140-155` — none of the 9 Circuit weapons have calibrated `PrecomputedWeaponGrip`, `Contacts`, or `Out.Support` left-hand anchors.
- `Source/ModArena/ArenaAnimInstance.cpp:207-209` — `FStock::Kick` omits `Bloom`/`Wisp`/`Crown` from `Heavy`, giving them lighter rifle stock kick.

## Definition of Done

- [ ] `CircuitPlay::FTriggerState` drives live `ArenaRunner.cpp` / `ArenaCorePlay.cpp` firing on server and client prediction: `Wisp` loads 1–6 rockets with audible lock-in ticks, HUD load counter, LMB+RMB tight-volley mode, and clean cancel on swap/death.
- [ ] `Needle` RMB zooms smoothly with zero ammo spent and zero auto-firing (fire strictly on LMB).
- [ ] `Vault` (Bio-Rifle) supports progressive hold-to-charge glob size/damage with clean cancel on swap/death.
- [ ] All Circuit weapons have calibrated `PrecomputedWeaponGrip`, `Contacts`, and 1P `Out.Support` hand placement; `Bloom`, `Wisp`, and `Crown` trigger `Heavy` 3P stock kick.
- [ ] Impact Hammer (charged melee + timed projectile deflect), Minigun (wind-up rotary hitscan + faster wide alt-fire), and host-toggleable Translocator (throw beacon, teleport, drop flag safely) are implemented with server-authoritative cooldowns and replicated visuals.
- [ ] `ModArena.Circuit.SecondaryTriggers`, `TestLoadout -Pack Circuit` / `CircuitAlt` across all 3 arenas, and two-client loopback tests pass with matching catalog fingerprint validation.
