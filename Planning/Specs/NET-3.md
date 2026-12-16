## Player experience

Each connected player owns their controls and preferences. Shared scores, world changes and match rules agree on all clients.

## Behavior

Replicate enduring world state separately from transient cues. Late clients must reconstruct the current pickups, obstacles, team ownership and contestant states without replaying old effects.

## Automated checks

Change each shared object with one client present, join another and compare the resulting world before and after a reset. Use separate client processes and user folders. Compare authoritative events and observed results using the same player and round IDs.
