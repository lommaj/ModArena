# Using Quixel Megascans / Fab Historic PBR Textures in QuankFree Arena

QuankFree Arena's `PbrTextureFactory` (`src/arena/pbr_texture_factory.gd`) natively supports **drop-in PBR surface packs** from **Quixel Megascans / Fab** (such as the [Historic Environment Collection](https://quixel.com/megascans/collections?category=environment&category=historic)) as well as CC0 PBR libraries like **Poly Haven** and **ambientCG** — **with zero file renaming required**.

When an override folder is present, QuankFree replaces the built-in procedural surface automatically on startup (capped cleanly at `2048x2048` with mipmaps for fast loading and low VRAM usage).

---

## 1. Where to Drop Texture Folders

Drop each downloaded surface folder into **any** of these locations (highest priority first):

1. **Personal / User Overrides** *(never committed to Git — recommended for licensed Megascans)*:
   - macOS: `~/Library/Application Support/Godot/app_userdata/QuankFree Arena/mods/textures/<mat_id>/`
   - Windows: `%APPDATA%\Godot\app_userdata\QuankFree Arena\mods\textures\<mat_id>\`
   - Linux: `~/.local/share/godot/app_userdata/QuankFree Arena/mods/textures/<mat_id>/`
2. **Active Mod Overrides** *(bundled with a specific mod, e.g. Fortress)*:
   - `mods/fortress/textures/<mat_id>/`
3. **Core Arena Overrides**:
   - `mods/core/textures/<mat_id>/`

---

## 2. Supported Material IDs (`<mat_id>`)

### Outdoor & Historic Fortress Surfaces (`ctf_2fort`)
| Folder Name (`<mat_id>`) | Used On | Suggested Quixel / Historic Search Terms |
|---|---|---|
| `historic_stone_wall` | Fort facades, battlements, stone walls, merlons, sewer arches | *Medieval Castle Stone Wall, Limestone Ashlar Masonry, Weathered Fort Wall* |
| `cobble_courtyard` | Front yards, moat bed, 1st-floor lobby, ramp room, basement floor | *Historic Cobblestone Pavement, Worn Flagstone Courtyard, Old Stone Tiles* |
| `weathered_timber` | Covered bridge deck & roof, bridge posts, interior ceiling rafters | *Aged Timber Planks, Old Wooden Bridge Boards, Weathered Barn Wood* |
| `canyon_rock` | Sunlit canyon mesa cliffs & valley ridges framing the open sky | *Red Sandstone Cliff, Layered Canyon Rock, Ochre Mesa Cliff Wall* |

### Industrial & Arena Surfaces (`foundry`, `ctf_twinforts`, catwalks/ramps)
| Folder Name (`<mat_id>`) | Used On | Suggested Search Terms |
|---|---|---|
| `concrete_floor` | Foundry floor slabs | *Worn Industrial Concrete Floor* |
| `bulkhead_wall` | Foundry walls & pillars | *Brushed Industrial Metal Wall* |
| `diamond_catwalk` | Upper catwalks & 2nd-floor walkways | *Metal Grate, Diamond Tread Plate* |
| `ramp_tread` | Combat ramps & water-stairs | *Non-Slip Metal Ramp Tread, Worn Stone Steps* |
| `dark_steel_trim` | Roof beams, lantern brackets, bridge trim | *Forged Dark Iron, Weathered Steel* |

---

## 3. Zero-Rename Automatic Map Detection

Inside each `<mat_id>/` folder (or nested `Textures/` subfolder inside an unzipped Fab archive), drop the exported `.jpg`, `.png`, or `.webp` maps directly as exported from Fab / Quixel / Poly Haven. QuankFree automatically detects channels by filename:

- **Albedo / Base Color**: contains `albedo`, `basecolor`, `base_color`, `diffuse`, `_col`, or Fab short suffix `*_B.png`
- **Normal Map**: contains `normal`, `_nrm`, `_nor`, or Fab short suffix `*_N.png` *(prefers OpenGL normals over DirectX automatically)*
- **Packed ORM (Fab / Megascans)**: contains `_orm` or `*_ORM.png` *(automatically binds R = AO, G = Roughness, B = Metallic!)*
- **Separate Roughness / AO / Metalness**: contains `roughness`/`_rgh`, `_ao`/`occlusion`, or `metalness`/`metallic`

### Optional 3D Photogrammetry Scenery (`user://mods/models/`)
QuankFree's `ExternalModelLoader` (`src/arena/external_model_loader.gd`) also auto-loads optional 3D Fab/Megascans `.gltf`/`.glb` canyon cliffs and castle wall ruins in `ctf_2fort` (falling back seamlessly to procedural canyon geometry when absent):

| Folder Name (`user://mods/models/<id>/`) | Placed In `ctf_2fort` |
|---|---|
| `cliff_xl_14` | Towering layered western canyon cliffs & distant horizon mesas |
| `cliff_xl_06` | Lower layered canyon rock ledges behind courtyard parapets |
| `cliff_red` | Warm red sandstone cliff outcrops along the courtyard flanks |
| `castle_wall_b` | 3D photogrammetry castle wall ruins crowning parapet shoulders |

### Example Folder Layout (macOS)
```text
~/Library/Application Support/Godot/app_userdata/QuankFree Arena/mods/textures/
├── historic_stone_wall/
│   ├── medieval_stone_2K_Albedo.jpg
│   ├── medieval_stone_2K_Normal.jpg
│   ├── medieval_stone_2K_Roughness.jpg
│   └── medieval_stone_2K_AO.jpg
├── cobble_courtyard/
│   ├── worn_cobble_2K_Albedo.jpg
│   ├── worn_cobble_2K_Normal.jpg
│   └── worn_cobble_2K_Roughness.jpg
├── weathered_timber/
│   └── ...
└── canyon_rock/
    └── ...
```

---

## 4. How to Download from Quixel Megascans / Fab (and Licensing Note)

1. Open the [Quixel Megascans Historic Environment Collection](https://quixel.com/megascans/collections?category=environment&category=historic) (Epic has migrated Megascans browsing/downloads onto **Fab** at `fab.com`).
2. Pick a **Surface** material (e.g., *Castle Wall*, *Historic Cobblestone*, *Weathered Wood*, *Sandstone Cliff*) and download **2K JPG/PNG** textures (2K gives crisp detail with fast load times).
3. Unzip the downloaded surface directly into `user://mods/textures/<mat_id>/` (e.g., `historic_stone_wall/`).
4. Launch QuankFree Arena and load **2Fort Classic** — the new photorealistic PBR surface loads immediately!

> **Licensing Tip**: Quixel Megascans assets are free under Epic's Unreal Engine license, while non-Unreal engines like Godot require a **Fab Standard license** (and should be placed in your local `user://mods/textures/` folder rather than committed to a public MIT Git repository). If you want **100% free CC0 public-domain** photorealistic historic stone, cobble, timber, and cliff scans that you can freely redistribute inside mods, **[Poly Haven](https://polyhaven.com/textures)** and **[ambientCG](https://ambientcg.com/)** use the exact same PBR channel naming and work identically with this loader!
