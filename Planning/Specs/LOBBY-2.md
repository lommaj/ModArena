## Player experience

Starting a solo team match from the lobby should put the player on a two-person team facing two opponents. The other three players have names and scorecards. The match should start without waiting for another human, play through its normal rules and reach a result. The setup screen remains available before the player commits. Holding Tab during Salt Run should show the scoreboard without a second banner over it.

## Behavior

- In standalone team matches, add three controller-driven runners after setup closes and warmup finishes. Give them the same movement, collision, visibility and scoring rules as the local player. Preserve the existing Team Deathmatch and Capture the Flag behavior. Do not add these local bots to network sessions or free practice.
- In Freeze and Instafreeze, pursue active opponents, give frozen teammates priority and stay close once thawing begins. The usual two-second proximity and line-of-sight check, brief protection after thawing and team elimination rules determine the outcome. Instafreeze retains its single-contact variant. A team win awards no individual frag points.
- In Salt Run, notify the roster after adding the bots so both teams can enter Buy. Have bots choose affordable kits through the player transaction. Reset movement plans at Live, approach the two sites using the map's tested lanes and rotate defenders toward a breached site. Preserve the normal five-second uncontested hold, elimination and timeout rules.
- Keep the normal round-end delay, alternating roles, credits, kit reset and spectator behavior. The first team to two rounds enters Results. While lobby setup is open, suppress purchases, contact, objective updates and the match banner.

## Automated checks

1. Run `./Tools/TestSoloModes.ps1` with a built Windows editor. Select a single case with `-Mode FREEZE`, `-Mode INSTAFREEZE` or `-Mode SALTRUN`. Each case uses the front-end match URL, the standard game mode and a 60 Hz fixed step, with separate logs and stats. The default child process timeout is 180 wall-clock seconds.
2. Require the expected map, mode and goal, three added bots, a balanced four-player roster, successful bot contact and exactly one winning event belonging to the winning team. Fail on a wrong score, missing results, runtime errors, dropped stats or timeout.
3. For both ice modes, require at least two freeze events, every losing teammate frozen and no frag awards. The existing network ice test separately checks thawing and protection.
4. For Salt Run, require two or three live rounds, three bot purchases per round, arrival at a site, switched attacking sides in round two and a final `Results` phase caused by `MatchWon`. Fail if a team receives a point outside the round count.
5. Run `./Tools/TestTeamBots.ps1` separately for Team Deathmatch, capture and defense regressions. The solo mode tests start with `?Front=Match` and do not exercise mouse navigation, a hosted lobby or the rendered scoreboard.
