## Priority

P0 — Modern Strike's current 0–10 credit scale lacks real Counter-Strike economy, incentives, and team accounting.

## Player experience

Players manage an authentic Counter-Strike dollar economy (`$800` pistol round up to `$16,000`), earn distinct rewards for kills, plants, defuses, and consecutive losses, see their teammates' cash and armor at a glance, and get a clear round-end accounting ledger explaining every dollar earned or spent.

## Scope & technical notes

- `Source/ModArena/Conversion/SaltRun.cpp:41-42, 630, 680-708` & `ArenaCatalog.cpp:239-249` — currently uses `4 CR` start, flat `+4` win / `+2` loss, cap `10 CR`, zero kill/objective rewards, zero loss-streak escalation, and `COND_OwnerOnly` replication hiding teammate economy.
- `Source/ModArena/ArenaSession.cpp:287-326` — `AArenaMode::Award` updates frags/medals with zero economy hooks.
- `Source/ModArena/ArenaResults.cpp:292-325` — Tab scoreboard omits cash/armor/economy columns.
- Must preserve `SaltSeats.cpp` reconnect snapshots and `SaltCatalog` version/fingerprint handshake.

## Definition of Done

- [ ] Server-authoritative dollar economy starts at `$800` with `$16,000` cap, configurable round win/loss payouts, escalating consecutive loss-streak bonus (`$1,400` -> `$1,900` -> `$2,400` -> `$2,900` -> `$3,400`), weapon-class kill rewards (e.g., pistol/rifle `$300`, SMG `$600`, shotgun `$900`, sniper `$100`, knife `$1,500`), and plant/defuse/hold objective bonuses.
- [ ] Same-round unused purchases can be refunded at 100%; carried items from prior rounds have `$0` resale value; exact balance checks prevent negative cash or overflow.
- [ ] Teammate cash and armor replicate to same-team players only (never leaked to enemies) and render on the HUD and Tab scoreboard.
- [ ] Round-end and buy-phase UI displays an accounting ledger detailing each credit delta (round result, loss streak, kills, objectives, refunds, purchases).
- [ ] Dedicated server and client tests verify zero duplicate payouts across elimination, simultaneous kills, late join, side swap, overtime, and `SaltSeats` reconnect; telemetry stream emits valid dollar deltas.
