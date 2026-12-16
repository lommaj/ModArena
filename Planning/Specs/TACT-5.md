## Player experience

When someone loses their connection in a two-player Salt Run room, the remaining player sees a bounded reconnect countdown. The returning player can use Join server from the same running client. If time runs out both sides need fresh ready votes and the next session starts with a clean economy.

## Behavior

- Keep the authoritative team, balance, equipped kit, armor, purchase status, utility use, health, position, scores, phase and exact remaining round time. A disconnect must never produce a second life, new utility, item copy or extra payout.
- Bind a reservation to a single running client and series with an in-memory key and a single-use server challenge. IP, nickname, user preferences and player index cannot authorize a claim. Never put key material in URLs, logs, user settings or telemetry.
- Refuse a different client while a reservation is active. Preserve the ready-room and capacity rules. Expire a reservation on timeout, abandonment of both seats, match completion or travel. A new process starts as a new player.

## Automated checks

Drive two separate clients through a real lobby vote, buy and rejoin. Validate a replacement with the same address and name cannot inherit the seat. Test expired and reused proofs, phase timing, balances, owner-only fields, restoration after an exchange, expiration to a fresh lobby and normal rematch. Retain the existing larger-room spectator replacement test.
