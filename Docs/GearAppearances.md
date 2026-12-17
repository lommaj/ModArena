# Equipment and the four Rook appearances

Use PowerShell 7.4 with a current ModArena editor module. The scripts reuse the existing [Deathmatch handoff](GearFollow.md) and freeze tests. No new game command, player setting or packaged code is needed.

```powershell
.\Tools\TestGearAppearances.ps1 -Modes DM
.\Tools\TestGearAppearances.ps1 -Render -Delayed
.\Tools\TestGearAppearances.ps1 -Render -Delayed -Modes DM,FREEZE,INSTAFREEZE
.\Tools\TestGearAppearances.ps1 -Render -Delayed -Modes DM,FREEZE,INSTAFREEZE -ReviewRun <suite-id>
```

The default modes are Deathmatch and Freeze. Each mode runs four rooms sequentially with a dedicated loopback host and three clients. `-Render` uses offscreen 960 × 540 D3D12 clients. `-Delayed` requests 60 ms of lag, 20 ms of variance and 2% packet loss. Without those switches the clients run headless at normal network timing. The host remains headless. All appearance overrides are arguments to isolated client processes. The user’s saved avatar stays untouched.

## Roles and checks

| Room | Aster, first viewer | Birch, live switch and second viewer | Cedar, departing target | All three freeze players |
| --- | --- | --- | --- | --- |
| 1 | Amber | Jade | Orchid | Amber |
| 2 | Jade | Orchid | Ash | Jade |
| 3 | Orchid | Ash | Amber | Orchid |
| 4 | Ash | Amber | Jade | Ash |

The [appearance verifier](../Tools/ConfirmGearAppearances.ps1) checks the versioned avatar and style in the host’s login and join records, then matches the participants’ IDs to the authoritative team assignments. Each observer must receive exactly the two expected remote Rook models with the right team and appearance. It also rejects fallback models and any host-side cosmetic setup.

In Deathmatch both eliminations must create the correct fallen outfit on every client between the corresponding checkpoints. The first viewer must load Tide on follow and Pulse on the live switch. The second viewer must load Nova during the handoff. The underlying test also checks the public hand models, camera ownership, spectator permissions, departure and respawns.

In Freeze and Instafreeze each room uses one look on both teams. That ensures the look is exercised by the moving blue contestant even when seat order changes on travel. The test checks the expected teams again using the new room’s IDs. It requires the ordinary hand attachment to survive freezing and thawing, retire at results and return in the next match. The moving contestant advances, strafes, jumps, lands and turns while both remote observers check the grip against the animated hand. The headless observer path explicitly refreshes bones. A frozen player must never get a fallen outfit.

For individual runs the optional `-Appearances` arguments follow the fixed alias order. The normal scripts and existing offline replays still work without that flag.

```powershell
.\Tools\TestGearFollow.ps1 -Appearances Amber,Jade,Orchid -Render
.\Tools\TestFreezeGear.ps1 -Modes FREEZE -Appearances Ash,Ash,Ash -Motion -Render
```

## Evidence and limits

`Saved/GearAppearances/<suite-id>/matrix.json` lists the editor module digest, options and child evidence IDs. A suite is marked complete only after every requested room passes. For offline verification repeat the same mode order, rendering and delay switches with `-ReviewRun`. The driver checks each child’s original logs and stats under `Saved/GearFollow` or `Saved/FreezeGear`.

The four looks use one skeleton. The observer check compares the set of remote looks and teams because each dress event lacks an individual pawn ID. A consistent swap between the two remote players would have to pass the other two observers’ different rosters as well. The fixture checks components and timing in rendered clients. It does not inspect pixels, judge hand occlusion, test a free camera, simulate a missing mesh or cover every catalog. Use the [separate Salt Run test](SaltFollow.md) for team-only follow restrictions.

### Delayed network results

Run `20261216-231144-36840` with editor module `8A3C36F3` passed all 12 headless three-player rooms and a second audit from the saved evidence. Each appearance went through every Deathmatch role and both team modes with simulated lag and packet loss. The tests checked the remote rigs, live item changes, camera permissions and handoffs. Freeze and InstaFreeze also checked grip position while moving, the frozen state, thaw, end cleanup and return to play. A replay expecting a different outfit failed. The observations cover gameplay components. Rendered visibility and the feel of camera changes still require separate review.
