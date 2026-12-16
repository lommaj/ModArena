## Player experience

Walking over available equipment adds it to a recognizable slot and shows the item name, slot and selection cue. The current item stays selected until the player chooses another. The player can press its displayed number, scroll through owned equipment in either direction or return to the last different selection. Each successful choice updates the indicator and the first-person model together.

## Behavior

- In desktop base matches and free runs, start with Pulse in slot 1. Collect blue Tide for slot 2 and amber Nova for slot 3. The number keys select a slot, the wheel cycles owned slots and Q returns to the previous slot. These cores change presentation and share the same scoring and recovery rules. Each pickup returns after 12 seconds. Leave Relay's role keys and Salt Run's purchases intact.

- Let the active mode define eligible items, starting slots, pickup locations, availability and respawn timing. Keep shared health separate from equipment. Preserve forced kits in beam modes and Salt Run's numbered purchase controls during Buy. A fixed-loadout mode must never acquire a disallowed slot.
- Resolve pickup eligibility and contention on the server. Check the active pawn, phase, range, availability and ownership. Award a contested pickup once and consume it only on success. A duplicate, ineligible or distant attempt leaves inventory and availability unchanged. Replicate the consumed state and its return to every relevant client, including late joiners.
- Maintain stable slot identifiers, the confirmed selection and the previous distinct valid slot per player. Direct selection ignores empty slots. Scrolling skips gaps and wraps in either direction. Last-slot swaps the current and previous valid choices. A repeated selection or a one-slot cycle is a no-op. Show the actual bound controls in the HUD.
- Allow immediate local presentation while the server validates selection. A rejected or superseded request restores the newest confirmed state. Never grant ownership, change ability timing or change scoring from predicted presentation. Menus, results, text entry and spectator input must not change the inventory.
- On elimination, invalidate pending requests and apply the mode's inventory reset. On respawn, equip a valid starting item and clear stale previous-slot history. Preserve only explicitly configured carryover. On disconnect, rematch, map travel or mode switch, clear old grants, timers and prompts.

## Automated checks

Run `./Tools/TestGear.ps1` from the project root against a current editor build. It launches a loopback server and two headless clients in Pump House. The clients contest Tide at (0, -525, 76) and the winner collects Nova at (0, 525, 76). The script checks the owner cue, real number key, wheel and Q input, a denied request, shared refill, duplicate rejection, elimination and respawn. Each run writes unique logs under `Saved/Gear`. The engine test `ModArena.Gear.Selection` covers slot operations in isolation.

Full acceptance also calls for the cases below.

1. Run an authoritative server with two clients and a late joiner. Contest a single pickup in the same simulation step. Require one grant, one owner cue, one consumed state and one return at the configured time. Repeat with reversed arrival order, duplicate contact, invalid range and a dead pawn.
2. Seed an inventory with gaps. Verify direct selection, both scroll directions, wrapping, last-slot toggling and repeated input through the real bindings. Test empty and one-slot cases. Compare the owner HUD, visible model and server selection after each change.
3. Add latency and issue rapid requests, including an unowned identifier and a request arriving after death. Verify that rejected or stale requests grant nothing and that presentation converges on the newest confirmed choice with no duplicate cues.
4. Test respawn, late join, reconnect, rematch and travel into a restricted mode. Verify starting selection, previous-slot reset, unchanged health pickup timing, Salt purchases and beam restrictions. Check rendered inventory visibility at two aspect ratios in quality and competitive profiles.
