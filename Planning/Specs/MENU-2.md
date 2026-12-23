## Priority

P1 — Multi-column layouts and in-game menus lack consistent Left/Right navigation and swallow the first shot click when closed.

## Player experience

Players can navigate every menu naturally with arrow keys, `A`/`D`, mouse, or gamepad D-pad across side-by-side buttons and grids; pressing Left/Right in the legacy pause menu never accidentally hosts or joins a server; `Orbital` appears in the pause menu map cycle; and closing any menu immediately lets the first click fire.

## Scope & technical notes

- `Source/ModArena/ArenaLobbyUI.cpp:538-558, 1282-1302` — Play screen side-by-side `[Manage mods | Asset browser]` row and 3×2 right-column button grid ignore `Left`/`Right`; `FrontInput` ignores `A`/`D` and gamepad D-pad (unlike `ArenaResults.cpp:102-103`).
- `Source/ModArena/ArenaLobbyUI.cpp:1283-1287, 1428` — Controls columns don't wrap on `Left`/`Right`; Graphics footer claims `ENTER  Apply` while `Enter` cycles the highlighted option.
- `Source/ModArena/ArenaMenu.cpp:16, 55, 146, 208-210` — missing `!bSessionMenu && !bSwitchMenu` guards allow `Left`/`Right` to trigger Host (Row 2), Join (Row 6), or close SwitchMenu (Row 0); `Maps[]` omits `Orbital`.
- `Core/ArenaPlayerController.cpp:120`, `ArenaLobbyUI.cpp:900`, `ArenaMenu.cpp:47` — bare `FInputModeGameOnly()` defaults to `SetConsumeCaptureMouseDown(true)`, swallowing the first click after closing Pause/Lobby/Role menus.
- `Conversion/SaltRun.cpp:202-256` & `Conversion/RelayMenu.cpp:68-93` — zero keyboard/gamepad navigation in buy and class menus.

## Definition of Done

- [ ] `Left`/`Right`, `A`/`D`, and gamepad D-pad navigate side-by-side buttons and multi-column grids on Play, Controls, Graphics (with accurate `ENTER` footer hint), Modern Strike buy menu, and Squad Fortress class menu.
- [ ] `ArenaMenu.cpp` guards `Left`/`Right` against `!bSessionMenu && !bSwitchMenu` (zero accidental Host/Join/Close) and includes `Orbital` in `Maps[]` (and `F4` cycle matches configured arenas).
- [ ] `ApplyUiInputMode(false)`, `SetFrontFocus(false)`, and `ToggleMenu()` all call `FInputModeGameOnly().SetConsumeCaptureMouseDown(false)` so the first click after exiting any menu fires cleanly.
- [ ] Waiting Room (`FrontPage == 4`) `Esc` prompts confirmation before closing a hosted room for all guests.
- [ ] Automated menu navigation tests pass covering `Left`/`Right`, `A`/`D`, column wrap, `ArenaMenu` submenus, and click-after-close firing with no swallowed input.
