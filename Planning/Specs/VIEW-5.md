## Scope

1.5.0 technical review · run against the existing candidate now, alongside the three composition decisions. The geometry sweep predates the new transient motion. Keep the 1.5.1 asset overhaul separate and hand off this check matrix to #346.

**Requires** #311.

## Verification

- [ ] Rerun TestGearProjection.ps1 -AllRates and TestGearClearance.ps1 -Motion against the candidate. Record build and tested forms, plus 4:3, 16:9, 21:9 and world FOV 80, 106, 125 coverage. Check the three mode representatives with live HUD, actual handling offsets, stable and reduced motion and cover.
- [ ] Require no near-plane or wall intersections, blocked centre reticles, missing action cues or broken grips. Compare the unchanged eye and server aim ray with the baseline. Scoped alignment must stay within the existing projection tolerance. List untested combinations and keep open until covered.
- [ ] Review with actual primary fire, reload, zoom and movement wherever supported. Record issues per weapon and aspect ratio. If #312–314 change a transform, repeat the affected cases before #316.

Record the build, test conditions and measured results before closure. Keep clips and raw captures local.
