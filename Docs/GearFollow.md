# Deathmatch spectator handoff

Run the editor test from PowerShell 7.4 or later after building ModArenaEditor.

```powershell
.\Tools\TestGearFollow.ps1
.\Tools\TestGearFollow.ps1 -Delayed -Render
```

The script starts an isolated dedicated server on a free loopback port and three clients in Pump House. Each peer has a separate user directory. The server stays headless. `-Render` runs the clients offscreen in D3D12 at 960 × 540. `-Delayed` applies 60 ms of simulated latency, 20 ms of variation and 2% packet loss. Both switches are independent. The script limits only the test processes to 60 FPS.

| Phase | Aster | Birch | Cedar |
| --- | --- | --- | --- |
| Ready | Own Pulse | Own Tide | Own Nova |
| Follow | Follows Birch with Tide | Own Tide | Own Nova |
| Switch | Follows Birch with Pulse | Selects Pulse | Own Nova |
| Handoff | No permitted target, no camera model | Follows Cedar with Nova | Own Nova |
| Departed | No camera model | No camera model | Exited |
| Respawn | Own Pulse | Own Pulse | Absent |

The fixture places Birch and Cedar on actual pickups, then issues the number keys through their local player controllers. The server uses the normal damage path to award Birch a frag against Aster and Cedar a frag against Birch. It holds the respawn countdown until all remaining peers confirm the handoffs. Cedar's game process exits while Birch is following. Both remaining players return through the normal respawn code. No test command selects a camera or writes inventory, view models, player permissions or scores.

The test requires each state to settle for 180 ms. It checks the actual camera target and location, permission to follow, private inventory and target replication, hand and camera collectors, visible ring, crystal and local fill. It retains weak references to Cedar's pawn and presentation components to check their removal on the remaining clients. The independent log reader compares all peer identities and stages against the authoritative joins, pickups, deaths, frags, leave and respawns.

Each run writes process logs, server stats, a module digest and a successful summary under `Saved/GearFollow/<timestamp-PID>`. Use `-ReviewRun` with the run directory name and the original rendering and delay switches to repeat the checks offline.

This fixture tests component state in a staged Deathmatch. It does not inspect pixels or prove uninterrupted frame-by-frame alignment, unmodified respawn timing, third-person free-camera behavior or Salt Run team permissions. Use the separate Salt Run handoff test for teammate restrictions.

## Results

On December 16, the normal headless run `20261216-173606-16860`, delayed headless run `20261216-173642-43364` and delayed D3D12 run `20261216-180752-36484` all passed. The three server histories had identical 23-entry sequences of event names, participant IDs and values. Session IDs and timestamps were excluded from this comparison. The spectator saw the live switch, lost permission, changed target, handled departure and completed both respawns. The rendered run verified attachment state on each client. Pixel alignment and other rigs still require their own checks.
