## Player experience

Each connected player owns their controls and preferences. Shared scores, world changes and match rules agree on all clients.

## Behavior

Handle delayed, duplicated and missing updates through authoritative snapshots, stable identifiers and bounded correction. A returning client receives the current phase and roster exactly once.

## Automated checks

Introduce reproducible packet delay and loss. Disconnect during play and reconnect through a fresh process. Check score agreement, corrections and resource ownership. Use separate client processes and user folders. Compare authoritative events and observed results using the same player and round IDs.
