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

## Equipment and conversion menus

Choose **Settings → Equipment motion → Stable** to hold first-person equipment steady without changing your aim or effects preset. [Stable motion](StableView.md) also applies while following another player.

In [Salt Run](SaltShop.md), point and click during Buy, or use the bindings printed on the cards. In [Relay](RelayMenu.md), press **C** or click the middle mouse button for a role list and support controls. If you have reassigned the middle button, use **C**. A visible menu gets priority over gameplay bindings for left and right clicks.

## Verification

`Tools/TestLobby.ps1 -Case Units` checks config round trips, malformed files, swaps and invalid wheel assignments. `Tools/TestControls.ps1` uses two editor game processes in a disposable user directory. It exercises pointer and keyboard navigation, restarts, enters a bot match, checks old and new movement inputs and resets in the live menu. `Tools/TestShippingProfile.ps1` exercises saved layouts and swaps with a packaged client on a separate desktop. The existing player profile is never used by these checks.

The December 16 Shipping test in `Saved/ShippingProfile/20261216-171605-41976` verified six identity states and twelve control states. Forward moved to 1 and Slot 1 moved to W. After a clean restart the player discarded a pending reset, then changed Forward to 2. Slot 2 inherited 1 while Slot 1 retained W. Applying Defaults restored the complete original layout. Neither launch opened a monitored socket. The two sessions recorded 128 samples.

For a packaged network check, use `Tools/TestShippingRoom.ps1` with the matched build arguments and `-Mode DM -InstallPair -Replacement -RebindFirst -BackToBase`. First changes Forward to 1 and Primary to 2 in setup. The replacement guest keeps the default layout. The normal room audit checks who won each match using server events. Add `-RequireBindings -RequireLifecycle` to `Tools/TestPairedReports.ps1` to verify the menu inputs, saved layouts, actual input sequence and return to solo play from a saved run. `Tools/TestShippingMatrix.ps1` includes this check when the frozen project contains the bindings implementation.
