# Aegis and the base collector bodies

The original meshes are generated locally with Blender 5.3 in a background process. No library content, external assets, generators or cloud credits are involved. The generated Unreal packages in `Content/Pickups/Aegis` are the game-ready outputs. Blender sources, FBX exchange files, PBR manifests and local studio images are regenerated under `Saved/ShieldForge`. Keep the Python generators with the project.

## Regenerate locally

Use PowerShell 7.4 or later from the project root. The scripts accept `-Blender` with a Blender binary path and otherwise resolve the Windows app execution alias or executable from PATH. Leave the Unreal editor closed while importing.

```powershell
.\Tools\ShieldForge\Build.ps1
.\Tools\ShieldForge\Build.ps1 -Gear
.\Tools\ShieldForge\Build.ps1 -Check
.\Tools\ShieldForge\Import.ps1 -Gear
```

The first two steps build the Blender source and FBX files. The check opens the generated Blender files in a new background process and verifies triangle counts, nonzero face areas, six assigned materials, and at least 5.4 cm radial clearance for the spinning collector core. The importer checks the Unreal mesh bounds on all axes and assigns each material by name. Existing assets are reused so a repeat import will not replace geometry or overwrite tuned materials. Use a fresh destination or the editor's explicit mesh reimport action when changing geometry.

For a four-second local armor turntable, invoke `Build.ps1 -Film`. It writes the verified H.264 MP4 to `Saved/Reviews`. Use `-EncodeOnly` if the 96 frames already exist.

## Runtime fitting

| Mesh | Size in cm, X × Y × Z | Triangles | Role |
| --- | --- | --- | --- |
| SM_Aegis | 46.40 × 17.52 × 50.99 | 22,040 | Floating two-sided armor token with beveled luminous seam |
| SM_Pulse | 8.51 × 21.34 × 25.71 | 13,312 | Twin white fins and green status strip |
| SM_Tide | 8.71 × 28.11 × 23.15 | 18,672 | Broad blue vanes and lateral discs |
| SM_Nova | 8.51 × 21.72 × 27.34 | 15,368 | Tall six-spur amber crown |

The root asset path is `/Game/Pickups/Aegis/`. Explicitly include this directory in client cooking for runtime-loaded meshes. No meshes create collision or gameplay outcomes. Keep pickup detection and inventory on the server.

For a collector, attach the local static mesh at identity beneath the existing first-person body. Preserve its camera-space transforms, visibility, lighting channels, first-person flags and owner-only rendering. Clear only the old procedural shell when the static mesh loaded. Retain the procedural ring and crystal. The pivot lies at the center of the spinning core and Unreal +X points forward. For unsupported forms or missing content, use the procedural shell as the fallback.

The `Ion` material slot has a `Signal` linear RGB vector controlling emission. Use a per-component dynamic material instance to vary brightness with charge. The `Tint` vector controls base color independently. The non-emissive `Signal` slot is paint. Carbon, titanium, enamel and obsidian are shared among the four meshes.
