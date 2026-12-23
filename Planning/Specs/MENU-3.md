## Priority

P0 — Modern Strike bypasses the entire Enhanced Input, gamepad, Slate overlay, and focus-safety stack.

## Player experience

Modern Strike gains full controller support, clean Enhanced Input layer isolation (`Lobby`, `Pause`, `Shop`, `Gameplay`), proper settings persistence, and zero accidental gunshots when clicking Resume from the pause menu.

## Scope & technical notes

- `Source/ModArena/Conversion/SaltRun.h:11` & `SaltRun.cpp:26` — `ASaltSeatController` inherits directly from `APlayerController`, not `AArenaPlayerController`.
- Consequences: `Cast<AArenaPlayerController>(PC)` fails everywhere in Modern Strike (`ArenaRunner.cpp:823`, `ArenaLobbyUI.cpp:895, 997`, `ArenaMenu.cpp:43`), bypassing `UArenaInputRouter` (gamepad + `bRequirePrimaryRelease` leak guard), `SArenaFrontOverlay`, `ApplyUiInputMode`, and `UArenaSettingsSubsystem` hydration/persistence.
- `Source/ModArena/ArenaLobbyUI.cpp:420-458, 1229-1230` vs `UI/SArenaFrontOverlay.cpp:118-212` — both Slate `SEditableTextBox` and raw `HandleTypingInput` process keystrokes when `bTypingFrontText == true`, risking duplicate characters or Enter/Backspace handling.
- `Source/ModArena/ArenaRunner.cpp:842` — `FrontInput()` returning `true` unconditionally assigns `EArenaInputLayer::Lobby` even during Pause (`FrontPage 3`), Warmup, or Squad Fortress `RelayMenu`.

## Definition of Done

- [ ] `ASaltSeatController` inherits from `AArenaPlayerController` and preserves all existing reserved-seat challenge/reconnect RPCs in `SaltSeats.cpp`.
- [ ] Modern Strike routes input through `UArenaInputRouter` with accurate priority layers (`Gameplay`, `Spectator`, `Lobby`, `Shop`, `Pause`) and working gamepad movement/aim/fire/reload/throw.
- [ ] Clicking `RESUME` in Modern Strike while holding LMB suppresses firing until release (`bRequirePrimaryRelease`).
- [ ] `FrontPage 3` assigns `EArenaInputLayer::Pause`, `RelayMenu` assigns `EArenaInputLayer::ClassMenu`, and warmup no longer traps `EArenaInputLayer::Lobby`.
- [ ] Join address and Mod URL typing uses a single authoritative text-input path (no duplicate keystrokes between Slate and `HandleTypingInput`).
- [ ] `TestSaltShop`, `TestSaltRejoin`, `TestControls`, and `ModArena.Arch.EnhancedInput` pass; verified in Saltworks with mouse+keyboard and gamepad.
