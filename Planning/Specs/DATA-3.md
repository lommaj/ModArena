## Player experience

Operators can observe their self-hosted game through a stable event format and players can see current sessions without sharing personal credentials.

## Behavior

Batch outgoing events only when enabled, with bounded memory, explicit drop counts and local recovery when the endpoint disappears. Keep private operator configuration out of public packages.

## Automated checks

Start a local collector, pause it, overflow a small test queue and restore service. Verify error reporting and unchanged frame progression. Use synthetic sessions, bounded queues and explicit opt-in for streaming. Never let a collector failure block game simulation or silently change scoring.
