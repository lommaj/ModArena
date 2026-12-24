# ModArena 1.5.5 map art

The runtime layout owns traversal, hit tests and spawn locations. Skyline adds the visual layer after layout construction. The map meshes have no collision or navigation influence. Dedicated servers skip this layer. The project uses Lumen for global illumination and Nanite for the architecture and launch mesh. The sky uses a conventional unlit, two-sided sphere.

## Editing

1. Build ModArenaEditor and run the automation test `ModArena.Maps.Exchange` with `-MapExchange=<folder>`. It writes one centimeter-scale CSV per map. It also sweeps the player capsule from nine starting points on each of 30 directed pads, under two gravity settings. Orbital shares the sky and launcher but has no authored building mesh.
2. Set `MA_ATELIER` to an empty working directory and `MA_EXCHANGE` to the CSV directory. Run Blender in background mode with factory settings on each script in this order. Use Blender 5.3 with NumPy.
   - `DeepField.py` synthesizes the sky texture.
   - `Patina.py` makes the tileable finish and normal textures.
   - `Scenes.py` imports layout proxies, creates the architectural meshes and writes the packed `ModArena-155.blend`, the FBX files and the material manifest.
3. Review the numbered scenes in Blender. The launch pad points along positive X and has a 100 cm nominal radius. The survey meshes approximate collision panels, rocks and pickups. Use gameplay code to move collision or adjust routes, then repeat the exchange. Edit the generator to preserve art changes across rebuilds.
4. Use a **fresh isolated** UE 5.9 content project named `Armory.uproject` with PythonScriptPlugin and EditorScriptingUtilities. Run UnrealEditor-Cmd with `-run=pythonscript -script=<absolute path to Ingest.py> -nullrhi -unattended -ExecCmds="Interchange.FeatureFlags.Import.FBX 0"`. The importer reuses meshes already present in the staging project. Set `MA_VERIFY=1` for a separate load-only pass. Run Blender on `Validate.py` to compare imported bounds against the source within 1 cm.
5. Copy the validated `Content/Foundry/Skyline` directory from staging into the project and repeat the map tests. The parent directory is already included in cooking.

## Review

Run `ModArena.Maps.Camera` with `-RenderOffscreen -SkylineCamera=<folder> -SkylineFrames=1` to collect luminance statistics with fixed exposure using only map lighting. Larger frame counts also write raw 960 × 540 BGRA sequences. Near-black coverage includes space and unlit scenery. It is a comparison of views, not a visibility score for a moving opponent.

The trajectory tests cover unobstructed ballistic travel and landing support. Confirm player steering, midair pushes and network correction in a live match. Retain the existing mode tests for Base Arena, Unreal Shooter, Modern Strike and Squad Fortress.

## Sky quality check

All five space arenas use the same 8192 × 4096 sky. The unlit material reads camera rays through `Sky.ush`. Its Azimuth vector comes from the per-map rotation in Skyline.cpp. The shader applies a local projection correction around the black hole and wraps the longitude gradients at the meridian. The source image in Blender contains the baked sky. Unreal performs the camera-dependent projection correction at draw time.

The texture uses BC7, mipmaps and the Skybox group. Keeping the full mip chain resident uses approximately 42.7 MiB while the sky is loaded. For isolated edits run DeepField.py then Ingest.py in the staging project and verify the dimensions and texture settings with MA_VERIFY=1 before copying the sky assets.

Use `-SkylineSky -SkylineFrames=2 -SkylineCamera=<folder>` with the Camera test to measure the center and off-axis rim at 1920 × 1080 with an 83 degree horizontal field of view. Optics.csv records the diameters and median edge transition in pixels. Each of the four sectors uses 41 rays. Taking the median at each radius separates the ring from the inclined disk. The first preview scene is discarded to let the renderer initialize. Use 48 frames for the five-shot review. ExportPhonePreview.ps1 accepts `-KeepResolution` for a short native-resolution detail check.
