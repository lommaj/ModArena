## Player experience

Choose a screen name and team preference before joining, then recognize yourself in the lobby, scoreboard, results and events. Never expose the Windows account name by default.

## Behavior

- Store preferences locally. Sanitize display names, cap displayed length and distinguish duplicates. Associate events with a stable session player ID even after a rename.
- Apply team preference at a safe boundary. Explain balancing or a full team, show the actual assignment on every client, and keep the chosen preference for future rounds.

## Automated checks

Launch two clients with the same name and team request. Confirm distinguishable rows, balanced teams, persistence after return, and rejection of empty, oversized and control-character names.
