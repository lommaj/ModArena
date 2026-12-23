## Priority

P0 — The current 1.5.0 kneeling animation feels robotic and canned because it ignores shot direction, lerps to fixed coordinates with a critically-damped elevator spring, and slides across the floor when moving.

## Player experience

Getting hit in the leg visibly knocks the struck limb and hips in the actual direction of the bullet with gravity-driven weight, a fast initial give-way, an organic foot-catch arrest, and smooth momentum-conserving recovery—whether standing, strafing, running, or jumping.

## Scope & technical notes

- `Source/ModArena/ArenaReaction.cpp:529-630` — Stance 0 uses hardcoded component-space targets (`KneePoint = (-KneeSide*12, 6, Patella.Height+7)`, front foot `(KneeSide*12, 40)`) regardless of bullet travel `Direction`.
- `Source/ModArena/ArenaReaction.cpp:554, 615` — multiplies directional `Travel` and leg joint springs by `(1. - Drop)`, erasing 100% of shot directionality as the drop reaches full weight.
- `Source/ModArena/ArenaReaction.cpp:40-47, 249-255` — `Approach()` uses a critically-damped spring (`Attack=2.7 Hz`, `Hold=0.83s`, `Rise=1.8 Hz`) giving peak acceleration at `t=0`, slow asymptotic arrival, frozen dwell, and symmetric reverse lerp.
- `Source/ModArena/ArenaReaction.cpp:201-218, 251` — knee floor-skates across `38–175 cm/s` (`Jog` plays under locked `Hold`), catapults `+51 cm` upward on crossing `175 cm/s`, and hard-zeroes all weights in 1 frame when `!bGrounded`.

## Definition of Done

- [ ] Shot direction and actor velocity drive asymmetric pelvis drop, shin kick-back, torso counter-lean, and dynamic foot-catch placement (front/back/left/right leg hits look clearly distinct).
- [ ] Directional momentum is preserved throughout the stagger (no `(1 - Drop)` zeroing of ballistic response).
- [ ] Drop timing uses a gravity-weighted ballistic curve (sharp initial velocity impulse from impact + grounded impact arrest/compression + asymmetric weight-transfer rise) with zero frozen statue dwell or mirrored reverse lerp.
- [ ] Moving between `38–175 cm/s` blends smoothly into a heavy stumble/limp stride (no knee floor-skating) and crossing `175 cm/s` never catapult-pops the pelvis upward.
- [ ] Leaving the ground (jumping or stepping off a ledge) blends reaction weights out smoothly over ~100–150 ms instead of a single-frame teleport pop.
- [ ] Reaction solver remains stateless and deterministic/fast-forwardable from compact replicated `FArenaWounds.Recent` events (zero per-frame bone replication).
- [ ] Side-by-side Gore Lab and Foundry slow-motion clips show front/rear/flank leg hits while idle, walking, running, and jumping with zero popping or skating.
