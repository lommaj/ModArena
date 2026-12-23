## Scope

Lab integration · GoreLab.cpp and LabReactionReplay.cpp. Own lab input, route reporting and parity tests. Consume the combat event and remains interfaces. Keep deliberate ice, blast and legacy demonstrations separately selectable.

**Requires** #303, #338, #353.

## Verification

- [ ] Replay an identical event, rig, pose, seed, tick and geometry in lab and Foundry. Cover upper arm versus forearm, thigh versus calf, moving versus planted, light versus heavy, and a left–right–left burst 200 ms apart. Require matching segment, support, strength, style and route. For deterministic living cases compare pelvis, knees and wrists within 2 cm at 100 and 250 ms.
- [ ] Repeat calf, thigh, opposite calf and arm hits, remove one arm, then hit the remaining arm. Require a fresh response on the intact side and no missing-chain drive. Test a leg cut, finish input and health depletion. A supported ordinary fall must enter the shared controller or emit the explicit incompatible-route reason.
- [ ] Expose the last decision and release reason in a development overlay. Reset and repeat the same seed without stale hits. Run Tools/TestLabReactions.ps1, including custom timing, and retain legacy replay coverage.

Record the build, test conditions and measured results before closure. Keep clips and raw captures local.
