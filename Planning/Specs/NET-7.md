## Priority

P0 — Multiplayer bandwidth and projectile smoothness.

## Player experience

Rockets, grenades, plasma orbs and Unreal Shooter projectiles glide smoothly at uncapped frame rates without snapshot stepping, even in busy matches with many players and bots.

## Behavior

Because `ArenaCorePlay` already advances projectiles on a deterministic 120 Hz step, broadcast projectile creation once with `(Origin, Velocity, Gravity, Kind, OwnerLife, ServerTime)` so clients simulate visual flight smoothly between authoritative impact/field events instead of replicating per-tick `OrbPositions` arrays. Convert dynamic replicated arrays on `AArenaState` (`Snapshot`, announcements, active orbs) to `FFastArraySerializer` for efficient delta replication.

## Acceptance checks

Compare network bandwidth and projectile smoothness on a busy 8-contestant match under simulated jitter and packet loss. Verify identical bounce counts, detonation positions and splash damage between host and clients, with clean teardown on owner death, respawn or round reset.
