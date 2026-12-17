## Player experience

Opponents, teammates and spectators can recognize the active equipment on a moving contestant. Its silhouette and signal color match the player's first-person kit. A spectator switching targets sees only the new contestant's equipment, with no leftover prop attached to the old camera or floating at the previous player's position.

## Behavior

- Replicate the confirmed active equipment identifier for each relevant human rig, including bot-controlled contestants using that rig. Resolve the identifier through the current mode's approved art set. Keep private inventory and unconfirmed selections out of the public presentation. Use a safe fallback for unknown or missing art.
- Attach one world-space model to the rig's designated attachment point. Check alignment during idle, turning, forward and lateral movement, jumps, landings and supported poses on each rig. Preserve team markings and silhouette at gameplay distances. The attachment must follow mesh and detail-level changes without drifting.
- Hide the owner's world-space attachment from the owner's first-person camera. Render it once to remote viewers, third-person cameras and free spectators. A first-person spectator should see the followed contestant's confirmed kit without the spectator's own model or a duplicate world model. Respect spectator permissions, including Salt Run's team restrictions.
- Reconcile changes regardless of the order in which the pawn, rig, selection and camera target become available. Remove stale attachments on unequip, unpossess, death, target change, disconnect and travel. On respawn, late join or renewed relevancy, reconstruct exactly the current selection. A frozen contestant keeps the confirmed gear aligned to the frozen pose until thaw or removal.
- Keep third-person models cosmetic. Their meshes and effects must not change collision, hit regions, movement, score or visibility through occluding geometry. Use world lighting and shadows appropriate to the graphics profile. Local first-person lighting must never follow another contestant.

## Automated checks

Run `./Tools/TestGear.ps1` to compare the owner's replicated inventory with the second client's public selection and attached model. Require a private inventory on the owner, a matching confirmed item on the other client, no attachment during death and no presentation components on the dedicated server. This headless fixture checks component state. Review the following cases in rendered play as well.

1. Use a server, two players and a spectator. Cycle allowed equipment on both players while recording owner, opponent and spectator views. Match each visible model to the authoritative selection. Verify a rejected request never changes another viewer's model.
2. Exercise every supported human rig and team, including a bot-controlled rig. Sample attachment transforms during motion, freeze and thaw, then change distance and graphics profile. Check rendered frames for displaced, missing or doubled props, alignment, readable team colors and shadows.
3. Change spectator target during an equip transition, elimination and disconnect. Exercise first-person and third-person views where permitted. Verify Salt Run never exposes an ineligible target. Repeat with delayed replication, late join, changed relevancy and a missing art identifier.
4. Repeat respawn, rematch and map travel. Count live attachments and effects by pawn before and after cleanup. Fail on orphaned components, retained old targets, an owner seeing both models or any presentation component on the dedicated server. Compare server collision and outcome logs with rendering disabled.
