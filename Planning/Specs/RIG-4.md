## Player experience

A contestant must remain recognizable through locomotion, contact, elimination, respawn and changes of viewing distance.

## Behavior

Define the entire region table with parent relationships, mirrored joints, attachment cleanup and a conservative fallback for unknown bones. Keep a single state per region across pose changes and level of detail.

## Automated checks

Replay mirrored and repeated events, then trigger ragdoll and respawn. Require no duplicate pieces or inherited state on the next life. Use one animation sample and event seed across detail levels. Check both the intended skeleton and a supported fallback. Retain rights information for every mesh, texture and clip.
