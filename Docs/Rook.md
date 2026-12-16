# Rook opponent

Rook is the clothed human presentation for lobby match opponents. The jacket, boots, eyes, brows, hair and visible skin follow the existing mannequin skeleton. Shoulder webbing, contrast bands, a split rear chevron and paired breast stripes sit on the jacket. Free-for-all selects one of four kits by player or bot identity. Red and blue take precedence in team games. The variations use a common face shape and hairstyle. There is no player character picker in this pass.

## Asset record

The [MakeHuman core asset license](https://static.makehumancommunity.org/about/license.html) and [project license, section C](https://github.com/makehumancommunity/makehuman/blob/master/LICENSE.md) identify the core models, targets, clothing and textures as [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Art in this import came from the following three inputs. The generator verifies each file before processing it. The original OBJ, target and clothing files include the September 2020 CC0 release notice.

| Source | SHA-256 |
|---|---|
| [hm08 geometry](https://raw.githubusercontent.com/makehumancommunity/makehuman/master/makehuman/data/3dobjs/base.obj) | `8e761e6624b8f54536409135d1636da63b32486a90d4897f84e121d144f6fb4c` |
| [Adult proportions](https://raw.githubusercontent.com/makehumancommunity/makehuman/master/makehuman/data/targets/macrodetails/caucasian-male-young.target) | `70e228ba7164737dae664454394536fc5935fa48d333c1a97d77e2dc6eacc5f5` |
| [System assets](https://files.makehumancommunity.org/asset_packs/makehuman_system_assets/makehuman_system_assets_cc0.zip) | `b542127a8e25547c7c29c19f2d1d2adb9a664c80396ecd694095dbc8028a0107` |

The system pack supplied male_casualsuit05 with diffuse and normal maps, shoes03, high-poly eyes with bluegreen iris texture, short01 hair, eyebrow001 and two middle-age male skin textures. See [Rook.py](../Tools/HumanForge/Rook.py) for exact paths. The generator applies proxy binding weights, selects the head, neck and hands, fits the outfit, splits fabric sections, projects original raised webbing onto both sides and assigns smooth skeletal weights. The two skin textures share one facial mesh. The character has no facial animation. There is one geometry detail level.

The template reference pose, animation clips, physics asset and skeleton come separately from the local Epic UE 5.9 High Characters template. Their terms remain governed by the [Unreal Engine EULA](https://www.unrealengine.com/eula/unreal). CC0 applies only to the selected MakeHuman data. Distribute the game through the normal licensed cooked build process. Keep the template export, SDK and local authoring intermediates in Saved.

## Rebuild

Use PowerShell 7, Visual Studio C++ and the UE 5.9 template environment. On a clean machine prepare the reference pose following [RigForge](RigCourier.md). The required inputs are `Saved/RigForge/Pose.txt` and `Saved/RigForge/Reference.fbx`. The build script compiles a standalone FBX helper adapted from the project's bridge and writes its intermediates under Saved/HumanForge. The initial fetch downloads the three pinned inputs. Leave out `-Fetch` to reuse them offline.

```powershell
.\Tools\HumanForge\Build.ps1 -Fetch
.\Tools\HumanForge\CheckPose.ps1
.\Tools\HumanForge\Import.ps1
```

CheckPose produces `Saved/HumanForge/Bind.png` with the front, a close facial view and the rear. This offline software projection checks fit and UV orientation. Lighting and shadows must be reviewed in the game. Run import against a built editor project with the Rook asset directory absent for a new generation. It reuses existing Rook packages by default. The editor commandlet saves one mesh, ten materials and eight textures under `/Game/Rigs/Rook`. The existing packaging steps cook `/Game/Rigs`.

The first import logged 36,586 triangles across ten sections. The importer checked the mannequin skeleton and resolved physics and material references. The outfit swap starts idle motion on the original component and delegates movement to the existing match animation logic. Review shoulder deformation, eye placement, sleeve coverage and foot contact during gameplay, including after respawn. A `ROOK skipped` line means the fallback retained the previous asset.
