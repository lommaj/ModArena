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

The editor's `ModArena.QA.VisualAudit` accepts `-VisualAudit -StrafeFilm=<fresh-directory> -UseFixedTimeStep -FPS=30` in Pump House practice. It captures a close-up and full-body reversal per model. The roster materials use 2048 by 2048 linear occlusion maps baked from each skinned mesh in Blender with a 9.2 cm local ray distance. The maps modulate indirect light and add up to 18% darkening in narrow creases.

## Shoulder deformation

The original Xan shoulder shell had right calf influence, and several shoulder caps followed forearm rotation. After editing a roster mesh, run `Tools/TestRosterShoulders.py` in the editor commandlet to check the source weights. The vertical limits assume this roster's standing reference pose and centimeter scale.

The armed animation blends out the large torso rotations of unarmed strafing before solving the weapon grip. The locomotion test checks both collarbones during repeated reversals at 30 Hz with rifle and launcher grips. Add `-ShoulderReview` to the strafe capture command for a 16-second close-up of all eight characters, with Commando at 4 seconds and Xan at 6 seconds.

## Listen server check

On December 21, `Tools/TestListenRoom.ps1 -Motion -Port 17923` passed in run `20261221-161606-28376`. Both peers observed the other Ranger's animation clock advancing through idle, forward movement, right strafe and idle. The host measured 51.4 cm of rightward travel and the guest measured 50.5 cm. This checks two local processes using loopback. It does not measure internet latency or rendered foot placement.

## December 22 baseline for [#299](https://github.com/lommaj/ModArena/issues/299)

The editor passed `ModArena.Cast.LocomotionAnim`, `ModArena.Gear.HandsAndGrips` and the [shoulder weight check](../Tools/TestRosterShoulders.py). Every rig recorded the same mean toe drift at 820 cm/s on level ground, 38.4 cm/s to the left and 87.9 cm/s to the right. Each weapon and rig combination below passed repeated reversals with less than 10 degrees of collar rotation per 30 Hz tick, less than 0.5 degrees of aiming error and less than 1 cm of support-hand separation where the weapon uses both hands.

| Rig | Upper vertices checked | Weapon poses tested | Next live check |
| --- | ---: | --- | --- |
| Ranger | 10,203 | All nine base weapons | Remote launcher reversal and recoil |
| Visor | 8,018 | Pulse, Vortex | Grip changes while moving |
| Commando | 9,063 | Pulse, Vortex | Unreal Shooter primary and alternate fire |
| Xan | 11,055 | Pulse, Vortex | Shoulder shell during fast Unreal Shooter reversals |
| CT | 9,428 | Pulse, Vortex | Modern Strike rifle reload |
| T | 9,431 | Pulse, Vortex | Modern Strike rifle reload |
| Trooper | 9,547 | Pulse, Vortex | Squad Fortress launcher recoil |
| Cryo | 9,853 | Pulse, Vortex | Freeze Tag weapon through freeze and rescue |

In two four-bot Foundry matches, `-RivalRotationProof -RivalGripProof` sampled the active pose after 1.5 seconds of steering and weapon selection. All eight samples matched the equipped weapon. Seed 91 covered Pulse and Vortex. Seed 7919 added Eclipse. These sessions used Ranger and Visor. Local evidence is in `Saved/RivalRotation/20261222-001902-40252` and `20261222-001943-37048`.

### Remote players on all eight rigs

Run the five editor checks in sequence from the project directory. The original `-Motion` check still runs a Foundry deathmatch with Pulse.

```powershell
foreach ($pack in 'arena','circuit','salt','relay','freeze') {
    .\Tools\TestListenRoom.ps1 -MotionPack $pack -Port 18648
}
```

Both controllers send forward and right input. Each process checks the other player's mesh, active animation clock, movement along the expected axis, equipped weapon attached to `hand_r`, and matching grip style through idle, forward jog, right strafe and stop. The Salt pair buys Wave before the round goes live. The Relay pair selects Anchor. Distances below cover the right strafe sample, with the observing process named in each column.

| Pack | Equipment | Host observed | Guest observed | Run in `Saved/RoomProof` |
| --- | --- | --- | --- | --- |
| arena | Pulse | Visor 51.4 cm | Ranger 50.0 cm | `20261222-004000-40520` |
| circuit | Duet | Xan 51.4 cm | Commando 54.0 cm | `20261222-004012-32008` |
| salt | Wave | CT 58.0 cm | T 50.6 cm | `20261222-004210-10372` |
| relay | Anchor | Trooper 53.2 cm | Trooper 51.6 cm | `20261222-004012-30800` |
| freeze | Rime | Cryo 51.4 cm | Cryo 53.5 cm | `20261222-004027-28044` |

The standard deathmatch also passed in `20261222-004044-4280`. These headless loopback checks leave rendered contact, recoil, reloads, rapid direction changes on uneven terrain and internet latency for separate review.

## Earlier verification

The December 17 editor build after Studio107 passed `Tools/TestListenRoom.ps1 -Motion -Port 17923` in run `20261217-003036-2684`. Two processes joined via loopback, readied, played and left. Each sent forward and lateral input through its own controller and checked the other player's Rook mesh and playing animation node. The test requires signed velocity above 125 cm/s and at least 48 cm of travel in each direction, with stable idle samples before and after movement.

| Observer | Forward distance | Right distance | Stopped |
| --- | ---: | ---: | ---: |
| Host | 51.4 cm | 51.4 cm | 0 cm/s |
| Guest | 49.8 cm | 48.3 cm | 0 cm/s |

Both observers read idle, forward jog, right jog and idle in order. Lobby units passed separately. This headless check establishes animation selection and displacement. Final rendered pose quality remains part of contestant review. Studio107 was already frozen and does not contain this fix.
