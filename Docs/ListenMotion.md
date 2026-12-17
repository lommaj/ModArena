# Remote movement on a player host

A guest could slide across the host's screen in the idle pose. The host has authority over remote humans, so the old client-only branch never updated their movement clips. Player hosts now use the same velocity and facing logic for a remote living human. Bot movement, local control, frozen or downed contestants and dedicated hosts keep their existing paths. No additional state travels over the network.

## Verification

The December 17 editor build after Studio107 passed `Tools/TestListenRoom.ps1 -Motion -Port 17923` in run `20261217-003036-2684`. Two processes joined via loopback, readied, played and left. Each sent forward and lateral input through its own controller and checked the other player's Rook mesh and playing animation node. The test requires signed velocity above 125 cm/s and at least 48 cm of travel in each direction, with stable idle samples before and after movement.

| Observer | Forward distance | Right distance | Stopped |
| --- | ---: | ---: | ---: |
| Host | 51.4 cm | 51.4 cm | 0 cm/s |
| Guest | 49.8 cm | 48.3 cm | 0 cm/s |

Both observers read idle, forward jog, right jog and idle in order. Lobby units passed separately. This headless check establishes animation selection and displacement. Final rendered pose quality remains part of contestant review. Studio107 was already frozen and does not contain this fix.
