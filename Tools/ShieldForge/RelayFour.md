# Relay class collectors

[RelayFour.py](RelayFour.py) models four original sporting artifacts from curves, cut panels and woven surfaces. Each fits the Swift and Bastion collar from [Fixed.py](Fixed.py). The geometry uses the project's own ShieldForge helpers. No external models, textures, sounds or reference art enter this generation.

| Class | Design | Width × height (cm) | Triangles | Clear core radius (cm) |
| --- | --- | ---: | ---: | ---: |
| Mender | Paired porcelain tuning forks, jade leaves and rounded resonators | 24.10 × 31.80 | 22,688 | 5.682 |
| Anchor | Broad brass drum, stepped rings and eight tuning pins | 28.36 × 30.30 | 28,864 | 5.917 |
| Kite | Two silver delta sails folded along a ridge, pale blue split tails | 28.62 × 30.68 | 16,672 | 5.917 |
| Weaver | Open violet loom with eight winding strands and a diamond shuttle | 25.20 × 30.75 | 21,500 | 5.879 |

The common depth is 8.53 cm. The animated core sits at the origin. The grip extends down along negative Z. The player sees the raised details from negative X, and the reverse carries color and light for other players.

Each class has a static mesh `SM_<class>` and two materials `M_<class>_Signal` and `M_<class>_Ion` under `/Game/Pickups/Relay`. The four shared Aegis finishes are Carbon, Enamel, Obsidian and Titanium. The Ion slot exposes the runtime `Signal` parameter for animated emission.

## Rebuild and verify offline

Use Blender 5.3, PowerShell 7.4 and a separate, built UE 5.9 project with the original Aegis and Fixed packages. Set `$ScratchProject` to that copied project's directory. For a fresh import omit all 12 Relay packages from the scratch copy. The importer refuses to overwrite existing versions. An FBX digest can change across Blender exports.

```powershell
.\Tools\ShieldForge\RelayFour.ps1
.\Tools\ShieldForge\ImportRelayFour.ps1 -ScratchProject $ScratchProject
.\Tools\ShieldForge\ImportRelayFour.ps1 -ScratchProject $ScratchProject
```

Blender writes four project files, FBXs, material settings and input hashes to `Saved/ShieldForge/RelayFour`. It verifies closed geometry, tangents, UVs, material indices, aperture and the original grip coordinates. Orthographic sampling found visible emission and color on both faces. The largest pairwise silhouette overlap above the grip across all six classes was 69.1% for Anchor and Bastion.

The [importer](ImportRelayFour.py) verified six slot assignments per mesh, dimensions, source digests and new material parameters on reload. Both UE commandlets reported zero errors and warnings. The first import preserved the 290 existing packages. The second verified all 302 without a byte change. Compare the scratch `Saved/ShieldForge/RelayFour/Import.json` and `Reload.json` receipts before staging the 12 files. The geometry tests leave in-game readability, animation and spectator fit for gameplay review.
