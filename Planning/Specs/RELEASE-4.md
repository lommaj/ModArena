## Player experience

A player can change movement, jump, equipment actions, support, drop, scoreboard, slot and wheel inputs before matchmaking or during a match. The server receives the same actions from either layout. Local settings stay on this PC when the player disconnects or changes modes.

## Behavior

- Reach Settings and Controls with keyboard or pointer. Show every current binding, the selected action and a clear waiting state. Keep menu and recovery keys independent of the layout.
- Let a player use a supported mouse button or keyboard key. Explain reserved inputs. A wheel event can select a slot, but cannot replace a held action, including through an indirect swap.
- Show both sides of a duplicate assignment immediately. Close capture with Escape. Offer a reset to defaults within the draft. Save only on Apply and leave previous values intact after Discard or a canceled edit.
- Use one mapping for the base game and conversions. Show the active key in the inventory strip, pickup message, standings, movement help, Relay team abilities, Salt Run shop, transfers and Surge jump reminder.
- Reject incomplete, unknown or conflicting saved layouts as a unit. Preserve other user settings. Custom layouts must never require other players or the server to edit configuration.

## Automated checks

1. Round-trip the supported inputs through the Unreal config writer. Exercise swaps, reserved shortcuts, wheel restrictions and malformed data.
2. Drive the actual settings page with keyboard and pointer, restart in an isolated user directory and check that the draft, saved and discarded layouts behave independently.
3. Start a match through the lobby. Confirm the old forward key is inactive, the new key moves the player and the assigned mouse button jumps. Reopen Settings during play and reset.
4. Run lobby, inventory and conversion regressions. Check a packaged client before desktop promotion and keep remaining visual accessibility review on RELEASE-2.
