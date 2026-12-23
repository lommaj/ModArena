## Scope

Upper-body fall control · ArenaFallControl.cpp after the support changes in #318. Work in parent-relative physical space. A surface probe is a candidate. Use collision data to verify support.

**Requires** #318.

## Verification

- [ ] Mirror left and right falls into a reachable wall and onto a floor. Compare the same approach with the hand drive disabled, a wall outside anatomical reach and an absent arm. Keep geometry, seed and velocity fixed within each pair.
- [ ] For reachable cases log hand or forearm collider contact, surface normal, normal impulse, contact duration, tangential slip and torso normal speed. In a controlled brace require positive resisting impulse across at least three 60 Hz ticks and at least 10% lower incoming torso speed 100 ms after first contact than the paired control. Use an approach with measurable incoming speed and no other prior torso collision.
- [ ] Unreachable or missing-arm cases must report zero false plants. Break contact when out of reach or support fails. No wrist remains pinned after control release. Show the catch and failure at normal speed from the side and shooter view.

Record the build, test conditions and measured results before closure. Keep clips and raw captures local.
