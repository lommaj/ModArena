# Character engine

The current milestone improves the existing web runtime. The first deliverable is a radial impulse that moves a rig, breaks connections and throws separated pieces from their actual poses. Preview it in Inspect and Impact study. It does not require a new game mode.

## Goals

Make a single character asset work across movement, imported skinning, physical simulation and close inspection. Measure the cost of each stage locally so a mod author can identify expensive content before enabling higher quality settings.

| Area | Work | Acceptance check |
| --- | --- | --- |
| Locomotion | Use the same staircase for player collision, character movement and contact queries. | Traverse both directions. Test the space under the landing independently of the level above it. |
| Animation | Adapt planted feet, pelvis motion, contacts and transfer to physical bodies on steel treads. | Test ascent, descent, idle, changes of direction, resets and unchanged flat movement. |
| Mesh deformation | Skip redundant vertex work and uploads on unchanged imported poses. | Compare positions, normals, culling and picking bounds across cut, motion, injury and reset. Measure idle cost. |
| Shockwave physics | Sample an authored radial field at each body and joint, including already separated pieces. | Preserve incoming momentum, impart spin, bound the result and test distance, geometry, rest and repeated events. |
| Fragments | Release small independent pieces from the joint on separation. | Use inherited motion, fixed-step collisions with the hall and a scene-wide pool. Subsequent waves can lift settled fragments. |
| Effects | Synchronize a short impulse flash, air disturbance, dust and spatial cue to the simulation. | No autonomous timers. A muted seek, pause and reset produce the correct state. |
| Resource lifetime | Exercise repeated damage, resets and disposal on existing rigs. | Bound live resources, verify paired cuts and surface marks are released, and prevent old marks from reappearing after reset. |

## Following pass

| Area | Work | Acceptance check |
| --- | --- | --- |
| Material layers | Allow an imported or procedural character to describe exposed layers by region. | Both sides share dimensions, offsets and material intent. Preserve older profiles and report invalid fields to authors. |
| Rendering | Select explicit render budgets or adjust resolution against sustained frame pressure. | Preserve the fast path, use bounded resolution changes, avoid rapid oscillation and verify the fallback renderer. |
| Profiling | Extend the existing [study report](../web/README.md#measure-playback) with separate CPU submission and GPU measurements. | Compare a warmed run and initial load, handle tab suspension and preserve the current frame intervals and settings. |

## Verification

Use the existing Inspect, Walk, Chase and Impact study paths. Test the default and lower graphics settings, both browser backends, and bundled rigs. Record observed costs with a specific workload and display size. CPU submission time cannot establish GPU time. Compare the development Mac and desktop GPU with the same capture before changing shipping defaults.
