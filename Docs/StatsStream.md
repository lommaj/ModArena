# Opt-in local match statistics

Run from the project root with Node.js 24.24 or a compatible Node 24 installation with built-in SQLite. No npm install or engine plugin is needed. The game writes JSONL only when the authority starts with `-ArenaStats`. Starting the collector and relay are separate local choices. All examples use the IPv4 loopback interface. There is no upload command or remote endpoint setting.

A new round emits one `rules.switches` event alongside `mod.active`. Its actor is −1 and its value is a mask from 0 through 15. Bits 1, 2, 4 and 8 mean low gravity, double jump, rocket jump and glass penetration. Older logs omit this event. Treat a missing value as unknown.

## Salt Run economy events

Salt Run 1.1.0 adds purchases and carry-over. Version 1.3.0 adds exchanges and utility actions. Version 1.4.0 links returning players to their original lives. All use the version 1 event format. Each requires a nonnegative actor. An accepted shop request emits its selection followed by that player's balance. Denials leave the ledger unchanged.

| Event | Value |
| --- | --- |
| `salt.kit` | Purchased or exchanged slot in the active [Salt catalog](SaltRun.md). Slots 0 through 8 omit the armor card |
| `salt.armor` | A full purchase of 25 armor |
| `salt.retained` | A surviving paid kit at the next purchase window |
| `salt.drop` and `salt.take` | Floor item slot 1 through 8. A live swap emits the old kit first, then the new kit |
| `salt.restore` | Actual points restored to the recipient, 1 through 28 |
| `salt.return` | One successful return to spawn |
| `salt.overtime` | At 2–2, both sides now need `4` wins. The actor scored the tying point. |
| `salt.decider` | The actor tied the series 3–3. Round `7` decides the winner. |
| `participant.resume` | Previous actor ID in the current session. The new actor continues that life |
| `salt.credits` | Balance from 0 to 10 at Buy entry, after a transaction or after a round award |

`impact.armor` reports absorbed points. `impact.damage` records only the remaining health loss. The retained kit event does not report the player's remaining armor. A collector receiving these events needs the updated validator.

The two-client ledger, one three-round bot match and two lobby replay matches produced 368 accepted events in four sessions, including 12 armor purchases and 14 retained kits. Replaying all four through the same SQLite store yielded 368 duplicates, zero additional events, zero conflicts and zero gaps.

## Relay class events

[Relay](Relay.md) uses the same version 1 match stream. Each event requires a player ID. Role, support, assist and counter values use the same order as the number keys, offset by one. Courier is 0, Warden 1, Mender 2, Anchor 3, Kite 4 and Weaver 5. Absorption and healing use point values.

| Event | Actor and value |
| --- | --- |
| `relay.role` | Player receiving a role on spawn or a valid role change |
| `relay.support` | Player activating E. The server only records accepted casts. |
| `relay.assist` | Teammate receiving support, immediately after the cast at the same timestamp |
| `relay.counter` | Player whose secondary contact changed a cooldown, haste, shield or health |
| `relay.absorb` | Shielded player and the amount absorbed, 1 to 40. Remaining health damage is recorded separately. |
| `relay.restore` | Player healed and points restored, 1 to 35. |

The collector test suite checks role and point ranges, missing actors and invalid input. Replaying the two full fortress matches accepted 745 events across two sessions with zero gaps, invalid rows, conflicts or retries.

## Replay saved matches

```powershell
node Tools/Stats/stream.mjs replay --source Saved/Stats
node Tools/Stats/stream.mjs totals
```

Replay reads the immediate `.jsonl` files in the directory. You can also supply one file path. Use the packaged game's own `ModArena/Saved/Stats` path when reviewing that build. The command starts an ephemeral loopback collector, validates complete rows, commits accepted rows into `Saved/StatsStream/arena.sqlite`, prints JSON, then closes its listener. It never modifies the match files. Use the same `--state` directory for replay and totals to share history.

For an isolated example, run these commands twice. The first replay into an empty state directory adds 19 events. The second reports 19 duplicates. Totals stay at 3 individual points, 2 deaths, 225 damage and 25 healing.

```powershell
node Tools/Stats/stream.mjs replay --source Tools/Stats/fixture.jsonl --state Saved/StatsExample
node Tools/Stats/stream.mjs totals --state Saved/StatsExample
```

## Follow live games

Start the collector in one terminal.

```powershell
node Tools/Stats/stream.mjs collect --state Saved/StatsStream --port 17973
```

Start the relay in a second terminal. The directory can appear after startup.

```powershell
node Tools/Stats/stream.mjs follow --source Saved/Stats --port 17973 --capacity 128
```

Launch a match with `-ArenaStats`. Check the local endpoint at any time.

```powershell
Invoke-RestMethod -Uri 'http://127.0.0.1:17973/v1/totals'
```

Use Ctrl+C to stop each process. Stop the relay first. If the collector goes away, keep the relay running and restart the collector on the same port and state directory. It retries after 250 ms, 500 ms, then doubles up to 8 seconds. When the queue fills, file reads pause. The original files provide durable history. **Keep the JSONL files until ingestion is complete.** A relay restart rereads from byte zero, so duplicates are expected. A live final line waits for its newline. Replay treats an unfinished final line as invalid.

## Read the result

`transfer` describes one run. `accepted` counts fresh inserts, `duplicates` counts identical retries, and `conflicts` counts changed events with an existing session and sequence. The first stored row wins. `invalid` counts rejected lines. Inspect stderr for the first five file and line diagnostics. `peak` and `queued` are event counts for the in-memory queue. Retry counts measure delivery attempts. An acknowledgment lost after a commit can turn an accepted row into a duplicate on retry.

`totals` covers the full state directory. Individual points and deaths sum the highest cumulative counter per session and actor. A three-point Surge score contributes three points. Team points count `score.team` increments separately. A win repeats the winner's score and adds no extra points. Damage and healing sum applied amounts. `byEvent` includes participant, pad, objective, score and round events. `gaps` estimates missing sequence numbers between 1 and each session's largest observed sequence. It can fall as delayed rows arrive. Missing trailing events are invisible to that calculation. Check the game's `STATS finished` log for writer drops.

Exit code 0 means the run completed without rejected rows. Code 2 reports invalid rows, conflicts or unfinished work. Code 1 reports an operational failure, such as a missing source, a busy port or an unavailable database. Fix the cause and replay the retained files. Keep state and match files on a local disk. SQLite history grows as matches accumulate. Start a fresh history by choosing a new `--state` directory.

## Contract and limits

- [ArenaStats.cpp](../Source/ModArena/ArenaStats.cpp) writes version 1 events with exactly nine fields. They are version, session, seq, ms, event, actor, value, map and profile. Session is a 32-digit hexadecimal ID. The sequence is positive. Milliseconds are nonnegative. Actor -1 represents an unavailable or session-level actor. Each event type has its own numeric range in [collector.mjs](../Tools/Stats/collector.mjs).
- The relay reads at most 2,048 immediate files. Each line is limited to 2,048 bytes before the newline. The queue accepts 1 to 512 events, defaulting to 128. Configure the local port from 1024 through 65535. The collector accepts at most eight concurrent connections.
- `POST /v1/events` accepts a JSON array of 1 to 32 events with content type `application/json` and a 32 KiB body limit. Every row must validate before a batch commits. Responses report accepted, duplicate and conflict counts. `GET /v1/totals` returns aggregate counts. The listener is local and unauthenticated. Other local processes can submit data. Keep the port private.
- The SQLite key is the lowercase session ID plus sequence number. A stored event is immutable through the collector. This is a local analytics aid, with no identity verification or leaderboard trust guarantee.

## Offline verification

```powershell
node --test Tools/Stats/stream.test.mjs
```

Tests use temporary state, an original fixture and ephemeral loopback ports. They exercise an actual collector outage and recovery, a full three-event queue, split lines, new files, duplicate and conflicting rows, malformed data, size limits, cumulative counters, team events and process restarts.

## Participant lives

Identify a life by session, actor and the most recent positive `participant.spawn` value. On `participant.resume`, the actor has just joined with a new ID. Carry forward the previous actor's current life and totals in that session. Do not issue a new spawn or merge identities across sessions. No player key, signature or address enters these records. Counting begins at one. A zero value is a legacy stream with no explicit life number. A `participant.fall` event identifies the life that ended before the next spawn. It does not award a frag or add a death. A `participant.team` value of zero or one updates the participant's assigned side. Use sequence order when several changes occur in the same millisecond.

Use the updated collector with the editor. Older collectors may reject these values. The current TeamRooms desktop release still emits zero on spawns. All three event types retain the nine-field v1 envelope.

Run `node --test Tools/Stats/stream.test.mjs` for the relay and collector suite. Run `node Tools/Stats/check-match.mjs <files>` with complete, distinct session files for offline checks. This runs in memory, validates sequence and lifetime continuity, and replays each file twice to check duplicate handling. It opens no network listener.

The ten automated tests passed. The three TeamRooms Docker streams, five gameplay fixtures, two ten-point Foundry games and four hosted room streams contributed 488 events across fourteen sessions. The collector accepted 80 numbered spawns and six falls with no gaps or double counting.
