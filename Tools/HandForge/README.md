# HandForge

Original articulated first-person gloves for the local ShieldForge collector family. The hand, sleeve, armor plates, knuckle folds, finger ridges, stitching and cuff display are procedural geometry. No downloaded assets, game animation clips or body mesh data are embedded. The local Rook export keeps the fingers together on one hand joint. HandForge uses its own five independent digit chains. It does not replace a contestant rig.

## Rebuild or audit

Use PowerShell 7.4+ with the local Blender 5.3 executable or execution alias. The wrapper starts a hidden, offline background process with factory settings and isolated user and temp paths. It reads the 36 existing collector FBX files under `Saved/ShieldForge`, excluding the armor token. Run the [collector generators](../ShieldForge/README.md) separately if those intermediates are absent.

```powershell
.\Tools\HandForge\Build.ps1
.\Tools\HandForge\Build.ps1 -AuditOnly
```

Artifacts stay under `C:\MA-Work\HandLab\Smooth`. Build regenerates both hands in that directory. AuditOnly reads those exports, recomputes both geometry hashes and writes only audit logs and visibility reports. Neither command starts Unreal or modifies project assets. The FBX scene metadata can change each run. Compare the JSON geometry digest, which covers coordinates, indices, material assignments, vertex weights and UVs.

| Output for each R or L | Purpose |
| --- | --- |
| `Glove_R.blend` | Editable rigged source in its closed grip pose |
| `SK_Glove_R.fbx` | Independent armature for a later animated import |
| `SM_Glove_R.fbx` | Single static mesh holding exactly the same pose |
| `SM_Glove_R.json` | Bounds, geometry fingerprint, material values, joint coordinates, flex distances and unoccluded framing estimates |
| `SM_Glove_R-fit.json` | Exported grip intersection and nearest sampled contact per shell |
| `SM_Glove_R-visibility.json` | Sampled coverage by hand part and shell after occlusion, produced by AuditOnly |

## Mount and articulation

The attachment frame is the collector core at the origin. Attach one glove at **identity relative to the moving first-person body**. The collector and hand are siblings. The rotating crystal and orbit are separate. Use the existing first-person visibility, scale, local lighting and collision rules. Hide the glove with the corresponding shell. Do not display the mirrored hand over the same grip.

The manifest uses Unreal centimeters, +X forward, +Y right, +Z up. R has a wrist at (-7.79, +5.96, -16.48). L mirrors Y only. The generator reflects Y for Blender coordinates and exports FBX with -Y forward, +Z up and a 0.01 m unit scale. Match the ShieldForge importer, preserve the common origin and check the wrist sign on import. Do not add an extra mirror or normalize the pivot to the bounding box.

* `root` is an unweighted identity anchor. `cuff` starts at (-15.61, +8.46, -20.17) on R. Its tip is the wrist and the start of `hand`.
* `hand` ends at (0.4, +5.0, -14.85) on R. Each of `thumb`, `index`, `middle`, `ring` and `pinky` has three links named `_01` to `_03` under `hand`. See the manifest for all joint positions. No leaf joints or animation clips are added. Use the separate rig only for first-person animation.
* UV0 wraps the individual padded sections. Seven named material slots use the JSON layout [linear RGB, metalness, roughness, emission multiplier]. Woven, Rubber and Leather form the base. Ceramic, Binding and Titanium provide contrast. Signal lights only the small cuff display. No separate texture images are required. The exporter includes per-face smoothing groups.

## Paired first-person finishes for 1.5.8

[StageGripSurfaces.ps1](StageGripSurfaces.ps1) leaves the original meshes, skeletons, default materials and Tactical158 support duplicate intact. It makes two sets of component overrides, **Field** and **Tactical**. The separate [StageGlove.ps1](StageGlove.ps1) workflow built the existing left support with tangent recomputation. Keep that duplicate for tactical support. The paired finish does not require an FBX reimport or bone, weight or UV changes.

Run with PowerShell 7.4+ on Windows from the repository root. The first command operates entirely in memory. The second uses two editor commandlets in a fresh staging project. Review the receipt and reports before running the optional third command with the game closed.

```powershell
$stage = 'C:\MA-Work\Art158GripSurfaces'
.\Tools\HandForge\StageGripSurfaces.ps1 -CheckTiles
.\Tools\HandForge\StageGripSurfaces.ps1 -Stage $stage -EngineRoot "$HOME\Epic Games\UE_5.9"
.\Tools\HandForge\StageGripSurfaces.ps1 -Stage $stage -Install
```

* [GripTiles.cs](GripTiles.cs) samples [Twill.png](../ArmoryForge/Atelier/Surfaces/Twill.png) inside a quilt cell to avoid painting repeated seams over the existing stitch geometry. [Leather.png](../ArmoryForge/Atelier/Surfaces/Leather.png) supplies the tumbled hide and a separate finer, shallower grain for molded rubber. Overlapping borders blend across both axes before the wrapped height gradients are computed.
* Each surface uses a 256² linear mask and a 256² tangent normal with mips. **R** modulates base tint about 0.5, **G** varies roughness around its midpoint and **B** shades the valleys. UV0 repeats at a nominal 6 cm in the source pose. Its islands overlap deliberately. Woven covers the sleeve, palm backing and thumb. Leather covers the four palm welts, digit overlays and broad cuff strip. Binding includes the cuff stitches. Check stretched cuffs during reload because the same UVs deform with the skin.
* [StageGripSurfaces.py](StageGripSurfaces.py) verifies the right, ordinary left and tactical left assets before creating one skeletal material and fourteen instances. Bind `/Game/Rigs/Grip/Surface158/MI_Grip158_<Field|Tactical>_<slot>` by original slot name. Only Field Signal emits by default. The display uses `Signal × Glow`. Bind before constructing the display's dynamic instance and refresh the overrides after changing hands or modes.
* A successful reload writes `Receipt.json` under the stage. It records the scratch folder and SHA-256 hashes for scripts, source plates, generated maps, input packages, output packages and matching `Build.json` and `Verify.json` reports. Installation checks these again and publishes only the complete 21-package folder. An identical installation is a no-op. Different existing files stop installation.
* A commandlet cannot establish visual fidelity. Check both hands under bright and dim gameplay lighting. Include tactical reloads, paired Duet, Relay priming and switching back to the field display. Check light spill, cloth grain, leather highlights, UV seams, hand contact and wrist shading at the widest reload stretch. Measure the resident textures on the actual poseable hands separately from the weapon’s static mesh.

## Validation and limits

On December 17 both meshes measured **26.944 × 18.589 × 17.209 cm**. Each contains 11,912 positions, 23,168 triangles and 164 closed layered pieces with a single connected contact graph. Overlap between adjoining fabric and trim pieces is intentional. Both FBX types have identical posed positions and triangles. Validation checks manifold parts, nonzero surface areas, valid UV tangents, no detached trim and no within-part triangle crossings away from shared vertices. Normalized weights deform all five digits independently. A 12° test rotation at each middle joint produced 1.34–1.70 cm maximum travel on the corresponding end link, with less than 0.0001 cm drift outside that digit.

Both hands cleared all 36 actual collector FBX surfaces at identity, for **72 static grip comparisons**. Nearest sampled soft contact ranged from 0.015 to 0.15 cm by shell. This compares the fixed pose with shell geometry only. The flex exercise verifies articulation independently. It does not certify moving fingers against the grip, UE bone conversion, dynamic view motion, lighting or player approval.

The offline coverage check casts one ray per 4 × 4 pixels over the lower right quadrant of a 1440 × 810 camera with a 76° horizontal field. It discounts the triangles hidden by each shell. At position (52,16.2,-13.7) and pitch, yaw, roll (12,-15,-13) the R glove had roughly 0–352 visible pixels. Raising the entire mount to Z -10.7 and using roll -24 yielded about 7,600–8,896 visible pixels. The report keys are vertical lift in cm for the original angles or lift/pitch/yaw/roll otherwise. Use these as starting estimates. Verify model visibility, near plane, reticle and HUD clearance across aspect ratios with the in-engine tests before release.
