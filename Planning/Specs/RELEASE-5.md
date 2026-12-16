## Player experience

A host or guest can account for every person in the waiting room, read readiness, identify teams and see how many places are reserved for bots. Long names do not obscure match information or prompts.

## Behavior

- Show every connected player up to the eight-person human capacity, including the host and the local identity. Include a clear readiness indicator for each player who can vote and an unambiguous team indicator where teams apply.
- Keep the map name, score and clock, bot reservations, notices and connection problems readable. Accommodate maximum-length names while leaving the readiness and team columns legible. Leave the underlying roster, readiness and capacity rules unchanged.
- Keep pointer and keyboard navigation usable after joins, departures, switching modes, changes to capacity and countdown cancellation. Retain a usable empty or waiting-for-guest state.

## Automated checks

Use the actual lobby layout and font measurements at 4:3, 16:9, ultrawide and 4K. Exercise capacities through eight, long and short names, team and solo labels, human-only rooms and reserved bots. Fail for a hidden name or status, clipping, collisions with notices or a missing reservation. Recheck a listen-room join and replacement to ensure menu input, the countdown and role indicators still work.
