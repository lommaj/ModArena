## Player experience

A conversion author defines the path from waiting room to play and results without reimplementing the networked match clock or roster.

## Behavior

Stage the phase configuration and supporting game code in both release artifacts. Verify that dedicated startup and client joining need no editor data or interactive setup.

## Automated checks

Use the packaged pair, compare lifecycle sequence and countdown on both sides, then rotate and check for stale callbacks. The server owns phase changes and deadlines. Clients display synchronized phase state and issue requests that are validated against the current phase. Test restart and return to base.
