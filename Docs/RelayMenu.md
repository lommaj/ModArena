# Relay role chooser

In a live Relay match on Sunlock or Cableworks, click the middle mouse button or press **C**. The chooser stays open while you inspect the [nine roles](FortressClasses.md). The match keeps running. The team score, flag status and compact role strip stay visible with the default HUD.

- Click a role to request it. The colored stripe marks your equipped role. Each row shows its current key, role name, equipment, base movement speed as a percentage of normal pace, and support effect.
- Stand at your spawn with full class health and no enemy flag to switch. The server reports why a request failed. A refused switch keeps your current role.
- Click **Use support** to activate the current role. The button shows the shared recharge timer. Changing roles does not refresh it. A Mender with nobody to heal or cure in reach keeps the charge. Check the message above the button for range, active effects or refusal details.
- Click **Close**, right-click, press Escape or F10, or repeat the opening gesture to return to play. Holding the dismissal click cannot activate an action.
- Slots 1 through 9 and **Use / support** (E by default) continue to work during play. The labels follow your bindings. If you bind middle mouse to a gameplay action, use **C** to open the chooser. Left and right clicks control the chooser while it is open.
- Opening standings or moving to a different match screen dismisses the chooser. It also closes on elimination. Opening the chooser never pauses the server.
- If you hold a mouse button while you open and close standings, release it before clicking again. The held click stays blocked until release.

## Verification

Run `.\Tools\TestRelayMenu.ps1` in PowerShell 7.4 or newer after building the editor. The standalone, headless checks cover 21 steps on both maps. They feed synthetic cursor coordinates into the same hit test as the live pointer and send button events through Unreal's player controller. Sunlock uses 1024 × 768 coordinates and Cableworks uses 3440 × 1440. The fixture never moves the desktop cursor. It selects the original six roles, a refused heal, one successful cast, a blocked repeat, shared cooldown, a click between buttons, close gestures, and a session-only middle-button rebind. The final step holds left click while opening and closing standings. It checks that gameplay input stays blocked until release.

Add `-Render` to capture 1440 × 810 PNGs per map and check the selected stripe at every role row, including high contrast. Use `-Maps Sunlock` or `-Maps Cableworks` to limit the run. Each run writes a module hash, game logs and optional screenshots beneath `Saved/RelayMenu/<run>`. The script checks the server's support log and the controller state. It does not exercise a physical mouse or a remote session.

The chooser uses the existing role and support requests and the existing server responses. Its cursor, waiting indicator and button state are local. No extra replicated gameplay fields are required.
