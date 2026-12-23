## Priority

P0 — Multiple broken core mechanics, information leaks, and match-stability bugs affect everyday matches.

## Player experience

Overdrive/Haste actually speeds up movement by 35%, team chat stays private to teammates, dropped CTF flags rest on the ground instead of floating, rematches cleanly reset First Blood and multi-kill streaks, custom maps load properly, bots animate once per tick without jitter, and player disconnects never leave teammates frozen.

## Scope & technical notes

- `Source/ModArena/ArenaRunner.cpp:168-184, 604` — `UArenaMovement::CalcVelocity` ignores `MaxWalkSpeed`/`HasteTime` and uses `MovementScale()` directly.
- `Source/ModArena/ArenaMode.cpp:228-245` & `ArenaHUD.cpp:238-254` — `MulticastChat` broadcasts team messages to every client and HUD renders `ChatLog` without team filtering.
- `Source/ModArena/ArenaSession.cpp:541` — `AArenaState::OnSnapshots` returns early when `!HealthItem`, blocking remote bot/orb sync on maps without floor health pickups.
- `Source/ModArena/ArenaObjectives.cpp:54-55, 110-112` — `AArenaState::OnFlags` runs `DoesPackageExist` + `LoadObject` every server tick; `ReleaseFlags` drops flags with `Z -= 88` and no downward floor trace.
- `Source/ModArena/ArenaDeathmatch.cpp:26-59` — `RestartDeathmatch` skips resetting `bFirstBloodAwarded`, `MultiKillStreak`, and `LastFragServerTime`, and dereferences `Scorecard()` without a null check.
- `Source/ModArena/Foundry.cpp:154-160` & `ArenaGear.cpp:48-49` — hardcoded 6-map allow-lists block `Custom_*` maps and prevent pickups from spawning on them.
- `Source/ModArena/ArenaTeamBots.cpp:1006-1020` & `ArenaRunner.cpp:556-573` — duplicate `ArenaBotMotion::Update` / `UpdateFace` tick on AI bots with conflicting facing vectors.
- `Source/ModArena/ArenaSession.cpp:199-220` — `Logout` skips removing/rebalancing when UE unpossesses the pawn early; rebalancing during warmup calls `DisableMovement()` without guaranteeing restore.

## Definition of Done

- [ ] Haste/Overdrive increases both ground and air max speed by `+35%` in `UArenaMovement::CalcVelocity` (verified server + client prediction with zero rubber-banding).
- [ ] Team chat messages are delivered only to same-team controllers (never sent to enemies over the network) and filtered by team in `AArenaHUD::DrawHUD`.
- [ ] `AArenaState::OnSnapshots` syncs remote bots and orbs even when `HealthItem == nullptr`.
- [ ] `SM_Obj_Flag` is cached once on `AArenaState::OnFlags` (zero per-tick `DoesPackageExist`/`LoadObject`), and `ReleaseFlags` traces downward to rest dropped flags on walkable geometry.
- [ ] `RestartDeathmatch` null-checks `Scorecard()` and resets `bFirstBloodAwarded`, `MultiKillStreak`, and `LastFragServerTime`.
- [ ] `Custom_*` maps load through `AArenaMode::BeginPlay` and spawn equipment via `ArenaGear::Enabled`.
- [ ] `ArenaBotMotion::Update` and `UpdateFace` execute exactly once per tick per bot with consistent facing.
- [ ] `Logout` removes disconnected players by controller/`PlayerState` even if `GetPawn()` is null, and warmup rebalancing never leaves a living player stuck in `MOVE_None`.
- [ ] Automated checks pass (`ModArenaEditor` compile, `TestLobby -Case Units`, `TestLocalSession` CTF/TDM, and a two-client chat privacy check verifying enemy clients never receive team messages).
