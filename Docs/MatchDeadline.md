# Match timing and overtime

The server now settles tied individual games after each scoring action. Previously it waited for the next update and could miss the first decisive lead if an opponent scored in the same frame. A trailing player who scores without taking the lead cannot win. Expiry and decisive scores share the same standings comparison for Deathmatch, Instagib and Surge. Team modes compare team totals. Capture the Flag also checks expiry before resolving a capture.

A tie at the deadline records one `round.overtime` event. The winning action locks the score and records one `round.win`. The regular HUD now distinguishes the next capture, the next team frag and taking the individual lead. Team goals remain visible during untimed play. The Surge setup uses points.

## Editor verification on December 16

Run `Tools\TestMatchDeadline.ps1` from PowerShell 7.4 or later. Each case runs a fresh UE process with the ordinary three-second warmup. The fixture seeds scores and lets the one-second game clock expire, then submits scoring actions directly. The runner checks the ordered JSONL stream and final score independently. The test does not evaluate aiming.

| Case | Expected and observed result |
| --- | --- |
| Human | The trailer advanced from 2 to 3 in a 4–4 tie. The player then won 5–4. The later bot attempt in the same frame had no effect. |
| Bot | The trailer also remained behind. The bot won 5–4 despite a same-frame player attempt. |
| TimedLead | A 5–4 leader won at expiry, below the target of 10. A late score made no change. |
| Untimed | Passing one second caused no overtime or victory. |
| Team | A 4–4 tie became 5–4 on the first team point. A duplicate attempt had no effect. |
| Capture | A tied flag match on Sunlock ended on the first legal overtime capture. A subsequent attempt left the team score at 5. |

All six passed with no telemetry drops. Four entered overtime exactly once. Five games produced one winning event each. The untimed game produced none. Local evidence is in `Saved/MatchDeadline/20261216-092027-50624/Results.json`. The tested editor module SHA-256 was `51D1B6B5067CC33D38D9233E0C6FCBF3CA4DDB5CE4CFA6DDA920C507544381EE`.

The same editor module also passed the full lobby journey, seven unit checks and all 21 unassisted match and replay combinations. A two-player dedicated server repeated both matches with four explicit votes. Local evidence is under `Saved/Unassisted/20261216-092137-46868` and `Saved/DedicatedReplay/20261216-092311-45444`.

## Full clocks, late joins and display

- `Tools/TestMatchClock.ps1` passed all 17 cases with deterministic editor ticks at 16 Hz, seeded standings and bot attacks suppressed. The test advances through every tick. Normal play remains uncapped. Deathmatch, Team Deathmatch, Capture the Flag, Instagib, Surge and Relay settled each one-minute lead at 60 seconds. Ties at 600 seconds went to overtime until the decisive action at 600.5 or 600.5625 seconds. Each clock showed all 16 final positive samples. Freeze, Instafreeze, free practice and untimed Deathmatch stayed open for 61 seconds. Salt Run completed its own 20-second buy phase and entered Live with 80 seconds. See `Saved/MatchClock/20261216-094120-45452/Results.json`.
- `Tools/TestLateClock.ps1` connected three independent loopback players to the editor dedicated server during warmup, live play and overtime. All saw the eight-second limit, goal of five, one overtime notice and the same 0–0–1 final standings after one scripted award to the late joiner. The server dropped no events. See `Saved/LateClock/20261216-094109-1952`.
- [Rendered checks](MatchFeed.md) cover both quality presets. Nine editor lobby tests include malformed and disabled limits. The newer editor reports malformed direct options and uses safe defaults. The packaged 093257 snapshot predates this extra input validation and the clearer labels for locked rules. Use the validated menu or server prompts for that package.
