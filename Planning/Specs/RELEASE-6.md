## Player experience

Make the interior and exterior arenas recognizable by ear. Give each map a quiet, original stereo environment with no phantom player cues or distracting loop boundaries. Keep objective, impact and action cues audible.

## Behavior

- Use original, documented sound sources for all seven stock environments. Keep the loop seam continuous and peak levels low. Include a distinct indoor Pump House and outdoor Spillway.
- Respect the local saved volume and changes made during play. Silence the environment at zero volume. Stop the previous room on travel, exit and return to setup. Avoid building a new layer for every remote contestant or respawn.
- Keep dedicated servers, rooms with no audio device and unknown map IDs silent. Keep expensive generation off the gameplay tick. Do not alter movement, simulation rate or the uncapped renderer.

## Automated checks

Measure stereo channels, loop boundary, repeatability, distinctness and level for all maps. Use Unreal's offline audio device for two different arenas, exercise the refill boundary, compare full and reduced settings, silence and resumption, and check that action sound tests can still be isolated. Do not use a microphone or change system sound settings. Verify that closing or changing rooms releases playback.
