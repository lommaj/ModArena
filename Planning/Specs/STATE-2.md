## Priority

P0 — Lag-compensation side effects corrupt teleports/heals/physics vectors, and a 1.5.0 regression breaks historical standing bone refinement.

## Player experience

Hitscan shots under latency accurately register against rewound enemy bodies (standing or reacting) without accidentally undoing teleports, shifting Chime heal radius to old positions, or launching dead/frozen bodies from stale locations.

## Scope & technical notes

- `Source/ModArena/ArenaMode.cpp:424` — `FArenaLagComp::FScope` currently wraps all of `AArenaMode::Pulse`, including `PlayConversionAction`, `PlayCore`, `ResolveCore`, `HurtPlayer`, `FreezeRunner`, `ReleaseFlags`, and `Award`.
- `Source/ModArena/ArenaLagComp.cpp:310-320` — `~FScope()` teleports saved pawns back to pre-rewind transforms, which can undo Veil spawn recalls (`SaltRun.cpp:517`) or resets and causes Chime heal distance (`SaltRun.cpp:499-502`) and freeze/fall directions to use rewound coordinates.
- `Source/ModArena/ArenaLagComp.cpp:245-252` — `bRefineStanding` checks `Bone.bBlockingHit` without setting `Bone.bBlockingHit = true` and `Bone.Component = Standing->GetMesh()` (unlike lines `231-233`).
- `Source/ModArena/ArenaLagComp.cpp:105-110` — `FArenaLagComp::FTrack::Sample` keeps `Older.Pose.Reacting` when interpolating into a newly reacting frame, skipping body-pose hit detection during the onset of a reaction.

## Definition of Done

- [ ] `FArenaLagComp::FScope` wraps only hitscan line/bone traces; all pawns are restored to live transforms before `HurtPlayer`, `FreezeRunner`, `TeleportTo`, `ResetRunner`, Chime heals, flag drops, or projectile spawns execute.
- [ ] `bRefineStanding` sets `Bone.bBlockingHit = true` and `Bone.Component` so historical standing bone refinement succeeds on `PhysicsAsset` hits.
- [ ] `FArenaLagComp::FTrack::Sample` propagates `Reacting` consistently when transitioning from idle/standing into an active reaction.
- [ ] Veil recall triggered during `Pulse` lands at spawn and is never snapped back by `~FScope()`.
- [ ] Projectile launches (`Vortex`, `Comet`, `Eclipse`, Relay projectiles) no longer perform pointless rewind teleports.
- [ ] `ModArena.Net.LagComp` and `TestReactionNet` pass with 100 ms simulated RTT covering standing headshots, reacting headshots, solid wall occlusion, and zero stale-position regressions.
