## Priority

P1 — Draw-call reduction, static caching and config hygiene.

## Player experience

Arenas load quickly and maintain steadier frame pacing with fewer render-thread spikes, while shipped configs contain zero leftover template settings or exposed debug tokens.

## Behavior

Batch repeated procedural architectural pieces in `PumpHouse`, `Spillway`, `Saltworks`, `Fortress` and `Foundry` (trusses, railings, stair treads, mullions, pipes, floor trim) into `UInstancedStaticMeshComponent`s and mark non-moving world components `EComponentMobility::Static`. Clean up `Config/DefaultEngine.ini` by removing duplicate `DefaultGraphicsRHI` entries, disabling `AndroidFileServerEditor` and removing its hardcoded `SecurityToken`, and aligning `GlobalDefaultGameMode` with the real game entry path.

## Acceptance checks

Run `TestArena.ps1`, `TestRoutes.ps1` and `TestPerformance.ps1` across all arenas before and after batching. Confirm zero collision or clearance regressions, measurable draw-call/render-thread reduction, and clean `DefaultEngine.ini` validation.
