# ModArena weapon sources

Run `./Tools/ArmoryForge/Atelier/Build.ps1` in PowerShell 7.4 or later with Blender 5.3 and the project's Unreal Editor installed. The command creates an isolated project and leaves the game unchanged. Specify a new workspace with `-Work C:\MA-Work\WeaponReview` and adjust `-EngineRoot` or `-Blender` for other installations.

The build writes the following files in the workspace.

* `ModArena-Arsenal.blend` holds one collection per weapon. Open an individual file under `Blend` for a closer look. Press Space to play the firing and magazine keyframes. The timeline runs at 60 fps. Materials and texture maps are packed.
* `FBX` contains the receiver, rigid action and applicable reload pieces. Every mesh is exported in the same centimeter coordinate system. The muzzle points along +X. The FBX conversion reflects the lateral axis.
* `manifest.json` records assembly names, palettes, pivots, stroke, timing, sections and source triangle counts. `verified.json` is a second-process audit of the saved Unreal assets.
* `Artboard.py` and `Studio.py` are optional Blender background renders using OptiX. They read the workspace from the `MA_ATELIER` environment variable.

To install a reviewed build into the local project, use `./Tools/ArmoryForge/Atelier/Build.ps1 -Work C:\MA-Work\WeaponReview -UseVerified -Install`. This updates the packages, provenance table and generated C++ profiles. The first overwritten packages are backed up in `Before`. Rebuild ModArenaEditor afterwards.

## Editing

Adjust the specifications and geometry in `BuildArsenal.py` for repeatable changes. Regeneration writes new Blender files from those definitions. Save hand-edited variants outside the staging folder. `Surfaces.py` creates linear albedo and roughness masks plus tangent normals for the materials. The Blender node graph converts the DirectX green channel for native preview.

The Unreal receiver uses the existing catalog path. Its action uses `Actions/SM_<name>_Action`. Reloadable models also have the pre-existing `Reloads` paths. `ArenaMechanism.cpp` animates the cosmetic assembly locally. Both meshes share the same light parameter. The game uses elapsed seconds and reload progress to position the parts, independent of Blender's playback frame rate.

## Verification

* Run `ModArena.Gear.MechanicalActions`, `ModArena.Gear.AllMuzzles`, `ModArena.Gear.HandsAndGrips`, `ModArena.Gear.WeaponHandling`, `ModArena.Salt.Muzzle`, `ModArena.Salt.WeaponRecoil` and `ModArena.Salt.Reload` in Unreal automation.
* Run `./Tools/TestCollectorRecovery.ps1` for pickup, hand, drop and fallback lifecycle checks.
* Run `./Tools/TestGearClearance.ps1 -Maps PumpHouse -Widths 960 -Items All` for the Arena viewport checks.
* The standalone `ModArena.Gear.ArmoryFilm` test uses the same offline Pump House setup as `Tools/PreviewPerspective.ps1`. Pass `-ArmoryFilm=<directory>` with the matching automation test. It drives every distinct weapon on the first-person rig and records ten representative firing cycles. It injects cosmetic shot cues only.

* Add `-RailgunReview` to the armory film run for three 90-frame clips in order of Prism, Lance and Glacier. Lance uses the independent right-arm rig, its moving jaws and a cooldown gauge. Glacier retains the two-handed legacy rail rig. Check both firing and recovery in a separate live match.
* For the 1.5.8 Lance, set `MA_ATELIER` to an external staging folder and run `Lance158.py` in background Blender. Check the round-trip report, motion clearance, and studio renders. Stage with `InstallSleeve158.ps1 -Stage $env:MA_ATELIER`. Inspect the verified package report before adding `-UseVerified -Install`. The cloth uses the project glove weave in Unreal to keep luminous atlas details off the arm.

## Relay Pyro

The flamethrower uses its actual muzzle anchor and a translucent flipbook. Its shader and atlas live under `/Game/Effects/Pyro`. To regenerate them, start with a fresh isolated armory build as above. From the project root run

```powershell
$env:MA_ATELIER='C:\MA-Work\WeaponReview'
$tool=Join-Path $PWD 'Tools/ArmoryForge/Atelier'
& blender-launcher.exe -b --factory-startup --python-exit-code 1 --python "$tool/Combustion.py"
& "$HOME/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$env:MA_ATELIER/Ready/Armory.uproject" -run=pythonscript "-script=$tool/ImportFire.py" -nullrhi -NoLiveCoding -unattended -nop4 -nosound
```

The fire packages are independent of the weapon installer. Review the two packages in `Ready/Content/Effects/Pyro` together and update `Docs/Art/VFX.csv` when promoting them. The atlas uses an 8 × 8 grid. Tiles 0–31 are four flame sequences, 32–47 contain smoke, 48–55 form the fuel jet and 56–57 are the ember and halo falloffs.

The primary attack keeps the 12 m limit, 85 ms cadence and 14 direct damage. The server resolves seven traces inside one rewind and deduplicates contacts. Health damage refreshes a single 2.4 second burn. Four ticks of 3 damage pass through the usual protection and scoring rules. The flare left on the ground is cosmetic.

Run `ModArena.Fortress.FlameTravel` in client automation for the full-range tap. Run `./Tools/TestLocalSession.ps1 -Mode CTF -Arena Sunlock -Relay -RelayCrew` to exercise hit, refresh, expiry, protection, friendly fire, reset, airblast and weapon switching in a two-client match. For the visual test use the isolated Relay film with `-RelayPass=Pyro -RelayFilmUserDir -RelayTake=154`, a fresh user directory and a fixed 60 Hz timestep. Both cuts check the stream, impact, independent ignition and expiry.

