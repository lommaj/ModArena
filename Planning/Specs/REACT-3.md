## Scope

Living upper body · ArenaReaction.cpp and grip tests. #338 owns the armed-hand knee fix and floor probes. Apply a directionally correct impulse followed by a shoulder turn, elbow response or guard appropriate to the hit. Preserve a single pose for every observer.

**Requires** #303, #338.

## Verification

- [ ] Compare a matched unhit pose versus both upper arms and forearms with rifle and sidearm at 5, 10 and 20 m. Record head, elbow and wrist separation in the image plane, plus visible silhouette changes from the front and side. Hold camera, initial grip, seed, damage and timing fixed.
- [ ] For the deliberately visible 10 m front-facing guard at 1920×1080 and 106° horizontal FOV, require at least 12 px of visible elbow or wrist separation from the unhit pose for 100 ms and an identifiable struck side. Confirm at 1× with HUD and muzzle effects. A hidden joint or a large motion into depth cannot satisfy this.
- [ ] Verify correct grip restoration with ModArena.Gear.HandsAndGrips, no weapon snapping to the knee and identical input acceptance, ammo, shot timing, aim ray and capsule motion. Test interrupted recovery and a missing arm. Check #309 for the independent readability decision.

Record the build, test conditions and measured results before closure. Keep clips and raw captures local.
