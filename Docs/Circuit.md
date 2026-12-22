# Unreal Shooter

Unreal Shooter is an optional Deathmatch conversion with nine original weapons. Each has a different secondary fire mode. No external game content or code is required.

## Start a match

In **ModArena Demo**, press **M**, select **Unreal Shooter**, then press **Enter** to play now. Choose **Customize match** to set the map, frag limit and clock. Free practice keeps the Unreal Shooter weapons. Use **F4** to cycle Pump House, Spillway and Foundry. Return to setup and select **Mods → Restore base game** to switch back.

Start with Duet. Walk over a colored pickup to claim it. Use the number row to select an owned weapon. Left mouse fires a primary shot and right mouse uses alternate fire. **Q** selects the previous weapon when the offhand grapple is disabled. Primary fire costs one charge except for Duet. Trying to fire an empty weapon returns you to Duet. Pickups respawn after 12 seconds, or 35 seconds for Crown.

Use `CIRCUIT` for existing server commands. The table lists normal damage before armor or powerups. The last column gives the charge cost per alternate activation, including every projectile it produces.

| Key | Weapon | Ammo | Primary | Alternate | Cost |
| --- | --- | ---: | --- | --- | ---: |
| 1 | Duet | Unlimited | One shot per press, 22 body or 44 head | Hold for rapid fire with slight spread, 20 per hit | 0 |
| 2 | Loop | 24 | Disc ricochets up to five times, 45 body or 90 head | Explodes on contact, 65 direct | 2 |
| 3 | Vault | 24 | Sticky glob, 32 direct, arms a mine for 4.5 seconds on surfaces | 85 direct and five smaller sticky globs | 3 |
| 4 | Chorus | 45 | Plasma bolts, 22 each | Close-range beam, 14 every 65 ms | 1 |
| 5 | Needle | 14 | 50 body or 110 head | Hold to zoom and fire, 65 body or 130 head | 1 |
| 6 | Nexus | 24 | 45 beam damage or detonate your own orb for up to 150 within 4.8 m | Launch a slow orb, 55 direct | 2 |
| 7 | Bloom | 16 | Nine ricocheting shards, 16 each | Arcing shell, 85 direct and six shards | 2 |
| 8 | Wisp | 16 | Straight rocket, 95 direct | Three bouncing grenades, 65 direct each | 2 |
| 9 | Crown | 1 | Straight missile, 250 direct and up to 200 splash within 7.2 m | Steer a faster missile with your crosshair | 1 |

## How the conversion fits into the game

The replicated `CircuitMode` selects catalog `circuit` version 1.1.0. Server login checks the base catalog and selected kit. The fingerprint includes the timing, damage and headshot rules for both actions. The ordinary Deathmatch lifecycle handles warmup, bot play, results and rematches. The pack reuses map locations, armor and inventory controls. It has its own charge limits, artwork, action sounds and event keys. Art is included in the cooked game. Choosing Circuit does not download code.

The server steps effects at 120 Hz, independent of rendering. It reserves space before consuming charge, including for child fragments. Shared flight capacity is 64. Delayed effects expire with the owner's current life or at match end. A Nexus interaction requires an unobstructed path to that player's own orb.

## Local verification

- `ModArena.Gear.FlightCombat` fires all 18 attacks against players in a test world. It checks direct damage, headshots, the two projectile fans, child counts, projectile retirement, the Nexus combo and Vault proximity through cover. The test reads the server's replication data before transmission.
- `Tools/TestGear.ps1 -Circuit -PulseProof` starts a dedicated editor server and two clients. The owner fires primary on keys 1, 3, 5, 7 and 9 and alternate on the remaining keys. The check compares owner and observer events, attack sounds, charge consumption, model swaps and cleanup. It also checks that the Chorus shaft uses eight dual-layer segments and Needle draws two stationary ribbons.

Vault mines require a clear path to an enemy within 135 cm. They still detonate on expiry. The Nexus beam forms five expanding rings. Only hitting your own active core with that beam triggers the 480 cm combo. A core hitting a surface produces the smaller 210 cm orb blast.

### Additional checks

- `Tools/TestLoadout.ps1 -Pack Circuit` and `-Pack CircuitAlt` exercise real selection and action inputs in practice on all three maps. Pickup placement uses a test-only reposition. Each run compares visible equipment, charge, cooldowns, empty attempts and the sound sequence with server events.
- `Tools/TestUnassistedMatches.ps1 -Modes CIRCUIT -Replay` recorded a bot win and rematch on each map in `Saved/Unassisted/20261216-135255-35680`. The client remained idle. `Tools/TestMatchClock.ps1 -Modes CIRCUIT` checked regulation at 60 seconds and overtime after 600 seconds in `Saved/MatchClock/20261216-135321-14500`.
- `Tools/TestCatalogAdmission.ps1 -Pack circuit` rejected the missing and stale required catalog, then accepted a stale unrelated kit and a matching installation. See `Saved/CatalogAdmission/20261216-135612-39260`.
- `Tools/PreviewActions.ps1 -Circuit` records the nine models with the Unreal stereo mix in an offline render. This checks presentation separately from network play.

### Catalog 1.1.0 checks for [#292](https://github.com/lommaj/ModArena/issues/292)

The December 22 editor automation run passed all 45 checks, including `ModArena.Gear.FlightCombat`. That test recorded 144 damage from nine close-range Bloom shards, 195 from three direct Wisp grenades, 120 from a Nexus combo at 128 cm and zero outside its radius. A Vault mine stayed armed behind cover and detonated when the target stepped into view.

On December 22, 2026, the two-client editor loopback verified nine accepted actions, nine immediate cooldown refusals and nine sound cues per client. Both clients received all 18 visual events with a maximum coordinate difference of 0.05 cm. Both restored the starter after respawn and displayed the next Vault pickup. See `Saved/Gear/4189957784ae4fc280fb493dbf15e64f/delivery.json`. The check used NullRHI and verified component state and event delivery. Pixel-level appearance needs a rendered review.

On December 21, 2026, standalone editor practice at a fixed 60 Hz passed both input sweeps in Pump House, Foundry and Spillway. Each map recorded 166 primary and 111 alternate-session uses, including the two required Nexus combos. All 831 accepted actions matched their launch cues. The six runs checked 54 cooldown refusals, 48 empty returns, Needle zoom, one Crown per pickup and the full set of 40 sticky droplets in each alternate session.

A separate Sunlock alternate run reproduced an early expiry on airborne Vault droplets. With the longer flight budget, all 40 droplets stuck and detonated. The practice test lets any Overdrive pickup expire before measuring normal cadence. These tests use real inputs and simulated game time. Player damage, multiplayer presentation and visual approval still require separate checks.

Local evidence is in `Saved/Loadout` under `20261221-230458-29508`, `20261221-230512-37552`, `20261221-230519-24580` and `20261221-230544-36752`.

### Earlier results for catalog 1.0.0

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
