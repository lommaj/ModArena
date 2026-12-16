# Playing ModArena on Windows

## On the build PC

Double-click **ModArena**. Press Enter to play against bots, or choose the map, mode, score and time first. **ModArena Demo** is the separate editor launcher.

To run a two-player room, open **ModArena Server** first. Press Enter for a room on this machine. Select a mode, map and target. Choose Y for custom settings to pick a profile, set the clock in minutes and switch low gravity, double jump, rocket jump and penetration independently. Zero minutes disables the clock. Freeze uses team elimination.

Keep the host window running. Open **ModArena** twice for local play. In each window choose **Join server → Join Docker server** and **Ready up**. Two votes start a three-second countdown. Results stay up for 15 seconds, then everyone returns to the room. Both players must vote again. Ctrl+C in the host window ends the server.

## Portable copy

The December 16 Windows Shipping build is in `C:\Users\John\ArenaPackages\Shipping\20261216-105032`. For another Windows PC, copy `ModArena-Windows.zip` and its checksum file. Compare `Get-FileHash .\ModArena-Windows.zip` with the hash below. Use **Extract All** into an empty directory and keep the entire Windows folder together. The ZIP includes the client. The host runs Docker separately.

- ZIP SHA-256 is `EDDDE55038B6E5FCA3316196C6D357AE9066F4BBCA49469D7EA9ED3B89CDA0D2`. The ZIP contains 507,794,456 bytes. The 36 extracted files total 618,237,723 bytes.
- Launch **Play ModArena.cmd** for local play. **Play Private.cmd** is the explicit private-network option. For a private invitation, the host selects LAN in the server launcher and enters both private IPv4 addresses. The guest uses Join server and enters the supplied host address with port 7777. The host can still use Join Docker server.
- Only loopback was exercised. Two people on separate PCs, private-network connectivity and any local firewall policy still need independent verification. No firewall settings were changed. No public listing or port forwarding is required for local play.

## Verification

The desktop release is **CrestRooms**. It adds the [rotating profile portrait and team symbols](Rook.md), numbered lives in the stats stream, respawn protection and rules rollback. The next equipment catalogs and revised Salt Run buy screen are still in the editor build.

| Check | Recorded result |
| --- | --- |
| Local launch | 27 samples over 15 seconds with no network listeners or matching firewall events. |
| Profile | Two keyboard-driven launches verified the saved appearance, canceling a reset and applying a second selection. Both quit normally. No sockets or firewall events in 90 samples. See `Saved/ShippingProfile/20261216-105348-43664`. |
| Solo | From a fresh ZIP extraction a bot scored at 4.951 seconds and the session closed at 6.924 seconds. The player returned to setup and quit. The first cold run timed out trying to quit while the menu was loading. After extending the test wait, a new extraction passed with 49 samples. See `Saved/ShippingJourney/20261216-110207-15672`. |
| Room | Three Shipping clients competed for two seats. The third saw the full-room message and reused the same window to join after the second left. The original player won in 3.645 seconds. After another ready vote the replacement won in 3.244 seconds. |
| Cleanup | All three exited normally. The server recorded 59 events over three sessions with no actor-channel failures. No matching firewall events in 468 endpoint samples. See `Saved/ShippingRoom/20261216-105850-41824`. |

The [pairing check](ShippingPair.md) matched all 379 inputs and 36 archived Windows files. The installer backed up the two managed shortcuts in `Saved/LauncherBackups/20261216-110322-8240`. The Windows PowerShell 5.1 host opened a room on UDP 127.0.0.1 port 7777, then removed its container and released the port.

## Previous TeamRooms release

The TeamRooms release includes [match feedback](MatchFeed.md), [match clocks](MatchDeadline.md), [hosted team bots and return votes](PartyFlow.md), the profile compatibility check and the Deathmatch bot inventory changes. In a listen game, guests may request a vote with Escape. Everyone must agree within 15 seconds. You can still use the four-outfit selector in this package. CrestRooms added the rotating portrait and numbered life telemetry.

| Check | Recorded result |
| --- | --- |
| Local launch | The rendered Shipping run sampled 26 times over 15 seconds with no TCP listener, UDP binding or matching Windows firewall event. |
| Solo | A fresh extraction with spaces in its path entered a bot game, observed a bot score at 4.951 seconds and closed the game session at 7.107 seconds. The player returned to setup and exited through the menus. No listeners or matching firewall events in 39 samples. See `Saved/ShippingJourney/20261216-101620-33628`. |
| Two seats, three clients | Two Shipping clients joined on Foundry. A third got the full-room error. After the second left, the same third window joined without restarting. The initial player won at 3.311 seconds. After new votes the replacement won at 3.378 seconds. Both results screens lasted 15.014 seconds. |
| Recovery | All three exited normally. The server recorded 26, 23 and 10 events in successive rooms with no losses or actor-channel failures. There were 437 endpoint samples across the clients and no matching firewall events. See `Saved/ShippingRoom/20261216-102045-49204`. |
| Pair | [Shipping pair verification](ShippingPair.md) checked 373 inputs, 36 archived files and the server image. All files still matched after play. |

Both managed shortcuts were installed with a backup in `Saved/LauncherBackups/20261216-102433-28416`. The PowerShell 5.1 launcher started a Pump House room from `modarena-server:player-1c2a04d35bb0`. Windows bound only 127.0.0.1 on UDP 7777. Shutdown released the port and removed the container.

The automated clients use scoped window input and local observation flags. These results do not establish the experience of two human players. Sampling can miss short-lived sockets. During Docker play, the clients bind local UDP sockets as expected.

## Reinstall or roll back

From PowerShell 7.4 or later in the project directory, run one of these commands. Add `-CheckOnly` to verify a pair without changing the shortcuts. The installer saves existing managed links under `Saved/LauncherBackups`. It leaves the editor launcher alone.

```powershell
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-105032" -Snapshot CrestRooms
# Previous TeamRooms pair
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-101038" -Snapshot TeamRooms
# Previous Shipping pair
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-093257" -Snapshot ShippingPair
# Previous Party Development build
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\20261216-090818"
```

The earlier [Party release](PackagedParty.md) uses a Development binary that can open a profiling listener. Prefer the Shipping pair for unattended local play.
