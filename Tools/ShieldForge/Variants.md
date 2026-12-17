# Base collectors, slots 3–8

Run in PowerShell 7.4 from the project root. See [the original build instructions](README.md) for the four shared Aegis finishes. These commands use Blender 5.3 in the background and the installed Unreal 5.9 editor commandlet.

```powershell
.\Tools\ShieldForge\Variants.ps1
.\Tools\ShieldForge\ImportVariants.ps1
```

The first command generates six Blender sources, studio stills, FBX files and material manifests under `Saved/ShieldForge/Collectors`. Geometry checks include radial clearance for the moving ring. Keep the editor closed during the second command. It creates missing assets under `/Game/Pickups/Aegis`, checks dimensions and material slots, and refuses to change an existing mesh. Use explicit reimport in the editor when replacing geometry. The commandlet uses the engine's standard local player for asset processing only. It does not test gameplay.

| Slot | Shell | Appearance | Triangles | Measured inner clearance radius |
| --- | --- | --- | ---: | ---: |
| 3 | Flux | Lime satellites | 20,260 | 5.860 cm |
| 4 | Comet | Raspberry vanes and twin circular nodes | 19,904 | 5.801 cm |
| 5 | Vortex | Violet spiral | 17,144 | 5.876 cm |
| 6 | Arc | Cyan forked paths | 12,744 | 5.876 cm |
| 7 | Prism | Silver diamond with pale lavender light | 10,344 | 5.876 cm |
| 8 | Eclipse | Black and gold corona | 23,028 | 5.846 cm |

The first-person shell surrounds the rotating ring and crystal. Floor pickups and third-person characters show the same Blender meshes with radial symbols at independent scales. Salt Run uses three separate collectors.

## Salt Run

Use `.\Tools\ShieldForge\Salt.ps1` and `.\Tools\ShieldForge\ImportSalt.ps1` in a separate built project with the four shared Aegis finishes available. The generator constructs each housing locally. The importer preserves existing models on repeat runs and checks names, dimensions and six material slots before accepting them. The game keeps the rotating ring and crystal at the center of each item.

| Model | Triangles | Inner clearance radius | Dimensions in cm |
| --- | ---: | ---: | --- |
| Spark | 24,572 | 5.889 cm | 8.57 × 22.62 × 29.16 |
| Wave | 21,488 | 5.895 cm | 8.57 × 28.32 × 25.43 |
| Salt Prism | 18,488 | 5.923 cm | 8.57 × 22.62 × 30.20 |

Each model uses its own Ion and Signal materials and the common Carbon, Obsidian, Enamel and Titanium finishes. Verify each new first-person shell once per runner in the client log with `COLLECTOR equipped SM_<name> slots=6`.
