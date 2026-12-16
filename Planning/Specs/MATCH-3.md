## Player experience

After a hosted match, the host can bring the current party back to the waiting room for another round. Joined players see the same roster and settings, can confirm readiness again and stay together when the host changes the arena. Anyone can leave. If the host closes the party, guests receive a clear explanation and a working route back to setup.

## Behavior

- The host owns the next-match decision. Guests can leave or quit from results and cannot independently restart the server. Only the intended party travels with the host. Do not silently rejoin guests who left.
- Retain display names, valid preferences and chosen match options. Rebuild actual team assignments for the selected mode. Clear readiness, scorecards, old winner, clocks, overtime, objectives, round economy, inventory, transient effects and pending input before the next countdown.
- Replicate the new roster and ready state. Invalidate stale confirmations after material setting changes or reconnections. Block early and duplicate starts. Begin one agreed countdown when the host starts with a valid, ready roster.
- Keep the group connected through same-map replay and compatible arena or mode changes. If a selection is unavailable to a guest, explain the mismatch and allow recovery in the room. Handle joins, leaves and disconnects during results, waiting and travel without duplicate players.
- On host departure, close the listing, stop waiting for the old room, restore local controls and return guests to a usable front end. Never report a disconnected session as a successful rematch.

## Automated checks

1. Run a real listen host and two independent loopback clients. Finish a match and compare final scores and roster identities on all three processes. Verify guests lack a host-only start action.
2. Start the rematch flow with one guest unready. Confirm no play begins until readiness is complete. Replay, then change the map and playlist for a subsequent match. Check agreed settings, countdown, a fresh score and retained participants after each transition.
3. Exercise a guest leaving, a late join, reconnect and a content mismatch. Verify unique roster slots, updated readiness and a recoverable error without unwanted travel.
4. End the host separately during results, waiting and travel. Require each remaining guest to recover keyboard and mouse input, display the disconnect outcome and start a new local session without relaunching.
