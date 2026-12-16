## Player experience

The lobby explains how to win and offers a short match and a full-length match where the mode allows it. Players see the active target, score and remaining time in play. At zero, a leader wins or tied leaders enter a clearly marked sudden death. The game presents the winner and final standings automatically.

## Behavior

- Display the scoring unit that decides the match. Count individual frags in Deathmatch and Instagib, team frags in Team Deathmatch, captures in Capture the Flag and points in Surge. Preserve team elimination in Freeze and Instafreeze and the separate Buy, Live and round clocks in Salt Run. Free run stays untimed and unscored.
- Resolve the selected limits on the server using the playlist, profile and supported lobby choices. Show locked values where the mode fixes a limit. Reject invalid values or report a safe fallback. An explicitly disabled clock has no countdown or time-based finish.
- Start the match clock at live play, after lobby and warmup. Replicate the effective settings, scores, clock and overtime state to existing and joining players. Show the last positive second until the deadline and never display negative time.
- A valid score that reaches the target ends the match immediately. At expiry with no earlier finish, award the win to the unique leader. If the leading score is tied, preserve scores and enter overtime once. A decisive lead in the same scoring unit resolves the tie. A non-scoring action or a score still below the lead cannot decide it.
- Use one authoritative order for scoring and deadline events, including bot scores. Publish one winning event, freeze final totals and block further score changes. Reset the clock, scores, winner and overtime on rematch while retaining the chosen rules.

## Automated checks

1. Start short and full-length presets using the lobby. Compare the displayed target and clock with the server and two clients, including one joining after warmup. Check fixed-rule modes, invalid limits, an untimed match and free run.
2. Exercise human and bot winners, a team target, a last-second capture and a timed lead below the target. Verify the correct scoreboard unit, one winner and no score change after results.
3. Force tied individual and team deadlines. Assert one overtime transition, no premature win for a trailing scorer and a single winning event at the next decisive score. Repeat at the exact deadline with two score attempts on the same tick.
4. Rematch from results. Require a fresh countdown, zero totals, original limits and no overtime or winner. Check the rendered score and time presentation on both quality profiles.
