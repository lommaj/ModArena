## Scope

Test infrastructure · ArenaFallStudy.inl, ArenaFirefightProof.cpp and Tools/TestFirefight.ps1. Own shared capture changes here. Expose scenario IDs and a result schema early so other workers can add cases without editing the same driver. The previous audit switches were in a temporary build. Implement a repeatable development-only path in the project.

## Verification

- [ ] Run standing upper-arm, sprint at 820 cm/s, interrupted knee, airborne and wall shots at fixed 60 Hz with a recorded seed. Keep Chaos, pose transfer, carry, direction and impact point identical on both sides. Dress before pausing updates. Require the same mesh and outfit, hit segment, impact tick and pelvis within 1 cm at handoff. Reject an obstructed camera or mismatch.
- [ ] Record a no-drive run and two enabled runs. Sample pelvis, head, both wrists, knees, feet and toes through two seconds. Report 0–250 ms displacement, half-drop time, planted contact and release reasons. Separate early differences from later divergence. Include real-time 10 m input at normal match FOV, HUD and effects.
- [ ] Run ordinary intact, explicitly targeted sever, and post-expiry cases separately. Prove a zero-cut run with valid contact can pass, an intentional missed cut fails only the cut case, and a duplicate score or damaged respawn always fails. Keep the seeded pose tests and smoke-test both CTF and TDM.

Record the build, test conditions and measured results before closure. Keep clips and raw captures local.
