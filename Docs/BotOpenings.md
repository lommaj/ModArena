# AI-3 opening scores and spawn protection

This report covers the older snapshot rivals. See [solo runner and active lineup tests](BotRivals.md) for the revised game, human-free comparisons and matched historical deltas.

The idle player changes the interpretation of the match results. In the archived run, **all 259 Deathmatch points** came from defeating the stationary player. In Team Deathmatch, **all 12 opening points** came from defeating the lone active bot on the stationary player's team. The two-bot side won all 12 team games. This makes the fixture useful for comparing pressure and equipment access. It cannot establish a fair score limit or a balanced matchup for active players.

## Reproduce offline

Use PowerShell 7.4 or later with the original [bot supplies](BotSupplies.md) Matches run. The source folder must contain the individual game logs and stats streams. A summary-only offline recheck folder lacks those inputs.

```powershell
.\Tools\TestBotOpenings.ps1 -ReviewRun 20261216-103702-42704 -SelfTest
$study = .\Tools\TestBotOpenings.ps1 -ReviewRun 20261216-103702-42704 -AsObject
$study.Games | Where-Object Mode -eq TDM | Format-Table Map, Seed, Difficulty, FirstPrismActor, FirstActor, FirstVictim, FirstSlot, FirstUseAgeMs
$study.HardMinusNormal | Format-Table
```

The script reads existing reports only. It requires all three standard arenas, DM and TDM, both difficulties and at least two matching seeds on one editor build. It checks each launched case against its log and verifies unique sessions, numbered lives, healing, health debits and event order. A point requires a lethal hit and death on the same tick. Team scores must follow the correct opponent's frag. The last point must produce the recorded ten-point win. The checker allows one fixed 60 Hz tick plus millisecond rounding on the one-second protection window. The supplied run recorded no damage earlier than 1,017 ms after a respawn in DM or 1,200 ms in TDM.

`-SelfTest` injects early damage, an impossible health debit, a same-side frag, a mismatched team point and a nine-point victory into an in-memory TDM copy. All five were rejected. The two-game source `20261216-102613-35380` also failed the complete-matrix check.

## December 16, 2026 archive

The original editor module was `34BB9474F6256327FA10D9CA8471E064EC710C1BCCE585DC905DE8F907E3CA8E`. Each row covers four ten-point games on seeds 7919 and 9371 at Normal and Hard. The local player had no recorded actions. A Prism opening requires the scorer's slot 7 action immediately before lethal damage on the same tick. Delayed effects can overlap actions, so this measures association. The event stream does not identify the action that caused each hit.

| Mode | Arena | First Prism pickup, ms | Prism openings | First Prism holder's side won | Idle deaths / points |
| --- | --- | ---: | ---: | ---: | ---: |
| DM | Foundry | 1,433–1,533 | 0/4 | 3/4 | 73/73 |
| DM | Pump House | 2,300–2,717 | 4/4 | 1/4 | 96/96 |
| DM | Spillway | 2,617–3,117 | 4/4 | 3/4 | 90/90 |
| TDM | Foundry | 567 | 4/4 | 4/4 | 20/45 |
| TDM | Pump House | 1,350 | 2/4 | 4/4 | 19/49 |
| TDM | Spillway | 1,417 | 2/4 | 4/4 | 19/52 |

In TDM the first Prism holder was always bot 10001. It opened every Normal match and both Hard Foundry matches. In the other four Hard matches, its teammate 10003 opened with a same-tick Pulse action. Bot 10002 was the opening victim in every case. The winning side's numerical advantage among active players is a confounding factor here.

Hard opened sooner in all six paired DM cases and four of six TDM cases. Match length decreased in four DM pairs and five TDM pairs. The largest difference came from Pump House DM seed 7919, which ended 70.628 seconds sooner on Hard. Foundry DM's two Hard openings followed the scorer's last recorded action by 633 and 616 ms. Those are examples where inferring a direct hit from the last selected item would be misleading.

For a pacing review, prioritize Foundry's first Prism route and Pump House's variable DM duration with a moving opponent. The test does not set a pacing threshold, change game settings or replace human feedback.
