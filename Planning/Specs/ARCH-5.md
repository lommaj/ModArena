## Priority

P2 — First-class input routing, rebinding and controller readiness.

## Player experience

Opening menus, shops, class choosers or scoreboards cleanly switches input focus without accidental weapon discharges, stuck movement or held-click leaks, and key rebinding / gamepad support works consistently across every mode.

## Behavior

Replace per-tick `PC->WasInputKeyJustPressed` and `IsInputKeyDown` polling inside `AArenaRunner::Tick` and conversion subclasses with Unreal Enhanced Input (`UInputAction` + priority `UInputMappingContext`s for Lobby, Gameplay, Pause, Shop, ClassMenu and Spectator). Preserve existing saved user bindings, conflict swaps, reserved-key guards and instant hold-to-hop / hold-to-fire responsiveness.

## Acceptance checks

Verify all 22 rebindable controls, conflict swaps, cancel/reset persistence, hold-to-hop buffering, held fire cadence across frame rates, and zero held-click leaks when dismissing Salt Run Shop, Relay Class Menu, Pause Menu or Standings.
