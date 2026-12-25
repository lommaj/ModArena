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

## Nightshift for 2Fort and Facing Worlds

For 2Fort, edit [FortSurvey.py](FortSurvey.py) and run `uv run --python 3.11 python Tools/Skyline/FortSurvey.py` before exporting the gameplay survey. This regenerates `Mods/Fortress/2Fort.map.json`. The channel bed and flag vault are at 0 cm, the bridge at 360 cm, the entry floor at 448 cm and the capture room at 850 cm. The surface ripples at 27 cm are decorative. The lower route uses walking physics. The two exposed flanks of the capture room follow the supplied footage around 5m30s. Interior dimensions and route turns are estimates.

For Facing Worlds, [FacingWorlds.h](../../Source/ModArena/FacingWorlds.h) supplies the eleven convex ground sections and runner paths. [ArenaClassicMaps.cpp](../../Source/ModArena/ArenaClassicMaps.cpp) places the towers, flag-hall pillars, firing cover and four teleporter pairs. Re-export the exchange after edits, including the ordered `Shelf*` vertices. The split paths and taper follow the two supplied videos. The distances are tuned to allow a 7620 cm shot between the two firing positions. Both flag rooms sit behind central pillars.

Run [OrbitalSky.py](OrbitalSky.py) after `DeepField.py` and before `Scenes.py` in the same atelier directory. It creates an 8192 × 4096 planetary field. The map-specific material `M_SC_Precession` rolls incoming rays and the lens reference together around the play axis in [Orbit.ush](Orbit.ush). The estimated period is 120 seconds. The shader uses game time on each client, so sky phase can differ for late joiners. Collision, aim and direct lighting stay fixed. Blender previews show a single orbital phase.

Set `MA_LAYOUT=2Fort,FacingWorlds` to build both maps in one Blender file. Use a separate staging directory with the three common textures and the gameplay exchange described above. [Nightshift.py](Nightshift.py) constructs the city, towers, gates, hardware and tileable finishes. The bridge pickup proxy is hidden in Blender renders and excluded from FBX. The Blender sky and preview lights are for art review. The playable maps use their own Unreal lighting.

Import into a fresh stage. Deploy the two SM_SC map meshes, the Keel, Ceramica, Brine, Regolith, Talus and Rainstone materials and paired textures, and the ten MI_SC finishes from `night_materials`. Deploy `M_SC_Precession` and `T_SC_OrbitalSky` for Facing Worlds. Keep the common finish and sky from the same generator version. The C++ shell checks for the new materials before hiding old panels, including Brine on 2Fort and Regolith on Facing Worlds. Playable collision comes from the current survey. A missing or incomplete mesh retains the blockout. Dedicated servers skip the art.

The Nanite residency target is 32768 KiB per shell. This keeps the full current meshes available in synchronous previews, including the small markings and gates. Reassess memory if adding districts. The editor's wall audit checks fallback geometry with reduction disabled and validates the final tangent basis.

- Run `ModArena.Maps.Exchange` with `-CanalCheck -WallAudit -MapExchange=<folder>`. Compare the spawn and solid rows with the source survey. Run `python Tools/Skyline/WallSeams.py <folder> SM_SC_2Fort SM_SC_FacingWorlds` to audit each map separately.
- Use `ModArena.Maps.Camera -NightProbes -SkylineFrames=48 -SkylineCamera=<folder>` on the offscreen renderer. Moving views track the entrance pier, channel grate, tower buttress, central relief and flag wall. The same limits as the Dust II wall checks apply.
- Run `./Tools/TestTeamBots.ps1 -Map 2Fort -Scenario Routes -TimeoutSeconds 240` for full-graph bridge and bed checks, eight starts and two forced respawns. The respawn test teleports the carrier below the world. A live knockoff into the channel still needs a playtest.
- Run `./Tools/TestTeamBots.ps1 -Map FacingWorlds -Scenario CTF,Defense,TDM` for capture, return and combat checks. Exchange tests cover portal exits, ground support, dropped flags, the central gap and sniper visibility.
- Use `-OrbitTour -SkylineFrames=54` for eight views of Facing Worlds. The camera test advances the same sky material by 1/24 second per frame with a different starting phase at each cut. View 1 measures blue-channel change in a stationary sky patch. The camera clock override defaults to disabled in gameplay.
- Use `-CanalTour -SkylineFrames=36` with the map camera test for eight views of 2Fort from the crossing to the vault and back to the capture room.
- Use `-NightTour -SkylineFrames=36` instead for four moving views per arena. The check verifies texture bindings and residency on each scene, including the warmup when changing maps. Exposure tests are independent of gameplay visibility and match performance.

## Sky quality check

All five space arenas use the same 8192 × 4096 sky. The unlit material reads camera rays through `Sky.ush`. Its Azimuth vector comes from the per-map rotation in Skyline.cpp. The shader applies a local projection correction around the black hole and wraps the longitude gradients at the meridian. The source image in Blender contains the baked sky. Unreal performs the camera-dependent projection correction at draw time.

The texture uses BC7, mipmaps and the Skybox group. Keeping the full mip chain resident uses approximately 42.7 MiB while the sky is loaded. For isolated edits run DeepField.py then Ingest.py in the staging project and verify the dimensions and texture settings with MA_VERIFY=1 before copying the sky assets.

Use `-SkylineSky -SkylineFrames=2 -SkylineCamera=<folder>` with the Camera test to measure the center and off-axis rim at 1920 × 1080 with an 83 degree horizontal field of view. Optics.csv records the diameters and median edge transition in pixels. Each of the four sectors uses 41 rays. Taking the median at each radius separates the ring from the inclined disk. The first preview scene is discarded to let the renderer initialize. Use 48 frames for the five-shot review. ExportPhonePreview.ps1 accepts `-KeepResolution` for a short native-resolution detail check.

## Dust II survey and materials

The gameplay layer is authored in `SaltClassicMaps.cpp`. Run the geometry exchange again after changing it. The exported `Fort` rows include hidden collision. Blender generates the close-range architecture in `SM_SC_Riad` and the Nanite surroundings in `SM_SC_DustII`. Both assets belong at the origin. The server skips the art.

[Gardens.py](Gardens.py) builds the Dust II courtyard dressing. Its independent random seed keeps plant variation stable when architecture changes. The B fountain, stalls and awnings belong to the street mesh. The trellises, upper window boxes and date palms belong to the Nanite mesh. Ground planters and loose goods use instanced meshes. These decorations provide no cover. Keep opaque decorations against masonry, outside door clearances and away from planted objectives. Match the facade lighting in BuildDustII when moving the stalls.

Run the camera test with `-GardenTour -SkylineFrames=48 -SkylineCamera=<folder>` for ten views of the gardens, scooters, carts and tea service. The separate `-CisternTour` still covers the layout and crate fit.

Set `MA_ATELIER` to the working directory, `MA_EXCHANGE` to the latest export directory, and optionally `MA_LAYOUT=DustII` to isolate this map. Run `./Tools/Skyline/FetchRiad.ps1` before Scenes.py when including Dust II. Keep the standard Skyline texture files in the working directory for Ingest.py. Use a clean import stage or omit both district meshes from the stage before an update. Run Validate.py against the resulting imported.json. Load the Unreal map and run `ModArena.Maps.Cistern`, `ModArena.Salt.HitProfiles` and `ModArena.Maps.Exchange` again.

[Souk.py](Souk.py) models the street props. With `MA_LAYOUT=DustII`, the Blender file includes a separate Market props scene with individual meshes for the scooter, handcart and tea service. The scooter and cart frames are batched into the street. The tea service and produce are separate instanced meshes. Place the cart beds and scooter bodies via BuildDustII and rerun Exchange. The cart beds use the timber shell profile and the engine and leg shield use metal. Wheels, mirrors, parasols and the tea sets remain decorative.

### Street architecture and materials

[Medina.py](Medina.py) builds the skylit barrel vault, gateway screens, projecting windows, roof towers and street margins. The lower shell uses the collision survey from BuildDustII. The decorative upper detail is in the Nanite mesh. Keep the market placements and the slatted crate aligned with their gameplay counterparts when changing the shell.

Scenes.py also generates `T_Riad_Street.tga` from DustII.csv. Red stores walking height, green stores horizontal distance to fixed walls and cover, and blue and alpha hold tileable weathering fields. [Wash.ush](Wash.ush) uses these in Unreal to place dust, stains and worn plaster. The survey is top-down and can store only one walking height under a bridge. Blender shows the source materials without this runtime layer. When changing the survey or shader, rebuild in a fresh stage with both district meshes, M_Riad, MI_Riad_* and T_Riad_* absent so the importer regenerates the full material graph. Copy the two meshes, M_Riad, M_Riad_Dust, all eight instances, the street texture and all eight sets of texture maps together. Use `-MedinaTour -SkylineFrames=48 -SkylineCamera=<folder>` with ModArena.Maps.Camera for a ten-view walkthrough with the normal map lighting and a shader compilation check.

[Workshops.py](Workshops.py) dresses the vault, shops and freight without changing the collision survey. The blue ribbed cases are painted timber and retain wood penetration. [Loom.py](Loom.py) generates six pairs of color/roughness and normal maps plus the continuous `T_SC_Carriage` wear mask for Long and the incline (survey u 833–935, v 34–546). Keep the bounds in sync with Wash.ush and the Blender ground shader.

For a clean rebuild, include the six new `M_SC_*` finishes and their texture pairs (Flax, Sienna, Limewash, Packing, Kilim and BluePine), `T_SC_Carriage`, both district meshes and the LooseSpice, LooseSumac and LooseRoll meshes with the material set above. Copy the matching generated market layout before building. Run `ModArena.Maps.Market` and use `-CaravanTour -SkylineFrames=48 -SkylineCamera=<folder>` with ModArena.Maps.Camera to check the vault light, view through the doors, shopping street, incline and both freight areas.

[Arcade.py](Arcade.py) builds the stone sidewalks, iron grates, pendants, loading-yard screen and high windows above the A underpass. Preserve the east-side cart break from v 424 to 444 and keep the window sill above the movable shop goods. The iron grates and stonework belong to the nonblocking street mesh. [Bazaar.py](Bazaar.py) places the rug pairs. The `-ArcadeTour` camera covers the timber screen, sidewalk, textiles and lanterns, including the vault scattering check.

### Woven goods

[Wool.py](Wool.py) maps four complete designs onto curved cloth, including the back of the fold over each rail. The wool atlas packs sRGB pigment and linear roughness in the first texture with a DirectX normal in the second. Both maps are 4096 × 4096. Each design has 1920 × 1920 usable texels and a 64-pixel gutter on every side. Resolve outlines continuously and preserve lower-frequency yarn bundles when reducing the image. Only the pigment and roughness atlas uses Sharpen2 mips. The woven motifs live in the textures. The hanging folds are static. Rolls retain the existing market impact behaviour.

When changing cloth geometry, rebuild `SM_SC_Riad`, `SM_SC_DustII` and `SM_SC_LooseRoll` together with `M_SC_Wool`, `T_SC_Wool` and `T_SC_Wool_N`. Keep the material two-sided and enabled for Nanite and instancing. Validate.py checks that each cloth polygon stays within one design. Use `-TextileTour -SkylineFrames=48 -SkylineCamera=<folder>` with ModArena.Maps.Camera for six views in sun and shade.

The synchronous Dust II camera warms the active Skyline textures before drawing. Normal game streaming remains enabled. In the first five textile views, `Detail.csv` reports resident color and normal widths and local contrast over two 90 × 130 pixel regions. The test requires full resolution and over 15% of sampled pixels to differ by more than 15 luma levels from a right or lower neighbor. A 64 px fallback scored below 9% in all five midpoint samples. High contrast alone cannot detect aliasing or certify that a weave looks natural. For visual review, compare matched Blender studies at the same size, lighting and distance.

### Wall stability

[WallSeams.py](WallSeams.py) clips same-facing, coplanar triangles after Blender has established the normals and before UV projection. Later detail takes precedence within a mesh. Street surfaces own any shared area with the distant district. The Blender 5.3 FBX export supplies missing tangent directions at sharp cut tips using the two matching corners of the same triangle. Keep import normals and tangents enabled for both meshes. Rebuild and install both assets together.

1. Run `ModArena.Maps.Exchange` in the editor with `-WallAudit -MapExchange=<folder>`. It checks that the collision proxies stay hidden and writes the two LOD 0 triangle buffers to that folder, including the Nanite fallback.
2. Run `python Tools/Skyline/WallSeams.py <folder>` with NumPy. It reports projected overlaps over 1 cm² within 0.012 cm of the same plane and fails for panel pairs where each triangle has a minimum altitude of at least 2 cm. Narrow bevels are reported separately from this gate. The scan does not simulate Nanite cluster selection at runtime.
3. Run `ModArena.Maps.Camera` with `-WallTour -SkylineFrames=48 -SkylineCamera=<folder>`. The first five strafes track a fixed point on mid, lower mid, the tunnel return, spawn and A. At 1280 × 720, average brightness over the central 12 × 12 pixels must change by less than 12 levels per step and span less than 28 levels within each shot. The remaining views cover the doors, market, B and ramp. These are local lighting checks with temporal AA and motion blur disabled. Add `-WallProbesOnly` to `-WallTour` to run the five instrumented shots without writing video frames.

### Market props and bullet reactions

[Bazaar.py](Bazaar.py) builds the fixed stalls, textiles, canopies and vault fittings. [Market.py](Market.py) exports separate `SM_SC_Loose*` meshes with centred pivots. The street and district omit the movable pieces. Use a fresh import stage for these assets and both district meshes. Copy the matching `MarketLayout.inl` from `MA_ATELIER` to `Source/ModArena` after changing the prop layout. Its support index links fruit to a box or basket and cups to a table. Children immediately follow their support. Add a matching mesh name and dimensions in StreetMarket.cpp when introducing another kind of prop.

[Kiln.py](Kiln.py) generates the 2048 × 2048 pottery atlas `T_SC_Faience` and 1024 × 1024 fruit atlas `T_SC_Peel`. RGB holds pigment and alpha holds linear roughness. Both PNGs are packed into the Blender scene. Keep instanced static mesh support enabled on `M_SC_Finish`, `M_Riad`, `M_SC_Faience` and `M_SC_Peel`. Keep the order of `pot_heights` in sync with the C++ pot types. Each vessel breaks into six sectors across three bands with its own glaze and exposed clay edges. Run the camera test with `-KilnTour -SkylineFrames=48 -SkylineCamera=<folder>` to check the rendered blue and turquoise pigments and scripted impacts.

Market props use the existing confirmed pulse segment on each viewer. An unreliable pulse can be missed, and a late joiner sees a fresh display. The replicated round counter restocks the street. These pieces have no collision or server state. The solid cart beds, timber cover and scooter bodies still use the original gameplay surfaces.

Run `ModArena.Maps.Market` for an impact and reset check, and `ModArena.Maps.Cistern` for gameplay clearance. Use `-MarketTour -SkylineFrames=48 -SkylineCamera=<folder>` with the camera test for scripted shots using the same cosmetic response. The fruit close-up plays at 38% speed and the other reaction shots at 82%.

[Riad.json](Riad.json) records the texture IDs, size in cm and Unreal color multipliers. All are [Poly Haven CC0 assets](https://polyhaven.com/license). Run FetchRiad.ps1 again when upgrading a staging folder that predates height maps. The packed Blender scene uses color, roughness, DirectX normals converted to Blender tangent space, and a height-driven bump layer. In Unreal, [Relief.json](Relief.json) supplies each surface's full depth range in cm, neutral height and normal strength. [Relief.ush](Relief.ush) offsets the three material samples together with a short parallax search that fades at distance. It leaves collision and silhouettes unchanged.

Long Doors uses a volume material inside the hall and shadowed volumetric scattering from one sun. The Blender scene uses a separate Cycles scattering volume. Quality mode with volumetric fog enabled is needed for the shafts. Competitive keeps its existing fog override. Use `-ReliefTour -SkylineFrames=48 -SkylineCamera=<folder>` with ModArena.Maps.Camera to check all 32 texture bindings and both shader maps. Vault.csv measures the green-channel differences under a fixed camera with dust and directional scattering independently disabled during warmup.
