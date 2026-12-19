## Priority

P2 — Compile speed, navigation clarity and sustainable codebase growth.

## Player experience

Faster build iteration and fewer cross-cutting regressions when implementing new modes, weapons, networking improvements and UI features.

## Behavior

Split the 655-line `ArenaMode.h` god header into focused per-class headers (`ArenaRules.h`, `ArenaPlayerState.h`, `ArenaGameState.h`, `ArenaMovementComponent.h`, `ArenaRunner.h`, `ArenaHUD.h`, `ArenaGameMode.h`), organize the ~120 flat files in `Source/ModArena/` into clear module folders (`Core/`, `Combat/`, `AI/`, `UI/`, `Maps/`, `Mods/`, `Net/`, `Lab/`, `Tests/`), and declare dedicated `DEFINE_LOG_CATEGORY` channels (`LogModArenaNet`, `LogModArenaCombat`, `LogModArenaMods`, `LogModArenaAI`) in place of raw `LogTemp`.

## Acceptance checks

Compile Editor, Game (Win64 Development & Shipping) and Linux Dedicated Server targets cleanly after reorganization. Verify UHT reflection, Blueprint subclasses/redirects and existing test scripts pass unchanged, and measure incremental rebuild time for single-class edits.
