## Priority

P1 — Eliminating overlapping phase flags, mixed clocks, and shipping test bloat prevents recurring cross-mode regressions (Quake III Arena architectural alignment).

## Player experience

Smooth, jitter-free timers and buff expirations across every mode, clean separation between live matches and automated test harnesses, no cross-match static state leaks, and smaller/safer Shipping binaries.

## Scope & technical notes

- Six overlapping phase mechanisms currently coexist: `bLobbyOpen`/`bFromLobby`, `Warmup`, `Winner`, `Overtime`/`TimeLimit`/`Elapsed`, `FArenaLifecycle` (`Flow`), and `ReconnectUntil`/`SuspendRound`.
- Four incompatible time domains cause drift/jitter: stepped 30 Hz `Match->Elapsed`, `GetServerWorldTimeSeconds()`, unsynced local `World->GetTimeSeconds()`, and per-tick decaying `QuadTime`/`HasteTime` floats.
- Process-global `static` state leaks across PIE worlds and map travels: `LastWarmupSeen` (`ArenaRunner.cpp:618`), `PlayModeScroll`/`PendingLAN`/`bPendingExternal`/`DiscoveredLanRooms` (`ArenaLobbyUI.cpp:40-42, 193`), and function-local statics in `ArenaInstance.cpp`/`ArenaMenu.cpp`/`ArenaStats.cpp`.
- Un-guarded proof paths/RPCs (`NetProof`, `RunChecks`, `RunFxTest`, `RunMenuTest`, `RunBotTest`, `RunBotMatch`, `CheckLocalSession`, `SurgeTest`, `RunHandoff`, `ServerProofAck`, `ServerReturnProof`) compile into Shipping builds.

## Definition of Done

- [ ] A single authoritative `EArenaMatchPhase` enum (`Lobby`, `Countdown`, `Buy`, `Live`, `RoundEnd`, `Overtime`, `Paused`, `Results`) on `AArenaState` governs match transitions across base modes and conversions.
- [ ] All phase deadlines, flag return timers, announcements, ability cooldowns, and powerup expirations (`QuadUntil`, `HasteUntil`) use `GetServerWorldTimeSeconds()` timestamps instead of mixed local/stepped/decaying clocks.
- [ ] All process-global UI/warmup `static` variables are moved to instance members on `AArenaPlayerController`, `UArenaSettingsSubsystem`, or `AArenaState`.
- [ ] All automated proof/test harnesses and test RPCs are guarded behind `#if !UE_BUILD_SHIPPING` (zero test `RequestExit` paths or test RPCs in Shipping).
- [ ] A short design note in `Docs/` outlines the retirement path from legacy `AImpactRig` + `Guides` bots to unified `AArenaRunner` bots.
- [ ] Both `ModArenaEditor` (Development) and `ModArena` (`Win64 Shipping`) compile cleanly, and `TestLobby -Case Units`, `TestLocalSession`, and a rematch/travel soak show zero regressions or stale state leaks.
