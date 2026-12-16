## Player experience

Operators can observe their self-hosted game through a stable event format and players can see current sessions without sharing personal credentials.

## Behavior

Write events at authoritative state transitions. Derive the same score and winner from the event stream as from the live scorecard. Avoid recording visual replays as new gameplay events.

## Automated checks

Replay a duplicate contact, reconnect and match transition. Compare ordering, counts and aggregate scores. Use synthetic sessions, bounded queues and explicit opt-in for streaming. Never let a collector failure block game simulation or silently change scoring.
