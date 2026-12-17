## Player experience

Operators can observe their self-hosted game through a stable event format and players can see current sessions without sharing personal credentials.

## Behavior

Specify event version, match, participant and sequence identifiers, authoritative timing and typed payloads for lifecycle, scoring, objectives, movement and rules. Keep display names optional and exclude network secrets.

## Automated checks

Validate samples against the schema, reject missing fields and demonstrate that an older reader ignores additive fields. Use synthetic sessions, bounded queues and explicit opt-in for streaming. Never let a collector failure block game simulation or silently change scoring.
