## Player experience

A contestant who is eliminated falls where they were playing. Their team, clothing and pose stay recognizable. A remote opponent, the victim watching a frag and a late observer see the correct state. At respawn the new character moves normally, without a second upright body. Frozen contestants stay in their own game state.

## Behavior

- Publish a per-life presentation marker for actual eliminations. Suppress it on spectator joins and during freeze. Play each fall once, regardless of network retries. Keep the existing server damage, respawn, scoring, collision and objective logic authoritative.
- Use the existing character skeleton, animation and outfit with local physical simulation. Let players choose reduced or full effects independently. The host must not need to simulate cosmetic bodies, and cosmetic parts must never block player movement or traces.
- Remove the previous effect on respawn, disconnection, lobby return and travel. Keep a bounded lifetime for a long round. Verify restoration of hidden attachments as well as the main character.

## Automated checks

Run at least two clients on a dedicated server plus a late observer. Compare effects on different settings, score and life transitions, active model, original hand removal, spectator camera and respawn. Repeat under packet loss. Check server exclusion, freeze and Salt spectator behavior. Capture a local moving review of a fall and return to play.
