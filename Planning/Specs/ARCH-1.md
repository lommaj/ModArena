## Priority

P2 — Shipping security hygiene, per-frame overhead removal and code clarity.

## Player experience

Shipping builds execute zero test-harness code or per-frame command-line parsing during live play, eliminating wasted frame overhead and preventing CLI proof flags from altering behavior in released clients or servers.

## Behavior

Audit every `FParse::Param(FCommandLine::Get(), ...)` call inside `AArenaRunner::Tick`, `AArenaMode::Tick`, `AArenaHUD::DrawHUD` and conversion classes (`SaltRun`, `RelayMode`, `ArenaGearArt`). Guard all `*Proof` and `*Test` harnesses strictly under `#if !UE_BUILD_SHIPPING` (or `#if WITH_EDITOR`), cache parsed dev flags once at startup (`BeginPlay` / `Initialize`) instead of scanning the command line every tick, and begin extracting inline proof state machines into dedicated test subsystems/helpers.

## Acceptance checks

Confirm a Shipping build compiles cleanly with zero `*Proof` symbols or CLI hooks active, confirm zero per-frame `FParse::Param` calls on live gameplay ticks, and rerun existing editor/automation proof suites (`BuildLab.ps1 -Test`, `TestArena.ps1`, `TestLobby.ps1`) with zero regressions.
