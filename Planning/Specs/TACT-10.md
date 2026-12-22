## Player experience

A thrower and an opponent should agree on where a grenade landed, when it went off and what cover protected them. The equipment already exists. The open question is how it looks and plays across clients. See [tactical grenade rules](https://github.com/lommaj/ModArena/blob/v1.3.1/Docs/SaltRun.md#tactical-grenades) and #293.

## Checks

On December 22, 2026 the player approved the HE, flash and smoke presentation. All 36 packaged throws passed across normal and impaired delivery, alternating thrower and observer. Maximum fuse error was 8.4 ms, estimated receipt offset 21.6 ms and position difference 0.60 cm in the isolated runs. See the [timing and gameplay results](https://github.com/lommaj/ModArena/issues/298#issuecomment-7939794454).

- [x] Use a dedicated server and two packaged clients in Saltworks. Swap thrower and observer. Compare an open throw, a bounce and a throw behind cover for each type.
- [x] Compare server fuse and location (1.45 s for HE and smoke, 1.15 s for flash) with both views. Record clock alignment, observed delay and the accepted tolerance for normal play and simulated latency and loss.
- [x] Check HE falloff, team immunity and solid cover. Check flash facing and occlusion, then smoke onset, obscuration and clearing on both clients.
- [x] Confirm each accepted throw consumes one grenade and each refused throw consumes none. Check for duplicate bursts and lingering effects after a round reset. Add regression coverage for any fix.
