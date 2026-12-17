# Action effects in a shared match

The host resolves an action once. A presentation event carries its original style, start, finish, contact normal and alternate flag. Changing equipment while an effect is in flight doesn't change the effect. Clients don't trace the level or award any points when receiving it.

Ordinary actions show short warm glints. Each Tide or Fold lane moves independently. A surface hit adds a small group of fragments after 38–85 ms, timed to the glint's arrival. A miss has a zero normal and leaves no fragments. Contact actions sweep near the hand. Chime and Veil support actions leave wisps at the destination. Traveling items retain their existing flight snapshots. Prism and the instant modes show a fixed bright core between the two endpoints. Reduced effects omit the outer layer. Arc draws short linked segments.

## Network delivery

The earlier instant-mode effect lived on the game mode. A dedicated server has no viewport and clients don't own that object. Both rival and player actions now use the replicated gear pool.

The first two-client delay test also exposed missing contacts. Five Tide lanes left the host, but each client received only two. Only two of the three simultaneous Chorus contacts arrived. This happened with no simulated loss. A single multicast for every contact exceeded the per-update RPC allowance.

The host now sends at most 16 contacts in one unreliable batch per tick. The queue holds at most 48 pending contacts. A full queue drops additional visual events. Results and setup cancel queued events. Solo and listen-host players see immediate feedback and ignore the network replay. The dedicated host allocates no presentation meshes. Clients reuse up to 96 collision-free components. These limits bound the cosmetic cost independently of the gameplay events. Real packet loss can still omit an effect. Use a matching client and server because the RPC layout changed.

### Simultaneous sounds and contacts

The separate sound queue accepts up to 16 cues per tick, matching the mixer voice budget. Each record carries the original action, source, position and alternate flag. Audio and visual queues have independent limits. A long fan can't displace the sound of another action. The host discards excess sounds instead of playing them a tick later.

The saturation fixture submits 52 cosmetic paths at once, each with a different origin and distance, plus eight synthetic sound sources. Only 48 paths fit. The test requires four capacity drops, three batches of 16 in order, eight distinct source receipts per client and an empty pool afterward. It then runs the ordinary nine-item sequence in the same match. The synthetic events never consume inventory or appear as scored actions. Network logs check sound generation before the device mixer. The isolated mixer check measures actual game audio separately.

## Automated checks

Run the following with a current editor module from the project root. Keep the local sessions sequential because they share a port.

```powershell
.\Tools\TestLobby.ps1 -Case Units
.\Tools\TestLobby.ps1 -Case SaltInventory
.\Tools\TestUnassistedMatches.ps1 -Modes INSTAGIB -PulseProof
.\Tools\TestLobby.ps1 -Case ActionMixer
.\Tools\TestGear.ps1 -PulseBurst
.\Tools\TestGear.ps1 -PulseBurst -PulseDelay
.\Tools\TestGear.ps1 -Circuit -PulseDelay
.\Tools\TestLocalSession.ps1 -Mode INSTAGIB -Stats -PulseProof
.\Tools\TestLocalSession.ps1 -Mode INSTAGIB -Stats -RenderPulse -PulseDelay
.\Tools\TestLocalSession.ps1 -Mode INSTAFREEZE -Stats -RenderPulse -PulseDelay
.\Tools\TestLocalSession.ps1 -Mode FREEZE -Stats -PulseDelay
```

The pool test advances registered components at 30, 60, 144, 360 and 480 Hz, forces a 250 ms hitch and injects 400 overlapping marks. It checks movement, fixed span, expiry, overflow and cancellation. Only the test supplies those time steps. Gameplay stays uncapped.

The network tests compare all six start and finish coordinates against the host within 0.061 cm per axis, including quantization and log rounding. Delay requests 60 ms with 15 ms variance and zero intentional loss. The D3D12 checks measure registered, visible geometry in running clients. They don't assess pixel contrast, real network loss or player preference.

## Verified editor runs on 16 December 2026

All rows below used module `0CAC417DD9576D6C521471735AA0179BD55C89B8CB2EA5DDADB9DB5701B17DA8`. The project network version is 1.0.5.

| Check | Saved run | Result |
| --- | --- | --- |
| Units | LobbyTest/20261216-214646-14696-Units | All 39 tests passed, including the pulse pool and audio queue |
| Salt Run | LobbyTest/20261216-214659-22556-SaltInventory | Nine purchases, 18 actions, 22 surface cues, both open sweeps and a return to the base kit |
| Stereo mixer | LobbyTest/20261216-214715-47916-ActionMixer | 15 windows, 10 distinct cues, both channels active, silence when muted, 48 kHz |
| Rival actions | Unassisted/20261216-214722-32032 | Three ordinary instant-mode bot victories. Each final action reached presentation and was retired at results |
| Base burst | Gear/3cfefb495d384a78831bc502374eb9ff | Both clients received 59 paths including the 48 admitted synthetic events and all five Tide lanes |
| Delayed base burst | Gear/5813764321ab45d4a7e1a624cb750eff | Same ordered events, four intentional overflow drops, peak pool 48 |
| Delayed Circuit | Gear/d8a3ab2b8d2d49a3b1cf42b1cc4ca3b4 | Ten contacts per client including all three Chorus contacts. No beams, peak pool 30 |
| Instagib | PulseDelivery/20261216-214755-26364-INSTAGIB | Clean owner and observer, two simultaneous paths, 20 ordered server events |
| Instagib | PulseDelivery/20261216-214646-36308-INSTAGIB | Delayed D3D12 clients, two cores for reduced effects and two cores plus two outer layers for full effects |
| InstaFreeze | PulseDelivery/20261216-214709-14196-INSTAFREEZE | Delayed D3D12 clients, one core for the owner and two layers for both observers, followed by thaw and team victory |
| Freeze | PulseDelivery/20261216-214734-48984-FREEZE | Three delayed clients, one moving mark on reduced and three on full, no fixed beam |

In both base runs the eight synthetic sound sources arrived once each on both clients. Each equipment run then passed the nine normal actions, nine cooldown refusals, source-specific sound checks and equipment restoration after death. Maximum coordinate deviation on both clients was 0.05 cm in all three runs.

## Simulated packet loss

On December 16, editor build `8A3C36F3` ran two fresh two-client rooms. Each requested 5% loss and 60 ms lag with 15 ms variance. All three processes in each room logged outbound packet drops during play. These counts include traffic unrelated to action cues.

| Run under Saved/Gear | Dropped packets, server / owner / observer | Delivered paths, owner / observer | Delivered sounds, owner / observer |
| --- | --- | --- | --- |
| Base with simultaneous actions, `b1cd7ca4c1a84e63acb43097d2e89121` | 92 / 73 / 70 | 59 / 43 of 59 | 17 / 17 of 17 |
| Circuit, `6daf7dbd38d2435aa6830f2e18bb1e05` | 98 / 90 / 60 | 10 / 9 of 10 | 8 / 9 of 9 |

The base observer missed one batch of 16 visual paths. In Circuit the observer missed one path and the owner missed the Nexus sound. The logs cannot associate these omissions with individual dropped packets. All received paths agreed with the host within 0.05 cm per coordinate. Both rooms preserved pickup ownership, cooldown refusals, inventory changes, death and respawn.

Run `Tools/TestGear.ps1 -PulseBurst -PulseLoss` and `Tools/TestGear.ps1 -Circuit -PulseLoss` for these conditions. The opt-in audit permits whole missing batches on the unreliable cosmetic streams. It rejects partial batches, duplicate or incorrect deliveries, changed endpoints and incorrect owner routing. The regular checks still require all expected cues. Each run writes `delivery.json` alongside the ordinary gear report.
