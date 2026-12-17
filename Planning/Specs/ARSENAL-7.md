## Player experience

An uncapped player and a player on a lower frame rate should have the same sustained action rate. Holding a button must not accumulate a burst of unused actions from a pause, hitch, empty slot or release. Each accepted action still costs its ordinary charge and produces one corresponding owner cue.

## Behavior

- Sample input on game frames. Carry only a bounded scheduling remainder when a repeated action falls between frames. Accept at most one input per frame and keep the server authoritative. Do not let early or repeated requests bypass a cooldown.
- Preserve single presses, alternate actions, charge costs, item changes and the timing rules supplied by each catalog. Avoid storing credit for time spent idle. Keep normal rendering uncapped.
- Validate the entire base inventory and both Circuit input paths at 30, 60, 144 and 480 simulation ticks per second. Do not interpret these editor steps as achieved rendering rates.

## Automated checks

Use ordinary input on a fixed-duration hold on a starter, a short-delay charged slot and a channel slot. Compare the number of accepted actions across simulation steps, allowing one boundary event. Check a release and restart and compare audio cues, charges and server events. Verify rejected requests at short and ordinary cooldowns. Check server rejection on duplicate requests, including an independent client. Record baseline and retest evidence. Leave live player pacing feedback on the corresponding catalog review.
