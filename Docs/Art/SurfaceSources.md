# ModArena surface library

Six free [Poly Haven](https://polyhaven.com/textures) PBR texture sets were acquired on December 15, 2026. No Fab account, purchase or game-specific assets were used. Each entry links to its original listing. Tile sizes use Poly Haven's physical dimensions, rounded to the nearest centimeter.

| Local stem | Source | Credit | Tile width and height | Intended placement |
| --- | --- | --- | --- | --- |
| concrete | [Concrete Wall 006](https://polyhaven.com/a/concrete_wall_006) | Charlotte Baglioni and Dario Barresi | 200 cm | Pitted concrete, interior walls and culvert lining |
| rust | [Rusty Metal Sheet](https://polyhaven.com/a/rusty_metal_sheet) | Amal Kumar | 200 cm | Weathered industrial steel, service doors and barriers |
| rock | [Rock Face 03](https://polyhaven.com/a/rock_face_03) | Dario Barresi and Rico Cilliers | 270 cm | Fractured quarry walls and boulders |
| gravel | [Gravel Floor 04](https://polyhaven.com/a/gravel_floor_04) | Charlotte Baglioni | 246 cm | Loose aggregate, dusty edges and paths |
| corrugated | [Worn Corrugated Iron](https://polyhaven.com/a/worn_corrugated_iron) | Dimitrios Savva and Jenelle van Heerden | 180 cm | Aged sheet siding and maintenance panels |
| soil | [Dirt](https://polyhaven.com/a/dirt) | Charlotte Baglioni | 200 cm | Compacted earth along the lower Spillway bypasses |

## Gaps

Gravel covers the high ridge. The lower basin uses the soil material. The reeds use generated geometry. Scanned foliage and Megascans content are outside this inventory.

## License and redistribution

[Poly Haven's asset license](https://polyhaven.com/license) dedicates these texture assets to the public domain under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). They may be modified and distributed with a commercial game or as editable textures in a creator kit. Attribution is optional. Retain the credits and source links to help creators trace the assets. The dedication concerns the asset files. Site branding, thumbnails and unrelated game content are outside this inventory.

## Reproduction and import

[The source manifest](../../Tools/SurfaceSources/SOURCES.json) lists the original HTTPS download address, source identifier, author, physical tile size, byte count and Poly Haven MD5 for each file. The 18 original JPGs total 56,643,685 bytes. All were decoded at 2048 × 2048 and matched the supplied file hashes before import.

For an incremental import into a project that already has `M_Scan`, set the commandlet process environment variable `MODARENA_SOIL_ONLY=1` and run [Environment.py](../../Tools/Environment.py) with Unreal's PythonScript commandlet. This path imports the three soil textures and creates `MI_soil`. It leaves the existing parent, other instances and crag meshes unchanged.

| Filename suffix | Source channel | Unreal import |
| --- | --- | --- |
| _color.jpg | Diffuse | Use sRGB for base color. |
| _normal.jpg | nor_dx | Use tangent-space Normalmap compression, linear sampling and no green inversion. |
| _rough.jpg | Rough | Sample the red channel as linear data with sRGB off. |

Keep tile coordinates consistent across all three channels. For world-space mapping, divide distances in centimeters by the corresponding tile size. Wet concrete reuses the concrete maps and can vary roughness and color in the material. None of these downloads contains a mesh or foliage. The asset pages do not establish a specific capture technique for every set.

To verify the local copies in PowerShell from the project root, run the following.

```powershell
$folder = Join-Path (Get-Location) 'Tools\SurfaceSources'
$inventory = Get-Content (Join-Path $folder 'SOURCES.json') -Raw | ConvertFrom-Json
if ($inventory.Count -ne 18) { throw 'Unexpected map count' }
foreach ($map in $inventory) {
    $file = Get-Item -LiteralPath (Join-Path $folder $map.name) -ErrorAction Stop
    if ($file.Length -ne $map.size -or (Get-FileHash $file.FullName -Algorithm MD5).Hash -ne $map.md5) {
        throw "Source mismatch for $($map.name)"
    }
}
```
