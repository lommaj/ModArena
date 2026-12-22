# Rook opponent

Rook is the clothed human presentation for lobby match opponents. The jacket, boots, eyes, brows, hair and visible skin follow the existing mannequin skeleton. Shoulder webbing, contrast bands, a split rear chevron and paired breast stripes sit on the jacket. Free-for-all selects one of four kits by player or bot identity. Red and blue take precedence on clothing in team games. Each kit keeps its own hair, brow and skin colors. The [CrestRooms desktop release](PlayerBuild.md) introduced the profile editor. The hairstyles below are a later source change.

## Player profile

Choose **Settings → Player profile**. Use the arrows or click either side of an adjustable row. Rotate in 15-degree steps and switch between a full-length view and a head-and-shoulders portrait. Neutral, red and blue previews are separate from the preferred team. The host assigns the final team. Paste a display name with Ctrl+V. Apply saves the outfit, name and team preference together. Cancel discards edits, including Restore defaults.

The local preview uses an isolated scene capture, the Rook gameplay mesh, the ordinary dressing code and an idle pose. It renders a new texture when the outfit, kit, angle or framing changes. Closing the page releases the capture. A server receives the versioned outfit key and maps it to a validated style index. It never loads a player-supplied asset path.

| Outfit | Catalog key | Head and face |
| --- | --- | --- |
| Amber | `rook1_amber` | Straight bridge and broad jaw, warm brown swept quiff and short parted moustache |
| Jade | `rook1_jade` | Round cheeks and broader nose, close dark coils and a cropped goatee |
| Orchid | `rook1_orchid` | High cheekbones and lifted nose tip, auburn hair in a high knot, clean-shaven |
| Ash | `rook1_ash` | Convex bridge and descending tip, silver side part, lighter temples and a full beard |

Earlier numeric profiles remain readable. Unknown catalog keys fall back to Amber. The four looks share body proportions, eye placement and mouth shape. Switch to a close view and compare the front and side profiles. Rotate Orchid to 135° to see the knot.

### Hair and facial details

[ArenaRookHair.cpp](../Source/ModArena/ArenaRookHair.cpp) generates four original sets of curved, tapered locks fitted in centimetres to the hairline, upper lip and jaw in the Rook reference pose. Each cut uses the dense strand area of the existing `T_Rook_Hair` texture over the original short hair. Two material instances separate the shadows and highlights. [ArenaOpponent.cpp](../Source/ModArena/ArenaOpponent.cpp) also applies a skin tint to the existing face, neck and hand material. No new packages or identity keys are required.

One local component follows the `head` bone. It inherits first-person hiding and portrait lighting, has no collision, and requires no animation tick. The geometry stays cached across outfit changes. Fallen rigs register this component with the same cleanup and attachment transfer used by other cosmetic details. The [portrait](../Source/ModArena/ArenaPortrait.cpp) keeps hair visible throughout the team symbol comparisons and releases it when closing the page.

The sculpted contours in [ArenaRookFace.cpp](../Source/ModArena/ArenaRookFace.cpp) use a third section on that same component. [RookFaces.py](../Tools/HumanForge/RookFaces.py) takes head-weighted triangles from the two HumanForge intermediates, checks that both rigs match and applies four original sets of local offsets. The contour edges sit below the original surface. The game preserves skin UVs, follows the change in surface normals and reuses the current skin material, including the alternate texture. Skin on the hands and neck is unchanged. The layer adds volume only. The underlying skeleton, contact surfaces and hit regions stay fixed.

After generating both meshes, run the following offline check. Append `--write` only to regenerate [ArenaRookContours.inl](../Source/ModArena/ArenaRookContours.inl) from the same intermediates. The game needs neither Python nor the source meshes at runtime.

```powershell
& "$HOME\Epic Games\UE_5.9\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe" -B Tools/HumanForge/RookFaces.py
```

Run `ModArena.Cast.RookHair` in an editor standalone game world. It cycles all four styles through neutral, red and blue, checks attachment, materials, mesh data, portrait inclusion and respawn visibility, then checks transfer to a captured head and removal on the next bot reset. The `ROOK face` lines report the number of vertices and submitted triangles per style. Check the rendered transitions around the nose and cheeks in motion separately, including glancing angles and distance shimmer. The locks follow the head rigidly and have no individual strand simulation.

## Team symbols

Red players wear **two upward chevrons**. Blue players wear **a ring with a central disc**. Both marks use the same pale reflective fabric on dark webbing. Try the red and blue previews at 0° for the chest, 90° for the sleeve, 135° for the rear quarter and 180° for the back. Neutral keeps the original jacket.

[ArenaCrest.cpp](../Source/ModArena/ArenaCrest.cpp) creates curved patches from the local Rook reference pose at `upperarm_l`, `upperarm_r` and `spine_05`. The chest and rear yoke share the same spine component and material sections. The chest slopes toward the collar, and each enlarged sleeve patch wraps around the upper arm. All four panels use Rook’s own Harness and Reflector materials, follow the existing bone animation and have no collision, navigation or replicated state. Changing teams replaces the three attachments. Closing the portrait releases them along with the capture. Check the fit again if the clothing changes.

The `ModArena.Cast.TeamCrests` automation test exercises repeated team changes on the local Rook asset, checks the three mounts, compares the two generated shapes and verifies neutral cleanup, capture membership and collision settings. It requires a running UE game world and supports headless rendering.

The editor command `Tools/TestPlayerProfile.ps1 -Film` also tests the rendered red and blue close-ups at 135°. It samples the same 512 × 768 render target four times per team, with all patches hidden, with the dark backing alone, with sleeve symbols and finally with all symbols. Camera, pose and lighting stay fixed. The extra comparisons run in memory and the normal image is restored for the preview.

The `PROFILE crest team=` log reports the area and mean absolute difference between the normal and hidden captures. Measurements use linear Rec. 709 luminance scaled to 0–255. At least 1,200 pixels must change by 12 or more levels, averaging at least 24 levels. A change to more than a third of the image fails the comparison. The reflective strokes must brighten at least 200 back pixels and 40 sleeve pixels by 24 levels relative to their backing. Each `PROFILE crest shape=` line compares the red and blue stroke masks in grayscale. At least 18% of their combined area must differ, with each kit contributing at least 5% exclusive area. These checks cover a single rear-quarter view. Use the [moving arena check](RookArena.md#grayscale-symbols-in-motion) for chest, back and sleeve views.

### Verification on December 16

- The offline contour check found 756 matching vertices and 1,298 triangles on both rigs. All 212 outer boundary vertices remained inset. The four sculpts reached 4.20–4.89 mm of outward displacement. Every triangle retained its orientation and more than 85% of its original area. These geometry checks predate a rendered review.
- `Tools/TestLobby.ps1 Units` passed `RookHair`, `FragmentOutfit` and `TeamCrests` in `Saved/LobbyTest/20261216-161420-46684-Units/Units.log`. The two hair sections add 6,384 triangles for Amber, 17,472 for Jade, 10,688 for Orchid and 13,712 for Ash. This was a headless test. The earlier profile runs below predate these hairstyles.
- `Tools/TestPlayerProfile.ps1` used isolated settings, tested menu input and pointer hit regions, saved a selection, canceled a reset and restored the selection in a second UE process. It also tested fallback for a retired key. See `Saved/ProfileReview/20261216-101806-32312`.
- `Tools/PreviewPlayerProfile.ps1` ran the same journey with rendering and eight distinct views. The test samples the actual portrait render target and rejects missing, dark or repeated captures. This does not establish visual appeal or long-distance identification. See `Saved/ProfileReview/20261216-101821-32312`.
- `Tools/TestLobby.ps1 Units` passed catalog, identifier, equipment and lobby checks. `Tools/TestPartyFlow.ps1 -DifferentRules` confirmed three distinct outfit choices through four rooms and three starts, including a switch from Deathmatch to Team Deathmatch. See `Saved/PartyProof/20261216-101836-22184`. These tests ran on editor module `F07AFC4B22ECCD18EAB317CFB9485E14F150F7C6773D3731FAA712CAB1911152`.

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

## Split sleeves for fallen contestants

For a legacy Rook rig, `ArenaOpponent::Dress(Mesh, Style, Team, true)` prefers `SK_RookSleeves` and falls back to `SK_Rook` if the sleeve mesh is missing or incompatible. Normal gameplay resolves the roster for the current playlist. [Fallen runners](ContestantFalls.md) pass their living mesh to retain the actual outfit and its materials.

[StageSleeves.py](../Tools/HumanForge/StageSleeves.py) derives the sibling from the same Rook intermediate. It splits the jacket at both elbows, closes each joint with overlapping padded surfaces and removes stray torso influences at the wrists. It adds 5,408 triangles for a total of 41,994. Both meshes share the ten material assignments, skeleton and physics asset. The change covers the elbows only.

After the base build, use Blender 5.3 and a separate built project containing the original Rook packages. The importer creates only the new sibling. Run it twice to verify the saved package on reload.

```powershell
.\Tools\HumanForge\StageSleeves.ps1
.\Tools\HumanForge\ImportSleeves.ps1 -ScratchProject $ScratchProject
.\Tools\HumanForge\ImportSleeves.ps1 -ScratchProject $ScratchProject
```

The staged mesh had zero triangles crossing either elbow, down from 277 per side. The geometry check passed 47,541 rays over 29 synthetic bends from −30° through 110°. See `Saved/HumanForge/Sleeves/Report.json` for the checks and intermediate hashes. The isolated UE 5.9 import and reload verified the ten sections, bindings and rig with no warnings or errors. The [package hash](Art/Sleeves.csv) identifies the copy staged in Content. Gameplay review should still check motion, separation and lighting.

## Missing appearance checks

`Tools/TestRookFallback.ps1` passed in `Saved/RookFallback/20261216-183235-47928`. Four expected fallback diagnostics identified the template. Three split-sleeve cases fell back to the complete base mesh and a subsequent ordinary lookup restored Rook. The test substituted candidates for an isolated component in editor automation. It did not delete or change an asset or test a damaged installation on disk. Normal lobby automation still fails on any skipped Rook.
