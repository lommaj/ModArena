# Remote movement on a player host

A guest could slide across the host's screen in the idle pose. The host has authority over remote humans, so the old client-only branch never updated their movement clips. Player hosts now use the same velocity and facing logic for a remote living human. Bot movement, local control, frozen or downed contestants and dedicated hosts keep their existing paths. No additional state travels over the network.

## Roster movement and foot contact

The eight directional mannequin jogs each cover three strides at 600 cm/s. Their first frames land on different parts of the stride. The motion proxy scales playback against that speed and aligns the left stance when it changes direction. The gameplay acceleration, capsule and replicated velocity stay unchanged.

`ModArena.Cast.LocomotionAnim` measures both feet on all eight roster meshes at 60 Hz. It estimates sliding by comparing the left toe's lateral velocity against the opposite of the capsule velocity while the toe is within 3.5 cm of the ground. The December 21 editor run at 820 cm/s produced these mean absolute speeds after the initial blend.

| Direction | Previous timing | Corrected timing |
| --- | ---: | ---: |
| Left | 307.4 cm/s | 38.4 cm/s |
| Right | 397.8 cm/s | 87.9 cm/s |

The test fails if drift reaches 15% of travel speed, the pelvis leaves its expected range or either foot stops moving. These measurements cover flat ground. Ramps, steps and rapidly changing directions still need visual review.

The editor's `ModArena.QA.VisualAudit` accepts `-VisualAudit -StrafeFilm=<fresh-directory> -UseFixedTimeStep -FPS=30` in Pump House practice. It captures a close-up and full-body reversal per model. The roster materials use 2048 × 2048 linear occlusion maps baked from each skinned mesh in Blender with a 9.2 cm local ray distance. The maps modulate indirect light and add up to 18% darkening in narrow creases.

## Shoulder deformation

The original Xan shoulder shell had right calf influence, and several shoulder caps followed forearm rotation. After editing a roster mesh, run `Tools/TestRosterShoulders.py` in the editor commandlet to check the source weights. The vertical limits assume this roster's standing reference pose and centimeter scale.

The armed animation blends out the large torso rotations of unarmed strafing before solving the weapon grip. The locomotion test checks both collarbones during repeated reversals at 30 Hz with rifle and launcher grips. Add `-ShoulderReview` to the strafe capture command for a 16-second close-up of all eight characters, with Commando at 4 seconds and Xan at 6 seconds.

## Listen server check

On December 21, `Tools/TestListenRoom.ps1 -Motion -Port 17923` passed in run `20261221-161606-28376`. Both peers observed the other Ranger's animation clock advancing through idle, forward movement, right strafe and idle. The host measured 51.4 cm of rightward travel and the guest measured 50.5 cm. This checks two local processes using loopback. It does not measure internet latency or rendered foot placement.

## Earlier verification

The December 17 editor build after Studio107 passed `Tools/TestListenRoom.ps1 -Motion -Port 17923` in run `20261217-003036-2684`. Two processes joined via loopback, readied, played and left. Each sent forward and lateral input through its own controller and checked the other player's Rook mesh and playing animation node. The test requires signed velocity above 125 cm/s and at least 48 cm of travel in each direction, with stable idle samples before and after movement.

| Observer | Forward distance | Right distance | Stopped |
| --- | ---: | ---: | ---: |
| Host | 51.4 cm | 51.4 cm | 0 cm/s |
| Guest | 49.8 cm | 48.3 cm | 0 cm/s |

Both observers read idle, forward jog, right jog and idle in order. Lobby units passed separately. This headless check establishes animation selection and displacement. Final rendered pose quality remains part of contestant review. Studio107 was already frozen and does not contain this fix.
