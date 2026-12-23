## Scope

Integration and regression tests · ArenaReactionTest.cpp and ArenaFirefightProof.cpp in coordination with #352. Implementation belongs to #336, #337 and #338. Replace obsolete expectations that a single Pulse shot must kneel or cycle three poses. Keep explicit heavy cases for knee and recovery coverage.

**Requires** #338.

## Verification

- [ ] On each side exercise planted, unloaded, airborne and injured states with 6, 10, 26, 34, 35, 44, 45 and 55 damage. Exercise a single pellet and a multi-hit burst. Separate isolated hits from accumulated damage. Record selected tier, knee clearance, hip excursion and time to rise.
- [ ] Require zero full knee plants below 35 single-hit damage. Check that 35–44 transitions continuously and cannot force a deep drop. Include a supported heavy case on each side that produces a real low catch and an unsupported case that cannot kneel. No loaded contact while airborne.
- [ ] Use mirrored directions at 0, 38, 65, 174, 175, 176 and 650 cm/s on flat ground. Repeat the speed transition on a ramp and step. Check the support against the actual floor and no nearby capsule. Require no more than 3 cm tangential slip during a claimed stationary plant and no discontinuity over 5 cm in the reaction offset in one 60 Hz tick at takeoff or the run boundary. Verify all eight outfits.

Record the build, test conditions and measured results before closure. Keep clips and raw captures local.
