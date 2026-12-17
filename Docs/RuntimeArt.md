# Runtime art and sound inventory

RELEASE-1 covers work that a file count under `Content` misses. This is a source audit, with code paths relative to [Source/ModArena](../Source/ModArena/). “Project” identifies local code or generators. “UE” identifies dependencies from the engine installation. Third-party labels reflect local records only. Neither rights clearance nor a packaged visual review is implied.

## Contestants and motion

| Item | Source and provenance | Remaining limits |
| --- | --- | --- |
| Rook | [ArenaOpponent.cpp](../Source/ModArena/ArenaOpponent.cpp) `Dress` and `ArenaIdentity.cpp` apply Amber, Jade, Orchid, Ash or team colors to jacket, band and hair. Odd styles use the alternate face texture when available. [Rook](Rook.md) records MakeHuman inputs as CC0 and [Rook.py](../Tools/HumanForge/Rook.py) pins sources. Skeleton, physics and clips depend on UE. | [ArenaRookHair.cpp](../Source/ModArena/ArenaRookHair.cpp) adds four head silhouettes and facial hair. The underlying face shape and single LOD are shared. No facial animation. A missing alternate texture keeps the original face. `ROOK skipped` leaves the prior mesh in place. |
| Insignia and portrait | [ArenaCrest.cpp](../Source/ModArena/ArenaCrest.cpp) `Dress` builds shoulder and back plates on upper arms and spine. Red wears twin chevrons, blue a ring and disc, neutral neither. [ArenaPortrait.cpp](../Source/ModArena/ArenaPortrait.cpp) `Open/Render` lights and captures the rotating idle model at 512 × 768. Project geometry and lighting. | Check moving silhouettes at distance. The profile shows “Preview unavailable” if capture fails. |
| Lab outfits | [GoreLab.cpp](../Source/ModArena/GoreLab.cpp) `BeginPlay` tries distance and regular [Courier](RigCourier.md) rigs, with UE Manny and Quinn available. Project suit, helmet, pack, gloves and boots use a UE rig. [LabGauntlet.cpp](../Source/ModArena/LabGauntlet.cpp) builds optional Relay-01 sleeves and joints. | Lab options are separate from arena outfits and Relay roles. |
| Animation | [LabRigProfile.h](../Source/ModArena/LabRigProfile.h) and `LabRigProfile.cpp` use UE idle, forward and lateral jogs, jump and land. [ArenaTeamBots.cpp](../Source/ModArena/ArenaTeamBots.cpp) `ArenaBotMotion::Update` uses idle and jogs, reversing for backward travel. | Shared template movement. First-person item motion is procedural. |

## Equipment and pickups

[Catalog rows](../Source/ModArena/ArenaCatalog.cpp) select forms, colors and optional meshes. [ArenaViewModel.cpp](../Source/ModArena/ArenaViewModel.cpp) builds the project visuals.

* `EquipCollector` uses [ShieldForge](../Tools/ShieldForge/README.md) shells for Pulse, Tide, Nova, Flux, Comet, Vortex, Arc, Prism and Eclipse. `Build` adds animated cores, sway and lighting. `COLLECTOR procedural fallback` indicates a missing shell.
* Salt Run uses [three Blender shells](../Tools/ShieldForge/Salt.py). In RelayRooms, [five more Blender meshes](../Tools/ShieldForge/Fixed.py) cover all other conversions. Instagib Lance and Instafreeze Glacier share the Lance mesh. Freeze uses Rime, Surge uses Surge, and Relay uses Swift and Bastion. GearRooms still uses generated exteriors for these five forms.
* `CreateArenaCore` and `AttachArenaCore` build floor and third-person forms, including collector meshes where available. [ArenaGearWorld.cpp](../Source/ModArena/ArenaGearWorld.cpp) updates remote and bot displays. [ArenaGear.cpp](../Source/ModArena/ArenaGear.cpp) `CreateArmor` falls back to a colored marker if Aegis is unavailable. `Environment.cpp` `BuildHealthItem` assembles a lit cross case.

## World, effects and interface

| Layer | Runtime sources and review gaps |
| --- | --- |
| Arenas | [Foundry.cpp](../Source/ModArena/Foundry.cpp) combines project panels and alloy with UE basic shapes. `ArenaDetail.cpp`, `FortressArt.cpp` and `Conversion/SurgeMode.cpp` dress arenas procedurally. `Spillway.cpp` uses UE volumetric clouds and primitive reeds. [Environment.cpp](../Source/ModArena/Environment.cpp) loads six [Poly Haven surface sets](Art/SurfaceSources.md) recorded as CC0 with [hashes](../Tools/SurfaceSources/SOURCES.json). `MAPFALLBACK` indicates plain panels or block substitutes for crags. |
| Match effects | [ArenaGearArt.cpp](../Source/ModArena/ArenaGearArt.cpp) `PresentPulse` tints pooled spheres by catalog. `ArenaCorePlay.cpp` draws moving cores and fields. `ArenaMode.cpp` supplies separate beam and bot cues. `ArenaFreeze.cpp` and `ArenaObjectives.cpp` use panel shards and flat flags. `ArenaRunner.cpp` `SetFieldCamera` applies grain, fringe and grading. Primitive effects remain visible. |
| Lab effects | `GoreLab.cpp` builds reactions, fragments, flashes and rings. `LabImpacts.cpp`, `LabSurface.cpp` and `LabSoftPieces.cpp` generate spray, marks and ribbons with [limited collision](GoreLab.md). `LabBodies.cpp` and `LabTimber.cpp` build props. [LabGlass.cpp](../Source/ModArena/LabGlass.cpp) generates shards. Missing UE `M_SimpleTranslucent` can leave opaque basic material. |
| UI | [ArenaHUD.cpp](../Source/ModArena/ArenaHUD.cpp) draws reticle, confirmation cross, bars and ally cues. `ArenaGear.cpp` draws colored numbers. `ArenaLobbyUI.cpp`, `ArenaFeed.cpp`, `ArenaResults.cpp`, `ArenaReturnVote.cpp`, `ArenaMenu.cpp`, `LabView.cpp` and conversion HUDs use Canvas text and shapes with UE fonts. No separate icon pack identified. |
| Audio | [ArenaMode.cpp](../Source/ModArena/ArenaMode.cpp) `CueSamples` synthesizes 24 kHz mono hit, damage, frag, pulse, burst, lift and health cues. Miss is visual only. [LabSound.cpp](../Source/ModArena/LabSound.cpp) synthesizes 32 kHz impact, glass and blast sounds. [ArenaTimbre.cpp](../Source/ModArena/ArenaTimbre.cpp) generates two original sounds for each of 27 catalog actions using project code, with no imported samples. [ArenaActionSound.cpp](../Source/ModArena/ArenaActionSound.cpp) centers the owner's cue and spatializes other players and bots. These replace the generic pulse and burst cues in lobby matches. Hit, health and lab feedback remain separate. No spatial ambience, recorded announcer or soundtrack identified. |

## Packaging checks

[BuildLab.ps1](../BuildLab.ps1) restores ignored mannequin assets from the installed UE template. [PackageWindows.ps1](../Tools/PackageWindows.ps1) checks template inputs and stages cook paths for animation, basic shapes, sky and debug materials. [DefaultGame.ini](../Config/DefaultGame.ini) includes Aegis, Salt and Fixed. Check [PackageVerify.ps1](../Tools/PackageVerify.ps1) and the fallback markers above on each candidate. Keep UE dependencies separate from the CC0 input records.
