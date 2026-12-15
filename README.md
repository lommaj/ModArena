# ModArena

[Parallel work plan](Planning/ROADMAP.md) · [Development backlog](Planning/BACKLOG.md) · Run `.\Tools\Backlog.ps1` for ready tasks.

Double-click **ModArena Demo** on the Windows desktop. The shortcut runs the latest locally built game through Unreal Engine 5.9. Allow time for shaders on the first launch. This is a single-player prototype, with a separate effects lab.

## Foundry

Reach 12 frags. Dodge orange projectiles, cross the green center pickup for health and use the glowing arrows to reach the two upper lanes. The timer stops at the frag limit.

| Control | Action |
| --- | --- |
| WASD and mouse | Move and look |
| Hold Space | Chain jumps. Turn into a strafe to accelerate in the air |
| Left mouse | Repeat pulse |
| Right mouse | Heavy burst |
| F3 | Restart with Orbit or return to Foundry |
| R | Restart the round |
| F2 | Open the damage lab |
| F1 in the lab | Return to Foundry |
| Esc in the arena | Quit standalone play |

## Build and verify

From PowerShell at the project root, run `.\BuildLab.ps1 -Test` to compile the editor target and check the damage lab. Then run `.\Tools\TestArena.ps1` for both rule sets. Add `-Render` to request screenshots and check Nanite data. Build with the editor closed. See [modding and hosting](Mods/README.md) for architecture and limitations.

The editable source assets for the environment are in Tools/Foundry.py. The generated panel and alloy material are tracked under Content/Foundry. The project targets DirectX 12 and shader model 6 with Lumen and virtual shadow maps. Nanite is enabled on the architectural panel mesh. Characters use ordinary skeletal animation.

## Damage lab

Run PlayLab.cmd on this machine, or open ModArena.uproject and press Play. The room appears at runtime in the engine Entry map. The editor viewport before Play is empty. First launch can take several minutes to compile shaders.

| Input | Result |
| --- | --- |
| Left click | Local hit mark and spray on the model |
| Right click | Remove a head or limb branch, or mark the torso |
| R | Reset the body, fragments and blood |
| Tab | Swap Manny and Quinn and reset |

The lab accepts 32 impacts per reset. A lost head, thigh or calf initiates ragdoll. The torso stays intact. Joint selection walks up the skeleton from the collision bone. There are thirteen supported branches, including hands and feet. Individual clickable areas depend on the physics asset.

### Engine location and lab checks

Use PowerShell from the project folder with the editor closed. Run `.\BuildLab.ps1 -Test`. Pass -EngineRoot for another UE 5.9 installation. Set UE_ROOT for PlayLab.cmd if the engine lives outside the default location. The script restores the ignored Content/Characters directory from the installed UE 5.9 High Characters template on a fresh checkout. Keep third-party or custom characters in separate folders. The engine template assets remain subject to Epic's terms.

The -LabTest game option runs torso traces, checks joint mappings, applies a forearm cut twice, tests a head cut and ragdoll, and switches models. -LabShots additionally requests screenshots during a rendered test. The headless test cannot assess materials or deformation.

## Prototype boundaries

This is a local single-player effects test built from scratch. The two armored template characters use the UE mannequin skeleton. Detached pieces use a frozen pose with unrelated bones collapsed to the joint. They bounce against the test floor using a simple trajectory. This can stretch triangles near cuts or allow a fragment to clip the floor. The character uses Chaos ragdoll physics. Wound caps, droplets and stains use tinted geometry. There are no authored anatomical interiors, texture masks, network replication, or gameplay damage rules. The original Godot project was unavailable for comparison.
