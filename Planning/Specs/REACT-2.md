## Scope

Living impact data · ArenaFall.cpp, replicated wound sample and ArenaAnimInstance.cpp. #323 owns standing hit refinement. Coordinate sample layout with #336 before editing shared fields. Preserve damage regions and the fatal-contact format. Keep capsule-only fallback explicit.

**Requires** #323, #336.

## Verification

- [ ] With the same pose, style, direction and damage, strike upper arm, forearm, hand, thigh, calf and foot on both sides. Log the source bone, local anchor, reconstructed chain and first joint affected. All 12 available segments must round-trip correctly on authority and replay. The old six-region reconstruction must fail the segment test.
- [ ] Reverse the lateral component and verify the signed initial response reverses. For equal-strength proximal and distal contacts require different shoulder-to-elbow or hip-to-knee response ratios. Test a missing bone, a capsule contact and a stale sample. No invalid index, fabricated precise hit, root change or gameplay impulse.
- [ ] Add coverage in ModArena.Reaction and replay a mixed burst over both host types. Report payload size and truncation, and keep the bounded history. #307 owns the full rewind matrix.

Record the build, test conditions and measured results before closure. Keep clips and raw captures local.
