## Priority

P1 — Major combat punch and spatial awareness upgrade.

## Player experience

Weapons sound weighty and distinct with real mechanical punch and room acoustics, hits and kills deliver unmistakable tactile audio feedback, and enemy footsteps communicate movement and surface material (wet concrete, metal grating, gravel) through walls and hallways.

## Behavior

Stop allocating a fresh `USoundWaveProcedural` object per shot in `ArenaActionSound.cpp` and `ArenaMode.cpp`. Replace thin 24 kHz sine-glide synthesis (`ArenaTimbre.cpp`, `CueSamples`) with pooled layered MetaSounds or cleared CC0/authored `USoundWave` assets with transient punch, sub-bass weight, mechanical foley and distant tails. Enable spatial reverb and occlusion on `ActionFalloff`, and add movement-driven footsteps keyed to physical surface type.

## Acceptance checks

Verify zero per-shot `USoundWaveProcedural` allocations under rapid fire, distinct audio profiles across all weapon archetypes, audible surface-dependent footsteps indoors and outdoors, clean voice concurrency limits, and passing offline mixer/action-audio checks.
