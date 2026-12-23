## Priority

P1 — Defusal (`?Defusal=1`) exists only as an unfinished, unreplicated server prototype that aborts planted bombs on timeout and deletes the bomb on disconnect.

## Player experience

Players can pick `Defusal` or `Site Hold` directly in the lobby/room UI. Attackers carry a visible signal core/bomb, drop it on death or disconnect for teammates to recover, hold interact to plant on A/B (starting a dramatic 40s countdown that overrides round timeout), and defenders hold interact to defuse (5s with Defuse Kit, 10s bare hands) with clear world and HUD feedback.

## Scope & technical notes

- `Source/ModArena/Conversion/SaltRun.h:208` & `SaltRun.cpp:719-758` — `FSaltDefusalState` is server-only and unreplicated (only `Site` and `Progress` replicate).
- `Source/ModArena/Conversion/SaltRun.cpp:32, 620, 751` — `bRoundClockExpired` is hardcoded `false`, and `Flow`'s 80s `Live` timeout awards Defenders even if a bomb is planted mid-fuse.
- `Source/ModArena/Conversion/SaltSeats.cpp:237-247` — `Logout` never calls `Defusal.DropCore(...)`, deleting the bomb on carrier disconnect.
- `Source/ModArena/Conversion/SaltRun.cpp:406, 739, 751` — auto-triggers plant/defuse on proximity without held key; `?Defusal=1` has no UI option.

## Definition of Done

- [ ] `FSaltDefusalState` replicates cleanly to clients: `CarrierId`, `Phase` (`Carried`/`Dropped`/`Planting`/`Planted`/`Defusing`), `CoreLocation`, `PlantedSite`, and `FuseEndServerTime` (on `GetServerWorldTimeSeconds()`).
- [ ] HUD and world markers show carrier icon (team-only), dropped core icon, planted site beacon, pulsing beep audio accelerating near detonation, and plant/defuse progress ring.
- [ ] Planting suspends the `Live` round-timeout award so a planted bomb always plays out its 40s fuse (even if all attackers are eliminated after planting).
- [ ] `ASaltRunMode::Logout` and carrier elimination both drop the core safely onto walkable ground so an eligible attacker can recover it.
- [ ] Planting and defusing require holding the interact key (`E`) inside the site/core radius, interrupting cleanly on release, movement out of range, death, or disconnect; Defuse Kit cuts defuse time from `10s` to `5s`.
- [ ] `Defusal` vs `Site Hold` selector is exposed in Play and Waiting Room UI and preserved across dedicated room reloads.
- [ ] Two-client + dedicated tests verify plant, wipe-before-plant, wipe-after-plant, timeout-after-plant, defuse with/without kit, carrier disconnect drop/recovery, and exact-tie expiry favoring defenders.
