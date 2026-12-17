## Player experience

A player starting a Salt Run bot match or hosting a local room can choose the short series or first to three with overtime. Keep the short format as the default. A compatible dedicated server offers the same decision when customizing the room. Both players can see the target before the match. During play, show the score, side, time remaining and phase. Label the overtime rounds OT1 and OT2, then label the deciding round FINAL.

## Behavior

- Finish regulation as soon as either side wins three rounds. At 2–2 raise the win target to four. Both sides get one attack in overtime. A sweep ends 4–2. If the sides split, the seventh round decides the series.
- The server owns scoring, the 20-second purchase phase, 80-second live deadline and four-second side swap. Award one point per winning side. Each eligible player receives the normal credits once. Maintain the survival rules for armor and equipped items. A spectator joining mid-round cannot collect that round's payout.
- Emit one salt.overtime event at 2–2 and one salt.decider event at 3–3. Keep the ordinary score and winner events so existing stats consumers can still show standings.
- On roster loss follow the existing reservation rules. A reset or rematch must clear the score, armor, balances and overtime state. Reopen the original target, require fresh votes and start with the original attacking side. Preserve unrelated score limits when leaving Salt Run.
- Check the frozen build and server capabilities before offering overtime. An older image must not silently launch a different series. Reject incompatible Salt kits before allocating a player slot.

## Automated checks

1. Cover the default, an explicit short series, invalid input, 3–0, 3–1, 4–2, 4–3 and a reset at 2–2. Check objective and elimination wins, role swaps, player ledgers and winner counts.
2. Exercise the desktop host choices and server startup checks for supported, absent and incompatible capabilities. Test both matching and mismatched clients.
3. On a dedicated server with two clients, compare the score and phase on all three peers, then vote again and confirm a clean first buy.
4. Run the long series from two independently extracted Windows clients against Docker. Use normal votes and game controls, verify all seven purchase windows, alternate winners, and compare the final 4–3 result with the saved telemetry. Confirm both seats return to a fresh room and quit cleanly.
