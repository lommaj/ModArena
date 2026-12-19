## Priority

P0 — Immediate multiplayer combat feel blocker.

## Player experience

Clicking to fire a high-cooldown weapon like the Railgun or Rocket Launcher never silently vanishes under packet loss, and firing your own weapon produces instant gunshot audio and visual feedback instead of waiting a full round-trip from the server.

## Behavior

Upgrade discrete fire delivery (`AArenaRunner::ServerPulse`) from `Unreliable` to rate-limited `Reliable` (or redundant input-sequenced RPCs) while keeping strict server-side cadence and anti-spam guards. On the owning client, trigger local weapon audio and muzzle/tracer cues immediately upon local cadence acceptance, and suppress the duplicate owner echo when `UArenaGearPool::HearActions` / `ShowPulses` multicasts return from the host.

## Acceptance checks

Test under 5% simulated packet loss and 80 ms RTT across Carbine, Shotgun, Rocket Launcher, Railgun and Unreal Shooter alternate fire. Confirm zero dropped discrete clicks, zero duplicate local gunshot audio, identical server-authoritative cooldown enforcement and passing existing gear/cadence proofs.
