## Player experience

An animated, three-dimensional energy core sits below and to the right of the reticle during play. The player can identify the selected kit from its outline and motion even with color or bloom turned down. Running, jumping and landing move the cradle while the camera stays steady. The inner ring accelerates on a pulse, the core regains its size and brightness as it recharges, and a confirmed contact adds a separate accent.

## Behavior

- Show one camera-attached model for the locally controlled player in matches and free runs entered through the desktop lobby. Use a layered cuff, segmented enamel cradle, independently rotating ring and suspended faceted core. Keep the center of the view, movement readout and objective cues clear.
- Use a six-sided mint core for the normal kit, a long blue crystal with two orbital segments for Instagib and Instafreeze, and a lime core with five segments for Surge. The Salt Run variants are Spark with eight amber rays, Wave with a wide blue core and concentric rings, and Prism with a three-sided pink core. Show the server-confirmed kit through Buy and Live, keep the prior model on a rejected purchase and return to Spark on the next Buy.
- Follow the active camera immediately. Smooth movement, turning and vertical motion independently of frame rate. Let motion settle at rest. Reduce sway and flash intensity with reduced effects and retain the shape and charge cues. Frozen players cannot initiate a pulse. A hit confirmation must come from authoritative feedback.
- Hide the player's own model and light during setup, menus, clean view, travel, death, spectating and results. A permitted first-person spectator sees the followed teammate's confirmed kit. Restore the current selection on return. Discard stale motion and action feedback after a respawn or new match. Keep first-person art out of the damage lab and dedicated servers.
- Give Pulse a short mint streak, Tide paired blue arcs and Nova an amber star pattern. A secondary burst spreads multiple short streaks. Add a brief puff on contact, leave open air clear and retain the continuous beam effect only in beam playlists. Use the resolved contact event for all cosmetic motion. Reduce brightness and particle count with reduced effects.
- Keep the model within the first-person depth range at walls, corners and low ceilings. Retain readable shading in sunlight and shadow. Prevent the local light or shadows from exposing the player's position to others. No model part participates in collision, navigation, scoring, movement or hit detection.

## Automated checks

The following checks define acceptance. They require rendered frames for visual assertions.

1. Capture desktop matches on an indoor map, Spillway, Conduit and Saltworks. Verify the six standard and conversion variants plus Tide and Nova, including both beam playlists. Switch Salt kits during Buy, attempt a rejected switch during Live, then advance a round. Compare the shown variant to the replicated kit at each step.
2. Sample idle, running, strafing, jumping, landing, turning, both recovery intervals, a confirmed contact and a miss at different frame rates. Verify continuous motion, a distinct confirmation and return to the resting envelope. Compare camera transforms and match outcomes with the presentation hidden.
3. At 80, 106 and 125 degrees of world FOV, check 16:9 and ultrawide captures against a nearby wall. Run quality and competitive profiles with reduced effects on and off. Fail on clipping, reticle overlap, missing surfaces, unreadable charge, an unintended world light or a stale model in hidden states.
4. In standalone and two-client sessions, repeat menu, clean view, elimination, spectator handoff, respawn, results, rematch and travel. Check component counts after each cycle and after collection. Require one active local set, no remote or server copies, no stale glow and no changes to collision or server outcomes.
