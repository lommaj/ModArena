# Salt Run teammate follow

An eliminated player can follow a living Salt Run teammate in Live or RoundEnd. Both player cards must still belong to the current world and roster, identify the correct pawns and have a valid, matching team. An inactive or spectator-only card grants no permission. When no permitted teammate remains, the camera returns to the eliminated player without a first-person item. The same permission check applies to the camera target and equipment presentation.

The viewer receives the followed teammate's public kit. The wallet, armor amount and carry flag are owner-only. The first-person fill light stays on the local player's model. An eliminated character has no hand item. Any equipment dropped on the floor is a separate collectible.

## Editor verification

Use PowerShell 7.4 or later and a current ModArena editor build.

~~~powershell
.\Tools\TestSaltFollow.ps1
.\Tools\TestSaltFollow.ps1 -Delayed
.\Tools\TestSaltFollow.ps1 -Render
~~~

The script starts a dedicated editor server bound to 127.0.0.1 and three isolated clients. It checks the bound endpoint, waits for three ready votes and runs two standard 20-second Buy windows on Saltworks. The server uses a three-point series so the second round can end without travelling to results. The two teammates start with Wave and Skip. Their opponent has Prism.

The server fixture places the teammates near one another and triggers eliminations through the normal damage handler. Players use the regular purchase keys. The surviving teammate uses E to swap Skip for the eliminated player's Wave. A deliberately late order is sent to the server to verify denial. The fixture then checks loss of the last eligible teammate, next-round equipment reset, carried Prism, new purchases, a second follow and the watched client leaving to local setup.

Each checkpoint requires agreement across the authoritative world and participating clients. The checks cover hand tags, visible collector meshes, first-person components, view target and camera position, lighting, drop models, fallen pawn collision, private balances and cleanup after departure. The server must not construct client equipment presentation. The script checks the authoritative order of joins, drops, pickup, deaths, team points, carried equipment and departure against the client logs.

Evidence stays in Saved/SaltFollow under the run ID. Report.json records the module hash, session, endpoint port, owner IDs and stage observations. The server is stopped after the final checkpoint, so the telemetry is an in-progress recording. The delayed option requests 60 ms client packet lag with 20 ms variance and 2% loss. Render starts three 960 × 540 offscreen D3D12 clients. It checks components in the rendered game, without saving images or measuring pixels. This test covers three player seats. The separate TestLocalSession.ps1 handoff covers mid-round replacement and the Salt rejoin tests cover two-seat reservations.

## Verified run

Headless run `20261216-213053-20184` passed on 16 December 2026. Viewer 256 followed teammate 258 through the change from Skip to Wave, regained their own view after that teammate fell and followed again in the next round. When 258 left, the viewer retired six equipment components and opponent 257 retired two. Neither retained a registered component from the departed player. The server recorded one departure and awarded 257 the second team point.

Rendered run `20261216-213534-17188` repeated all stages on D3D12 with simulated 60 ms lag, 20 ms variance and 2% loss. The existing Saltworks handoff also passed with a new spectator joining after a departure. In Deathmatch, rendered run `20261216-213704-32720` verified live slot changes, loss of permission, departure and both respawns. The viewer keeps their own motion setting. Each client has a single local equipment light. Following another player does not add a second one.

The initial Deathmatch log review treated the Windows carriage return following the last display option as part of the resolution. Trimming trailing whitespace allowed the unchanged log to be checked against all six required launch options.
