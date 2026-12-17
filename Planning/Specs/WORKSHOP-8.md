## Player experience

A mod maker can change how much charge players collect and how quickly items return. The player sees those values during review. The server applies the reviewed version to players and bots in a match. The base game restores its ordinary pickups on exit.

## Contract

- Add a versioned JSON example that combines stock actions, original inline artwork and resource values. Require one reviewed entry for every selected action in canonical slot order. Bound resource quantities and delays. Reject unsupported, incomplete, duplicate, malformed or non-integer values and changes to unlimited actions.
- Show the exact amounts and delays before installation and on the host. Preserve existing API versions and their digests. Include the new data in the approval and peer identity. A player who lacks the correct revision gets an explanation before joining. Approval never executes external code.
- Apply the resource values on the authority for runner and snapshot bot pickups and respawn timers. Keep other conversions and armor independent. Keep current inventory, pickup visibility and the event stream consistent.
- Allow restart, rollback and removal using the existing Mods UI. Restoring the base game clears the custom values. A build without support must refuse to host the mod.

## Verification

Check the valid fixture, malformed variants and a revision that changes one resource. Exercise approval, install, three base modes, a restart and a return to stock. Measure actual available charges and pickup delays. Compare the host and client recipe and try joining with a matching, missing and altered review. Verify older profiles continue to work.
