# Equipment catalogs

## What players can use

In a paired review build or the current editor build, open **Mods** from setup, activate a mode and start a match. Leave through Escape, return to Mods and deactivate the mode to get the base inventory back. A slot number only has meaning in its own catalog.

| Game | ID | Selection |
| --- | --- | --- |
| Deathmatch, team deathmatch, capture the flag | arena | Pulse, Tide, Nova, Flux, Comet, Vortex, Arc, Prism, Eclipse |
| Instagib | beam | Lance |
| Freeze | freeze | Rime |
| Instafreeze | instafreeze | Glacier |
| [Salt Run](SaltRun.md) | salt | Spark, Wave, Prism, Skip, Reach, Fold, Chime, Knot, Veil |
| Surge | surge | Surge |
| Relay | relay | Courier with Swift, Warden with Bastion, Mender, Anchor, Kite and Weaver |
| [Circuit](Circuit.md) | circuit | Duet, Loop, Vault, Chorus, Needle, Nexus, Bloom, Wisp, Crown |

[Salt Run 1.3.0](SaltRun.md) adds six choices, side restrictions, utility actions and live equipment transfers. In **Salt Run 1.1.0**, the shop opens for 20 seconds. Start with four credits. Use **1** for Spark (free), **2** for Wave (two credits), **3** for Prism (four credits) or **4** for 25 armor (two credits). Armor absorbs damage before health. Use up the existing pool before buying another. The shop shows the balance after each trade and explains unavailable choices.

Survive to keep your kit and remaining armor when sides change. Elimination removes both. Players receive four credits for a win or two for a loss, up to ten. A kit bought this round can be exchanged at its purchase price. A carried kit has no refund value. Keeping it is free and replacing it costs the full new price. Returning to the lobby resets both sides. **RelayRooms** and older packages run Salt 1.0.0, which starts every round with Spark and only carries credits.

The current source contains eight compiled catalogs. EchoRooms includes the first seven. Activating a mode selects the catalog for play and presentation. It does not install arbitrary assets. Broader inventories, downloadable catalogs, package trust and rollback for content packs remain open.

## Action sounds

The server announces one sound when it accepts an action. The event carries the original slot, source player, location and variation. Switching items before the event arrives cannot change the sound. Pellet contacts, delayed impacts, empty attempts and cooldown refusals do not retrigger it. Other game feedback, such as hit confirmation, is independent.

The owner hears a centered cue. Other players and bots are positioned in stereo with distance falloff from 250 to 4,000 Unreal units. The listener's volume and mute settings apply. The shared limit is 16 voices, favoring louder sounds. These events use unreliable delivery so a dropped packet may omit a sound without changing gameplay.

The eight catalogs use 37 action IDs, each with two original 24 kHz mono variations. The mode selects which variations are available. Lance and Glacier use the heavy variation in play. The game generates and caches each clip locally on first use. The dedicated server does not generate audio.

### Verification on December 16

- `Tools/TestLobby.ps1 -Case ActionAudio` checked 74 distinct clips across 2,701 pairs in `Saved/LobbyTest/20261216-153812-24516-ActionAudio`. The earlier CircuitFix run checked 54 unique clips for duration, levels, fades, cache stability and similarity across 1,431 pairs. The largest measured correlation was 0.3568 rounded up. The seven-catalog EchoRooms build checked 36 clips and 630 pairs.
- `-Case ActionMixer` tested 15 windows in Unreal's offline stereo mix. It checked both directions, distance, centered playback, half volume, mute and 10 distinct sounds. The recorded mix had 719,872 frames at 48 kHz. Fixed timing is limited to review runs.
- `Tools/TestLoadout.ps1` matched 875 owner cues to 875 accepted actions in order on five maps. See `Saved/Loadout/20261216-133544-40008`.
- `Tools/TestGear.ps1 -ActionAudio -Port 17884` verified nine accepted actions, nine cooldown refusals, nine owner cues and nine observer cues on loopback. See `Saved/Gear/75a571695d0747a788d8f133dad9783b`. The network check verifies the events independently of the mixer check.
- `Tools/TestLobby.ps1 -Case ActionJourney` checked all three Salt purchases or starter choices, the first two Relay roles, Lance, Rime, Glacier, Surge and the return to Pulse in one session. See `Saved/LobbyTest/20261216-133540-34068-ActionJourney`.
- `Tools/PreviewActions.ps1` records the nine base items and game mix for local review. Listening on real hardware and human balance review remain open.

## First-person framing

The camera normally maintains the vertical field of view. Fitting models for a fixed horizontal field of view instead made them too large at 4:3 and too small on very wide displays. The adjusted fit preserves screen height at and above 16:9. It reserves a little more turning room at narrower widths and handles an explicit horizontal camera override separately. It leaves movement, collision, frame timing and the player's selected field of view untouched.

Run `Tools/TestGearProjection.ps1` against the rebuilt editor. It samples the live model mount in practice with full motion at 60 Hz and reduced motion at 144 Hz. At each rate it captures rest, sprint, strafe with feedback, airborne rise and fall, and landing. Each of the 37 entries uses its highest-detail geometry. Three camera settings (80°, 106°, 125°) and four aspect ratios give 5,328 cases. The check measures the orbiting core, near clip plane, clearance around the reticle, the right edge, visible bounds and share of mesh vertices in frame. Models can extend through the bottom edge.

| Resolution | Minimum visible vertices before | After | Failed shell checks before | After |
| --- | ---: | ---: | ---: | ---: |
| 1440 × 1080 | 18.1% | 84.9% | 1,245 | 0 |
| 1920 × 1080 | 60.4% | 63.3% | 0 | 0 |
| 3440 × 1440 | 98.2% | 63.3% | 0 | 0 |
| 5120 × 1440 | 100% | 63.3% | 0 | 0 |

The old 32:9 model was so small that its core sat too close to the center in all 36 poses and FOV combinations. The revised core passed every case. Reports under `Saved/GearProjection` are `20261216-155652-32592` and `20261216-160352-4512`. The test uses a single sampled mount with each model, so lighting, wall occlusion and player review remain separate. This correction postdates the RelaySix package. `Tools/PreviewLoadout.ps1 -Aspect 4x3` rendered all nine base items at 1440 × 1080 and encoded the local nine-second review at 1120 × 840. The other aspect presets are `16x9` and `32x9`.

`Tools/TestGearProjection.ps1 -AllRates` tests both motion settings at simulated update rates of 30, 60, 144 and 1,000 Hz. In `20261216-160245-19096` Kite entered the conservative reticle clearance area during the 30 Hz strafe with full motion in nine combinations. Moving the mount 0.6 cm to the right after the 4:3 preview resolved those cases. The extended run `20261216-160332-2240` passed 21,312 cases. Minimum depth was 13.97 cm. The test varies the animation step independently of rendering throughput.

## Opponent models

The base nine and nine Salt Run choices use the same Blender shell in the first-person and opponent views. RelayRooms adds five more Blender shells across Beam, Freeze, Instafreeze, Surge and Relay. Glacier shares the Lance shell. Relay 1.2.0 adds four distinct silhouettes to Swift and Bastion. The 21 unit tests in `Saved/LobbyTest/20261216-153800-23336-Units` cover the expanded catalog. Four Relay admission cases passed in `Saved/CatalogAdmission/20261216-153824-5640`. The previous GearRooms package predates these five shells. See [Relay](Relay.md) for role selection, E support, secondary actions and counters. Base pickups also use their full shell around a ring and crystal. A new selection removes both pieces of the old world model. Only the server's confirmed selection is visible on another player. The client's predicted choice stays local. Picking an item up hides its shell and center together without changing the pickup radius.

Use `.\Tools\PreviewWear.ps1` to capture a twelve-second local review in Pump House and Saltworks. It follows an animated Rook wearing each selection on an isolated rig. This is staged footage. The network test below checks the replicated selection and the actual components on two clients. Movement under network delay, freeze poses and rapid spectator target changes still need rendered coverage.

### Freeze and thaw

Rime and the instant variant's Lance mesh stay attached to the contestant's right hand while frozen. Only the frozen player's camera model and its light disappear. The nine ice pieces are visible to everyone. They hide again after rescue. The normal two-second thaw restores the owner's view. At results, the hand models clear. A new match creates fresh ones.

The three clients in `Tools/TestFreezeGear.ps1` represent the frozen player, a rescuer and an opponent. The fixture arranges their positions and the contacts. The game decides thaw progress, scoring, results and session travel. The server and all three clients must agree at eight checkpoints in each mode. The checks cover socket alignment, ownership, collision, duplicate attachments, visibility, old components after travel and a fresh ready vote.

| Run under Saved/FreezeGear | Configuration |
| --- | --- |
| `20261216-163631-50316` | Headless Freeze and InstaFreeze |
| `20261216-163846-41724` | Both modes with 60 ms simulated lag, 20 ms variation and 2% packet loss |
| `20261216-164038-33192` | Both modes with three offscreen D3D12 clients requesting 960 × 540 |

The initial run `20261216-163447-13636` checked the camera as soon as the roster arrived and failed in the second lobby. The repeated InstaFreeze run recorded a temporary spectator camera on all three clients. Each acquired the correct contestant and held it for 200 ms within 250 ms of the first sample. The test now waits for stable possession before voting, fails immediately on a different contestant and times out after three seconds. It never sets the camera. The checks verify rendered components and state. Visual clipping during fast movement still needs review.

### Tracking an animated hand

In the second match, the optional `-Motion` check sends movement, jump and mouse input to the blue contestant. Two stationary remote players observe the moving Rook. All three clients compare the equipped mesh with the hand socket and the initial mount offset through idle, forward travel, lateral travel, ascent, descent, landing and a turn. The camera owner has a hidden fixed-pose mesh. Remote clients must measure changes in the animated hand relative to the rig. Headless checks force bone updates. These offscreen D3D12 runs used the normal animation settings.

| Run under Saved/FreezeGear | Mode | Frames per client | Remote hand travel from first pose | Maximum measured alignment error |
| --- | --- | ---: | --- | --- |
| `20261216-165437-41348` | Freeze | 273 | 60.91 and 60.92 cm | 0 cm and 0° at logged precision |
| `20261216-165555-11276` | InstaFreeze | 273 | 60.59 cm on both clients | 0 cm and 0° at logged precision |

Replay either report using `Tools/TestFreezeGear.ps1 -Motion -Render -Modes FREEZE -ReviewRun 20261216-165437-41348` or the corresponding InstaFreeze mode and run ID. The earlier accidental duplicate without motion, `20261216-164711-34192`, was stopped before the match and is excluded.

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

## Effect timing

Run `Tools/TestEffectRates.ps1` in the editor build, or replay `-ReviewRun 20261216-183231-37068` on the test machine. The test acquires Vortex, switches to Nova in flight and exercises Eclipse across two natural respawns. All four sessions produced the same 28 ordered event types and two points. Three distinct launch sound cues were registered and the spent effect components retired.

| Simulation ticks per second | Vortex delay in ms | Nova delay in ms | Eclipse pulses |
| ---: | ---: | ---: | ---: |
| 30 | 500 | 0 | 6 |
| 60 | 500 | 0 | 6 |
| 144 | 507 | 0 | 6 |
| 480 | 506 | 0 | 6 |

The rates apply only to the standalone test. The normal renderer stays uncapped. This verifies simulated contacts, component registration and scoring. Pixel appearance, sound playback, client prediction and transmission delays need separate observations.

See [held inputs and cooldowns](HeldCadence.md) for the 1.0.3 timing fix, before and after counts, server checks and the complete base and Circuit input comparison across four simulation rates.
