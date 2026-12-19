## Priority

P1 — Makes opponents and teammates look alive and readable in combat.

## Player experience

Other players and bots transition smoothly between idle, forward run, backpedal, strafe, jump and landing without snapping poses, and their upper body pitches up and down to show where they are actually aiming.

## Behavior

Replace `ArenaBotMotion::Update` (`ArenaTeamBots.cpp`), which currently hard-swaps four single-node `UAnimSequence` clips via `Mesh->PlayAnimation`, with a lightweight `UAnimInstance` using a 2D directional locomotion BlendSpace, jump/fall/land state transitions, and a pitch Aim Offset driven by replicated view pitch (`GetBaseAimRotation()`). Preserve existing wound/dismemberment overlays, ragdoll collapse and team insignia attachments.

## Acceptance checks

Verify smooth transitions on listen host, remote clients and solo bots across idle, strafe reversals, jumps, landings and vertical aiming. Confirm zero regressions on Courier/Rook outfits, team emblems, weapon attachments, freeze states and dismemberment.
