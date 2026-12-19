## Priority

P0 — First impression, usability, and core menu clarity.

## Player experience

Opening ModArena immediately makes sense: you see a clean, logical main menu where every button does what it says, you can navigate naturally with mouse OR keyboard without memorizing hidden hotkeys (`M`, `G`, `J`, `H`, `Ctrl+V`), and starting a solo match, switching modes/maps, joining a friend, or changing settings feels effortless.

## Behavior

Redesign the front-end information architecture and navigation flow in `ArenaLobbyUI.cpp` (and pair with Slate/UMG migration in `ARCH-4`):
- Replace the fragmented 11-page state machine (`FrontPage` 0..10) with a clear top-level navigation bar/rail: **Play**, **Mods**, **Multiplayer**, **Damage Lab**, **Settings**, **Quit**.
- Unify match setup onto one clean, scannable screen: Mode/Conversion selector, compatible Arena cards, Bots/Rules/Mutators toggle section, and a prominent **Start Match** button.
- Eliminate confusing split interactions (like dual-purpose browse-arrow/play-button hitzones, clipboard-only text entry, and hidden hotkey-only submenus), show clear active selection state and breadcrumbs, and ensure consistent `Esc` back behavior everywhere.

## Acceptance checks

Complete end-to-end keyboard and mouse walkthroughs across solo play, switching modes/maps, hosting/joining, changing settings/controls, opening Damage Lab, and returning from results. Update `TestLobby.ps1` journeys and verify intuitive usability with the player.
