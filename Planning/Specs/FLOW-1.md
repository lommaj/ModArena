## Player experience

A conversion author defines the path from waiting room to play and results without reimplementing the networked match clock or roster.

## Behavior

Expose versioned phase definitions, entry and exit signals, roster events and optional timed transitions to conversion authors. Reject missing destinations and non-terminating immediate transitions.

## Automated checks

Construct valid and invalid graphs, verify exactly one entry per transition and reject stale or unauthorized phase signals. The server owns phase changes and deadlines. Clients display synchronized phase state and issue requests that are validated against the current phase. Test restart and return to base.
