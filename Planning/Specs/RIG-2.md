## Player experience

A contestant must remain recognizable through locomotion, contact, elimination, respawn and changes of viewing distance.

## Behavior

Align the capsule and render rig during acceleration, backpedaling, strafing and landing. Choose gait from measured movement and keep the camera and collision independent from animation offsets.

## Automated checks

Exercise idle, start, turn, fast lateral travel, landing and collapse. Check foot contact, mesh bounds and attachment stability. Use one animation sample and event seed across detail levels. Check both the intended skeleton and a supported fallback. Retain rights information for every mesh, texture and clip.
