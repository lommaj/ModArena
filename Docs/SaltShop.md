# Salt Run shop input

During Buy, click a card or press the key shown next to its name. Hover highlights the entire card. The card shows the price and the balance after a trade, or the reason it is unavailable. The active kit and equipped armor have separate ownership bars. A successful order updates the server balance, equipment and ownership indicators. A refused order displays the server's reason below the grid.

The pointer uses the left mouse button like other menus. Rebinding Primary changes the live control. If a purchase shortcut has been bound to the left mouse button, the shop says “Click” for that card and the card under the pointer takes priority. A click in a gap, a held drag and a click on the standings cannot buy another item. Existing keyboard shortcuts, Escape and F8 remain available. No binding or pointer preference is saved by the test.

The shop consumes aiming and play input while it owns the cursor. The pause menu, results and lobby manage their own focus. Shop input is unavailable to spectators and during reconnect. After Buy, release any held action before starting a new one. This prevents a held purchase click from becoming a live primary action.

## Verification

Run in PowerShell 7.4 or later from the project root, after building the editor target.

~~~powershell
.\Tools\TestSaltShop.ps1
.\Tools\TestSaltShop.ps1 -Render -Resolution 1920x1080
.\Tools\TestSaltShop.ps1 -Render
.\Tools\TestSaltShop.ps1 -ReviewRun <run-id>
~~~

The default run is headless. The editor fixture runs a normal standalone Saltworks match with bots, waits through the initial countdown and 20-second Buy, and passes button, key and axis events to the local player controller. It supplies viewport coordinates inside the test process because offscreen windows have no physical cursor. It never moves the desktop pointer. The proof exercises a temporary F binding for Skip, a click in a gap, the standings, pausing and resuming, a role restriction, a Wave purchase concurrent with a conflicting shortcut, a drag across cards, armor, duplicate and insufficient-credit responses, and a held click across the change to Live. The final action requires a fresh press.

The script cross-checks the owner's exact purchase and balance events, all three refusal notices, and one local Wave audio dispatch after release. Rendering adds 1080p, 4:3, ultrawide, 4K and portrait checks. The portrait grid has three columns and a centered final card. Other tested sizes use five columns. Each run retains Game.log, the stats stream and a hash report under Saved/SaltShop. Rendered runs keep Shop.png, Confirmed.png and Buy.png under the resolution's Saved directory. Pixel checks look for ownership bars and visible content on each card's three text lines. The editor automation test ModArena.Salt.ShopLayout also checks hit geometry, gutters, F8 and notice clearance at six sizes.

Use the run directory name for the offline review option. The review rereads logs, telemetry and any screenshots, checks file hashes and does not start Unreal. This fixture does not exercise OS pointer capture, network delay, speaker playback or full text recognition. Existing TestLobby.ps1 SaltInventory, TestLifecycle.ps1 and the packaged Salt Run room tests cover the wider equipment and multiplayer flows.
