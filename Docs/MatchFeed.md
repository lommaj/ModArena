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
