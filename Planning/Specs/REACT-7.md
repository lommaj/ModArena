## Scope

Network integration · Tools/TestReactionNet.ps1 and ArenaReactionNetTests.cpp. Verify both listen and dedicated hosts using actual firing and scripted marker checks. The visible time on a falling body belongs to #357.

**Requires** #307.

## Verification

- [ ] Run clean transport and 60 ms lag with 15 ms variation and 2% loss. Include an owner, remote opponent, spectator and bot. Preserve the 24-event reference sequence and add arm-to-leg, moving, interrupted, missing-branch and respawn cases.
- [ ] For every authoritative event in the fixture, reconcile life, serial, segment or fallback, side, style, support, onset and recovery at each eligible receiver. Allow one simulation tick of timing error when comparing the same event age. Report any stale, lost, duplicate or divergent event. Require zero unresolved mismatches.
- [ ] Compare input, movement, aim, shot sequence, damage and score with cosmetic motion disabled on equivalent scripted hits. No artificial stun, disarm or camera kick. Verify no prior-life pose crosses into respawn, late join or freeze.

Record the build, test conditions and measured results before closure. Keep clips and raw captures local.
