## Scope

Hit verification · extend existing reaction ray and rewind tests. #323 owns rewind scope, restored pawns and standing bone refinement. Exercise the new responses after those fixes. The capsule and authority over damage must remain stable.

**Requires** #306, #323.

## Verification

- [ ] At rest, recoil onset, peak guard, loaded buckle, deep catch, rise and recovery, shoot visible head, torso and limb samples plus exposed empty space and cover. Record the expected surface, sampled server pose, age and actual bone. Repeat on both sides at 0 and 100 ms RTT.
- [ ] Require zero false positives in empty space or behind cover, zero missed unambiguous body samples and correct side and segment when bone data is present. Classify boundary cases separately. Test missing-bone fallback, interpolated onset, a stale life and actor-only history. Restore transforms and collision before applying any damage or other game effect.
- [ ] Report counts by phase, role and fallback. Include the existing live and historical ray matrix and a follow-up after the body has become cosmetic. Zero authoritative corpse obstruction or second score.

Record the build, test conditions and measured results before closure. Keep clips and raw captures local.
