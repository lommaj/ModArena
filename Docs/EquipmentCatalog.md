# Equipment catalogs

## What players can use

In a paired review build or the current editor build, open **Mods** from setup, activate a mode and start a match. Leave through Escape, return to Mods and deactivate the mode to get the base inventory back. A slot number only has meaning in its own catalog.

| Game | ID | Selection |
| --- | --- | --- |
| Deathmatch, team deathmatch, capture the flag | arena | Pulse, Tide, Nova, Flux, Comet, Vortex, Arc, Prism, Eclipse |
| Instagib | beam | Lance |
| Freeze | freeze | Rime |
| Instafreeze | instafreeze | Glacier |
| Salt Run | salt | Spark, Wave, Prism |
| Surge | surge | Surge |
| Relay | relay | Swift for courier, Bastion for warden |

In **Salt Run 1.1.0**, the shop opens for 20 seconds. Start with four credits. Use **1** for Spark (free), **2** for Wave (two credits), **3** for Prism (four credits) or **4** for 25 armor (two credits). Armor absorbs damage before health. Use up the existing pool before buying another. The shop shows the balance after each trade and explains unavailable choices.

Survive to keep your kit and remaining armor when sides change. Elimination removes both. Players receive four credits for a win or two for a loss, up to ten. A kit bought this round can be exchanged at its purchase price. A carried kit has no refund value. Keeping it is free and replacing it costs the full new price. Returning to the lobby resets both sides. **RelayRooms** and older packages run Salt 1.0.0, which starts every round with Spark and only carries credits.

These seven catalogs ship as compiled definitions. Activating a mode selects the catalog for play and presentation. It does not install arbitrary assets. Broader inventories, downloadable catalogs, package trust and rollback for content packs, independent cooked tests and the tournament conversion remain open.

## Opponent models

The base nine and three Salt Run choices use the same Blender shell in the first-person and opponent views. RelayRooms adds five more Blender shells across Beam, Freeze, Instafreeze, Surge and Relay. Glacier shares the Lance shell. Swift and Bastion have different silhouettes even with color removed. The previous GearRooms package predates these five shells. See [Relay](Relay.md) for role selection, E support, secondary actions and counters. Base pickups also use their full shell around a ring and crystal. A new selection removes both pieces of the old world model. Only the server's confirmed selection is visible on another player. The client's predicted choice stays local. Picking an item up hides its shell and center together without changing the pickup radius.

Use `.\Tools\PreviewWear.ps1` to capture a twelve-second local review in Pump House and Saltworks. It follows an animated Rook wearing each selection on an isolated rig. This is staged footage. The network test below checks the replicated selection and the actual components on two clients. Movement under network delay, freeze poses and rapid spectator target changes still need rendered coverage.

## Compatibility

`ArenaCatalog.cpp` validates the local definitions and builds a BLAKE3 fingerprint for each ordered set of records. The canonical input includes the format, pack ID, version, action and form IDs, labels, categories, collector paths, charge, timing, bot choices, cost, effect values, crossing flag and tint. The fingerprint describes definitions. It does not hash the mesh payload or prove what code a peer is running.

A login offers the base fingerprint and the validated optional fingerprints. A host reached through the game lobby checks base plus its selected conversion. A mismatch for an inactive conversion does not block the player. A missing required kit produces a specific notice after the client returns to setup. Only known local messages are eligible for display. The proof flags that omit or alter a digest are compiled only into editor builds.

## Local verification

Run in PowerShell 7.4 with a current editor build. Multiplayer tests use loopback. Their frame limits apply only to the test processes.

```powershell
.\Tools\TestLobby.ps1 Units
.\Tools\TestLobby.ps1 Catalog
.\Tools\TestCatalogAdmission.ps1 -Pack salt
.\Tools\TestCatalogAdmission.ps1 -Pack relay
.\Tools\TestLoadout.ps1
.\Tools\TestGear.ps1
.\Tools\TestGear.ps1 -Delayed
.\Tools\TestGear.ps1 -LateJoin -Delayed
.\Tools\TestLocalSession.ps1 -Arena Saltworks -Mode SALTRUN -Handoff -SpectatorGear
.\Tools\TestPartyFlow.ps1 -DifferentRules
.\Tools\TestLifecycle.ps1 -CaptureShop
```

- The 15-test unit suite covered invalid definitions, fingerprints, negative trades and source-specific presentation. The input test switched through all seven catalogs, checked ten held selections including both trades, validated the right-hand attachment and returned to the base game in one process. See `Saved/LobbyTest/20261216-115659-33920-Catalog`.
- In each of two editor rooms an absent or stale required fingerprint returned the client to setup with the exact required version. An outdated inactive kit and a stock client then occupied both seats. See `Saved/CatalogAdmission/20261216-121143-23256/report.json` for Relay 1.1.0 and `Saved/CatalogAdmission/20261216-121217-23256/report.json` for Salt Run 1.0.0. The Salt 1.1.0 server repeated the four admissions under `Saved/CatalogAdmission/20261216-123209-47200/report.json`. The earlier frozen RelayRooms package enforces the same fingerprint but still names 1.0.0 on a Relay mismatch. Use the matching client ZIP with that server.
- Five arenas recorded 175 base-item uses apiece. The two-client equipment test checked all nine attached models on the observer’s copy of the character, rejected an unavailable selection and checked inventory reset after death. A separate three-player test crossed four rooms and switched to team play. See `Saved/Loadout/20261216-112821-46700`, `Saved/Gear/b5e94ea85b6f43d39f29cc9f71ef4871/report.json` and `Saved/PartyProof/20261216-110557-40944`.
- The repeated equipment run with 60 ms simulated lag, 20 ms variation and 2% packet loss confirmed all nine models and respawn in 41.44 seconds. See `Saved/Gear/f2a9ac66959c4ef6b8db53c92c6ab08d/report.json`.
- A third client joined after the first observer had confirmed Prism. The server waited for the new client's acknowledgment, then changed the player to Eclipse. The late observer saw cleanup at death and Pulse on respawn. All four processes reported the lag and loss settings. This headless check took 50.15 seconds. See `Saved/Gear/5536c5939e22480986cac4fdebab19fa/report.json`.
- The rendered Salt Run review covered all 20 seconds of buying, the switch to Wave, a denied late request and the next shop. See `Saved/Lifecycle/20261216-105742-49542-37386f1f37a04e70aabd7ec60dc3c193`.
- The Saltworks handoff test waits for the actual buy phase before choosing kits. The first spectator and a replacement each followed a teammate with Prism. At the next buy phase the replacement regained Spark. The test checked one visible camera model, one correctly tagged right-hand attachment on the focus character and no remaining hand item on the eliminated player. It checks components in a headless session. Rendered readability remains a separate review.
