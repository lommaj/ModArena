# Equipment surfaces

The editor build after Studio107 uses two original material families on held equipment, field pickups and Salt Run drops. The grip tile has alternating raised diamonds with matte recesses. The housing tile uses a directional grain, color variation and shallow tapered scratches. Carbon, Titanium, Enamel and Obsidian use individual tints, roughness response and metallic values. The underlying mesh materials remain available if an override is missing. Each item keeps its original Signal slot and the camera retains a dynamic Ion charge cue.

## Sources and scale

[FinishMaps.py](../../Tools/ShieldForge/FinishMaps.py) generates 512 × 512 periodic fields and tangent normals using fixed seeds. No sampled images or third-party surface assets were used. The masks store linear tint intensity in red and roughness response in green. Both texture families disable sRGB. Normal maps use Unreal normal compression. The first UV set on the authored meshes spans 55 cm per unit. Four repetitions per unit yield a 13.75 cm tile at source scale. Presentation scales such as enlarged pickups also scale those details.

To reproduce, use a fresh isolated copy of the 302-package project, its matching installed editor module, Config and project file. Run `Tools/ShieldForge/ImportFinishes.ps1 -ScratchProject <copy>` from the main checkout with PowerShell 7.4. Repeat in a new editor commandlet to recheck existing assignments. The importer refuses the live directory and compares every pre-existing asset hash. [Finishes.csv](Finishes.csv) records the eight approved input hashes for automated inventory. Newly generated Unreal files can have different serialization IDs. Review a new import separately.

## December 17 checks

- An isolated import and fresh reload verified dimensions, color space, compression, four material outputs and eight expressions per surface. All 37 meshes under Pickups had a UV channel and the expected six named slots. The second commandlet changed none of the 310 assets.
- A separate Windows cook of Entry and configured directories completed 726 packages without warnings or errors. All eight new packages were present. The current inventory passed 310 files across 12 groups. A separate `-RelayFour` check accepted the 302 Studio107 inputs and the corresponding Windows archive.
- `Tools/TestCollectorRecovery.ps1` passed on the scratch and editor projects. The 37 camera and hand entries, 16 field pickups and eight drops required all four surface overrides and the original Signal assignment. Two failure paths recovered. Both peers then passed all 16 Salt transfer checks.
- `Tools/TestGear.ps1 -Exhaustion` passed 256 checks per peer with 177 accepted uses. Circuit passed 158 checks with 58 uses. `Tools/TestGearProjection.ps1 -AllRates` passed 21,312 placement checks across 37 rows, 36 forms, 48 poses and four view sizes.

These tests cover geometry, asset integrity and bindings. Player approval, localized contact wear, rendered lighting and motion comparisons, and residency measurements are still open. The packaged Studio107 clients retain the previous surfaces.
