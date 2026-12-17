## Player experience

A conversion author defines the path from waiting room to play and results without reimplementing the networked match clock or roster.

## Behavior

Allow an operator to select the complete conversion in a rotation. Validate required map, player count and profile compatibility. Clear the conversion state before entering a base arena.

## Automated checks

Reject an invalid rotation, complete a valid Salt Run match and verify that the next ordinary game has default rules, loadout and HUD. The server owns phase changes and deadlines. Clients display synchronized phase state and issue requests that are validated against the current phase. Test restart and return to base.
