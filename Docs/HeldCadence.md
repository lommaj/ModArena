# Sustained input across frame rates

## What changed

A held action used to begin a fresh delay on the first frame after its cooldown ended. The fraction of a frame between the deadline and that sample was lost on every use. Over a 5.5-second hold the difference reached 13 actions for Arc between 30 and 480 Hz.

A continuous press now keeps the leftover fraction of a game tick, bounded by one 30 Hz frame and half the current period. Releasing the button, changing slots or input type, respawning, or skipping an input frame interrupts the hold. A long hitch discards the leftover fraction. There is at most one request per frame. The server uses its own clock, checks the cooldown and charge and preserves the schedule for closely spaced requests. Its ten-millisecond input tolerance no longer compounds across a sequence.

This is an input timing change for 1.0.3. No frame limiter, movement setting, global time step, user graphics setting or catalog delay changed.

## Measurements

The local practice fixture acquires Nova and Arc through world pickups. It holds the primary input on Pulse and Arc for 5.5 seconds each, and on Nova for four seconds to stay within its 52 charges. Each test releases the button for a second and holds it again for half a second. The audit compares authoritative events with the owner's sound registrations and remaining charges. These are simulation steps. They do not claim a particular rendering rate on a GPU.

| Simulation Hz | Pulse before → after | Arc before → after | Nova before → after | Half-second restart after fix, Pulse / Arc / Nova |
| ---: | ---: | ---: | ---: | ---: |
| 30 | 33 → 37 | 55 → 69 | 40 → 42 | 4 / 6 / 5 |
| 60 | 33 → 37 | 66 → 69 | 40 → 42 | 4 / 7 / 6 |
| 144 | 36 → 37 | 66 → 69 | 42 → 43 | 4 / 7 / 6 |
| 480 | 37 → 37 | 68 → 69 | 42 → 43 | 4 / 7 / 6 |

The full-hold spread fell to zero for Pulse and Arc and one for Nova. At the release boundary the final accepted input can differ by one event. The worst accumulated drift across held actions fell from 1,080 ms to 34 ms. The idle pause did not produce an initial catch-up burst. A separate regression for the server idle reset uses a one-microsecond floating point tolerance. The original exactness check failed on the rounding of 5.07 seconds.

## Reproduce on a built editor module

```powershell
.\Tools\TestHeldCadence.ps1 -ReviewRun 20261216-191422-46368 -Measure
.\Tools\TestHeldCadence.ps1 -ReviewRun 20261216-191617-16192
.\Tools\TestHeldCadence.ps1
.\Tools\TestLobby.ps1 -Case Units
.\Tools\TestLoadoutRates.ps1
.\Tools\TestGear.ps1 -ActionAudio
.\Tools\TestGear.ps1 -Circuit -Delayed
.\Tools\TestEffectRates.ps1
```

Replays use the saved streams and logs without launching Unreal. Only `-Measure` accepts a valid off-pace baseline. The first two commands use December 16 runs stored under `Saved/HeldCadence`. The cooldown fixture in `TestLoadoutRates` uses individual taps. At 30 Hz an extra blank frame was enough to put a planned retry outside the shortest cooldowns. That test now retries on the next input frame when necessary. It still requires refusal in all nine slots, and verifies the actual simulation interval.

The 32 tests in `Saved/LobbyTest/20261216-191724-33960-Units` covered release, hitch, life, slot, alternate changes and repeated requests at the server's earliest permitted time. In separate loopback tests, `Saved/Gear/09b33f3184694cde959f0417f634af54` verified base actions and cues on an owner and an observer. `Saved/Gear/79a1e79a019942f7ab518afd899c6ef2` verified Circuit with packet simulation. Both passed the server's duplicate-request check and the two client views. These tests exercise dedicated multiplayer separately from the standalone rate comparison. They do not establish perfect delivery of held inputs during packet loss.

The final inventory suite and independent replay in `Saved/LoadoutRates/20261216-191943-27620` passed all 12 games on Pump House. Each of the four step rates recorded 175 base uses, 95 Circuit primary uses and 50 uses in the alternate-action scenario, including its primary fallbacks. Across the 1,280 actions the model selection, owner cue, charge checks and accepted action order agreed within each scenario. All 108 deliberate early retries were refused. `Saved/EffectRates/20261216-191907-32512` also retained the 28-event order, two scores and two respawns across all four rates.
