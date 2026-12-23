# December 17 combat playtest

This is a historical record of 1.0.8. See the [1.5.0 combat notes](Release150.md#firefights) for current hit reactions, severance thresholds, pose rewind and package checks.

Open **ModArena Demo** for the current Windows editor game. The December 16 **ModArena** package and its paired Docker host still run 1.0.6. The new development version is 1.0.8 because the network now carries wound state. Keep client and server builds matched.

## In a match

Pick Capture the Flag in setup and start with bots. Hit an opponent on the outside of an arm or below the hip with the starter carbine. A sufficiently hard hit can detach a limb. Repeated hits can also cause a live cut once damage reaches 72 and the latest hit deals at least 24. A strong blast can remove two limbs at once. A living runner can lose up to two limbs and still move, fire and carry the flag. Missing regions persist through death and clear on respawn.

The server uses a hit bone if available. With a player capsule, it estimates the region from the contact height and side. Missing regions are visual and do not resize the hitbox. The gore setting controls visible wounds and fragments. **Flashes & impact detail** controls other effects. Freeze Tag and InstaFreeze keep their ice and rescue rules.

**M** opens Mods. Browse with **Left** or **Right** and press **Enter** or click **Play now**. Choose **Customize match** for setup. **Restore base game** clears the selection and preserves installed files. See [Playing on Windows](PlayerBuild.md).

## Weapons

The [original weapon models](../Tools/ArmoryForge/README.md) use a rigged right glove in first person. The same models appear in other players' hands and on applicable pickups. In the base arsenal, the HUD shows carbine, shotgun, machine gun, gauntlet, grenade launcher, rocket launcher, lightning gun, railgun and plasma cannon. The first three use short moving tracers. Railgun fire keeps its beam. Mod scripts continue to use the original action IDs.

## Automated checks

| Check | Result |
| --- | --- |
| `-LabTest` at 60 Hz | Two large waves per character, with a reset between them, each produced five separations, 25 loose parts and 24 soft pieces across all three rigs. The lab has no gore key binding or preset. |
| `TestFirefight.ps1 -Aftermath -CheckOnly` | A Pulse kill in Foundry leaves an interactive body. Follow-up shots move it and can detach parts. The test checks the four-second timeout, one frag and a healthy respawn. |
| `TestWounds.ps1` | 30 CTF checks and five Freeze checks. A direct hit left 64 health. Ordinary deaths kept the prior cut and emitted two small fragments. The explicit rail cases had five detached regions, 33 flying pieces and 24 soft pieces. The four presets agreed. Friendly fire, protection, score, restoration and freezing were checked. |
| `TestLocalSession.ps1 -DmProof -Arena PumpHouse` | Two local clients with different visual settings both observed five regions, 24 soft pieces and 80 released glass fragments. The rematch completed. |
| `TestLobby.ps1 -Case ModLaunch` | The seven bundled mods reached live play via keyboard or pointer. The test reviewed and installed CadenceDuel in an isolated folder, customized Team Deathmatch, launched with the profile and restored stock Deathmatch. Journey and Units also passed. |
| `TestGear.ps1 -PulseProof` and `-LateJoin` | Both clients received 11 base shot paths and nine Circuit paths. All nine Circuit models and reacquisition after respawn passed. All nine base switches, death and respawn passed. A third client joined during railgun use and observed the plasma cannon and return to the starter. |
| `TestGearProjection.ps1 -AllRates` | 21,312 geometry checks passed at four aspect ratios, three FOV settings and 48 poses. Simulated 30, 60, 144 and 1,000 Hz motion samples are independent of the game's frame rate cap. |
| `TestArtInventory.ps1 -CheckSources` and `TestCollectorRecovery.ps1` | 427 packages verified. All 37 entries resolved to 36 weapon models. The test also checked 16 pickups, eight drops and two intentional failures. |

These tests use the Windows editor game on one machine. The new build has no two-human LAN or packaged Docker sign-off. Visual review of the body effects and weapon presentation is still open.
