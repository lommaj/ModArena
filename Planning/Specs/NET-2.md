## Player experience

Each connected player owns their controls and preferences. Shared scores, world changes and match rules agree on all clients.

## Behavior

Spawn two distinct controllers and pawns with safe positions. Resolve competing actions in server order, release a departing player's slot and invalidate references tied to the prior controller.

## Automated checks

Move both clients independently, complete a scoring exchange and disconnect one. Verify unique identities and clean removal. Use separate client processes and user folders. Compare authoritative events and observed results using the same player and round IDs.
