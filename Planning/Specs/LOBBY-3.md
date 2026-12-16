## Player experience

Two players can form a party before combat starts. Each sees the chosen game, their own row, the guest readiness and who is hosting. The host starts the match once everyone is ready.

## Behavior

- The host owns the room state. An arriving guest begins unready. A guest may change only their own readiness. Re-evaluate it when anyone joins or leaves. A missing second player must never count as ready.
- Keep pawns still and suppress timers, scoring and mode events until launch. Share a single countdown and reset both spawns. Display a useful message if the host tries to start early or a connection fails.

## Automated checks

Start two game processes on loopback. Verify solo start refusal, join, early-start refusal, guest toggle and cancellation, then a valid start. Compare both rosters and live playlist. Drop one player during setup and verify recovery.
