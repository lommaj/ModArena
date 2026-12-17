# ModArena weapon models

The models in `Content/Pickups/Armory` are original Blender geometry. Each weapon uses the same grip coordinates in the first-person camera, on a pickup and in a remote player's hand. Two accent materials distinguish each model, with shared Obsidian, Titanium, Enamel and Carbon finishes. The stable action names in the mod API map to player-facing weapon names in [ArenaCatalog.cpp](../../Source/ModArena/ArenaCatalog.cpp). The two instant modes share Lance.

## Rebuild

Generate the [glove exports](../HandForge/README.md) first. Use PowerShell 7.4 and Blender 5.3. The Blender wrapper runs offline and writes to `D:\MA\ArmoryLab`. It checks the meshes, material assignments, exported positions and grip fit. Run `-Batch Audit` to check the existing 36 exports and 432 hand poses without replacing the FBX files. Each JSON file records its model's geometry digest and the coordinates used in [ArenaViewModel.cpp](../../Source/ModArena/ArenaViewModel.cpp).

```powershell
.\Tools\ArmoryForge\Build.ps1 -Batch All
```

## Check imports in isolation

Use a separate scratch copy of ModArena with the shared materials, the compiled editor module and no preexisting Armory packages. The first pass creates assets there. The second loads the saved packages and checks for changes to prior content. Keep the scratch path separate from the live project.

```powershell
$names = Get-ChildItem 'D:\MA\ArmoryLab\SM_*.fbx' | ForEach-Object { $_.BaseName.Substring(3) }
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
