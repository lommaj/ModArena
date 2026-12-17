## Player experience

Opening ModArena should feel like setting up an arena match. From the first screen, select a playlist, map, rules, score or clock, then start solo without a console or a second machine. Free practice, settings, mods and multiplayer are separate choices.

## Behavior

- Use one launch contract for the shortcut and regression test. Show the setup screen on first boot, after leaving play and on a failed join. Spend no time on the match clock and give no points while choosing.
- Offer Deathmatch, Team Deathmatch and Capture the Flag as core choices. Limit the map picker to playable arenas, explain fixed rules, and carry the last choices across rematches. Explicitly activating a conversion may replace the arena and objective.
- Make hover, click, arrow navigation, Enter and Back operate the same actions. Release pointer capture in menus and restore game input only after travel. Prevent duplicate starts.

## Automated checks

Run the desktop launch URL with -LobbyProof. Verify no opponents or scoring before input, change the game and switches, choose a one-point game, wait through countdown and assert a live roster. Test practice and return after a conversion separately.
