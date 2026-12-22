## Problem

The [conversion test](https://github.com/lommaj/ModArena/blob/v1.3.1/Tools/TestShippingConversion.ps1#L47-L59) counts every UDP endpoint as a gameplay socket. Join can also open the [LAN discovery listener](https://github.com/lommaj/ModArena/blob/v1.3.1/Source/ModArena/ArenaLanDiscovery.h#L28). The [startup check](https://github.com/lommaj/ModArena/blob/v1.3.1/Tools/TestShippingConversion.ps1#L215-L217) can see the room before the statistics session ID appears. Both can produce false failures. The v1.3.1 release check used an adjusted runner.

## Checks

- [ ] Recognize the expected discovery listener for the client process and log it separately. Continue requiring a distinct, stable loopback gameplay socket per connected client. Reject unrelated listeners and leftover gameplay sockets.
- [ ] Wait with a bounded timeout for both the room and valid session ID. Preserve class, map and session validation. Report which prerequisite failed.
- [ ] Exercise delayed and missing IDs, an unexpected endpoint and an unstable gameplay port. Check the normal path with discovery present and absent.
- [ ] Repeat the packaged two-client smoke test using the repository script without local patches. Record join, purchases, actions and clean exits. Separate-PC and full release coverage remain under #188 and #200.
