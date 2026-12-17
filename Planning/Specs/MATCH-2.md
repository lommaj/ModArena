## Player experience

A fresh desktop launch should open a usable lobby. A player can choose an arena and mode, start a populated match, see the score change, finish, play again and return to setup without opening a console or restarting the game. The automated journey should notice the same missing controls, blank screens and stalled matches a player would encounter.

## Behavior

- Resolve the shortcut or the distributed launch configuration, including executable, project, map options, working directory and window size. Fail clearly if it bypasses setup or uses stale files. Keep test-only logging and isolation options separate from the launch behavior under review.
- Interact through the same visible controls a player uses. Exercise pointer hit testing and keyboard navigation independently. Verify focus, highlighted choice, compatible map and objective before starting. Direct travel, changing score variables or invoking button handlers directly cannot prove this journey.
- Wait for observable transitions through setup, countdown, live play, standings and results. Require real opponents in a populated playlist, a score earned through play, an updated visible score and a winner consistent with the final standings. Keep the player camera and underlying match input inactive behind menus.
- Select rematch, verify retained choices and a new scoreless round, then return to setup and launch a different selection. Confirm pointer visibility and keyboard focus recover after travel. End through the visible quit control.
- Bound every wait. Save the failed step, expected state, observed state, launch arguments, log and latest rendered frame. Use an isolated test session and clean up only its processes and temporary settings.

## Automated checks

1. Run the desktop entry point at its shipped size using keyboard only. Repeat with pointer selection at a different window size. Capture setup, the chosen values, countdown, live roster, first score, final result, rematch and return.
2. Cover at least one individual match and one team or conversion route. Confirm populated opposing sides, match progression and consistent visible scores. Open and release live standings and ensure no duplicate overlay remains.
3. Check regressions with a missing opponent, an unresponsive selection, a stale launch target and a results control that fails to travel. Each must fail at the relevant checkpoint within its timeout.
4. Verify exit, process cleanup and preserved user settings. Report headless rule checks separately from a rendered desktop pass.
