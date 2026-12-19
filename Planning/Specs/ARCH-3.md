## Priority

P2 — Proper UE5 ownership boundaries between Pawn, Controller, Subsystems and GameMode.

## Player experience

Settings, bindings, server browser state, mod browser sessions and menu state stay intact seamlessly across death, respawn, spectating and map travel without pawn-lifecycle coupling.

## Behavior

Move front-end menu state, settings persistence, keybind editing, local server listings, `FModBrowser` ownership and room profile negotiation off `AArenaRunner` (`ACharacter`) into a dedicated `AArenaPlayerController` and `ULocalPlayerSubsystem` / `UGameInstanceSubsystem`. Refactor stringly-typed `Playlist == "CTF"` / `"SALTRUN"` / `"DM"` branching inside `AArenaMode` into composable playlist/rule components.

## Acceptance checks

Verify settings, bindings, mod browser, waiting-room ready states, return votes, spectator handoffs and respawn cycles across solo, listen-server and dedicated-server matches with zero leaked state across mode switches.
