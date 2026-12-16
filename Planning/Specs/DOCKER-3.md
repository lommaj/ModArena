## Player experience

Launch two distinct clients into the same container. Require matching rosters, movement, combat score, a winner, a second round and recovery from disconnect. Keep both direct joins and error messages usable without developer commands.

## Behavior

- Run against a server built from the matching revision. Record client and server build identity, route, roster and shared events. Distinguish a successful UDP exchange from replicated gameplay. Reject a third join clearly when both slots are occupied.

## Automated checks

Use separate user directories and connections. Verify round-end totals and identities in three logs, replace one guest after a disconnect and rejoin. Repeat with one person on each of two authorized machines before external release.
