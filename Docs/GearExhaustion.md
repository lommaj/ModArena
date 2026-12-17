# Network gear exhaustion

The active item stays in your inventory after using its final charge. You can still select it with a number key or scroll to it. Trying to use an empty item sends you back to Pulse in the [base game](EquipmentCatalog.md) or Duet in [Circuit](Circuit.md). That attempt does not use the starter. A Circuit alternate on keys 2–8 needs two charges. With just one left, the primary still works.

## What the test plays

`TestGear.ps1 -Exhaustion` runs a dedicated editor server and two hidden editor clients on loopback. They use separate user directories, the normal Pump House pickups and the normal action cooldowns. The server repositions the owner on a pickup, then moves them away so the item cannot refill during the trial. The owner uses bound number keys and wheel input for selection and sends the ordinary action RPC for each use. A server fixture requests one elimination per row. The game performs the respawn.

On each finite item the owner drains the reserve, tries one more action, scrolls back to the spent item, returns to the starter and directly selects the spent item again before death. Infinite items use three actions each. Circuit tests Crown twice, once early and once after the stock 35-second refill, because each Crown pickup pays for just one use.

| Base item | Charge | Accepted uses | Circuit item | Charge | Accepted uses |
| --- | ---: | ---: | --- | ---: | ---: |
| Pulse | Unlimited | 3 | Duet | Unlimited | 3 |
| Tide | 12 | 12 | Loop | 12 | 7 |
| Nova | 52 | 52 | Vault | 8 | 5 |
| Flux | Unlimited | 3 | Chorus | 24 | 13 |
| Comet | 8 | 8 | Needle | 10 | 6 |
| Vortex | 10 | 10 | Nexus | 16 | 9 |
| Arc | 80 | 80 | Bloom | 10 | 6 |
| Prism | 7 | 7 | Wisp | 12 | 7 |
| Eclipse | 2 | 2 | Crown | 1 | 2 across two lives |

The owner checks local and replicated selection, reserve, first-person model and right-hand attachment. The observer checks the public held model and verifies that the other player's inventory remains private. `reserve=-2` in the observer log marks that privacy check. Both clients verify cleanup on death and the starter on respawn. Every checkpoint waits for both peers. An invalid selection request acknowledges the checkpoint without changing equipment.

The verifier compares the server's ordered pickup, use, damage, death and spawn events with an independent action plan. It matches action ID, owner ID, variation and local or remote source on each client's sound cue. These checks use silent headless processes, so they verify cue generation and delivery only. They do not assess audible mixing, rendered appearance, pointer timing or packet loss.

## December 16 results

Both runs used editor module SHA-256 `8A3C36F3404C3D059A401E1B834917064D712E125441E23EFE074F0E58070605`.

| Run under Saved/Gear | Checks per peer | Uses and cues per client | Empty returns | Alternate refusals at one charge | Respawns |
| --- | ---: | ---: | ---: | ---: | ---: |
| Base TDM `984c266b65204ef99facf8aeac5dd899` | 256 | 177 | 7 | 0 | 9 |
| Circuit DM `b96aadf2a7a642b68720d57962aa9433` | 158 | 58 | 9 | 7 | 10 |

## Reproduce

Use PowerShell 7.4 or later from the project root with a current editor build. Each run has its own five-minute timeout. Exact cue checks require a clean two-client connection.

```powershell
.\Tools\TestGear.ps1 -Exhaustion
.\Tools\TestGear.ps1 -Exhaustion -Circuit
```

Replay the local evidence without launching the game.

```powershell
.\Tools\ConfirmGearExhaustion.ps1 -Directory Saved\Gear\984c266b65204ef99facf8aeac5dd899
.\Tools\ConfirmGearExhaustion.ps1 -Directory Saved\Gear\b96aadf2a7a642b68720d57962aa9433 -Circuit
```
