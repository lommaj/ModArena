## Player experience

A nearby player should be able to tell when an opponent is reloading. In v1.3.1 the first-person insert moves while the magazine housing remains part of the weapon mesh. See [the handling review](https://github.com/lommaj/ModArena/blob/v1.3.1/Docs/Rules/ModernStrike.md) and #293.

## Checks

On December 22, 2026 the player approved the Modern Strike reloads, including hand placement and magazine seating. Both packaged clients passed 16 partial and empty cycles in owner and remote views across all eight firearms. Fold interruption, follow-camera reload, drop, death and reset passed. See the [packaged results](https://github.com/lommaj/ModArena/issues/297#issuecomment-7939735969).

- [x] Inspect each of the eight firearms. Separate removable magazines where appropriate, align the grip and socket, and check for a second magazine or visible gaps in both views. Keep Fold's individual shells.
- [x] Drive the remote hand and weapon motion from the accepted reload. Compare the first-person view, an opponent and a spectator during moving, empty and partial reloads.
- [x] Interrupt Fold by firing. Check switching, dropping, death and respawn for stranded props or free rounds. Preserve the existing reload durations, ammunition rules and approved Wave muzzle flash.
- [x] Record the weapons, build and multiplayer results. Obtain visual feedback on the hands and seating of the magazine.
