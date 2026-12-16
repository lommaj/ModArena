# Circuit

Circuit is an optional Deathmatch conversion. The design takes 1999-era arena tournaments as a reference for the variety of roles and alternate actions. The models, names, sounds, game rules and code are original. Every selection is a fictional sporting artifact. No external game content or code is required.

## Start a match

Open **Mods** with **M** at setup. Browse past Relay to **Circuit**, activate it and choose Pump House, Spillway or Foundry. Set the frag target and clock, then start. Free practice keeps the selected Circuit inventory. Use **F4** to cycle the three arenas without leaving Circuit. The Foundry rules stay active. Return to setup, open Mods and disable the conversion to restore the base equipment.

Start with Duet. Walk over a colored pickup to claim it. Use the number row to select an owned item or **Q** for the previous one. The left and right mouse buttons choose the two actions. The HUD displays remaining charge. Primary actions cost one and alternate actions cost two except for Duet and Crown. With just one charge left on keys 2–8, use primary. The next attempt with an empty item returns to Duet. Other players can collect the same item after 12 seconds, or 35 seconds for Crown.

| Key | Artifact | Charge | Primary | Alternate |
| --- | --- | ---: | --- | --- |
| 1 | Duet | Unlimited | Two close orbiting cores | A wider, reversed pair |
| 2 | Loop | 12 | A ring returns on contact with scenery or after 0.7 seconds | Earlier turn and faster return |
| 3 | Vault | 8 | An arcing sun | A higher arc with one rebound |
| 4 | Chorus | 24 | Three horizontal notes | Three vertical notes |
| 5 | Needle | 10 | A single focus point | A pair of offset points |
| 6 | Nexus | 16 | A line that activates your own live orb on contact | Launch an orb, then use primary for the combo |
| 7 | Bloom | 10 | A crystal splits into three fragments | Five fragments in a wider pattern |
| 8 | Wisp | 12 | A light that follows your gaze | Slower flight with a tighter turn |
| 9 | Crown | 1 | A six-pulse halo | Four wider pulses, also costs one |

## How the conversion fits into the game

The replicated `CircuitMode` selects catalog `circuit` version 1.0.0. Server login checks the base catalog and selected kit. The fingerprint includes the tuning of both actions. The ordinary Deathmatch lifecycle handles warmup, bot play, results and rematches. The pack reuses map locations, armor and inventory controls. It has its own charge limits, artwork, action sounds and event keys. Art is included in the cooked game. Choosing Circuit does not download code.

The server steps effects at 120 Hz, independent of rendering. It reserves space before consuming charge, including for child fragments. Shared flight capacity is 64. Delayed effects expire with the owner's current life or at match end. A Nexus interaction requires an unobstructed path to that player's own orb.

## Local verification

- `Tools/TestLoadout.ps1 -Pack Circuit` and `-Pack CircuitAlt` exercise real selection and action inputs in practice on all three maps. Pickup placement uses a test-only reposition. Each run compares visible equipment, charge, cooldowns, empty attempts and the sound sequence with server events.
- `Tools/TestUnassistedMatches.ps1 -Modes CIRCUIT -Replay` recorded a bot win and rematch on each map in `Saved/Unassisted/20261216-135255-35680`. The client remained idle. `Tools/TestMatchClock.ps1 -Modes CIRCUIT` checked regulation at 60 seconds and overtime after 600 seconds in `Saved/MatchClock/20261216-135321-14500`.
- `Tools/TestCatalogAdmission.ps1 -Pack circuit` rejected the missing and stale required catalog, then accepted a stale unrelated kit and a matching installation. See `Saved/CatalogAdmission/20261216-135612-39260`.
- `Tools/PreviewActions.ps1 -Circuit` records the nine models with the Unreal stereo mix in an offline render. This checks presentation separately from network play.

### Recorded results

- Foundry, Pump House and Spillway each produced 95 primary uses and 50 in the alternate-action test, including two Nexus combinations and a final single-charge primary. Across the six sessions all 435 activations matched the sound and event sequence. Checks covered 48 pickups, 54 cooldown refusals, 48 empty returns, 54 returning rings, 12 rebounds, 45 fragment splits and 30 halo pulses. See `Saved/Loadout/20261216-135810-41996` and `20261216-135744-42044`.
- `Tools/TestGear.ps1 -Circuit -LateJoin -ActionAudio` checked all nine on the owner and observer. A third client joined while Wisp was active and saw Crown, the reset to Duet and Vault after the player collected a fresh pickup. The second run used 60 ms simulated lag, 20 ms variation and 2% packet loss with the same visual checks. The exact audio counts apply to the clean run. See `Saved/Gear/02b902ae75fa4f94b8a56faa547bedff` and `bcd5090beee34fe88dd8e94766549730`.
- The 18-test suite passed, including action math, capacity limits, 54 distinct sounds, admissible catalog fingerprints and the base item regression checks. The menu test activated Circuit through Mods and returned to the base Pulse model and sound in the same process. See `Saved/LobbyTest/20261216-135903-5920-Units`, `20261216-135838-22072-Catalog` and `20261216-135848-32936-ActionJourney`.

### Follow-up checks

- The final single charge now shows **PRIMARY ONLY** for keys 2–8. Repeated alternate inputs cannot play a false cue or delay primary. Both loadout routes passed on all three maps under `Saved/Loadout/20261216-140531-14536` and `20261216-140556-49244`. This includes 24 attempts with one charge remaining.
- Server and client cooldowns reset with inventory life. The server test inserted a pending cooldown before death. The new life restored Duet and a fresh pickup worked on every client. See `Saved/Gear/3d3d03f9f63740d99ef9413f31369812`.
- Wisp now follows a bot's visible target and retains its heading without guidance. The unit test checks mirrored directions. F4 retained the Circuit catalog and Duet on Pump House. See `Saved/LobbyTest/20261216-140621-50460-Units` and `20261216-140922-41268-Catalog`.

[CircuitFix](ShippingMatrix.md#circuitfix) passed the two-installation Foundry Docker run. The host launcher uses the staged server's capabilities, so older releases keep their original menu options. See [the desktop build](PlayerBuild.md) for local controls and rollback.

### Watching a frag

During the 1.2-second Deathmatch respawn, the server identifies the opponent who scored. If that player is alive, the eliminated player sees their first-person model with the viewer's field of view and camera settings. The camera returns on respawn, departure of the target, menu entry or match end. Team modes retain their separate spectator rules. Solo opponents represented by a score snapshot have no player camera.

Three editor clients verified the opponent, camera position, field of view, public Loop model and absence of private charges. The scoring event came from player 257. The eliminated owner returned to Duet and picked up Vault. The death in this test was requested by the server fixture. It did not depend on an input hit. Clean results are in `Saved/Gear/9070344ac3ed412888ff38d2b5a6ec11`, with 60 ms delay, 20 ms variance and 2% loss in `d045eaf4356141ec8fc346481f6be750`. The base team regression passed under `4d1dcabdb1104e86ab5f13683fddbf79`.

A [rendered three-player run](ContestantFalls.md) checked the HUD banner and the simulated fall. Human balance and cross-PC play remain open. The CircuitFix build predates this camera change.
