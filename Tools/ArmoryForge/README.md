# ModArena weapon models

The models in `Content/Pickups/Armory` are original Blender geometry. The original kits share grip coordinates across views and combine two accent materials with Obsidian, Titanium, Enamel and Carbon finishes. The stable action names in the mod API map to player-facing weapon names in [ArenaCatalog.cpp](../../Source/ModArena/ArenaCatalog.cpp).

Instagib Lance uses `SM_LanceSleeve` with a private first-person arm. InstaFreeze Glacier uses the two-handed `SM_Glacier158` with `Actions/SM_Glacier158_Action`. Preserve Glacier’s `GripR`, `GripL` and `Muzzle` sockets on the body. Keep the moving plate on the same origin and retain the `Chassis_Glacier158` and `Ion` body slots.

## Detachable magazines

The reload parts derive from the seven intact Modern Strike firearms in the checked-in Armory. Pickups and dropped weapons continue to use the originals. Keep the same origin and units on both pieces. The magazine rotates around its measured grip in [ArenaReloadMotion.cpp](../../Source/ModArena/ArenaReloadMotion.cpp).

1. Use a scratch copy of the project with the original Armory and Aegis materials and an empty `Content/Pickups/Armory/Reloads` folder. Set `MODARENA_RELOAD_DIR` to a new absolute staging directory.
2. Run [ExportReloads.py](ExportReloads.py) with the Unreal Python commandlet. From the staging directory run [SplitReloads.py](SplitReloads.py) in a separate Python process with Blender 4.5.3 bpy. The script resets its scene, caps the cuts and writes the paired FBX files and `Reloads.blend`.
3. Run [ImportReloads.py](ImportReloads.py) with the same commandlet and environment variable. It refuses to overwrite existing pairs, assigns the original surface materials and checks each combined bounding box against the source within 0.12 cm before saving.
4. Review the pairs before updating [Armory.csv](../../Docs/Art/Armory.csv). Run `ModArena.Salt.ReloadMotion`, the Saltworks `-StrikeDrill` and the PumpHouse `-VisualAudit -HeldReloadReview` at 30 Hz. The observer review produces 656 frames and mono 24 kHz signed 16-bit `reloads.pcm`.

## Rebuild

Generate the [glove exports](../HandForge/README.md) first. Use PowerShell 7.4 and Blender 5.3. The Blender wrapper runs offline and writes to `C:\MA-Work\ArmoryLab`. It checks the meshes, material assignments, exported positions and grip fit. Run `-Batch Audit` to check the existing 36 exports and 432 hand poses without replacing the FBX files. Each JSON file records its model's geometry digest and the coordinates used in [ArenaViewModel.cpp](../../Source/ModArena/ArenaViewModel.cpp).

```powershell
.\Tools\ArmoryForge\Build.ps1 -Batch All
```

## Check imports in isolation

Use a separate scratch copy of ModArena with the shared materials, the compiled editor module and no preexisting Armory packages. The first pass creates assets there. The second loads the saved packages and checks for changes to prior content. Keep the scratch path separate from the live project.

```powershell
$names = Get-ChildItem 'C:\MA-Work\ArmoryLab\SM_*.fbx' | ForEach-Object { $_.BaseName.Substring(3) }
.\Tools\ArmoryForge\Import.ps1 -ScratchProject $scratch -Weapons $names
.\Tools\ArmoryForge\Import.ps1 -ScratchProject $scratch -Weapons $names
```

Review `Saved/ArmoryForge/Reload.json` against [the package ledger](../../Docs/Art/Armory.csv). The import script never publishes packages into the live checkout. Recheck muzzle coordinates following any geometry edits. Build the editor, then run the following in the project directory.

```powershell
.\Tools\TestArtInventory.ps1 -CheckSources
.\Tools\TestCollectorRecovery.ps1
.\Tools\TestGearProjection.ps1 -AllRates
.\Tools\TestGear.ps1 -PulseProof
```
