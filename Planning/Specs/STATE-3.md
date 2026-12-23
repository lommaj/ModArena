## Priority

P0 — Dedicated solo-bot rooms softlock in several modes, `INSTAFREEZECTF` loses its clock and wrong HUD text, and grapple vaulting rubber-bands online.

## Player experience

`INSTAFREEZECTF` plays with a real capture limit, match clock, and CTF HUD; starting a dedicated room with 1 human and bots actually spawns bots in every advertised mode; switching rules preserves `Defusal` and `RelayCrew`; and grappling vault jumps feel crisp online.

## Scope & technical notes

- `Source/ModArena/Foundry.cpp:246-252`, `ArenaLobby.cpp:116`, `ArenaFeed.cpp:278-282` — `INSTAFREEZECTF` has `FreezeGame() == true`, causing `BeginPlay` to wipe `TimeLimit` to `0` and `DrawMatchInfo` to draw `"ROUND 1 / FIRST TO 3 TEAM POINTS"`.
- `Source/ModArena/ArenaDedicatedLobby.cpp:59-60` & `ArenaTeamBots.cpp:128-146, 596-599` — `MinHumans` drops to `1` whenever `BotSlots > 0`, but `Hosted()`/`HostedDeathmatch()` only spawn bots on `AArenaMode` for `DM`/`TDM`/`CTF`/`INSTAFREEZECTF`, leaving `FREEZE`, `INSTAFREEZE`, `SALTRUN`, and `RELAY` stranded with 0 bots.
- `Source/ModArena/ArenaDedicatedLobby.cpp:23-28` — `ReloadDedicatedRoom` drops `Defusal` and `RelayCrew` URL options and forces `?Front=Room`.
- `Source/ModArena/ArenaRunner.cpp:285-305, 1049-1056` & `ArenaSession.cpp:227-285` — offhand grapple vault jump runs `LaunchCharacter` client-side only, mutates velocity/gravity outside `FSavedMove`, and `ResetRunner` never clears `bGrappling`.

## Definition of Done

- [ ] `INSTAFREEZECTF` retains user-configured `TimeLimit` and capture `Target` through `BeginPlay` and renders capture-count + clock HUD (no `"ROUND 1"` / round-freeze text).
- [ ] Dedicated server `MinHumans` matches actual bot-backfill support (or bot backfill is enabled for `FREEZE`, `INSTAFREEZE`, `SALTRUN`, and `RELAY`) so no 1-human room can start and deadlock with 0 bots.
- [ ] `ReloadDedicatedRoom` preserves `Defusal`, `RelayCrew`, and originating front mode across room reloads (and recovers safely without infinite retry loops if `ServerTravel` fails).
- [ ] Grapple vault launch executes authoritatively on both client and server (no rubber-band snap-down), and `ResetRunner` clears `bGrappling` and restores `GravityScale`.
- [ ] Automated checks pass for `INSTAFREEZECTF` lobby/clock/HUD, dedicated 1-human+bots room launch across supported modes, and networked grapple vault/death reset.
