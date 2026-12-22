# Foot contact on uneven ground

[Issue #299](https://github.com/lommaj/ModArena/issues/299) calls for checking each contestant's feet and weapon grip during changes of direction. The [shared locomotion instance](../Source/ModArena/ArenaAnimInstance.cpp) applies a visual correction after the normal animation, aiming and weapon grip.

## How it works

The game thread checks the floor under each ankle using short vertical traces. A third trace at the center measures normal capsule clearance on uneven surfaces. The [leg solver](../Source/ModArena/ArenaGroundPose.cpp) uses a smoothed plane for each foot. It tilts boots with the floor and bends the knee in its animated direction without stretching either leg. The pelvis follows the lower foot so the upper body and both hands move together. The correction fades as the toe lifts during a stride.

The authored pose passes through on level ground. Airborne motion clears the correction. The probe skips hidden meshes, scene-capture-only meshes, ragdolls and dedicated servers. The solver changes no movement, collision, hit processing or replicated state.

Both feet need support within 27 cm above or below the mesh origin. The surface must block pawns, have an upward normal component of at least 0.71 and have no physics simulation. Vertical adjustment is limited to 16 cm down and 20 cm up. At ledges and larger drops the pose blends back to the unmodified animation.

## December 22 headless results

Both `ModArena.Cast.RosterGround` and `ModArena.Cast.LocomotionAnim` passed. Ranger, Visor, CT, T, Xan, Commando, Trooper and Cryo use the same skeleton. Each produced the following results.

| Check | Result per skin |
| --- | --- |
| Flat floor with 2 cm clearance | Every bone matched the control pose within 0.001 transform tolerance. |
| Standing on slopes of +16° and −16° and across a 12 cm step | Maximum ankle clearance error 0.001 cm. Maximum slope angle error 0.002°. |
| Left and right strafes at 520 cm/s on a 10° slope | 49 toe contact samples. Maximum clearance error 0.092 cm. |
| Hands, collision and jumping | The relative hand transform held with Pulse. The mesh position and collision setting stayed fixed. Jumping cleared the correction. |

Clearance error measures the bone's distance from the surface relative to its authored height. It does not measure the rendered boot sole. The strafe test samples the settled portion of each direction after a reversal. The step test places the feet on adjacent treads. The player approved visible stair contact in the December 22, 2026 character review for [#299](https://github.com/lommaj/ModArena/issues/299).

## Reproduction

Run the following from the project root with a current editor build. The [contact test](../Source/ModArena/ArenaGroundPoseTest.cpp) creates two synchronized copies of each roster character, placing test geometry under one of them. The other supplies a reference pose for the flat-floor comparison, hand alignment and toe clearance.

```powershell
$editor = "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$map = '/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup'
& $editor "$PWD\ModArena.uproject" $map -game -nullrhi -unattended -nosound -NoShaderCompile -NoLiveCoding -NoSteam -NoMessaging -DisablePlugins=ModelContextProtocol '-ExecCmds=Automation RunTests ModArena.Cast.RosterGround+ModArena.Cast.LocomotionAnim' '-TestExit=Automation Test Queue Empty'
```
