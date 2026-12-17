# AI-3 · Shared supplies and fortress routes

## Reproduce

PowerShell 7.4 or later runs each scenario in an isolated editor process. Matches use a fixed 60 Hz simulation step for comparison. Live gameplay keeps its usual frame settings.

```powershell
.\Tools\TestBotSupplies.ps1 -Suite Fixtures
.\Tools\TestBotSupplies.ps1 -Suite Matches -Modes DM,TDM -Difficulty Normal,Hard -Seeds 7919,9371
.\Tools\TestBotSupplies.ps1 -Suite Fortress
```

The fortress suite drives the ordinary lobby, match, results, rematch and return to setup in CTF and Relay on Sunlock and Cableworks. The local player stays idle. The editor records each change to a bot's steering target or objective role under `-PlaylistProof`. The checks observe the same bots, navigation, contacts and score limits used by the lobby.

Use the original run ID to recheck stored logs without opening the editor. Fixtures and Matches read `Saved/BotSupplies`. Fortress reads `Saved/Unassisted`. Reports go to a fresh folder under `Saved/BotSupplies`. Review requires logs with numbered lives and, for fortress runs, the editor's `TEAMROUTE` records.

```powershell
.\Tools\TestBotSupplies.ps1 -Suite Fixtures -ReviewRun 20261216-102406-31460
.\Tools\TestBotSupplies.ps1 -Suite Matches -ReviewRun 20261216-102613-35380
.\Tools\TestBotSupplies.ps1 -Suite Fortress -ReviewRun 20261216-103429-42780
```

## Evidence and limits

`Results.json` reports the final score, first frag time, the first scorer's last item use in that life, total upgraded actions, Prism actions and game length. The last item used may differ from the item responsible for a delayed score. A complete set of Normal TDM games on seed 7919 reports upgraded actions against the earlier three-map baseline of 51. The comparison does not set a minimum.

Each `*-Lives.json` records the actor, life number and counts of grants and uses by slot. The checker rejects broken event order, actions outside an active life, early refills, cooldown violations and spending an unowned or depleted item. A fall requires a new life. Death, fall and spawn clear the tracked inventory. Relay must not grant or use base-game upgrades.

On the fortress maps the check reconstructs possession from takes, drops and returns. A capture requires the correct carrier and a home flag, followed by a team point and a victory for that carrier. The route check rejects steering toward a supply during a carry, recovery, guard assignment or pursuit of a dropped flag. Passing over an item already on the objective path is allowed. Recovery attempts count occasions when a bot saw too little movement toward a distant waypoint and tried to escape. These counts alone cannot establish the cause of a route delay.

## December 16, 2026 · Eight fortress games passed

The source run `20261216-103429-42780` used editor module SHA-256 `F5E9F36E3FCEB9CA61AE738D791996E0E49D9FDC9BE2BB24BF00D6817E4D9F82`. The offline review is in `Saved/BotSupplies/20261216-103531-47044`. Each row describes one game. The rematch reproduced the same values in a different telemetry session.

| Mode | Map | Win, s | Final carry, s | Drops / returns | Gear grants | Upgraded actions | Detours | Recovery attempts |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| CTF | Sunlock | 41.316 | 12.133 | 0 / 0 | 1 | 2 | 1 | 2 |
| CTF | Cableworks | 61.249 | 8.166 | 2 / 2 | 5 | 14 | 5 | 0 |
| Relay | Sunlock | 78.069 | 11.086 | 2 / 2 | 0 | 0 | 0 | 6 |
| Relay | Cableworks | 72.734 | 7.451 | 2 / 2 | 0 | 0 | 0 | 0 |

Across all eight games, each side had two players and all three bots reported their routes. No protected role diverted for equipment. Cableworks CTF recorded 14 Prism actions in each game. Sunlock's six recovery attempts in each Relay game warrant a closer look before drawing conclusions about path quality. The tests used a one-capture limit and did not measure pacing against human opponents.

The earlier six fixtures and two ten-point Foundry matches also passed offline review on the December 16 10:24 build. Normal seed 7919 produced 33 upgraded actions in DM and 23 in TDM. See [the previous difficulty and map comparison](PartyQA.md) for the broader historical matrix. Human pacing feedback remains open.

## Ten-point matches on December 16

All 24 matches finished in `Saved/BotSupplies/20261216-103702-42704` on module `34BB9474F6256327FA10D9CA8471E064EC710C1BCCE585DC905DE8F907E3CA8E`. The full run used seeds 7919 and 9371 on Foundry, Pump House and Spillway with an idle local player. The table reports means for the two time columns and totals for grants and actions. This run preceded the replicated protection indicator and expanded fixed-kit tests.

| Mode | Difficulty | Games | First frag, s | Win, s | Gear grants | Upgraded actions |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DM | Normal | 6 | 4.53 | 101.64 | 41 | 284 |
| DM | Hard | 6 | 3.53 | 86.45 | 44 | 419 |
| TDM | Normal | 6 | 1.57 | 17.27 | 45 | 105 |
| TDM | Hard | 6 | 1.50 | 14.91 | 35 | 89 |

The three Normal TDM matches with seed 7919 recorded 57 upgraded actions against the historical 51. The first scorer's last selected item was Prism in eight of twelve team matches. That observation alone does not establish which item caused the frag. The short team games need pacing review with active players before changing score limits.

## Pursuit correction

The route planner now removes overlapping legs and keeps progress if a moving objective triggers a new plan on the same segment. The test checks vertical separation and corners before skipping the first node. The two Sunlock modes previously needed two and six recovery attempts per game. Both dropped to zero in `Saved/Unassisted/20261216-104640-29468`. The match and rematch reached the same outcome in all four map and mode combinations.

| Mode | Map | Win, s | Drops / returns | Upgraded actions | Recovery attempts |
| --- | --- | ---: | ---: | ---: | ---: |
| CTF | Sunlock | 57.283 | 1 / 1 | 1 | 0 |
| CTF | Cableworks | 90.722 | 3 / 3 | 18 | 1 |
| Relay | Sunlock | 96.806 | 3 / 3 | 0 | 0 |
| Relay | Cableworks | 56.566 | 1 / 1 | 0 | 0 |

The new CTF route on Cableworks used one recovery near the center in each game. At 57.766 seconds runner 10002 kept life 11 through the steering correction, traversed a pad, and was eliminated at 60.483 seconds. The next spawn was at 61.683 seconds. The telemetry review in `Saved/BotSupplies/20261216-104816-10120` checks that a correction never replaces a life. Review this center crossing and the longer CTF capture times with players. No change to map geometry or game timers was made.
