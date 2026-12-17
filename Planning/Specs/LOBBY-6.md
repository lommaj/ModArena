## Player experience

A party leader can manage human and bot slots, change the next match, end a stalled round and return the group to a room together. Other players see the planned changes before they commit.

## Behavior

- Validate authority, capacity, team balance, playlist and mod availability on the server. Keep ready state per player and invalidate it on rule changes. Expose a vote and a visible timeout for guests.
- Handle join in progress, a host disconnect, empty teams and a missing mod without leaving a guest trapped. A removed bot releases its objectives and gear.

## Automated checks

Exercise two live clients plus one bot. Refuse guest administration, fill and remove a slot, change playlist, end play, vote, rematch and leave. Assert one score reset and matching party membership on both clients.
