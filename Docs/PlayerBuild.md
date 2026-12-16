# Playing ModArena on Windows

## On the build PC

Double-click **ModArena**. Press Enter to play against bots, or choose the map, mode, score and time first. **ModArena Demo** is the separate editor launcher.

To run a two-player room, open **ModArena Server** first. Press Enter for a room on this machine. Select a mode, map and target. Choose Y for custom settings to pick a profile, set the clock in minutes and switch low gravity, double jump, rocket jump and penetration independently. Zero minutes disables the clock. Freeze uses team elimination.

Keep the host window running. Open **ModArena** twice for local play. In each window choose **Join server → Join Docker server** and **Ready up**. Two votes start a three-second countdown. Results stay up for 15 seconds, then everyone returns to the room. Both players must vote again. Ctrl+C in the host window ends the server.

## Portable copy

The December 16 Windows Shipping build is in `C:\Users\John\ArenaPackages\Shipping\20261216-093257`. For another Windows PC, copy `ModArena-Windows.zip` and its checksum file. Compare `Get-FileHash .\ModArena-Windows.zip` with the hash below. Use **Extract All** into an empty directory and keep the entire Windows folder together. The ZIP includes the client. The host runs Docker separately.

- ZIP SHA-256 is `ACBF0D22B7CA7591C5DD85525F66069F3C28510256F0789449926DF9300B4F40`. The ZIP contains 507,744,901 bytes. The 36 extracted files total 618,157,995 bytes.
- Launch **Play ModArena.cmd** for local play. **Play Private.cmd** is the explicit private-network option. For a private invitation, the host selects LAN in the server launcher and enters both private IPv4 addresses. The guest uses Join server and enters the supplied host address with port 7777. The host can still use Join Docker server.
- Only loopback was exercised. Two people on separate PCs, private-network connectivity and any local firewall policy still need independent verification. No firewall settings were changed. No public listing or port forwarding is required for local play.

## Verification

The source snapshot for this pair includes the [match feedback](MatchFeed.md) and [match clocks](MatchDeadline.md). The editor also has additional malformed-input checks and locked-rule labels. The server prompts validate player choices before launching. The packaged clients run without the editor or developer console.

| Check | Recorded result |
| --- | --- |
| Local launch | Headless and rendered Shipping runs of 15 seconds each sampled 21 and 22 times. No TCP listener, UDP binding or matching Windows firewall event. |
| Solo | A fresh extraction with spaces in its path entered a bot game, observed a bot score at 9.059 seconds, returned to setup at 11.387 and exited through the menus. No listeners or matching firewall events in 45 samples. See `Saved/ShippingJourney/20261216-093618-37444`. |
| Two players | On Foundry, two separate Shipping clients entered Docker from the menus. Both moved. One won by normal game input. Fresh votes started the next match and the other client won. The server recorded 23 events in each game and returned both players to a third room. See `Saved/ShippingRoom/20261216-095050-36632`. |
| Host settings | `Tools/TestHostOptions.ps1` verified 12 valid and invalid configurations under Windows PowerShell 5.1 and PowerShell 7. |
| Pair | [Shipping pair verification](ShippingPair.md) checks 368 shared inputs, 36 archived Windows files and the server image stamp. |

The first server sent a developer-only debugging actor to each Shipping client on every connection. Disabling its creation at server startup reduced failed actor channels from six to zero. On the final run the two wins took 3.679 and 3.411 seconds, results lasted 15.013 and 15.016 seconds and both clients exited normally. There were no matching firewall events across 333 endpoint samples.

Both managed shortcuts were installed with a backup in `Saved/LauncherBackups/20261216-095314-40684`. The Windows PowerShell 5.1 host launcher started a Pump House room from `modarena-server:player-d77cb5b62847`. Windows bound only 127.0.0.1 on UDP 7777. Shutting down the host released the port and removed the container.

The automated clients use scoped window input and local observation flags. These results do not establish the experience of two human players. Sampling can miss short-lived sockets. During Docker play, the clients bind local UDP sockets as expected.

## Reinstall or roll back

From PowerShell 7.4 or later in the project directory, run one of these commands. Add `-CheckOnly` to verify a pair without changing the shortcuts. The installer saves existing managed links under `Saved/LauncherBackups`. It leaves the editor launcher alone.

```powershell
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-093257" -Snapshot ShippingPair
# Previous Party Development build
.\Tools\InstallPartyShortcuts.ps1 -PackageRoot "$HOME\ArenaPackages\20261216-090818"
```

The earlier [Party release](PackagedParty.md) uses a Development binary that can open a profiling listener. Prefer the Shipping pair for unattended local play.
