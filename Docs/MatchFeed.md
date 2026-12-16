# Match feedback

The three most important recent notices appear on the HUD. The server assigns a serial number to each notice and keeps six. Players see flag changes, rescues and changes of phase ahead of routine combat. Pickup feedback stays with its recipient. Announcements expire on server time and a respawn clears stale cues. There is no dependency on a stats file or network collector.

Follow the objective pointer for the flag, return, escort or recovery route. Freeze uses the nearest frozen teammate. Hold Tab for standings. F7 clears optional indicators while essential purchase and results controls remain available.

## Verified on December 16

- `Tools/TestMatchFeed.ps1` exercised a flag take, drop, recovery, score, respawn and expiry, a two-second thaw, and Salt Run's 20-second purchase phase transitioning to play. See `Saved/FeedTest/20261216-093201-32968`.
- `Tools/TestLobby.ps1 Units` includes 80 feed entries, repeated serials, priority, bounded retention and expiry. Nine lobby tests passed in `Saved/LobbyTest/20261216-094105-45452-Units`.
- Run `Tools/TestMatchFeed.ps1 -Modes CTF -Layout -Width 1920 -Height 1080` on the editor build. The layout checks use drawn text and canvas positions. They check safe margins, intersections, foreground contrast of at least 4.5 to 1 against the backing, a five-capture goal, a score change from zero to one and a countdown from 05:00 through 04:57. They cover normal play, Tab and clean view. Results are in `Saved/FeedLayoutChecks.log`.

| Profile | Tested sizes |
| --- | --- |
| Quality | 1024 × 768 and 1920 × 1080 |
| Competitive | 2560 × 1080 and 3840 × 2160 |

## Long names in the match feed

When two aliases share a FRAG row, the HUD measures the pair with the current font. It preserves short names and shortens the middle of a long name, keeping its last two characters. Unused space goes to the longer name.

The editor layout test replaces one visible row for 0.4 seconds with two 20-character names ending in 01 and 02. It uses the regular drawing path and leaves scores and announcements alone. The rendered CTF checks in `Saved/FeedTest/*-18300` retained both suffixes. The calculated font heights were 12.05 pixels at 1024 × 768, 20.69 at both 1080-line sizes and 41.38 at 3840 × 2160. All four passed the geometry, standings, clean view, clock, score and contrast checks. The 15-test suite also checks local names and unequal lengths.

These checks exercise display logic. A player's judgment of combat readability remains a separate review.

## Capture the Flag readout

The left panel shows an arrow, distance and your current task. Both flag rows remain visible while you respawn. Each shows the flag color in words and whether it is home, carried by you, with another player or dropped. A dropped flag counts down on the match clock. If the countdown runs out before the server sends an update, the row says **RETURNING** until the server confirms the flag is home.

If both flags are away, recover your flag first. **YOU CARRY** stays visible beside the opposing flag while you do this. Once your flag is home, the arrow points to your scoring zone. If a teammate carries the opposing flag, the arrow directs you to escort them. Live standings repeat the task, capture goal and flag status under each team's score. Hold the standings key (Tab by default) to bring this up even in clean view.

F8 shows camera, field of view and mouse controls between the left panel and the feed. Notices get a separate strip beneath the controls. When the standings are open, an active return vote moves above the board so it cannot hide the last players in the list.

### Regression checks

Run `Tools/TestLobby.ps1 Units` on an editor build. `ModArena.Lobby.FlagReadout` covers both teams, possession changes, a missing player ID, late replication, distinguishing suffixes on long names, and the layout at 1024 × 768, 1280 × 720, 1920 × 1080, 2560 × 1080 and 3840 × 2160.

Run `Tools/TestMatchFeed.ps1 -Modes CTF -Layout -Width 1280 -Height 720` for the rendered check. Adjust the two dimensions to repeat at another size. The fixture presses F8, takes the opposing flag, opens live standings, returns to play, drops the flag, enters clean view, scores and closes F8. It uses the normal HUD font and checks the bounds of the drawn feed text and F8 captions. Look for `FEED flag`, `FEED F8`, `FEED layout standings`, `FEED layout clean` and `FEED verified CTF` in `Saved/FeedTest/<run>/CTF.log`.

The geometry test uses the same screen anchors as the HUD. At 1280 × 720, the flag panel clears the left side of F8 by 21.3 pixels. The right side of F8 clears the feed by 8.9 pixels. The vote panel clears the top of standings by 8.9 pixels. These are calculated margins. The single-player render fixture has no other player to trigger a return vote.

On December 16, `ModArena.Lobby.FlagReadout` passed in `Saved/LobbyTest/20261216-184626-8940-Units`. The headless checks in `Saved/FeedTest/20261216-184639-2500` also passed for CTF, Freeze and Salt Run.

The December 16 editor also rendered the complete flag sequence on four viewports. Each run required F8 to draw before possession, both flags to start at home, the same flag to show possession, a running drop countdown and home again, plus a capture on the clock and live standings and clean view in between. A missing transition fails the test.

| Viewport | Graphics | Run under `Saved/FeedTest` |
| --- | --- | --- |
| 1280 × 720 | Quality | `20261216-184904-22264` |
| 1920 × 1080 | Quality | `20261216-184916-18708` |
| 2560 × 1080 | Competitive | `20261216-184927-8312` |
| 3840 × 2160 | Quality | `20261216-184938-43192` |

These HUD changes followed the Roster101 desktop package.
