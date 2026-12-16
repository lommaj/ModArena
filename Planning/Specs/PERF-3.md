## Player experience

Players should be able to move and aim smoothly even during effects bursts. Any optimization must preserve visual and gameplay correctness.

## Behavior

Track lab startup separately from steady-state simulation. Separate capture, shader, streaming and effects costs. Mark each expensive action and keep diagnostic overhead measurable.

## Automated checks

Repeat each event with recording enabled and disabled, report residual stalls and check that cosmetic cleanup returns to its baseline. Retain uncapped gameplay. Use matching hardware, resolution, build type, seed and route. Separate observed measurements from unapproved performance targets.
