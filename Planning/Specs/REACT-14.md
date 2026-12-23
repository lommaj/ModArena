## Scope

Remains response · ArenaRemains.cpp, HitRemains and the control-removal interface. Coordinate the interface with #318. Limit edits in ArenaFallControl.cpp to the agreed removal helper. The lab consumes this path in #355.

**Requires** #317.

## Verification

- [ ] Use an ordinary standing death whose single-shot control run still has support at 350 ms. Replay at 100 and 250 ms with a light intact forearm hit, a detached fragment hit, an invalid segment, and a forced branch removal. Test both sides. Record drive IDs, affected bone, velocity change, support and release cause before and after.
- [ ] For intact contact require signed velocity change at the struck chain along the incoming direction. At least one unrelated supporting chain must remain active through the next 100 ms in this supported fixture. A loose or invalid hit removes zero controls. Severed bodies have zero live constraints before removal and unrelated valid drives survive. Allow documented loss of support, teardown and normal fade.
- [ ] Under sustained Pulse fire at 3 and 10 m require at least one accepted post-death contact, one frag, one death, zero new damage from the remains and 100 HP at respawn. Reject contacts before 25 ms and at or after 4 s. Do not require any particular count of cuts.

Record the build, test conditions and measured results before closure. Keep clips and raw captures local.
