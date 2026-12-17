## Player experience

A conversion author defines the path from waiting room to play and results without reimplementing the networked match clock or roster.

## Behavior

Replicate the active phase, sequence and server deadline so a late client can reconstruct the current state without replaying every prior transition.

## Automated checks

Connect during each phase, restart one client, introduce network delay and compare remaining time, available controls and final result. The server owns phase changes and deadlines. Clients display synchronized phase state and issue requests that are validated against the current phase. Test restart and return to base.
