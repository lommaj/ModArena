# Equipment model recovery

If an equipment mesh or its charge material cannot load, the camera, hand and field pickup retain visible procedural geometry. A dropped Salt Run item now has a tinted marker. The substitute has no collision or navigation role. Item ownership, team visibility and pickup rules stay with the match. Each distinct failed lookup logs the asset, action, context and cause once per process. The affected component carries a fallback tag. An expected model check rejects that tag.

## Editor verification

The December 17 editor build after Studio107 passed the following checks.

- `Tools/TestCollectorRecovery.ps1` in run `20261217-003058-40608` checked the public mesh path and Ion slot in 37 camera views, 37 hand views, 16 field pickups and eight Salt Run drops. The harness independently enumerates the expected models. It verifies registration, visibility, camera ownership, hand socket, collision, scale and component cleanup.
- Copies of the Wave entry referenced an absent package and a real shape lacking its Ion slot. Each failure was exercised twice across the four presentation paths. Exactly eight diagnostics appeared. Both returns to healthy content cleared the fallback. No catalog, installed asset or active game was altered.
- `Tools/TestSaltTransfers.ps1` in run `20261217-003109-41060` passed all 16 checkpoints on both local peers, including three transfer IDs, private inventory, the public model and floor cleanup.
- `Tools/TestArtInventory.ps1 -CheckSources` accepted the complete 302-package input. Running the same inventory on a separate copy with just `Pickups/Salt/SM_Wave.uasset` omitted failed with that exact missing file.

This code first ships after Studio107. A working diagnostic substitute does not count as art approval.
