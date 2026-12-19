## Priority

P2 — Modern commercial-grade UI, typography, text entry and accessibility.

## Player experience

Menus, Lobby, Settings, Join Server, Mod Browser, Tactical Shop, Class Selector and Scoreboard look crisp and intentional rather than engine debug overlays, with real text input boxes (for host addresses, display names and GitHub URLs), smooth hover/focus states, scrolling lists and clean ultrawide/4K scaling.

## Behavior

Add `Slate` and `SlateCore` (and `UMG` / `CommonUI` where appropriate) to `ModArena.Build.cs`, replace `GEngine->GetMediumFont()` with a deliberate licensed/open-source font family, and migrate front-end screens off legacy `AHUD::DrawHUD()` Canvas pixel positioning into structured Slate/UMG widgets supporting keyboard, mouse and controller navigation.

## Acceptance checks

Run full keyboard and mouse navigation journeys across Lobby, Setup, Mods (including live URL typing and recipe review), Join (typing addresses), Settings, Controls, Salt Run Shop, Relay Class Selector and Results at 4:3, 16:9, 21:9 and 4K in both Standard and High-Contrast modes.
