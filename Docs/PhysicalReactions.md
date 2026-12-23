# Physical hit reactions in 1.5.0

The [firefight and network review](Release150.md) covers the replay, server checks and player review. This page describes the pose response to [local impacts](https://github.com/lommaj/ModArena/issues/303), [arm protection](https://github.com/lommaj/ModArena/issues/304), [loss of balance](https://github.com/lommaj/ModArena/issues/305) and [follow-up hits](https://github.com/lommaj/ModArena/issues/306).

## Contact and recovery

`UArenaLocomotionAnimInstance::ReactToHit` converts the contact point and shot direction into the skeletal mesh's frame of reference. [The solver](../Source/ModArena/ArenaReaction.cpp) combines force along the shot path with torque from the contact offset. Each joint has a damped angular response. New hits add velocity to the existing motion. A hard stop removes the outward velocity without throwing away the return motion.

| Joint | Maximum full-body spring rotation |
| --- | ---: |
| Shoulder | 18° |
| Elbow | 24° |
| Hip | 14° |
| Shin | 25° |
| Torso | 16° |

These are limits on the impact component of the pose. The protective arm lift, balance recovery and normal locomotion also move the joints. The struck forearm can rise across the face, stay closer to the chest or reach outward as the shoulders turn. During a drop, the character can brace over the forward knee, turn inward around the weapon or reach out for balance. Wrist rotation uses the same left and right palm offsets as the weapon grip solver. Applying the response after the current weapon grip lets the hand leave the weapon and return to the correct grip as the impulse fades.

In editor and Development builds, tune the next lab impact with `ma.Lab.ReactionResistance` (0.7–1.6 times the natural frequency of 2.65 Hz) and `ma.Lab.ReactionDamping` (damping ratio 0.75–1.4). Both default to 1. The match path uses the defaults.

## Balance in combat and the lab

| Input | Response |
| --- | --- |
| Swinging leg, or planted leg below 0.5 strength | Corrective step |
| Planted leg at 0.5 to below 0.8 | Lower the hips into a brace |
| Planted leg at 0.8 or higher | In matches, kneel, step back into a lunge or catch balance sideways. The default lab fixture uses the braced knee. |
| Further hit of at least 0.6 while more than a quarter of the way down | Fold forward temporarily and extend the recovery |
| Airborne | Clear ground support and suppress drops |

Strength is normalized to 0–1. The support side stays fixed during a drop, including an interrupted rise. The game thread samples the floor under the knee and both feet. Pose evaluation uses these samples to solve leg reach, rear toe roll and the bracing arm for the current skeleton. If a floor probe misses, the solver uses the mesh's local zero plane. In combat the server selects support using movement, foot height and airborne state. In the lab the test selects support explicitly.

## Independent reactions in matches

For strong, planted leg hits the server picks a knee drop, a long backstep or a wider lateral step. The initial choice takes the character slot, life and impact into account. A heavy opening hit favors a knee. Each group of three isolated leg hits uses all three stances. The next group changes order and avoids repeating the previous choice at the boundary. Hits within the 1.55-second overlap window retain the stance.

Upper-body motion has its own sequence. The torso bends, rolls or twists in response to a hit, with partial head counter-rotation. During the drop the character can post a hand on the lead leg, keep the weapon tucked or extend an arm for balance. A follow-up can add a new flinch without moving the feet to another stance. The server sends the two choices in one byte per contact. Replaying a delayed burst uses the recorded choices. The internal knee weight describes the load phase for all three stances.

The standing catches use their own foot positions and sample the ground under both boots. Their hip displacement accounts for the slope correction already applied to the incoming pose. The brace and recovery end at the current locomotion and weapon pose.

## Match recovery

For an ordinary hit the effective strength is 0.48 plus 0.04 per point of damage, clamped to 0.50–1.00. Heavy and burst hits use 0.95. At 10 damage a planted leg can buckle. A swinging leg takes a corrective step instead. A subsequent impact can interrupt the rise. The full-body response expires within 2.15 seconds after the last hit. The owner's camera remains steady, while opponents see the same reaction used to validate shots on the server. See [hit registration](Release150.md#hit-registration) for rewind and cover checks.

During recovery the hips shift toward the planted foot before the trailing foot comes back under the body. The bracing hand releases ahead of the final weapon grip. Small changes in timing and load derive from the replicated contact and life so the same pose can be replayed after a delay. In editor tests on flat ground, ±14° slopes and a split step, the backstep lowered the hips by 28.76–31.78 cm and the sideways catch by 15.61–20.61 cm. The standing catches both kept the toe joints above the surface during the measured motion.

### Movement between hits

Grounded movement now uses velocity changes for acceleration and braking. The head leads changes of direction, the hips follow and the lower toe briefly supports a stop. Each roster mesh has its own weight, turn response and stop depth. An airborne character or one already dropping into a hit yields control to the jump or hit pose.

A surviving hit records the side, severity and server time for the most recently wounded arm and leg, plus a breathing response. The normal wound update carries these values to viewers. No per-frame joint messages are needed. Late viewers can see a limp after the short impact window has closed. A second hit on the same side carries forward a portion of its remaining severity. Freeze, death and respawn clear the injury.

- The arm eases its grip for up to five seconds. Both hands shift together so the support hand follows the weapon.
- For up to six seconds, an injured runner unloads that leg with a shorter swing and a dip as the boot bears weight. The solver reads toe height from the current stride after ground alignment. Standing still or leaving the ground removes the limp.
- The chest and neck respond to exertion for up to eight seconds. Lower remaining health increases the initial response.

The simulation keeps its movement speed, aim and damage rules. A changed body position can still change where a round connects because the server tests the posed character. A confirmed shot compresses the visible shoulder and raises the muzzle on separate springs. The first-person view has its own [weapon handling](FirstPerson150.md#weapon-handling).

### Death and follow-up hits

The server records the struck bone, bone-relative contact, strength, velocity, airborne flag and weakened limbs before stopping the runner. The receiving client seeds the visible pose and Chaos bodies together. It combines the recorded movement with each body's estimated translation and rotation from the last two evaluated poses. The local limits on limb velocity guard against discontinuities. The old 320 cm/s limit on overall movement is gone. Missing or unavailable bones fall back to the region or torso.

[Fall control](../Source/ModArena/ArenaFallControl.cpp) uses Unreal Physics Control between simulated bodies. A short torso drive resists folding. The hands reach along the projected fall and probe the floor or a wall. When there is a reachable step, a healthy foot tries to catch the weight. Sprinting and airborne falls skip that step. These controls can fail to reach the surface. They cannot suspend the body from a world anchor. They fade with time, impact severity, existing injuries and pelvis height. A follow-up strike releases the remaining drives before any branch is removed.

At default gore a fresh ordinary kill produces two small fragments at the hit. Existing cuts stay missing. Reduced gore keeps the body without loose chunks and the off setting also suppresses spray.

A detonation, rail or high-power precision shot can still trigger a full breakup. The precision exceptions are Modern Strike's Salt Prism, Circuit's Needle and the Relay Kite rifle. Reach, automatic weapons, melee, plasma, nonexplosive shrapnel and damage without weapon information use the ordinary fall. Freeze retains its own ice rules.

From 25 ms to four seconds after death the rendered fall responds to shot segments. The closest intersected physics body takes the impulse. A direct hit on an eligible branch can detach it at default or higher gore. A passing projectile can strike that body only once. A shot at the torso can move the body without severing unrelated limbs. The window survives an early respawn. Further hits do not restart the timer.

### Trying the new movement

In Gore Lab press **M** for another motion. Left-click the leg of a stationary intact target, then **Ctrl+left-click** the shoulder as the target drops. Use **T** for slow motion and **R** to reset. Ordinary lethal contacts on intact targets use the same fall controls. The lab keeps cursor traces enabled for subsequent hits. Breaks, blasts and the legacy comparison keep their own paths.

In matches a moving leg impact now distinguishes a low, loaded foot from a swinging foot. A loaded strike adds a signed weight shift and opposing arm swing. A sprint out of a planted stance releases the knee into a short stumble. The server sends the support decision with the existing hit event. The capsule and fire controls are unchanged.

Run `./Tools/TestFirefight.ps1 -FallStudy -PhoneDirectory <local-folder>` for the five staged Foundry examples. Add `-CheckOnly` for measurements alone. This fixture drives the approach and injects the contact, then observes the actual fall. It checks the first pelvis transform, simulated motion, local limb velocities, wrist reach, control lifetime and final drop. The separate `-Aftermath` run exercises ordinary weapon input and respawn.

These intersections use the already resolved shot or visual projectile path. The body cannot absorb a live shot, obstruct movement, apply damage or grant a second kill. The server replicates the death type. Clients simulate their own motion and fragments, so exact resting positions and later cuts can differ. This also means the presentation can miss an unreliable cue. The viewer tracks up to eight recent falls, then the existing bounded cleanup removes old remains.

### Diagnosing a playtest

Launch the editor game with `-ArenaMotionLog -ArenaStats` to correlate local motion samples with the ordinary match event stream. The optional `-AbsLog` and `-UserDir` arguments keep evidence separate from other sessions. This diagnostic is compiled only for the editor. An existing packaged desktop build cannot emit these samples.

Look for `MOTION` lines. The start entry identifies the map and mode. Subsequent entries identify the mesh, simulation and tick state, measured speed in cm/s and positions in cm. The monitor samples five times per game second. It records falls and flags unusual poses or speeds on live characters. A positive `footAbove` means the higher visible foot is above the pelvis. A value of −999 means neither foot was available. The same sentinel in `floorGap` means the downward visibility trace found no surface. Steps, moving platforms and launch pads can yield brief high values. Check several consecutive samples for the same mesh and compare them with nearby damage, death and respawn events.

## Repeatable checks

Run the [automation tests](../Source/ModArena/ArenaReactionTest.cpp) in the Unreal editor test runner with the template and roster assets installed.

- `ModArena.Reaction.Dynamics` checks mirrored responses, contact offset, reversed force, resistance, damping, guard lift and counterbalance, leg loading, follow-up hits through rising, airborne suppression, saturation and expiry.
- `ModArena.Reaction.Pose` checks arm lift and return to a synchronized control for Pulse and Spark. It compares left and right drops on flat ground, ±14° ramps and a 12 cm split tread. Finally, it compares all skeletal transforms against a control under eight consecutive frames of simultaneous maximum match impulses on the right arm and left leg.

Both tests passed on December 22. The pose test checked toe clearance throughout all 38 frames of each drop. During the support checks, knee joint centers measured 6.80–7.01 cm above the surface. Toe centers measured 1.25–1.26 cm at the end of the drop. The supporting wrist was 13.36–13.37 cm from the forward knee center. The palm center was within 0.007 cm of the target 7 cm directly above that joint. These are skeletal distances. Player review checks the visible surfaces of boots, clothing and gloves.

The 3 cm displacement limit applies only to the older low-amplitude control in the test. Live combat uses the full-body solver. The roster test also replays a delayed leg and torso burst and checks the forearm guard, knee, collapse, pelvis displacement and recovered grip on each of the eight skins.
