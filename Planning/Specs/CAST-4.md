## Player experience

When hosting a private game, see a joined player jog, strafe and return to idle. Keep both the host and guest first-person controls intact.

## Behavior

Check the host-side visual update for every remote human. Use replicated character motion and facing, preserve the existing bot path, and keep animation off downed or frozen rigs. Avoid extra network messages and gameplay changes.

## Acceptance checks

Start an actual private listen match with a second client. On the host, inspect the remote human mesh and active animation during movement, stops and lateral input. Verify quiescent states and client visibility as well as normal exit. Document the affected build and proof.
