## Player experience

A conversion author defines the path from waiting room to play and results without reimplementing the networked match clock or roster.

## Behavior

Configure Salt Run to wait for teams, start a timed purchase window, release players into live play, then show the result and choose another round or match end. Keep purchases and controls phase-aware.

## Automated checks

Play a complete match, remove a teammate during setup and test the final purchase boundary. Verify no double payouts. The server owns phase changes and deadlines. Clients display synchronized phase state and issue requests that are validated against the current phase. Test restart and return to base.
