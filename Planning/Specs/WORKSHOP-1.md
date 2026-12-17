## Player experience

The base playlist offers Deathmatch, Team Deathmatch and Capture the Flag. A separate browser explains what each bundled conversion changes, where it can be played and how to win. Players can inspect an option without changing their match, enable it deliberately and restore the base game from the same flow.

## Behavior

- Present each available conversion with a recognizable name, objective, supported maps, rule changes and any required content. Distinguish a bundled conversion from a community rules profile. Explain missing requirements before launch.
- Keep browsing, highlighting and backing out free of side effects. On explicit enable, resolve one compatible selection. Update the mode, arena, rules, available switches and objective together. Prevent invalid combinations from reaching travel.
- Respect conversion-specific requirements such as Conduit for Surge and Saltworks for Salt Run. Surface forced kits, freeze objectives and timing changes when relevant. The host's resolved selection is the one joined players see.
- Returning to base restores a compatible base map, profile and playlist. Remove conversion-specific pawn, HUD, scoring, switches, equipment restrictions, timers and queued travel options. Preserve unrelated graphics and input preferences.
- Support keyboard and pointer navigation, visible focus, unambiguous active state and a useful explanation when a mode cannot be enabled.

## Automated checks

1. Launch a clean lobby. Assert exactly the three base playlists in base rotation. Traverse every bundled card by keyboard and pointer, cancel selection and compare effective match settings before and after browsing.
2. Enable each available conversion and verify its advertised objective and compatible arenas against the actual match. Check that an unsupported arena or missing dependency cannot start silently.
3. Run a conversion, return through results, restore base and launch a different base playlist. Compare effective rules, mode classes, HUD, movement, scoring and reset state with a fresh base match.
4. Repeat a conversion switch while hosting. Verify guests see the selected map and mode, and confirm that rematching or returning to setup does not accidentally reactivate a disabled conversion.
