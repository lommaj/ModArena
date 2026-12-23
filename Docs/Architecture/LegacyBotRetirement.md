# Legacy `AImpactRig` Bot Retirement & Unification Plan

ModArena currently maintains two bot representations:
1. **Legacy `AImpactRig` bots** (`Bots` / `Match->BotCards` / `Match->Snapshot`): lightweight server-animated skeletal proxies spawned in classic standalone/listen DM.
2. **Unified `AArenaRunner` bots** (`ArenaTeamBots.cpp` / `bRunnerDeathmatch` / `Players`): full `ACharacter` pawns driven by `AAIController` with identical hitboxes, weapon replication, dismemberment, falls, inventory, CTF/Freeze/SaltRun/Relay rules, and lag-comp tracks as human players.

## Phased Migration Path

### Phase 1 — Completed (1.5.1)
- All `AArenaState` match phases unified under `EArenaMatchPhase` (`Lobby`, `Warmup`, `Live`, `Overtime`, `Results`) with `MatchClockStart` backed by `GetServerWorldTimeSeconds()`.
- Removed duplicate `ArenaBotMotion::Update` / `UpdateFace` ticks on unified bots (`STATE-1`).
- `TraceRailBeam` now pierces legacy `AImpactRig` bots identically to `AArenaRunner` (`STATE-5`).
- Per-instance lobby/join UI state moved off file-scope statics onto `UArenaInstance` (`STATE-4`).

### Phase 2 — Default Unified Bots for All Modes (Next)
- Flip `bRunnerDeathmatch = true` as the default for standalone and hosted DM/TDM/CTF/Circuit/Freeze once bot count cap performance is benchmarked at 8 bots + 4 humans.
- Migrate remaining legacy-only tests (`ArenaBotSupplyProof`, `ArenaClockProof` legacy branch) to assert against `Players` instead of `Match->BotCards`.
- Remove `Match->BotCards` special cases from `ArenaFeed.cpp` scoreboard sorting once all modes use `AArenaPlayer` PlayerStates.

### Phase 3 — Remove Legacy Bot Loop & Snapshot Structs
- Retain `AImpactRig` strictly for **non-combat visual effects** (Gore Lab mannequins, local `FallRig` ragdolls, `WoundRig` / `ArenaStains` decals, and breakable glass panes).
- Delete `FArenaBotList`, `AArenaState::Snapshot`, `AArenaState::RemoteBots`, and the legacy `Bots` movement/fire tick in `ArenaMode.cpp`.
- Verify zero net-serialization overhead regression on `TestReactionNet`, `TestGear -Circuit`, and `TestLobby -Case Units`.

## Invariants to Preserve
- Dedicated server solo rooms backfill cleanly without stranding at `MinHumans` (`STATE-3`).
- Hit registration, lag compensation, and dismemberment execute identically for humans and bots.
- `AImpactRig` stays untouched as the cosmetic physics/gore shell so existing Gore Lab proofs remain intact.
