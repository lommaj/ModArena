## Scope

Living recovery tests · ArenaReactionTest.cpp and combat replay. The strength timer fix belongs to #336. #338 owns support encoding. #353 handles contact after death.

**Requires** #304, #305.

## Verification

- [ ] Replay left–left–left and left–right–left calf hits at 200 ms spacing. Add arm and torso shots during descent, support and rise, both at rest and at 100 cm/s. Measure response from the current pose against the same sequence with the last hit omitted.
- [ ] Each valid follow-up must produce a fresh directional change on the struck chain within 100 ms. Require no one-tick reaction offset jump above 5 cm at 60 Hz when replay starts mid-recovery. Preserve the loaded foot until its actual release and reject strikes on absent branches.
- [ ] Start with a heavy supported hit and follow with a nonlethal 3-damage stream for 2 s. Require at least one release of deep support during the stream and recovery of knee, brace and guard weights below 0.05 within 2.15 s of the last round. Verify reset, death, freeze and respawn clear pending holds. No forced input penalty.

Record the build, test conditions and measured results before closure. Keep clips and raw captures local.
