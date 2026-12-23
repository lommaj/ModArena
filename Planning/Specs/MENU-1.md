## Priority

P0 — Everyday mouse and scroll navigation is broken across almost every front-end, settings, and graphics menu.

## Player experience

Clicking `<` on any adjustable menu option always steps left (decrements), clicking `>` always steps right (increments), right-clicking decrements, the Play screen `BOTS` chip `<` / `>` buttons match their glyphs, and the mode-list scroll arrows stay where you scroll them instead of snapping back.

## Scope & technical notes

- `Source/ModArena/ArenaLobbyUI.cpp:745-756, 1397-1398` — `DrawLobby` right-aligns `<   Value   >` in the rightmost ~44% of each 620 px row (placing `<` at ~65–85% across), while `HitRow` splits at `U < R.X + R.W * 0.55f`. Clicking directly on `<` returns `+1` (goes right). Affects Play, Settings, Switches, Waiting Room, Join, Mod Manager, Profile, and all 20 Display & Graphics rows.
- `Source/ModArena/ArenaLobbyUI.cpp:270-271, 393-399, 1683-1689` — Play screen `BOTS` chip has the exact same midpoint split bug (`1239` while `<` renders near `1260–1280`).
- `Source/ModArena/ArenaLobbyUI.cpp:209-217, 257-260, 383-387` — `ComputePlayModeWindowStart` clamps `PlayModeScroll` back to `Active` on the very next frame after clicking scroll arrows.
- `Source/ModArena/ArenaLobbyUI.cpp:1272` — `FrontInput` ignores `RightMouseButton`.

## Definition of Done

- [ ] `HitRow` (or separate `<` / `>` drawn chevron boxes matching `PlayPick`) computes exact left/right chevron bounds on every `Adjust = true` row across all menu pages, including all 20 Display & Graphics rows.
- [ ] Clicking the rendered center of `<` decrements (`-1`) and clicking the rendered center of `>` increments (`+1`) on every adjustable row and on the Play screen `BOTS` chip.
- [ ] Right-clicking an adjustable row decrements (`-1`) consistently with `ArenaMenu.cpp`.
- [ ] Clicking `<` / `>` on the Play screen `GAME MODES & LOADED MODS` list scrolls and stays scrolled (only auto-scrolling when the active selection actually changes).
- [ ] `FArenaInactiveProfiles` / menu unit tests are updated to click the **actual rendered `<` and `>` chevron positions** (not row outer edges) and pass at `1280x720`, `1920x1080`, and `3440x1440`.
- [ ] Verified in a live rendered playtest across Play, Settings, Switches, Profile, and Display & Graphics menus with player sign-off.
