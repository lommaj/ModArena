## Priority

P0 — Currently the buy menu locks the player's cursor and movement for the entire 20-second `Buy` phase and snaps right back open after pressing `Esc` → Resume, even after buying everything.

## Player experience

Rounds start with a crisp freeze window (5–6s) and a 20s buy window inside spawn buy zones. Press `B` to open/close the buy menu anytime inside the buy window. Buying a primary weapon cleanly closes the menu right back into gameplay (with an explicit Done/Close button, `Esc`, or `RMB` also closing it) so players can move, aim, drop guns for teammates, and fight immediately.

## Scope & technical notes

- `Source/ModArena/Conversion/SaltRun.cpp:211-255, 798, 860` — shop visibility and input lock are hardcoded 1:1 to `State->Flow.Phase == "Buy"` with no `bShopOpen` flag, no `B` toggle, no auto-close on buy, and no Done button.
- `Source/ModArena/Conversion/SaltShopProof.cpp:51, 61, 93-97, 136-154` — currently asserts that `bShopCursor` stays open for the whole Buy phase; must be updated to match the dismissible flow.
- `Source/ModArena/Conversion/SaltRun.cpp:327-335` & `SaltTransfers.cpp:152` — `G` drop / `E` pickup are blocked during `Buy`, preventing CS-style teammate weapon drops.

## Definition of Done

- [ ] `bShopOpen` is decoupled from `Flow.Phase == "Buy"`: short freeze timer (default `5s` or configurable) + `20s` buy window restricted to spawn buy-zone volume (with clear buy-zone HUD indicator).
- [ ] Pressing `B` toggles the buy menu open/closed anytime during the valid buy window; once the buy timer expires or player leaves the buy zone, the menu closes cleanly and cannot reopen.
- [ ] Buying a primary weapon **automatically closes the buy menu** (optionally configurable via a quick-toggle if player prefers staying open for armor/grenades), restoring `FInputModeGameOnly().SetConsumeCaptureMouseDown(false)` with zero swallowed clicks or leaked gunshots.
- [ ] `Esc`, `RMB`, and an explicit `CLOSE / DONE` button all dismiss the buy menu and keep it dismissed (never snapping back open on the next frame).
- [ ] Buy menu organizes categories (`Pistols`, `SMGs / Heavy`, `Rifles`, `Gear`, `Grenades`) with full mouse, number-key (`1`–`6`), and `Left`/`Right`/`Up`/`Down` + `Enter` + gamepad navigation, displaying owned items, prices, affordability, and quick team-economy summary.
- [ ] Teammates can drop (`G`) and pick up (`E`) weapons during the buy phase.
- [ ] Updated `SaltShopProof` and `TestSaltShop` pass across widescreen, narrow/4:3, and 4K viewports; verified via player playtest sign-off.
