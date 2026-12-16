## Player experience

A conversion author defines the path from waiting room to play and results without reimplementing the networked match clock or roster.

## Behavior

Provide a compiled Blueprint authoring path for phase definitions, roster callbacks, server signals and client display state. Keep content-specific scripting isolated from base code.

## Automated checks

Compile a minimal example in a clean project. Trigger roster and phase changes, verify notification order and verify the authority restrictions in multiplayer. The server owns phase changes and deadlines. Clients display synchronized phase state and issue requests that are validated against the current phase. Test restart and return to base.
