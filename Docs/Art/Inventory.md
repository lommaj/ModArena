# Release art inventory

[Packages.csv](Packages.csv) lists each Unreal package relative to Content, its source group and its SHA-256 in the CrestRooms input snapshot. [Salt.csv](Salt.csv) adds nine packages for GearRooms, bringing the total to 229. [Fixed.csv](Fixed.csv) adds five meshes and ten materials for RelayRooms. These lists record 244 packages through EchoRooms. [Circuit.csv](Circuit.csv) adds 27 for CircuitFix. [Sleeves.csv](Sleeves.csv) records the additional Rook mesh for FallRooms. [SaltSix.csv](SaltSix.csv) adds 18 for the 290-package Salt build. [RelayFour.csv](RelayFour.csv) adds 12 for 302 inputs through Studio107. [Finishes.csv](Finishes.csv) adds four materials and four textures for 310 inputs. [Grip.csv](Grip.csv) originally added nine right-hand packages. [Armory.csv](Armory.csv) then contained 254 packages, including the 14 [reload meshes](../../Tools/ArmoryForge/README.md#detachable-magazines). [Gore.csv](Gore.csv) and [VFX.csv](VFX.csv) cover additional effects. [Release131.csv](Release131.csv) records 127 previously unlisted files verified byte for byte against Git commit `8924b86` (92 roster, 30 projectile and five effect packages). That snapshot totaled 724 packages. For code-generated art, audio and engine fallbacks see [Runtime art](../RuntimeArt.md).

The verifier applies [Release141.csv](Release141.csv) to seven meshes, their seven materials and the shared scan material used by Spillway's instanced rocks. Each replacement requires the original package path and hash. This preserves the original snapshot. Subsequent releases added [Skyline.csv](Skyline.csv) (198 map-architecture, parallax-relief PBR, interactive street-market prop, Nightshift `2Fort`/`FacingWorlds`, and 8K celestial/orbital sky packages under `Content/Foundry/Skyline/`), bringing the verified inventory to **1,177 packages across 19 groups**. See [CAST-8](../../Planning/Specs/CAST-8.md) for movement and surface checks.

The table includes earlier release snapshots. Use the verified ledger for current totals. The PT106 grip and forearm rows include the PT104 additions.

| Group | Files | Origin and release considerations |
| --- | ---: | --- |
| EpicTemplate | 128 | Local UE 5.9 High Characters template for the shared skeleton, animation, physics, mannequin meshes and materials. The installation matched all 128 files. Git excludes the template. Keep template dependencies separate from original art and third-party texture records. |
| Courier | 9 | Two generated suit meshes and seven materials from [RigForge](../RigCourier.md). Uses the template reference pose and skeleton. Git includes all nine packages so fresh checkouts match the release hashes. The preferred distance mesh has all seven materials. The older base fallback has empty assignments. The clean reimport verified seven bindings on both meshes. |
| Rook | 20 | Two meshes share ten materials and eight textures. [HumanForge records](../Rook.md) identify the three MakeHuman source inputs as CC0. Their hashes matched the cached inputs. The additional mesh has original split cuffs. Both use the local UE template rig. |
| PolyHaven | 18 | Six sets of color, normal and roughness maps. See [source and license records](SurfaceSources.md) and [source checksums](../../Tools/SurfaceSources/SOURCES.json). All 18 imported maps matched their JPEG source records. |
| Scenery | 10 | [Environment.py](../../Tools/Environment.py) generates three crags, the scan material and six instances. The instances reference the recorded texture sets. |
| Foundry | 2 | [Foundry.py](../../Tools/Foundry.py) creates a beveled panel and procedural alloy material. |
| Salt | 27 | Three original [Salt Run shells](../../Tools/ShieldForge/Salt.py) and [six additional collectors](../../Tools/ShieldForge/SaltSix.md). Each combines two unique finishes with four shared Aegis finishes. Both imports verified dimensions, names and six material assignments on reload. |
| Circuit | 27 | Nine original [Blender meshes](../../Tools/ShieldForge/Circuit.py) and 18 materials. The [importer](../../Tools/ShieldForge/ImportCircuit.py) checks sizes, slots and material parameters. Uses four shared Aegis materials. The independent import and reload each finished without errors or warnings. |
| Fixed | 15 | Five original [Blender shells](../../Tools/ShieldForge/Fixed.py) and ten finishes. A second [UE import](../../Tools/ShieldForge/ImportFixed.py) validated the existing packages, dimensions and six slots on each model. |
| Relay | 12 | Four original [Relay collectors](../../Tools/ShieldForge/RelayFour.md) and eight materials. Mender, Anchor, Kite and Weaver share the Fixed grip and four Aegis finishes. The isolated UE import and reload verified all twelve packages. |
| Armory | 108 | [36 original weapons](../../Tools/ArmoryForge/README.md), each with two accent materials and four shared finishes. Instagib and InstaFreeze share a railgun. |
| Grip | 74 | [Grip.csv](Grip.csv) covers both original gloves, two skeletons and seven shared materials. [Tactical158.csv](Tactical158.csv) adds ten left support packages and the 21 paired glove finishes described below. [RosterGrip158.csv](RosterGrip158.csv) records the two skinned grips and two skeletons per outfit from PT104. |
| Arms158 | 8 | [Arms158.csv](Arms158.csv) records the separate forearm meshes. |
| Finishes | 8 | [Grip and metal](Finishes.md) use original procedural material maps, generated on the build PC and verified in an isolated Windows cook. |
| Collectors | 34 | [ShieldForge](../../Tools/ShieldForge/README.md) and [variants](../../Tools/ShieldForge/Variants.md) generate ten original Blender meshes and 24 materials. The ten import hashes matched the local FBX intermediates. |
| Skyline | 198 | [Skyline 1.5.5/1.5.6 map art](../../Tools/Skyline/README.md) ([Skyline.csv](Skyline.csv)): 14 non-colliding Nanite architectural surrounds (`SM_SC_*`), close-range Dust II Medina/Riad street shell (`SM_SC_Riad`), 41 interactive shootable loose street-market props (`SM_SC_Loose*`), 8 sets of Poly Haven CC0 4-map PBR textures (`T_Riad_*`, [Riad.json](../../Tools/Skyline/Riad.json)) with parallax relief (`Relief.ush`) & street weathering (`Wash.ush`), 4K woven wool carpets (`T_SC_Wool*`), ceramic/fruit atlases (`T_SC_Faience`, `T_SC_Peel`), Nightshift `2Fort`/`FacingWorlds` materials, and 8192×4096 `T_Skyline_DeepField` & rotating `T_SC_OrbitalSky` (`M_SC_Precession` + `Orbit.ush`). All generated in Blender 5.3 under MIT + Poly Haven CC0. |

These records document inputs and attribution. Public distribution terms for project-created assets or a creator kit remain undecided. A package being present in this inventory does not imply that it is shown in a match.

## 1.5.8 glove finishes

The 1.5.8 ledger now lists 1,771 packages across 20 groups. The 21 `Rigs/Grip/Surface158` entries in [Tactical158.csv](Tactical158.csv) use the softer weave from [HandForge](../../Tools/HandForge/README.md) pass B. One master material serves seven Field and seven Tactical instances. Six textures pair a grain mask with a normal map for twill, leather and rubber. The source plates are [Twill.png](../../Tools/ArmoryForge/Atelier/Surfaces/Twill.png) and [Leather.png](../../Tools/ArmoryForge/Atelier/Surfaces/Leather.png). All 21 original glove and support packages retain their earlier hashes.

The staging receipt SHA-256 is `AAC1A4357EE030BE57BFDA7F8D3DEB2315610AA888E932E1C10D47300E0E6F4F`. The build and independent reload reports both hash to `953B29DCE3ED195F8CF77C5EB0A49852D326C8F7D5A4F309496640259E7FF0EF`. These checks establish package identity and material settings. Visual approval requires gameplay review.

## Recheck

Run in PowerShell 7.4 or later from the project root. The default check is read-only. It reports missing, changed and unlisted packages, including ignored assets. Use `-CheckSources` to also compare the template and source JPEGs. Use `-ContentRoot` for a frozen project.

```powershell
.\Tools\TestArtInventory.ps1 -CheckSources
.\Tools\TestArtInventory.ps1 -SaltSix -ContentRoot "$HOME\ArenaPackages\Shipping\20261216-150905\Project\Content"
.\Tools\TestArtInventory.ps1 -SaltSix -ContentRoot 'D:\MA\ArenaPackages\Shipping\20261216-152918\Project\Content'
.\Tools\TestArtInventory.ps1 -FallRooms -ContentRoot "$HOME\ArenaPackages\Shipping\20261216-144201\Project\Content"
.\Tools\TestArtInventory.ps1 -CircuitFix -ContentRoot "$HOME\ArenaPackages\Shipping\20261216-140600\Project\Content"
.\Tools\TestArtInventory.ps1 -GearRooms -ContentRoot "$HOME\ArenaPackages\Shipping\20261216-113016\Project\Content"
.\Tools\TestArtInventory.ps1 -GearRooms -ContentRoot D:\MA\Linux59\GearRooms\Content
.\Tools\TestArtInventory.ps1 -CrestRooms -ContentRoot D:\MA\Linux59\CrestRooms\Content
```

Use `-SaltSix` with either verifier for the 290-package builds including SeatRooms with nine Salt collectors and the original two Relay collectors. Use `-RelayFour` for 302-package snapshots through Studio107. Use `-Finishes` for the 310-package snapshot and `-Grip` for 319 packages. The default check includes the full Armory. Both verifiers use the same package list. `TestArtInventory.ps1 -ListPackages` returns the individual rows after full verification.

FallRooms verified all 272 input packages across ten groups. Use `-FallRooms` with either verifier to include the split-sleeve Rook mesh and the original three Salt collectors.

CircuitFix verified all 271 input packages across ten groups. Its Windows container holds 143 project packages and 51 template packages. The Linux stage verified the 27 Circuit packages including the nine named meshes. Use `-CircuitFix` with either verifier for those snapshots. Earlier 244-package builds use the `-EchoRooms` switch.

RelaySix verified 489 inputs, including 302 art packages. The Windows container `20261216-154550` contains 174 project art packages plus 51 template packages. The Linux cook processed 832 packages with zero warnings and errors. The Linux staging check covered 115 pickup packages including all 12 additional Relay assets, four rig meshes and eight mod files.

The RelayRooms pair matched 410 total inputs, including 244 art packages. The Windows container for `20261216-115932` includes all 116 project art packages and 51 template packages. The staged Linux build includes the 15 new Fixed packages. Use `TestCookedArt.ps1 -EchoRooms` for the 244-package RelayRooms, SaltRooms and EchoRooms snapshots.

The GearRooms Windows and Linux inputs matched all 229 packages. Run `.\Tools\TestCookedArt.ps1 -GearRooms -PackageRoot "$HOME\ArenaPackages\Shipping\20261216-113016"` to check the actual Windows container. Its index contained all 101 project art packages and 51 of 128 template packages. The check specifically requires the three mannequin mesh and skeleton packages, their physics asset and the six clips in the rig profile.

The CrestRooms projects matched all 220 original entries. Use `-CrestRooms` to check those older snapshots. A separate fixture with a changed template file, an unlisted map and 127 missing template files verified that `-RestoreTemplate` installs only missing, hash-matched template packages. It preserved the changed file, flagged the unexpected map and made no changes on a second run. The template restore leaves existing files alone. For Courier, restore the tracked packages with `git restore -- Content/Rigs/Courier` if you have no local changes to keep. For an older project without them, either [regenerate both meshes](../RigCourier.md) or point `-RestoreCourierFrom` to a frozen project's Content folder. Both restore options verify source hashes first and only fill gaps. A fixture rejected an incomplete source, then restored all nine files from the frozen release.

```powershell
.\Tools\TestArtInventory.ps1 -RestoreTemplate -RestoreCourierFrom "$HOME\ArenaPackages\Shipping\20261216-105032\Project\Content"
```

Before refreshing the ledger, review new files, their authoring sources and rights records. Use hashes from the new paired release. Reimporting a mesh can change package bytes even when geometry matches, so validate the imported model separately.

## Files outside Git

`Foundry/Skyline/SM_SC_DesertWestR2.uasset` (191 MB) and `Foundry/Skyline/SM_SC_DesertEastR2.uasset` (162 MB) are larger than GitHub accepts in Git. They are listed in [Skyline.csv](Skyline.csv) like every other package, attached to the v1.5.9 release and ignored by Git. `Tools/LargeArt.ps1` checks them and `Tools/LargeArt.ps1 -Fetch` downloads them. After changing one of them, update its checksum, attach the new file to the next release and update the address in the script.

## Outside sources and credits

- **Meshy:** the lines that say "Made with Meshy" in [Armory.csv](Armory.csv), [Gore.csv](Gore.csv) and [Release131.csv](Release131.csv), and the character cavity maps that belong to them. Changed by ModArena. [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
- **Poly Haven:** environment and street textures, CC0. See [SurfaceSources.md](SurfaceSources.md) and [Riad.json](../../Tools/Skyline/Riad.json).
- **MakeHuman:** three source files for Rook, CC0. See [Rook.md](../Rook.md).
- **OpenAI image generator:** `Enamel.png`, `FieldSteel.png`, `Leather.png` and `Twill.png` in `Tools/ArmoryForge/Atelier/Surfaces`. Each file carries the generator's mark. The build scripts of these 1.5.8 models load them for surface detail: Anchor, Arc, Chorus, Comet, Duet, Eclipse, Flux, Glacier, ImpactHammer, Injector, LanceSleeve, Minigun, Prism, Pulse, RailPistol, Swift, Translocator, Vault, Vortex, Wisp and Wrench. The glove textures `Rigs/Grip/Surface158/T_Grip158_*` use `Twill.png` and `Leather.png`.
