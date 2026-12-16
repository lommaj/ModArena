# Salt Run collector expansion

[SaltSix.py](SaltSix.py) builds six original sporting artifacts from geometric profiles and parametric surfaces. The modeler reuses the Salt grip and the project's existing ShieldForge mesh, gemstone and FBX helpers. No downloaded geometry, images, fonts or scans enter this generation.

The shared origin sits at the animated core with the grip below. All six use the original Salt depth of 8.57 cm. The camera faces the relief on the negative X side. The opposite face also carries a colored finish and luminous details. The procedural core and animation are separate in-game components.

| Model | Form | Width × height in cm | Triangles |
| --- | --- | --- | ---: |
| Skip | Six violet flywheel pockets with swept white rim inserts | 20.33 × 28.36 | 28,736 |
| Reach | Twin ice-blue quartz resonators on an open tuning fork | 19.51 × 31.66 | 16,696 |
| Fold | Thirteen copper fan leaves with scalloped edges and two pivots | 27.73 × 30.20 | 27,544 |
| Chime | Five suspended mint bells with rolled rims and recessed bead clappers | 28.69 × 31.29 | 21,144 |
| Knot | Three crimson tubular strands woven around an oval | 26.06 × 29.03 | 19,048 |
| Veil | Faceted gold prism cage with rows of tapered drops | 27.32 × 31.73 | 12,516 |

Each model under `/Game/Pickups/Salt` has three packages named `SM_<name>`, `M_<name>_Ion` and `M_<name>_Signal`. Obsidian, Titanium, Enamel and Carbon refer to existing Aegis materials. The Ion material exposes the vector parameter `Signal` for changing the glow at runtime. See the [package hashes](../../Docs/Art/SaltSix.csv).

## Offline generation and verification

Use Blender 5.3 and an independent UE 5.9 scratch project with matching project binaries and a copy of the original Salt and Aegis packages. Set `$ScratchProject` to that project's directory. For a fresh generation omit the 18 additional packages from the scratch copy. Blender FBX bytes can vary between exports. The importer rejects a different FBX digest on an existing mesh.

```powershell
.\Tools\ShieldForge\SaltSix.ps1
.\Tools\ShieldForge\ImportSaltSix.ps1 -ScratchProject $ScratchProject
.\Tools\ShieldForge\ImportSaltSix.ps1 -ScratchProject $ScratchProject
```

Blender writes the six project files, FBXs, material data and SHA-256 receipts to `Saved/ShieldForge/SaltSix`. It checks closed mesh islands, UV0, normals and tangent lengths, FBX material indices and an unobstructed central opening. The minimum measured radius was 5.825 cm. Orthographic ray checks found visible emissive material on both faces of each collector. The largest pairwise overlap between silhouettes above the grip was 71% for Fold and Knot.

The first import created 18 packages and left the other 272 unchanged. The [importer](ImportSaltSix.py) validated the saved meshes again in a second commandlet, including the six slots, dimensions, FBX digests, assigned materials, colors, emission and surface parameters. Both runs reported zero errors and warnings in the UE summary. Compare the scratch `Saved/ShieldForge/SaltSix/Import.json` and `Reload.json` receipts before staging. Use only the 18 listed files. Review in-game scale, animation and visibility in first-person and spectator views separately.
