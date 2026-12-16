# Keyboard and mouse

Open **Settings → Controls** in the lobby or press **Esc → Settings → Controls** in a live match. The match continues in the background. Select an action with the pointer or arrow keys, press Enter, then press the new key or mouse button. The page shows the pending layout.

- Assigning an occupied key swaps the two actions. A wheel event can trigger a single action, but movement, jump, primary, alternate and scoreboard need inputs you can hold.
- **Esc** cancels capture. Pressing it again discards the draft. **Defaults** stages the original layout. **Apply** saves the entire layout on this PC.
- The supported inputs are the defaults below plus F, X, U, O, P, middle click and the two side mouse buttons. Menu keys, Q for the previous item, the view shortcuts, voting and lab controls stay fixed.
- Client settings are local. They never change server rules or another player's inputs. An incomplete or invalid layout falls back to defaults on load.

| Action | Default |
| --- | --- |
| Forward, back, left, right | W, S, A, D |
| Jump | Space |
| Primary, alternate | Left and right mouse buttons |
| Use, Relay support, Salt Run pickup or swap | E |
| Drop in Salt Run | G |
| Show standings | Hold Tab |
| Select equipment, role or shop card | 1 through 9 |
| Last shop card | 0 |
| Cycle equipment | Scroll up or down |

## Verification

`Tools/TestLobby.ps1 -Case Units` checks config round trips, malformed files, swaps and invalid wheel assignments. `Tools/TestControls.ps1` uses two editor game processes in a disposable user directory. It exercises pointer and keyboard navigation, restarts, enters a bot match, checks old and new movement inputs and resets in the live menu. `Tools/TestShippingProfile.ps1` exercises saved layouts and swaps with a packaged client on a separate desktop. The existing player profile is never used by these checks.
