## Player experience

A player who hosts a private Deathmatch from the lobby can invite a friend and fill remaining slots with rivals. They should see those rivals compete with the host, guests and one another. A room explicitly configured for humans stays that way.

## Behavior

- Use the agreed count from setup and enforce capacity on the host. Keep human join and invitation slots distinct from optional bots. Preserve the current room policy for late arrival, replacement and team assignments.
- Use the same server-controlled contestant model, item rules, movement, presentation and score attribution as solo Deathmatch. Send every guest a consistent roster and current loadout. Exclude observers and inactive contestants from targeting. Prevent a departing player from becoming a permanent target.
- Keep bot scores separate from the host and guests. Include their standings in results. Reset score, health, equipment and stale targets on rematch, mode change and return to setup. Keep human-only dedicated hosts and team room rules intact.

## Automated checks

Use isolated loopback hosts and guests with zero, one and multiple bots. Compare local and remote loadouts, health, scores and results against server events. Verify mutual bot scoring, guest loss and replacement, rematch, a switch to a team mode and a return to no bots. Repeat the mixed room with delay and packet loss. Exercise an approved restricted catalog on both ends and confirm that excluded items never appear.
