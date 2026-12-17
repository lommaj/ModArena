## Player experience

A player can distinguish a contact, a miss, a frag, damage taken and an available pickup while tracking opponents at speed.

## Behavior

- Separate local presentation from server-confirmed feedback. End stale indications when a newer event supersedes them. Prioritize score and damage cues over ambient effects. Offer readable visual equivalents with audio disabled.

## Automated checks

Replay rapid hits and misses, two events in one frame, latency and respawn. Assert event counts, cue lifetimes and absence of false confirmations across both maps. Play through with sound muted and with reduced effects, then collect feedback.
