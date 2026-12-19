## Priority

P0 — Immediate multiplayer hit-registration blocker.

## Player experience

Hitscan weapons (Carbine, Shotgun, Machine Gun, Railgun, Sniper) register where the player aims at realistic internet latencies (60–150 ms) without forcing players to lead hitscan shots, and shooting human opponents resolves true headshots and bone-accurate limb cuts just like bots.

## Behavior

Maintain a bounded ~250 ms server-side history ring buffer of runner transforms/capsules (and skeletal bone poses where needed) keyed by server time. When validating an authoritative hitscan shot in `AArenaMode::Pulse` / `ArenaCorePlay`, rewind eligible opponents by the shooter's clamped half-RTT (capped to prevent abuse). Add a dedicated `WeaponTrace` collision channel configured against human runner SkeletalMesh PhysicsAssets while retaining the capsule solely for movement collision.

## Acceptance checks

Run two-client tests at 100 ms simulated RTT with strafing targets at 820 cm/s. Verify hitscan shots on the visible target connect reliably, high-latency rewind caps cleanly at 250 ms, wall geometry always blocks rewound hits, and human opponents register distinct headshots and bone-accurate limb dismemberment.
