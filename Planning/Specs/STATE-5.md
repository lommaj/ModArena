# STATE-5 · Fix secondary mode, HUD, network admission and weapon-pack edge bugs

## Priority
P1 — Follow-up correctness fixes from the 1.5.0 game-mode, HUD, networking, and weapon-pack audits.

## Player experience
Surge keeps shared HUD feedback (chat, damage arcs, hitmarkers, medals, grapple HUD, and return vote banner), early network joins cannot bypass server admission checks, custom weapon packs respect projectile limits and gravity consistently, rail beams pierce legacy bots without misleading miss cues, environmental deaths replicate reliably, results screens cleanly release front-end focus, and hosted lobby options stay intact across transitions.

## Scope & technical notes
- `Source/ModArena/Conversion/SurgeMode.cpp`: `ASurgeHUD::DrawHUD()` currently bypasses `AArenaHUD::DrawHUD()` and drops shared HUD cues.
- `Source/ModArena/ArenaSession.cpp`: `AArenaMode::PreLogin()` skips capacity/catalog/community checks when `Match == nullptr`; `HurtPlayer()` mutates `Wounds` in the `!Contact` branch without incrementing `Wounds.Serial`.
- `Source/ModArena/ArenaCorePlay.cpp`: `ActiveWeaponPack` custom `Projectile` path skips `MaxOrbs`, risks `Stats[INDEX_NONE]` when a hero lacks `UArenaGear`, and ignores `Orb.CustomGravity` in `SyncOrbsToState()`. Also `Prism` loop plays miss feedback when `RailHits[0]` is a teammate even if `RailHits[1]` damages an enemy.
- `Source/ModArena/ArenaMode.cpp`: `TraceRailBeam()` stops on the first legacy `AImpactRig` bot; `ResolveCore()` hardcodes `bPierceArmor = false` on capsule headshots.
- `Source/ModArena/ArenaResults.cpp`: `ResultsInput()` bypasses `ApplyUiInputMode(true)` and leaves `bFrontFocus = true` when match ends with a menu open.
- `Source/ModArena/ArenaLobby.cpp`: `BeginLobbyGame()` only clears `HostedCountdownCount` for `FreezeGame()`; `ReadHostedSettings()` drops `bRelayCrew`.

## Definition of Done
- [ ] `ASurgeHUD::DrawHUD()` renders shared HUD elements (chat log, damage direction arcs, return vote banner, medals, hitmarkers) alongside Surge's Conduit banners without duplicating base DM health/score bars.
- [ ] `AArenaMode::PreLogin()` rejects connections cleanly when `Match == nullptr` so no peer can bypass capacity, catalog, or community-pin checks during startup.
- [ ] `ActiveWeaponPack` custom `Projectile` path enforces `MaxOrbs`, null-guards `Hero` without `UArenaGear` (never indexing `Stats[INDEX_NONE]`), and forwards `Orb.CustomGravity` in `SyncOrbsToState()` matching server simulation sign conventions.
- [ ] `TraceRailBeam()` pierces multiple legacy `AImpactRig` bots without stopping on the first hit, and `PlayCore` Prism does not trigger MISS feedback when a teammate occupies `RailHits[0]` while an enemy is hit later on the ray.
- [ ] `ResolveCore()` preserves the caller's `bPierceArmor` flag on capsule headshots instead of hardcoding `false`.
- [ ] `HurtPlayer()` increments `P->Wounds.Serial` inside the `!Contact` branch so environmental/untraced deaths replicate reliably to clients.
- [ ] `ResultsInput()` clears `bFrontFocus = false` and calls `AArenaPlayerController::ApplyUiInputMode(true)` (with fallback preserved for non-Arena controllers).
- [ ] `BeginLobbyGame()` unconditionally clears `HostedCountdownCount = 0` when a lobby game goes live.
- [ ] `ReadHostedSettings()` reads `?RelayCrew=1` into `UArenaInstance::bRelayCrew`.
- [ ] `BuildLab.ps1` compiles cleanly and `TestLobby -Case Units`, `TestSaltShop`, and `TestReactionNet` pass without regressions.
