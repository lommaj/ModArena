## Player experience

In a solo Deathmatch, every opponent can move as soon as the match starts, including the one directly in front of the player. An opponent should close the gap when the player retreats, create space if the player rushes, and sometimes stop briefly before changing direction. Breaking line of sight should buy the player time. A wounded opponent can contest the shared health pickup.

## Behavior

- Run the active opponent logic in playable Deathmatch and Instagib matches. Keep free practice clear of opponents. Preserve the stationary first target in the original movement, balance and scripted verification scenarios.
- Use a real character capsule for movement and keep the visible impact rig aligned to it. Choose idle, forward, left or right motion from the measured velocity relative to the facing direction. Backpedaling reverses the forward cycle. Skip simulated bodies.
- Sample visibility every 120 ms on Normal and 80 ms on Hard. Face a visible player and allow a short reaction interval when reacquiring them. Once contact is lost, face the route ahead and investigate the last seen location for up to 1.4 seconds before resuming patrol. Require visibility to launch the next attack.
- Vary preferred spacing by opponent and remaining health. Alternate sideways movement at seeded intervals of 0.62 to 1.28 seconds, with short pauses when near the desired range. Check nearby obstacles before committing to a sidestep.
- Below 70 health, seek an available pickup. A successful pickup restores up to 35 health and uses the shared nine-second cooldown. Stop retrying an unreachable pickup indefinitely. Back out of stalled movement, try another direction and eventually change the patrol waypoint.

## Automated checks

1. Launch the built game at `/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=Foundry?Mode=DM?Profile=Foundry?Front=Match` with `-game -nullrhi -BotMatch -BotPatrol -DuelBotTest -UseFixedTimeStep -FPS=60 -nosound -unattended -nop4`. Repeat on PumpHouse and Spillway for obstacle coverage.
2. Require `DUEL movement complete` within the 12-second sample. The test moves the player across the home lane and measures the first opponent's actual displacement and velocity. Fail on a missing movement capsule, zero player crossings, displacement below 180 cm, or less than 0.16 seconds above 110 cm/s in either lateral direction while the player is visible. Treat an error, timeout or missing completion marker as a failure.
3. Run `./Tools/TestBots.ps1` and `./Tools/TestBots.ps1 -Match` to cover the previous patrol, pad, pursuit, obstruction, health, recovery and match fixtures. Keep their original fixed-target assertions. These regressions exercise the legacy fixtures separately from the active opponent test.

The headless check measures movement. Visual review should also confirm that feet follow the direction of travel, that turns line up with the visible player, and that a bot losing sight of the player stops facing through the wall.
