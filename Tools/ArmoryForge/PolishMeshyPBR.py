"""ModArena 1.5.1 High-Craft Meshy PBR Weapon Finishing Pipeline (Blender 5.3.1).

Upgrades all 35 non-Modern-Strike weapons (19 brand-new Ultra-4K Meshy 7.5 downloads
in C:\\MA-Work\\MeshyWeapons\\Batch151\\<Name>\\ plus 16 existing Q3A/UT99 Meshy 7.5 weapons
from C:\\MA-Work\\MeshyWeapons\\Ready\\SM_<Name>.fbx) from plain single-texture meshes into
multi-material AAA FPS firearms with BVH-surface-snapped hard-surface Blender details:
  - Rear-angled 5-bar glowing charge / ammo LED gauge in a beveled bezel
  - Micro diagnostic LED cluster (LEDGreen + LEDAmber in BrassCopper bezels + ribs)
  - Tactical laser sight / flashlight pod (BluedSteel + Alloy + Glass + Ion + LEDGreen)
  - Illuminated holographic reflex optic hood (open-window Glass + glowing Ion reticle)
  - Twin glowing Ion energy conduits inside OpticGlass sleeves with BrassCopper C-clamps
  - Machined flared BrushedAlloy muzzle crown + recessed hollow glowing Ion inner bore

Strict exclusions (NEVER touched):
  Modern Strike (9): Wave, SaltPrism, Chime, Skip, Reach, Fold, Spark, Veil, Knot
  Reload splits:     Content/Pickups/Armory/Reloads/

Exact material slot names (aligned with Tools/ArmoryForge/ImportPBR.py):
  Signal, Ion, BluedSteel, BrushedAlloy, BrassCopper, OpticGlass,
  RubberGrip, LEDGreen, LEDAmber

CLI Usage:
  blender --background --factory-startup --python PolishMeshyPBR.py -- <out_dir> [names_csv_or_all] [skip_renders]

Examples:
  blender --background --factory-startup --python PolishMeshyPBR.py -- C:\\MA-Work\\ArmoryMeshy151
  blender --background --factory-startup --python PolishMeshyPBR.py -- C:\\MA-Work\\ArmoryMeshy151 Prism,Lance,Bloom
  blender --background --factory-startup --python PolishMeshyPBR.py -- C:\\MA-Work\\ArmoryMeshy151 all skip_renders
"""
import sys
sys.dont_write_bytecode = True

import hashlib
import json
import math
import traceback
import zipfile
from math import cos, pi, radians, sin, tau
from pathlib import Path

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector
from mathutils.bvhtree import BVHTree

# ---------------------------------------------------------------------------
# Directories & Strict Exclusions
# ---------------------------------------------------------------------------
MESHY_ROOT = Path(r'C:\MA-Work\MeshyWeapons')
BATCH151_DIR = MESHY_ROOT / 'Batch151'
READY_DIR = MESHY_ROOT / 'Ready'
READY_MANIFEST_PATH = READY_DIR / 'manifest.json'
DEFAULT_OUT_DIR = Path(r'C:\MA-Work\ArmoryMeshy151')

MODERN_STRIKE = frozenset({
    'Wave', 'SaltPrism', 'Chime', 'Skip', 'Reach', 'Fold', 'Spark', 'Veil', 'Knot',
})

IMAGE_EXTS = {'.png', '.jpg', '.jpeg', '.tga', '.webp', '.exr', '.tif', '.tiff'}

# ---------------------------------------------------------------------------
# Per-Weapon Manual Orientation Overrides (for Batch151 auto-orient tweaks)
# ---------------------------------------------------------------------------
FLIP_X = {'Flamethrower', 'Wrench'}  # verified against Sheet_Expansion_151.png
ROT_Z = {}            # e.g. {'Wrench': 90.0} -> extra Z rotation in degrees
ROT_X = {}            # e.g. {'Minigun': 90.0} -> extra X rotation in degrees
SCALE_OVERRIDE = {'Anchor': 0.78}  # fits 1440x1080 TestGearProjection margin (28.19cm -> ~22cm tall)

# ---------------------------------------------------------------------------
# Canonical Material Palette (9 exact UE5 slot names)
# Format: (base_rgb, metallic, roughness, emission_strength, coat, alpha)
# Emission kept in 2.5-3.8 range so AgX preserves rich saturated LED glow.
# ---------------------------------------------------------------------------
MAT_SPECS = {
    'Signal':       ((0.35, 0.38, 0.42), 0.35, 0.40, 0.00, 0.08, 1.00),
    'Ion':          ((0.12, 0.88, 1.00), 0.04, 0.14, 2.75, 0.25, 1.00),
    'BluedSteel':   ((0.11, 0.13, 0.16), 0.90, 0.30, 0.00, 0.12, 1.00),
    'BrushedAlloy': ((0.56, 0.60, 0.64), 0.92, 0.24, 0.00, 0.08, 1.00),
    'BrassCopper':  ((0.72, 0.48, 0.20), 0.92, 0.28, 0.00, 0.10, 1.00),
    'OpticGlass':   ((0.08, 0.42, 0.56), 0.18, 0.05, 0.42, 1.00, 0.44),
    'RubberGrip':   ((0.035, 0.038, 0.042), 0.02, 0.86, 0.00, 0.00, 1.00),
    'LEDGreen':     ((0.07, 0.98, 0.34), 0.05, 0.15, 2.90, 0.35, 1.00),
    'LEDAmber':     ((1.00, 0.54, 0.06), 0.05, 0.15, 3.00, 0.35, 1.00),
}
MAT_NAMES = list(MAT_SPECS.keys())
M = {name: idx for idx, name in enumerate(MAT_NAMES)}

SG = M['Signal']
IO = M['Ion']
BS = M['BluedSteel']
BA = M['BrushedAlloy']
BC = M['BrassCopper']
OG = M['OpticGlass']
RG = M['RubberGrip']
LG = M['LEDGreen']
LA = M['LEDAmber']

# ---------------------------------------------------------------------------
# Feature Assignment Sets (DISTINCT DESIGN LANGUAGE PER WEAPON FAMILY!)
# ---------------------------------------------------------------------------
# 1. Railguns & Sci-Fi Precision: Prism, Lance, Rime, Surge
RAIL_FAMILY = frozenset({'Prism', 'Lance', 'Rime', 'Surge'})
# 2. Q3A / Base Arena: brutalist gothic-industrial energy hardware
Q3A_FAMILY = frozenset({'Vortex', 'Tide', 'Comet', 'Arc', 'Eclipse', 'Nova', 'Flux', 'Pulse'})
# 3. UT99 / Unreal Shooter: heavy Liandri industrial hazard machinery
UT99_FAMILY = frozenset({
    'Bloom', 'Wisp', 'Nexus', 'Vault', 'Loop', 'Chorus', 'Needle', 'Duet', 'Crown',
    'ImpactHammer', 'Minigun', 'Translocator',
})
# 4. TFC / Squad Fortress: grounded rugged retro-industrial mercenary hardware
TFC_FAMILY = frozenset({
    'Swift', 'Bastion', 'Mender', 'Anchor', 'Kite', 'Weaver',
    'Flamethrower', 'Incendiary', 'Tranquilizer', 'Wrench', 'RailPistol',
})

# Only Railguns keep full 5-bar digital capacitor gauge!
GAUGE_5BAR_WEAPONS = RAIL_FAMILY | {'RailPistol'}
# Restrained micro status diodes only on tech/precision/medic/spy gear (NOT raw ballistic/flame/melee!)
DIAG_LED_WEAPONS = RAIL_FAMILY | {'Mender', 'Kite', 'Tranquilizer', 'RailPistol', 'Nexus', 'Chorus', 'Translocator'}

LASER_WEAPONS = {
    'Prism', 'Lance', 'Rime', 'Surge',  # Railguns
    'Pulse', 'Arc', 'Eclipse', 'Nova',  # Q3A energy/carbine only (no Vortex/Comet/Tide/Flux)
    'Needle', 'Nexus', 'Chorus', 'Duet',  # UT99 precision/energy only (no Bloom/Wisp/Crown/Vault/Loop/Minigun)
    'Kite', 'Tranquilizer', 'RailPistol',  # TFC recon/spy/eng tech only
}

OPTIC_WEAPONS = {
    'Prism', 'Lance', 'Rime', 'Surge',  # Railguns
    'Arc', 'Eclipse', 'Nova',           # Q3A energy only (skip raw launchers/shotgun)
    'Needle', 'Nexus', 'Chorus',        # UT99 precision/energy only
    'RailPistol',                       # TFC tech sidearm only
}

CONDUIT_WEAPONS = {
    'Prism', 'Lance', 'Rime', 'Surge',  # Railguns
    'Arc', 'Eclipse', 'Nova',           # Q3A energy weapons only
    'Nexus', 'Vault', 'Chorus', 'Bloom', 'Crown', 'Translocator', 'ImpactHammer',  # UT99 energy/bio/hazard
    'RailPistol',                       # TFC tech sidearm
}

MUZZLE_RING_WEAPONS = {
    'Prism', 'Lance', 'Rime', 'Surge', 'Arc', 'Eclipse', 'Nova', 'Nexus',
    'Vault', 'Loop', 'Chorus', 'Bloom', 'Wisp', 'Crown', 'Bastion', 'Anchor',
    'Minigun', 'Flamethrower', 'Incendiary', 'Vortex', 'Comet', 'Tide',
    'RailPistol', 'Translocator', 'Weaver', 'Mender', 'Pulse', 'Flux',
}

NO_GAUGE_WEAPONS = {'Wrench'}
COMPACT_WEAPONS = {'Duet', 'Tranquilizer', 'RailPistol', 'Translocator', 'Wrench'}
MELEE_WEAPONS = {'Wrench'}

# Twin-barrel offset from ArenaViewModel.cpp BarrelOffset()
TWIN_BARREL_Y = {
    'Tide': 2.26,
    'Duet': 3.48,
}

# ---------------------------------------------------------------------------
# All 35 Target Weapons (aligned to Ready/manifest.json & ArenaViewModel.cpp)
# Fields: group, kind ('rifle'|'heavy'|'pistol'|'launcher'|'sniper'|'melee'),
#         rear_x_cm, length_cm, muzzle_cm, signal_rgb, ion_rgb
# ---------------------------------------------------------------------------
TARGETS = {
    # RAIL-1 (2)
    'Prism':        ('rail', 'sniper',   -13.65, 76.00, (62.35, 0.0, -2.42), (0.18, 0.48, 0.44), (0.08, 0.92, 1.00)),
    'Lance':        ('rail', 'sniper',   -13.88, 79.00, (65.12, 0.0, -1.31), (0.14, 0.28, 0.68), (0.35, 0.62, 1.00)),
    # Q3A (8)
    'Vortex':       ('q3a',  'rifle',    -12.24, 54.00, (41.76, 0.0, -0.81), (0.66, 0.15, 0.12), (1.00, 0.42, 0.10)),
    'Tide':         ('q3a',  'rifle',    -14.00, 62.00, (48.00, 0.0,  1.92), (0.56, 0.16, 0.12), (1.00, 0.52, 0.14)),
    'Comet':        ('q3a',  'launcher', -13.50, 57.00, (43.50, 0.0, -1.61), (0.24, 0.42, 0.22), (1.00, 0.68, 0.12)),
    'Arc':          ('q3a',  'rifle',    -13.50, 68.00, (54.50, 0.0, -1.41), (0.22, 0.36, 0.48), (0.24, 0.88, 1.00)),
    'Eclipse':      ('q3a',  'heavy',    -13.00, 59.00, (46.00, 0.0, -0.14), (0.28, 0.26, 0.52), (0.22, 0.82, 1.00)),
    'Nova':         ('q3a',  'heavy',    -13.50, 70.00, (56.50, 0.0, -1.04), (0.18, 0.36, 0.44), (0.12, 0.86, 1.00)),
    'Flux':         ('q3a',  'rifle',    -13.00, 41.00, (28.00, 0.0, -3.84), (0.58, 0.16, 0.12), (0.20, 0.90, 1.00)),
    'Pulse':        ('q3a',  'rifle',    -15.19, 64.00, (48.81, 0.0, -1.86), (0.46, 0.38, 0.22), (1.00, 0.72, 0.20)),
    # UT99 (9)
    'Bloom':        ('ut99', 'heavy',    -13.00, 56.00, (43.00, 0.0,  0.07), (0.84, 0.56, 0.06), (1.00, 0.44, 0.06)),
    'Wisp':         ('ut99', 'heavy',    -13.00, 54.00, (41.00, 0.0, -0.59), (0.32, 0.36, 0.28), (1.00, 0.50, 0.12)),
    'Nexus':        ('ut99', 'rifle',    -13.50, 64.00, (50.50, 0.0, -0.24), (0.30, 0.22, 0.58), (0.64, 0.26, 1.00)),
    'Vault':        ('ut99', 'launcher', -13.50, 54.00, (40.50, 0.0, -1.62), (0.24, 0.48, 0.20), (0.22, 1.00, 0.26)),
    'Loop':         ('ut99', 'heavy',    -13.50, 58.00, (44.50, 0.0, -0.28), (0.48, 0.28, 0.14), (1.00, 0.44, 0.10)),
    'Chorus':       ('ut99', 'rifle',    -13.50, 60.00, (46.50, 0.0, -2.22), (0.18, 0.52, 0.24), (0.18, 1.00, 0.44)),
    'Needle':       ('ut99', 'sniper',   -13.50, 76.00, (62.50, 0.0, -1.02), (0.22, 0.26, 0.30), (1.00, 0.22, 0.12)),
    'Duet':         ('ut99', 'pistol',    -8.50, 32.00, (23.50, 0.0,  1.61), (0.28, 0.32, 0.38), (1.00, 0.68, 0.18)),
    'Crown':        ('ut99', 'heavy',    -13.00, 61.00, (48.00, 0.0,  0.16), (0.76, 0.48, 0.08), (0.22, 0.92, 1.00)),
    # TFC / Q3F (6)
    'Swift':        ('tfc',  'rifle',    -12.00, 57.00, (45.00, 0.0,  0.87), (0.22, 0.42, 0.30), (0.16, 0.95, 0.58)),
    'Bastion':      ('tfc',  'launcher', -13.00, 69.50, (56.50, 0.0, -0.38), (0.76, 0.36, 0.10), (1.00, 0.56, 0.12)),
    'Mender':       ('tfc',  'rifle',    -13.00, 56.00, (43.00, 0.0,  1.15), (0.72, 0.14, 0.12), (0.16, 1.00, 0.44)),
    'Anchor':       ('tfc',  'launcher', -13.00, 58.50, (45.50, 0.0,  0.14), (0.56, 0.30, 0.12), (1.00, 0.48, 0.10)),
    'Kite':         ('tfc',  'sniper',   -11.50, 46.50, (35.00, 0.0,  3.76), (0.24, 0.34, 0.42), (0.24, 0.82, 1.00)),
    'Weaver':       ('tfc',  'rifle',    -13.00, 55.00, (42.00, 0.0, -0.59), (0.58, 0.34, 0.12), (0.22, 0.85, 1.00)),
    # Expansion (10)
    'Rime':         ('exp',  'rifle',    -13.00, 59.39, (46.39, 0.0, -1.18), (0.18, 0.46, 0.68), (0.36, 0.90, 1.00)),
    'Surge':        ('exp',  'rifle',    -13.00, 60.19, (47.19, 0.0, -1.18), (0.16, 0.28, 0.62), (0.44, 0.72, 1.00)),
    'ImpactHammer': ('exp',  'melee',    -13.00, 55.00, (42.00, 0.0,  0.00), (0.76, 0.46, 0.08), (1.00, 0.62, 0.10)),
    'Minigun':      ('exp',  'heavy',    -13.00, 75.00, (62.00, 0.0, -1.00), (0.36, 0.38, 0.40), (1.00, 0.48, 0.10)),
    'Translocator': ('exp',  'pistol',    -8.00, 34.00, (26.00, 0.0,  0.50), (0.20, 0.44, 0.62), (0.18, 0.94, 1.00)),
    'Flamethrower': ('exp',  'heavy',    -13.00, 64.00, (51.00, 0.0,  0.00), (0.74, 0.26, 0.10), (1.00, 0.38, 0.06)),
    'Incendiary':   ('exp',  'launcher', -13.00, 59.00, (46.00, 0.0,  0.20), (0.78, 0.32, 0.08), (1.00, 0.42, 0.08)),
    'Tranquilizer': ('exp',  'pistol',    -8.00, 33.00, (25.00, 0.0,  1.40), (0.18, 0.46, 0.36), (0.22, 1.00, 0.56)),
    'Wrench':       ('exp',  'melee',     -6.00, 38.00, (32.00, 0.0,  0.00), (0.62, 0.38, 0.14), (0.20, 0.88, 1.00)),
    'RailPistol':   ('exp',  'pistol',    -8.00, 35.00, (27.00, 0.0,  1.20), (0.16, 0.38, 0.58), (0.14, 0.92, 1.00)),
}

assert len(TARGETS) == 35, f'Expected 35 target weapons, got {len(TARGETS)}'
assert not (set(TARGETS.keys()) & MODERN_STRIKE), 'Modern Strike weapon leaked into TARGETS!'

# ---------------------------------------------------------------------------
# Logging (works under headless blender-launcher.exe)
# ---------------------------------------------------------------------------
LOG_FILE = None


def say(msg):
    line = str(msg)
    print(line, flush=True)
    if LOG_FILE is not None:
        with open(LOG_FILE, 'a', encoding='utf-8') as f:
            f.write(line + '\n')


# ---------------------------------------------------------------------------
# Scene & Input Discovery
# ---------------------------------------------------------------------------
def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = 0.01
    bpy.context.preferences.filepaths.save_version = 0
    return scene


def load_ready_manifest():
    if READY_MANIFEST_PATH.is_file():
        try:
            return json.loads(READY_MANIFEST_PATH.read_text(encoding='utf-8'))
        except Exception as exc:
            say(f'WARN failed reading {READY_MANIFEST_PATH}: {exc}')
    return {}


def classify_texture_files(paths):
    """Map Meshy PBR textures to {'base_color', 'metallic', 'roughness', 'normal'}.

    Handles both explicit names (*BaseColor*, *Albedo*, *Metallic*, *Roughness*, *Normal*)
    and Meshy's default naming where albedo is just <stem>.png alongside
    <stem>_metallic.png, <stem>_roughness.png, <stem>_normal.png.
    """
    found = {'base_color': None, 'metallic': None, 'roughness': None, 'normal': None}
    candidates = [Path(p) for p in paths if Path(p).is_file() and Path(p).suffix.lower() in IMAGE_EXTS]
    # Prefer largest file per map type (e.g., 4K over thumbnails), deterministic tie-break by name.
    candidates.sort(key=lambda p: (p.stat().st_size, p.name.lower()), reverse=True)

    unclassified = []
    for p in candidates:
        stem = p.stem.lower()
        if any(tok in stem for tok in ('_orm', 'occlusion', '_ao', 'height', 'displace', 'bump', 'preview', 'thumb')):
            continue
        if any(tok in stem for tok in ('metallic', 'metalness', '_metal', 'spec')):
            if found['metallic'] is None:
                found['metallic'] = p
        elif any(tok in stem for tok in ('roughness', '_rough')):
            if found['roughness'] is None:
                found['roughness'] = p
        elif any(tok in stem for tok in ('normal', '_norm', '_nrm')):
            if found['normal'] is None:
                found['normal'] = p
        elif any(tok in stem for tok in ('basecolor', 'base_color', 'albedo', 'diffuse', '_color', '_col', '_bc')):
            if found['base_color'] is None:
                found['base_color'] = p
        elif not any(tok in stem for tok in ('emissive', 'emission', 'alpha', 'opacity')):
            unclassified.append(p)

    if found['base_color'] is None and unclassified:
        # Prefer an unclassified image sharing stem prefix with metallic/roughness/normal.
        ref_stem = ''
        for key in ('normal', 'roughness', 'metallic'):
            if found[key] is not None:
                ref_stem = found[key].stem.lower().rsplit('_', 1)[0]
                break
        if ref_stem:
            for p in unclassified:
                if p.stem.lower() == ref_stem or p.stem.lower().startswith(ref_stem):
                    found['base_color'] = p
                    break
        if found['base_color'] is None:
            found['base_color'] = unclassified[0]

    return {k: str(v) if v is not None else None for k, v in found.items()}


def extract_images_from_zip(zip_path, cache_dir):
    """Extract only PBR image files from a Meshy zip into out_dir/_tex_cache/<Name>/."""
    cache_dir.mkdir(parents=True, exist_ok=True)
    extracted = []
    try:
        with zipfile.ZipFile(zip_path, 'r') as zf:
            for info in zf.infolist():
                if info.is_dir():
                    continue
                suffix = Path(info.filename).suffix.lower()
                if suffix not in IMAGE_EXTS:
                    continue
                dest = cache_dir / Path(info.filename).name
                if not dest.is_file() or dest.stat().st_size != info.file_size:
                    with zf.open(info, 'r') as src, open(dest, 'wb') as dst:
                        dst.write(src.read())
                extracted.append(dest)
    except Exception as exc:
        say(f'WARN zip texture extract failed for {zip_path}: {exc}')
    return extracted


def find_weapon_source(name, out_dir):
    """Locate FBX + PBR texture maps for a weapon.

    Priority:
      (a) C:\\MA-Work\\MeshyWeapons\\Batch151\\<Name>\\*.fbx (brand-new Ultra-4K Meshy 7.5)
      (b) C:\\MA-Work\\MeshyWeapons\\Ready\\SM_<Name>.fbx (16 existing Q3A/UT99 weapons)
    Returns dict or None if no FBX is available yet.
    """
    if name in MODERN_STRIKE:
        raise ValueError(f'Refusing to touch excluded Modern Strike weapon: {name}')

    # (a) Batch151 extracted folder (highest priority)
    batch_dir = BATCH151_DIR / name
    if batch_dir.is_dir():
        fbxs = [p for p in batch_dir.rglob('*.fbx') if p.is_file()]
        if fbxs:
            # Prefer newest, breaking ties by largest size.
            fbxs.sort(key=lambda p: (p.stat().st_mtime, p.stat().st_size), reverse=True)
            fbx = fbxs[0]
            imgs = [p for p in batch_dir.rglob('*') if p.is_file() and p.suffix.lower() in IMAGE_EXTS]
            tex = classify_texture_files(imgs)
            if tex['base_color'] is None:
                # Check if textures remain inside a zip in Batch151/<Name>/
                zips = sorted(batch_dir.rglob('*.zip'), key=lambda p: p.stat().st_mtime, reverse=True)
                for zp in zips:
                    ext_imgs = extract_images_from_zip(zp, out_dir / '_tex_cache' / name)
                    if ext_imgs:
                        tex = classify_texture_files(imgs + ext_imgs)
                        break
            return {
                'fbx': fbx,
                'source_kind': 'batch151',
                'textures': tex,
            }

    # (b) Fallback to Ready/SM_<Name>.fbx
    ready_fbx = READY_DIR / f'SM_{name}.fbx'
    if ready_fbx.is_file():
        tex_dirs = [MESHY_ROOT / name, READY_DIR]
        imgs = []
        # Gather extracted images inside C:\MA-Work\MeshyWeapons\<Name>\ first
        wdir = MESHY_ROOT / name
        if wdir.is_dir():
            imgs.extend(p for p in wdir.rglob('*') if p.is_file() and p.suffix.lower() in IMAGE_EXTS)
        # Also allow matching Ready/<Name>* textures if present
        if READY_DIR.is_dir():
            nl = name.lower()
            imgs.extend(
                p for p in READY_DIR.iterdir()
                if p.is_file() and p.suffix.lower() in IMAGE_EXTS and nl in p.stem.lower()
            )
        tex = classify_texture_files(imgs)
        # If no extracted textures found on disk, unpack images only from newest zip in <Name>/
        if (tex['base_color'] is None or tex['normal'] is None) and wdir.is_dir():
            zips = sorted(wdir.rglob('*.zip'), key=lambda p: p.stat().st_mtime, reverse=True)
            if zips:
                ext_imgs = extract_images_from_zip(zips[0], out_dir / '_tex_cache' / name)
                if ext_imgs:
                    tex = classify_texture_files(imgs + ext_imgs)
        return {
            'fbx': ready_fbx,
            'source_kind': 'ready',
            'textures': tex,
        }

    return None


# ---------------------------------------------------------------------------
# Import, Decimation, UV0 Hygiene & Orientation
# ---------------------------------------------------------------------------
def import_fbx_as_single_mesh(fbx_path, obj_name):
    """Import an FBX cleanly, join multiple mesh sub-objects if needed, return (obj, embedded_tex)."""
    existing_objs = set(bpy.data.objects)
    existing_imgs = set(bpy.data.images)
    bpy.ops.import_scene.fbx(
        filepath=str(fbx_path),
        use_manual_orientation=False,
        global_scale=1.0,
        bake_space_transform=False,
        use_custom_normals=True,
        use_anim=False,
    )
    new_objs = [o for o in bpy.data.objects if o not in existing_objs]
    meshes = [o for o in new_objs if o.type == 'MESH' and len(o.data.vertices) > 0]
    for o in new_objs:
        if o.type != 'MESH' or len(o.data.vertices) == 0:
            bpy.data.objects.remove(o, do_unlink=True)
    if not meshes:
        raise RuntimeError(f'No mesh geometry imported from {fbx_path}')

    # Capture any images embedded inside the FBX itself as fallback texture source.
    embedded_imgs = [img for img in bpy.data.images if img not in existing_imgs]

    bpy.ops.object.select_all(action='DESELECT')
    for o in meshes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    if len(meshes) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = obj_name
    obj.data.name = obj_name

    # Bake object transform directly into vertices so world == local cm space.
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    return obj, embedded_imgs


def ensure_uv0_and_decimate(obj, max_tris=42000, target_tris=40000):
    """Rename primary UV layer to UV0 (preserving UV0) and gently decimate if > 42k tris."""
    mesh = obj.data
    if len(mesh.uv_layers) > 0:
        uv0 = mesh.uv_layers[0]
        uv0.name = 'UV0'
        mesh.uv_layers.active = uv0
        uv0.active_render = True
        # Remove extra redundant UV layers so join() keeps a clean single UV0 channel.
        while len(mesh.uv_layers) > 1:
            mesh.uv_layers.remove(mesh.uv_layers[-1])
    else:
        uv0 = mesh.uv_layers.new(name='UV0')
        mesh.uv_layers.active = uv0
        uv0.active_render = True
        for poly in mesh.polygons:
            ax = max(range(3), key=lambda k: abs(poly.normal[k]))
            for li in poly.loop_indices:
                co = mesh.vertices[mesh.loops[li].vertex_index].co
                uv0.data[li].uv = (co[1 if ax == 0 else 0] / 55.0, co[1 if ax == 2 else 2] / 55.0)

    # Count triangles cleanly without altering quads yet
    tri_count = sum(max(1, len(p.vertices) - 2) for p in mesh.polygons)
    if tri_count > max_tris:
        ratio = max(0.008, min(0.99, float(target_tris) / float(tri_count)))
        mod = obj.modifiers.new(name='GentleDecimate', type='DECIMATE')
        mod.decimate_type = 'COLLAPSE'
        mod.ratio = ratio
        mod.use_collapse_triangulate = True
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.modifier_apply(modifier=mod.name)
        tri_count = sum(max(1, len(p.vertices) - 2) for p in obj.data.polygons)
        say(f'  DECIMATE {obj.name}: ratio={ratio:.3f} -> tris={tri_count}')
    return tri_count


def mesh_bounds(obj):
    xs = [v.co.x for v in obj.data.vertices]
    ys = [v.co.y for v in obj.data.vertices]
    zs = [v.co.z for v in obj.data.vertices]
    return (min(xs), max(xs)), (min(ys), max(ys)), (min(zs), max(zs))


def apply_matrix_to_verts(obj, mat4):
    obj.data.transform(mat4)
    obj.data.update()


def _rear_score(verts, x_lo, x_hi):
    """Heuristic score > 0 means +X end looks like rear receiver/grip (needs 180 Z flip)."""
    span = max(1e-4, x_hi - x_lo)
    zs = [v.z for v in verts]
    ys = [v.y for v in verts]
    z_min, z_max = min(zs), max(zs)
    z_span = max(1e-4, z_max - z_min)
    z_mid_all = sum(zs) / len(zs)

    lo_band = [v for v in verts if v.x <= x_lo + span * 0.34]
    hi_band = [v for v in verts if v.x >= x_hi - span * 0.34]
    if not lo_band or not hi_band:
        return 0.0

    def band_stats(pts):
        bz = [p.z for p in pts]
        by = [p.y for p in pts]
        return (
            max(bz) - min(bz),
            max(by) - min(by),
            sum(bz) / len(bz),
            len(pts),
        )

    lo_zs, lo_ys, lo_zc, lo_n = band_stats(lo_band)
    hi_zs, hi_ys, hi_zc, hi_n = band_stats(hi_band)

    # Bottom 14% vertices strongly indicate where the pistol grip / magazine hangs down.
    z_thresh = z_min + z_span * 0.14
    bot = [v for v in verts if v.z <= z_thresh]
    bot_x_norm = ((sum(v.x for v in bot) / len(bot)) - (x_lo + x_hi) * 0.5) / (span * 0.5) if bot else 0.0

    # Combine normalized indicators: lower Z centroid, taller Z span, grip-bottom location, mass.
    score = 0.0
    score += 1.40 * bot_x_norm
    score += 0.90 * ((hi_zs - lo_zs) / z_span)
    score += 0.65 * ((lo_zc - hi_zc) / z_span)
    score += 0.35 * ((hi_n - lo_n) / max(1, hi_n + lo_n))
    score += 0.20 * ((hi_ys - lo_ys) / max(1e-4, max(ys) - min(ys)))
    return score


def normalize_ready_transform(obj, name, ready_info):
    """Preserve exact Ready\\SM_<Name>.fbx cm transform; guard only against 100x unit mismatch."""
    (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
    cur_len = max(1e-5, x1 - x0)
    expected_len = ready_info.get('size_cm', [TARGETS[name][3]])[0] if ready_info else TARGETS[name][3]
    ratio = expected_len / cur_len
    if abs(ratio - 1.0) > 0.10:
        # Handle clean metric/cm conversion factors if Blender importer scaled by 0.01 or 100.
        if 80.0 < ratio < 125.0:
            apply_matrix_to_verts(obj, Matrix.Scale(100.0, 4))
            say(f'  SCALE_FIX {name}: Ready FBX imported at m scale -> x100 to cm')
        elif 0.008 < ratio < 0.0125:
            apply_matrix_to_verts(obj, Matrix.Scale(0.01, 4))
            say(f'  SCALE_FIX {name}: Ready FBX imported at 100x scale -> x0.01 to cm')
        else:
            apply_matrix_to_verts(obj, Matrix.Scale(ratio, 4))
            say(f'  SCALE_FIX {name}: Ready FBX len {cur_len:.2f} -> {expected_len:.2f} (x{ratio:.4f})')


def orient_and_scale_batch151(obj, name):
    """Auto-orient a new Meshy Batch151 weapon to +X forward, +Z up, cm scale, ModArena pivot."""
    _, kind, rear_x, target_len, muzzle_cm, _, _ = TARGETS[name]

    # Step 1: align longest axis to X
    (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
    dx, dy, dz = x1 - x0, y1 - y0, z1 - z0
    if dz > max(dx, dy) * 1.12:
        apply_matrix_to_verts(obj, Matrix.Rotation(radians(90.0), 4, 'Y'))
        (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
        dx, dy, dz = x1 - x0, y1 - y0, z1 - z0
    if dy > dx * 1.02:
        apply_matrix_to_verts(obj, Matrix.Rotation(radians(90.0), 4, 'Z'))
        (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
        dx, dy, dz = x1 - x0, y1 - y0, z1 - z0

    # Step 2: ensure upright (+Z taller than Y thickness for non-wide weapons)
    if dy > dz * 1.25 and kind != 'heavy':
        apply_matrix_to_verts(obj, Matrix.Rotation(radians(90.0), 4, 'X'))
        (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
        dx, dy, dz = x1 - x0, y1 - y0, z1 - z0

    # Step 3: apply optional explicit axis overrides before muzzle direction check
    if name in ROT_X:
        apply_matrix_to_verts(obj, Matrix.Rotation(radians(ROT_X[name]), 4, 'X'))
    if name in ROT_Z:
        apply_matrix_to_verts(obj, Matrix.Rotation(radians(ROT_Z[name]), 4, 'Z'))

    # Step 4: flip 180 deg around Z if +X looks clearly like the thicker/lower rear grip
    (x0, x1), _, _ = mesh_bounds(obj)
    score = _rear_score([v.co for v in obj.data.vertices], x0, x1)
    did_flip = False
    if score > 0.18:
        apply_matrix_to_verts(obj, Matrix.Rotation(pi, 4, 'Z'))
        did_flip = True
    if name in FLIP_X:
        apply_matrix_to_verts(obj, Matrix.Rotation(pi, 4, 'Z'))
        did_flip = not did_flip

    # Step 5: uniform scale to target length (cm)
    (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
    cur_len = max(1e-5, x1 - x0)
    scale = (target_len / cur_len) * SCALE_OVERRIDE.get(name, 1.0)
    apply_matrix_to_verts(obj, Matrix.Scale(scale, 4))

    # Step 6: shift pivot so x_min == rear_x, y_mid == 0, front barrel center ~ muzzle_cm[2]
    (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
    shift_x = rear_x - x0
    shift_y = -0.5 * (y0 + y1)

    front_slice = [v.co.z for v in obj.data.vertices if v.co.x >= x1 - target_len * 0.08]
    if front_slice:
        front_z = 0.5 * (min(front_slice) + max(front_slice))
    else:
        front_z = 0.5 * (z0 + z1)
    shift_z = muzzle_cm[2] - front_z
    # Keep pistols/rifles grounded safely around grip height even on unusual silhouettes
    new_z_min = z0 + shift_z
    if new_z_min > -6.0 and kind != 'melee':
        shift_z -= (new_z_min + 10.5)
    elif new_z_min < -21.0:
        shift_z += (-18.0 - new_z_min)

    apply_matrix_to_verts(obj, Matrix.Translation((shift_x, shift_y, shift_z)))
    say(f'  ORIENT_151 {name}: rear_score={score:+.2f} flipped={did_flip} scale={scale:.4f}')


# ---------------------------------------------------------------------------
# Fast BVH Construction & Surface-Snapping Queries (Exact cm Space)
# ---------------------------------------------------------------------------
def build_bvh_from_obj(obj):
    verts = [v.co.copy() for v in obj.data.vertices]
    polys = []
    for p in obj.data.polygons:
        vs = p.vertices
        for i in range(1, len(vs) - 1):
            polys.append((vs[0], vs[i], vs[i + 1]))
    return BVHTree.FromPolygons(verts, polys, all_triangles=True)


def raycast_hit(bvh, origin, direction, max_dist=120.0):
    d = Vector(direction).normalized()
    loc, normal, idx, dist = bvh.ray_cast(Vector(origin), d, max_dist)
    if loc is None:
        return None
    return (loc, normal, idx, dist)


def probe_flank_patch(bvh, x, z, side=-1, x_half=1.6, z_half=0.7, y_bound=20.0):
    """Cast 5 inward rays along Y on flank `side` (-1 = -Y 1P side, +1 = +Y).

    Returns (hit_y, avg_normal_y, hit_z, hit_count) picking a solid outermost flank hit,
    or None if no rays hit the mesh.
    """
    oy = side * (y_bound + 24.0)
    dy = -side
    hits = []
    for dx in (-x_half, 0.0, x_half):
        for dz in (0.0, z_half, -z_half):
            if dx != 0.0 and dz != 0.0:
                continue
            h = raycast_hit(bvh, (x + dx, oy, z + dz), (0.0, dy, 0.0), max_dist=2.0 * (y_bound + 28.0))
            if h is not None:
                loc, nrm, _, _ = h
                hits.append((loc, nrm))
    if not hits:
        return None
    # Use outermost hit along `side` so bezels never bury completely inside curved ribs,
    # while mounting feet extend deeply inward to prevent any gaps!
    if side < 0:
        best_loc, best_nrm = min(hits, key=lambda hn: hn[0].y)
    else:
        best_loc, best_nrm = max(hits, key=lambda hn: hn[0].y)
    return (best_loc.y, best_nrm.y, best_loc.z, len(hits))


def scan_best_flank_z(bvh, x, z_lo, z_hi, side=-1, y_bound=20.0, steps=11):
    """Sweep Z at station X to find the widest, most solid flank zone for mounting."""
    best = None
    best_score = -1e9
    for i in range(steps):
        t = i / max(1, steps - 1)
        z = z_lo + (z_hi - z_lo) * t
        hit = probe_flank_patch(bvh, x, z, side=side, x_half=1.4, z_half=0.55, y_bound=y_bound)
        if hit is None:
            continue
        hy, ny, _, count = hit
        if count < 2:
            continue
        flatness = abs(ny)
        width = abs(hy)
        score = width * 0.45 + flatness * 1.4 + count * 0.30
        if score > best_score:
            best_score = score
            best = (hy, ny, z, count)
    return best


def probe_top_surface(bvh, x, z_max, half_x=2.2, half_y=0.75):
    """Probe top spine along -Z over a small footprint; returns (hit_z, min_hit_z, nrm_z) or None."""
    hits = []
    oz = z_max + 24.0
    for dx in (-half_x, 0.0, half_x):
        for dy in (-half_y, 0.0, half_y):
            h = raycast_hit(bvh, (x + dx, dy, oz), (0.0, 0.0, -1.0), max_dist=80.0)
            if h is not None and h[1].z > 0.20:
                hits.append(h)
    if not hits:
        return None
    zs = sorted(h[0].z for h in hits)
    nrms = [h[1].z for h in hits]
    # Center-biased median top + lowest edge z so riser skirt bridges down past curvature!
    med_z = zs[len(zs) // 2]
    low_z = zs[0]
    return (med_z, low_z, sum(nrms) / len(nrms))


def probe_muzzle_slices(obj, x_max, slice_depth=3.0, y_filter=None):
    """Measure real barrel cross-section center (y, z) and radius at the weapon muzzle tip."""
    pts = [
        v.co for v in obj.data.vertices
        if v.co.x >= x_max - slice_depth
        and (y_filter is None or y_filter(v.co.y))
    ]
    if len(pts) < 6:
        pts = [
            v.co for v in obj.data.vertices
            if v.co.x >= x_max - slice_depth * 2.4
            and (y_filter is None or y_filter(v.co.y))
        ]
    if not pts:
        return None
    ys = [p.y for p in pts]
    zs = [p.z for p in pts]
    cy = 0.5 * (min(ys) + max(ys))
    cz = 0.5 * (min(zs) + max(zs))
    ry = 0.5 * (max(ys) - min(ys))
    rz = 0.5 * (max(zs) - min(zs))
    # Geometric mean resists thin top sights / rails pulling radius way up.
    r = max(0.75, min(5.4, min(ry, rz) * 0.92 + 0.08 * max(ry, rz)))
    return (cy, cz, r, ry, rz)


def slice_z_bounds(obj, x_center, half_w=4.5):
    pts = [v.co.z for v in obj.data.vertices if abs(v.co.x - x_center) <= half_w]
    if not pts:
        return (-4.0, 4.0)
    return (min(pts), max(pts))


# ---------------------------------------------------------------------------
# Fast Beveled Hard-Surface Kitbash Geometry Builder
# ---------------------------------------------------------------------------
class Builder:
    def __init__(self):
        self.verts = []
        self.faces = []
        self.mats = []
        self.smooth = []

    def _add_bm(self, bm, mat_idx, bevel=0.0, segs=1, xform=None, smooth=False):
        if bevel > 0.0:
            edges = [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0.0) > 0.24]
            if edges:
                try:
                    bmesh.ops.bevel(
                        bm, geom=edges, offset=bevel, offset_type='OFFSET',
                        segments=segs, profile=0.5, affect='EDGES', clamp_overlap=True,
                    )
                except Exception:
                    pass
        bmesh.ops.triangulate(bm, faces=bm.faces[:])
        if xform is not None:
            bmesh.ops.transform(bm, matrix=xform, verts=bm.verts[:])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        base = len(self.verts)
        for v in bm.verts:
            self.verts.append((float(v.co.x), float(v.co.y), float(v.co.z)))
        for f in bm.faces:
            if f.calc_area() > 1e-7:
                self.faces.append(tuple(base + v.index for v in f.verts))
                self.mats.append(mat_idx)
                self.smooth.append(bool(smooth))
        bm.free()

    def box(self, cx, cy, cz, sx, sy, sz, mat, bevel=0.08, segs=1, rx=0.0, ry=0.0, rz=0.0, smooth=False):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        bmesh.ops.scale(bm, vec=(max(0.04, sx), max(0.04, sy), max(0.04, sz)), verts=bm.verts)
        b = min(bevel, min(sx, sy, sz) * 0.28)
        rot = Matrix.Rotation(rz, 4, 'Z') @ Matrix.Rotation(ry, 4, 'Y') @ Matrix.Rotation(rx, 4, 'X')
        xf = Matrix.Translation((cx, cy, cz)) @ rot
        self._add_bm(bm, mat, bevel=b, segs=segs, xform=xf, smooth=smooth)

    def box_xf(self, xf, sx, sy, sz, mat, bevel=0.06, segs=1, smooth=False):
        """Add a beveled box in an arbitrary local 4x4 transform frame."""
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        bmesh.ops.scale(bm, vec=(max(0.04, sx), max(0.04, sy), max(0.04, sz)), verts=bm.verts)
        b = min(bevel, min(sx, sy, sz) * 0.28)
        self._add_bm(bm, mat, bevel=b, segs=segs, xform=xf, smooth=smooth)

    def cyl(self, cx, cy, cz, length, r1, r2=None, mat=BS, segs=18, axis='X', bevel=0.04,
            rx=0.0, ry=0.0, rz=0.0, smooth=True):
        if r2 is None:
            r2 = r1
        bm = bmesh.new()
        bmesh.ops.create_cone(
            bm, cap_ends=True, cap_tris=False, segments=segs,
            radius1=max(0.03, r1), radius2=max(0.03, r2), depth=max(0.04, length),
        )
        if axis == 'X':
            orient = Matrix.Rotation(pi * 0.5, 4, 'Y')
        elif axis == 'Y':
            orient = Matrix.Rotation(-pi * 0.5, 4, 'X')
        else:
            orient = Matrix.Identity(4)
        rot = Matrix.Rotation(rz, 4, 'Z') @ Matrix.Rotation(ry, 4, 'Y') @ Matrix.Rotation(rx, 4, 'X')
        xf = Matrix.Translation((cx, cy, cz)) @ rot @ orient
        b = min(bevel, min(r1, r2, length) * 0.22)
        self._add_bm(bm, mat, bevel=b, segs=1, xform=xf, smooth=smooth)

    def cyl_xf(self, xf, length, r1, r2=None, mat=BC, segs=14, axis='Y', bevel=0.02, smooth=True):
        if r2 is None:
            r2 = r1
        bm = bmesh.new()
        bmesh.ops.create_cone(
            bm, cap_ends=True, cap_tris=False, segments=segs,
            radius1=max(0.03, r1), radius2=max(0.03, r2), depth=max(0.04, length),
        )
        if axis == 'X':
            orient = Matrix.Rotation(pi * 0.5, 4, 'Y')
        elif axis == 'Y':
            orient = Matrix.Rotation(-pi * 0.5, 4, 'X')
        else:
            orient = Matrix.Identity(4)
        b = min(bevel, min(r1, r2, length) * 0.22)
        self._add_bm(bm, mat, bevel=b, segs=1, xform=xf @ orient, smooth=smooth)

    def tube_hollow(self, cx, cy, cz, length, r_outer, r_inner, mat=BA, segs=24, axis='X',
                    r_outer_front=None, smooth=True):
        """Hollow bored muzzle crown or inner glowing plasma sleeve (optional flared front lip)."""
        if r_outer_front is None:
            r_outer_front = r_outer
        r_in = max(0.05, min(r_inner, min(r_outer, r_outer_front) * 0.90))
        half = length * 0.5
        bm = bmesh.new()
        o0, o1, i0, i1 = [], [], [], []
        for k in range(segs):
            a = tau * k / segs
            ca, sa = cos(a), sin(a)
            o0.append(bm.verts.new((ca * r_outer, sa * r_outer, -half)))
            o1.append(bm.verts.new((ca * r_outer_front, sa * r_outer_front, half)))
            i0.append(bm.verts.new((ca * r_in, sa * r_in, -half)))
            i1.append(bm.verts.new((ca * r_in, sa * r_in, half)))
        for k in range(segs):
            nk = (k + 1) % segs
            bm.faces.new((o0[k], o0[nk], o1[nk], o1[k]))
            bm.faces.new((i0[nk], i0[k], i1[k], i1[nk]))
            bm.faces.new((o1[k], o1[nk], i1[nk], i1[k]))
            bm.faces.new((i0[k], i0[nk], o0[nk], o0[k]))
        if axis == 'X':
            orient = Matrix.Rotation(pi * 0.5, 4, 'Y')
        elif axis == 'Y':
            orient = Matrix.Rotation(-pi * 0.5, 4, 'X')
        else:
            orient = Matrix.Identity(4)
        self._add_bm(bm, mat, bevel=0.0, xform=Matrix.Translation((cx, cy, cz)) @ orient, smooth=smooth)

    def rod_between(self, p0, p1, radius, mat=IO, segs=12, smooth=True):
        a = Vector(p0)
        b = Vector(p1)
        d = b - a
        ln = d.length
        if ln < 0.05:
            return
        mid = (a + b) * 0.5
        q = Vector((0.0, 0.0, 1.0)).rotation_difference(d.normalized())
        bm = bmesh.new()
        bmesh.ops.create_cone(
            bm, cap_ends=True, cap_tris=False, segments=segs,
            radius1=radius, radius2=radius, depth=ln,
        )
        self._add_bm(bm, mat, bevel=0.0, xform=Matrix.Translation(mid) @ q.to_matrix().to_4x4(), smooth=smooth)

    def domed_led(self, xf, radius, mat_led, side=-1):
        """Micro BrassCopper circular bezel + seated domed glowing LED diode facing `side` along local Y."""
        # Deeply embedded rear bezel stem + protruding knurled lip
        self.cyl_xf(xf @ Matrix.Translation((0.0, -side * 0.14, 0.0)), 0.42, radius * 1.38, radius * 1.38, BC, segs=12, axis='Y', bevel=0.02)
        self.cyl_xf(xf @ Matrix.Translation((0.0, side * 0.06, 0.0)), 0.22, radius * 1.32, radius * 1.15, BA, segs=12, axis='Y', bevel=0.015)
        # Domed glowing diode capsule
        bm = bmesh.new()
        bmesh.ops.create_uvsphere(bm, u_segments=12, v_segments=6, radius=radius * 0.94)
        bmesh.ops.scale(bm, vec=(1.0, 0.72, 1.0), verts=bm.verts)
        self._add_bm(bm, mat_led, bevel=0.0, xform=xf @ Matrix.Translation((0.0, side * 0.12, 0.0)), smooth=True)


# ---------------------------------------------------------------------------
# Hard-Surface Surface-Snapped Attachment Builders (ZERO Floating Parts!)
# ---------------------------------------------------------------------------
def add_q3a_thermal_plate(b, obj, bvh, name):
    """Q3A gothic-industrial riveted BluedSteel/BrassCopper reinforcement plate + single recessed thermal core diode."""
    if name not in Q3A_FAMILY:
        return False
    _, _, _, length, _, _, _ = TARGETS[name]
    (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
    y_bound = max(abs(y0), abs(y1))
    x_probe = x0 + length * 0.27
    z_lo_s, z_hi_s = slice_z_bounds(obj, x_probe, half_w=4.5)
    hit = scan_best_flank_z(bvh, x_probe, z_lo_s + (z_hi_s - z_lo_s) * 0.42, z_hi_s - (z_hi_s - z_lo_s) * 0.14, side=-1, y_bound=y_bound, steps=11)
    if hit is None:
        return False
    hy, _, hz, _ = hit
    xf = Matrix.Translation((x_probe, hy - 0.14, hz))
    # Heavy riveted armor plate buried cleanly inside receiver
    b.box_xf(xf @ Matrix.Translation((0.0, 0.46, 0.0)), 4.6, 1.05, 1.9, BS, bevel=0.09)
    # Recessed brass collar + glowing thermal diode eye
    b.cyl_xf(xf @ Matrix.Translation((-0.9, -0.06, 0.0)), 0.42, 0.62, 0.56, BC, segs=12, axis='Y', bevel=0.03)
    b.cyl_xf(xf @ Matrix.Translation((-0.9, -0.18, 0.0)), 0.22, 0.34, 0.34, IO if name in ('Arc', 'Eclipse', 'Nova') else LA, segs=12, axis='Y', bevel=0.02)
    # Vertical brutalist armor ribs on forward edge
    for k in range(3):
        b.box_xf(xf @ Matrix.Translation((0.45 + k * 0.62, -0.08, 0.0)), 0.28, 0.28, 1.42, BA, bevel=0.03)
    for sx in (-2.0, 2.0):
        for sz in (-0.72, 0.72):
            b.cyl_xf(xf @ Matrix.Translation((sx, -0.10, sz)), 0.22, 0.14, 0.11, BC, segs=8, axis='Y', bevel=0.01)
    return True


def add_ut99_heat_strip(b, obj, bvh, name):
    """UT99 Liandri heavy hazard shroud with recessed amber/ion thermal vent strip & bolted brass frame."""
    if name not in UT99_FAMILY:
        return False
    _, _, _, length, _, _, _ = TARGETS[name]
    (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
    y_bound = max(abs(y0), abs(y1))
    is_compact = name in COMPACT_WEAPONS
    sc = 0.68 if is_compact else 1.00
    x_probe = x0 + length * 0.30
    z_lo_s, z_hi_s = slice_z_bounds(obj, x_probe, half_w=4.5)
    hit = scan_best_flank_z(bvh, x_probe, z_lo_s + (z_hi_s - z_lo_s) * 0.40, z_hi_s - (z_hi_s - z_lo_s) * 0.16, side=-1, y_bound=y_bound, steps=11)
    if hit is None:
        return False
    hy, _, hz, _ = hit
    xf = Matrix.Translation((x_probe, hy - 0.18 * sc, hz))
    sh_w, sh_h = 6.2 * sc, 1.65 * sc
    # Bolted BluedSteel hazard recess + top/bottom BrassCopper guard bars
    b.box_xf(xf @ Matrix.Translation((0.0, 0.44 * sc, 0.0)), sh_w, 1.02 * sc, sh_h, BS, bevel=0.08 * sc)
    b.box_xf(xf @ Matrix.Translation((0.0, -0.06 * sc,  sh_h * 0.42)), sh_w * 0.96, 0.34 * sc, 0.28 * sc, BC, bevel=0.03 * sc)
    b.box_xf(xf @ Matrix.Translation((0.0, -0.06 * sc, -sh_h * 0.42)), sh_w * 0.96, 0.34 * sc, 0.28 * sc, BC, bevel=0.03 * sc)
    # Recessed horizontal glowing heat-vent slits (amber core + outer Ion slit for crisp family ID)
    for k in range(3):
        lx = (-1.65 + k * 1.65) * sc
        b.box_xf(xf @ Matrix.Translation((lx, -0.02 * sc, 0.0)), 1.25 * sc, 0.18 * sc, 0.42 * sc, LA if k < 2 else IO, bevel=0.02 * sc)
        b.box_xf(xf @ Matrix.Translation((lx + 0.82 * sc, -0.08 * sc, 0.0)), 0.22 * sc, 0.26 * sc, sh_h * 0.66, BA, bevel=0.02 * sc) if k < 2 else None
    return True


def add_tfc_pressure_collar(b, obj, bvh, name):
    """TFC rugged retro-industrial BrassCopper pressure flange, iron guard & tiny recessed pilot Ion pip."""
    if name not in TFC_FAMILY:
        return False
    _, _, _, length, _, _, _ = TARGETS[name]
    (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
    y_bound = max(abs(y0), abs(y1))
    is_compact = name in COMPACT_WEAPONS
    sc = 0.64 if is_compact else 0.96
    x_probe = x0 + length * (0.48 if name in MELEE_WEAPONS else 0.34)
    z_lo_s, z_hi_s = slice_z_bounds(obj, x_probe, half_w=4.0)
    hit = scan_best_flank_z(bvh, x_probe, z_lo_s + (z_hi_s - z_lo_s) * 0.38, z_hi_s - (z_hi_s - z_lo_s) * 0.16, side=-1, y_bound=y_bound, steps=11)
    if hit is None:
        return False
    hy, _, hz, _ = hit
    xf = Matrix.Translation((x_probe, hy - 0.14 * sc, hz))
    # Machined BrassCopper pressure-valve collar & hex flange nut
    b.cyl_xf(xf @ Matrix.Translation((0.0, 0.38 * sc, 0.0)), 0.88 * sc, 0.72 * sc, 0.72 * sc, BC, segs=6, axis='Y', bevel=0.04 * sc)
    b.cyl_xf(xf @ Matrix.Translation((0.0, -0.06 * sc, 0.0)), 0.30 * sc, 0.48 * sc, 0.48 * sc, BA, segs=12, axis='Y', bevel=0.02 * sc)
    # Recessed pilot / thermal Ion pip inside the valve center (subtle, zero neon strips!)
    b.cyl_xf(xf @ Matrix.Translation((0.0, -0.14 * sc, 0.0)), 0.16 * sc, 0.22 * sc, 0.22 * sc, IO, segs=10, axis='Y', bevel=0.01 * sc)
    # Heavy bolted steel bracket plate (only on non-melee rifles/launchers)
    if name not in MELEE_WEAPONS and not is_compact:
        b.box_xf(xf @ Matrix.Translation((1.75 * sc, 0.40 * sc, 0.0)), 2.2 * sc, 0.90 * sc, 1.35 * sc, BS, bevel=0.06 * sc)
        b.cyl_xf(xf @ Matrix.Translation((1.75 * sc, -0.05 * sc, 0.0)), 0.26 * sc, 0.32 * sc, 0.32 * sc, BC, segs=8, axis='Y', bevel=0.02 * sc)
    return True


def add_charge_gauge(b, obj, bvh, name):
    """Rear-facing 5-bar glowing charge/ammo LED gauge on the -Y 1P receiver flank (Railguns & RailPistol ONLY)."""
    if name not in GAUGE_5BAR_WEAPONS:
        return False
    _, kind, rear_x, length, muzzle_cm, _, _ = TARGETS[name]
    (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
    y_bound = max(abs(y0), abs(y1))
    is_compact = name in COMPACT_WEAPONS

    # Station behind mid-receiver so it's prominently visible in 1P and clear of side conduits.
    x_probe = x0 + length * (0.24 if is_compact else 0.25)
    z_lo_s, z_hi_s = slice_z_bounds(obj, x_probe, half_w=4.5)
    # Bias upper receiver (away from lower grip!)
    z_scan_lo = z_lo_s + (z_hi_s - z_lo_s) * 0.42
    z_scan_hi = z_hi_s - (z_hi_s - z_lo_s) * 0.12
    hit = scan_best_flank_z(bvh, x_probe, z_scan_lo, z_scan_hi, side=-1, y_bound=y_bound, steps=11)
    if hit is None:
        hit = scan_best_flank_z(bvh, x0 + length * 0.38, z_lo_s + 2.0, z_hi_s - 1.0, side=-1, y_bound=y_bound, steps=11)
        x_probe = x0 + length * 0.38
    if hit is None:
        return False

    hy, _, hz, _ = hit
    sc = 0.68 if is_compact else 1.00
    bezel_w = 5.6 * sc
    bezel_h = 2.05 * sc
    # Embed mounting block 0.90 cm deep INSIDE mesh surface; face protrudes ~0.46 cm cleanly!
    embed_depth = 1.05 * sc
    out_depth = 0.46 * sc
    # Subtle rear-up tilt so bars read effortlessly in 1P while buried deep on curved receivers.
    base_y = hy - out_depth * 0.45
    rot = Matrix.Rotation(radians(-10.0), 4, 'Z') @ Matrix.Rotation(radians(8.0), 4, 'X')
    xf = Matrix.Translation((x_probe, base_y, hz)) @ rot

    # Deep solid embedded BluedSteel backing foot + recessed screen slot
    b.box_xf(xf @ Matrix.Translation((0.0, embed_depth * 0.48, 0.0)), bezel_w * 0.96, embed_depth + out_depth * 0.55, bezel_h * 0.92, BS, bevel=0.08 * sc)
    # Chamfered BrushedAlloy outer bezel frame (4 mitered lips framing recessed glowing bars)
    rim = 0.28 * sc
    frame_y = -out_depth * 0.42
    b.box_xf(xf @ Matrix.Translation((0.0, frame_y,  bezel_h * 0.5 - rim * 0.5)), bezel_w, 0.48 * sc, rim, BA, bevel=0.05 * sc)
    b.box_xf(xf @ Matrix.Translation((0.0, frame_y, -bezel_h * 0.5 + rim * 0.5)), bezel_w, 0.48 * sc, rim, BA, bevel=0.05 * sc)
    b.box_xf(xf @ Matrix.Translation((-bezel_w * 0.5 + rim * 0.5, frame_y, 0.0)), rim, 0.48 * sc, bezel_h, BA, bevel=0.05 * sc)
    b.box_xf(xf @ Matrix.Translation(( bezel_w * 0.5 - rim * 0.5, frame_y, 0.0)), rim, 0.48 * sc, bezel_h, BA, bevel=0.05 * sc)
    # Recessed dark backing plate
    b.box_xf(xf @ Matrix.Translation((0.0, frame_y + 0.14 * sc, 0.0)), bezel_w - rim * 1.6, 0.24 * sc, bezel_h - rim * 1.6, RG, bevel=0.02 * sc)
    # 5 crisp glowing slanted charge bars (4 Ion + 1 top peak LEDAmber!)
    n_bars = 5
    inner_w = bezel_w - rim * 2.5
    bar_pitch = inner_w / n_bars
    bar_w = bar_pitch * 0.72
    bar_h = bezel_h - rim * 2.6
    bar_rot = Matrix.Rotation(radians(-14.0), 4, 'Y')
    for i in range(n_bars):
        bx = -inner_w * 0.5 + (i + 0.5) * bar_pitch
        bmat = LA if i == 4 else IO
        b.box_xf(xf @ Matrix.Translation((bx, frame_y - 0.06 * sc, 0.0)) @ bar_rot, bar_w, 0.22 * sc, bar_h, bmat, bevel=0.02 * sc)
    # Tiny BrassCopper corner rivets pinning the bezel
    for sx in (-1.0, 1.0):
        for sz in (-1.0, 1.0):
            b.cyl_xf(
                xf @ Matrix.Translation((sx * (bezel_w * 0.5 - 0.16 * sc), frame_y - 0.18 * sc, sz * (bezel_h * 0.5 - 0.16 * sc))),
                0.22 * sc, 0.12 * sc, 0.10 * sc, BC, segs=8, axis='Y', bevel=0.01 * sc,
            )
    return True


def add_diagnostic_leds(b, obj, bvh, name):
    """Micro diagnostic LED cluster (LEDGreen + LEDAmber in BrassCopper bezels + heat-sink ribs)."""
    if name not in DIAG_LED_WEAPONS:
        return False
    _, kind, _, length, _, _, _ = TARGETS[name]
    (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
    y_bound = max(abs(y0), abs(y1))
    is_compact = name in COMPACT_WEAPONS
    is_melee = name in MELEE_WEAPONS
    sc = 0.65 if is_compact else 1.00

    # Place slightly forward of the charge gauge on -Y (plus mirror on +Y for rifles/heavies)
    sides = (-1,) if (is_compact or is_melee) else (-1, 1)
    placed_any = False
    for side in sides:
        x_frac = 0.38 if not is_melee else 0.62
        if side == 1:
            x_frac = 0.32
        x_probe = x0 + length * x_frac
        z_lo_s, z_hi_s = slice_z_bounds(obj, x_probe, half_w=3.5)
        z_lo = z_lo_s + (z_hi_s - z_lo_s) * (0.35 if is_melee else 0.40)
        z_hi = z_hi_s - (z_hi_s - z_lo_s) * 0.18
        hit = scan_best_flank_z(bvh, x_probe, z_lo, z_hi, side=side, y_bound=y_bound, steps=9)
        if hit is None:
            continue
        hy, _, hz, _ = hit
        xf = Matrix.Translation((x_probe, hy + side * 0.18 * sc, hz))
        plate_w = (2.6 if is_melee else 4.0) * sc
        plate_h = (1.3 if is_melee else 1.55) * sc
        # Solid embedded plate (extends 0.85 cm into receiver!)
        b.box_xf(xf @ Matrix.Translation((0.0, -side * 0.44 * sc, 0.0)), plate_w, 0.96 * sc, plate_h, BS, bevel=0.06 * sc)
        # Micro vertical heat-sink ribs on the forward edge (non-melee)
        if not is_melee:
            for k in range(3):
                rx = (0.55 + k * 0.42) * sc
                b.box_xf(xf @ Matrix.Translation((rx, side * 0.10 * sc, 0.0)), 0.18 * sc, 0.32 * sc, plate_h * 0.78, BA, bevel=0.02 * sc)
            # 3 diagnostic diodes: Green (power), Green (link), Amber (thermal)
            b.domed_led(xf @ Matrix.Translation((-1.25 * sc, side * 0.12 * sc,  0.22 * sc)), 0.24 * sc, LG, side=side)
            b.domed_led(xf @ Matrix.Translation((-0.55 * sc, side * 0.12 * sc,  0.22 * sc)), 0.24 * sc, LG, side=side)
            b.domed_led(xf @ Matrix.Translation((-0.90 * sc, side * 0.12 * sc, -0.28 * sc)), 0.24 * sc, LA, side=side)
        else:
            b.domed_led(xf @ Matrix.Translation((-0.68 * sc, side * 0.10 * sc, 0.0)), 0.22 * sc, LG, side=side)
            b.domed_led(xf @ Matrix.Translation(( 0.00 * sc, side * 0.10 * sc, 0.0)), 0.22 * sc, IO, side=side)
            b.domed_led(xf @ Matrix.Translation(( 0.68 * sc, side * 0.10 * sc, 0.0)), 0.22 * sc, LA, side=side)
        placed_any = True
    return placed_any


def add_laser_pod(b, obj, bvh, name):
    """Tactical laser sight / flashlight pod snapped onto the forward lower -Y flank."""
    if name not in LASER_WEAPONS:
        return False
    _, kind, _, length, muzzle_cm, _, _ = TARGETS[name]
    (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
    y_bound = max(abs(y0), abs(y1))
    is_compact = name in COMPACT_WEAPONS
    sc = 0.62 if is_compact else (1.06 if kind == 'heavy' else 0.92)

    x_probe = x0 + length * (0.66 if not is_compact else 0.68)
    z_lo_s, z_hi_s = slice_z_bounds(obj, x_probe, half_w=4.0)
    z_mid = z_lo_s + (z_hi_s - z_lo_s) * 0.36
    hit = scan_best_flank_z(bvh, x_probe, z_lo_s + 0.6, z_mid + (z_hi_s - z_lo_s) * 0.25, side=-1, y_bound=y_bound, steps=9)
    if hit is None:
        # Fallback to barrel height if lower flank is empty skeleton rail
        hit = probe_flank_patch(bvh, x_probe, muzzle_cm[2], side=-1, x_half=1.6, z_half=0.8, y_bound=y_bound)
    if hit is None:
        return False

    hy, _, hz, _ = hit
    pod_l = 6.6 * sc
    pod_w = 1.95 * sc
    pod_h = 2.05 * sc
    # Pod body sits cleanly just outside flank; deep alloy clamp foot bites 1.05 cm inward!
    pod_cy = hy - pod_w * 0.44
    b.box(x_probe, pod_cy + pod_w * 0.62, hz, pod_l * 0.68, 1.45 * sc, pod_h * 0.68, BA, bevel=0.08 * sc)  # embedded clamp foot
    b.box(x_probe, pod_cy, hz, pod_l, pod_w, pod_h, BS, bevel=0.18 * sc)  # main chamfered housing
    # BrushedAlloy clamping collar rings around pod
    for dx in (-pod_l * 0.24, pod_l * 0.20):
        b.box(x_probe + dx, pod_cy, hz, 0.72 * sc, pod_w * 1.14, pod_h * 1.12, BA, bevel=0.06 * sc)
    # Recessed front laser aperture + OpticGlass lens + bright Ion emitter diode
    fx = x_probe + pod_l * 0.50
    b.cyl(fx + 0.14 * sc, pod_cy, hz, 0.68 * sc, 0.76 * sc, 0.84 * sc, BS, segs=16, axis='X', bevel=0.04 * sc)
    b.cyl(fx + 0.46 * sc, pod_cy, hz, 0.16 * sc, 0.60 * sc, 0.60 * sc, OG, segs=16, axis='X', bevel=0.01 * sc)
    b.cyl(fx + 0.32 * sc, pod_cy, hz, 0.20 * sc, 0.34 * sc, 0.34 * sc, IO, segs=14, axis='X', bevel=0.02 * sc)
    # Tiny twin BrassCopper windage/elevation adjuster screws
    b.cyl(x_probe + 0.6 * sc, pod_cy, hz + pod_h * 0.52, 0.36 * sc, 0.26 * sc, 0.24 * sc, BC, segs=10, axis='Z', bevel=0.02 * sc)
    b.cyl(x_probe + 0.6 * sc, pod_cy - pod_w * 0.50, hz + 0.22 * sc, 0.36 * sc, 0.26 * sc, 0.24 * sc, BC, segs=10, axis='Y', bevel=0.02 * sc)
    # Rear-facing micro LEDGreen switch indicator visible in 1P
    xf_rear = Matrix.Translation((x_probe - pod_l * 0.49, pod_cy, hz)) @ Matrix.Rotation(radians(-90.0), 4, 'Z')
    b.domed_led(xf_rear, 0.24 * sc, LG, side=-1)
    # Rubberized tactical pressure pad on side flank
    b.box(x_probe - 0.8 * sc, pod_cy - pod_w * 0.50, hz - 0.32 * sc, 2.2 * sc, 0.28 * sc, 0.62 * sc, RG, bevel=0.04 * sc)
    return True


def add_holo_optic(b, obj, bvh, name):
    """Open-window holographic reflex optic hood with OpticGlass pane & glowing Ion reticle."""
    if name not in OPTIC_WEAPONS:
        return False
    _, kind, _, length, _, _, _ = TARGETS[name]
    (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
    is_compact = name in COMPACT_WEAPONS
    sc = 0.68 if is_compact else 1.00

    # Try receiver top stations to find a solid elevated mounting rail/spine.
    # Auto-detect existing integrated scopes / high carry handles so we never stack an optic on a scope!
    _, _, _, _, muzzle_cm, _, _ = TARGETS[name]
    best = None
    for frac in (0.34, 0.28, 0.42, 0.50):
        xp = x0 + length * frac
        res = probe_top_surface(bvh, xp, z1, half_x=2.4 * sc, half_y=0.72 * sc)
        if res is not None:
            best = (xp, res)
            break
    if best is None:
        return False

    cx, (med_z, low_z, _) = best
    # Compare receiver top against forward forend top: a huge step (> 4.2 cm) means a scope/handle already sits here.
    fore_res = probe_top_surface(bvh, x0 + length * 0.66, z1, half_x=2.2 * sc, half_y=0.72 * sc)
    if not is_compact and ((med_z - muzzle_cm[2]) > 7.8 or (fore_res is not None and (med_z - fore_res[0]) > 4.2)):
        say(f'  OPTIC_SKIP {name}: existing top scope/handle detected (med_z={med_z:.2f})')
        return False
    # Anchor riser skirt deeply below the lowest sampled edge so curved tops show ZERO gap!
    skirt_bot = low_z - 0.55 * sc
    base_top = med_z + 0.52 * sc
    base_h = max(0.75 * sc, base_top - skirt_bot)
    base_cz = 0.5 * (skirt_bot + base_top)

    hood_l = 4.6 * sc
    hood_w = 2.8 * sc
    hood_h = 1.55 * sc
    wall_t = 0.26 * sc

    # Short Picatinny base riser + BrushedAlloy side clamp + BrassCopper thumb nut
    b.box(cx, 0.0, base_cz, hood_l * 1.12, hood_w * 0.90, base_h, BS, bevel=0.08 * sc)
    b.box(cx, -hood_w * 0.48, base_top - 0.36 * sc, hood_l * 0.72, 0.42 * sc, 0.74 * sc, BA, bevel=0.05 * sc)
    b.cyl(cx - 0.8 * sc, -hood_w * 0.68, base_top - 0.36 * sc, 0.42 * sc, 0.38 * sc, 0.38 * sc, BC, segs=12, axis='Y', bevel=0.03 * sc)

    # Open-window chamfered protective hood (left wall, right wall, top roof; front & rear open!)
    wz = base_top + hood_h * 0.5
    for s in (-1.0, 1.0):
        b.box(cx, s * (hood_w * 0.5 - wall_t * 0.5), wz, hood_l, wall_t, hood_h, BS, bevel=0.08 * sc)
        # Beveled BrushedAlloy armor lip on front chamfer
        b.box(cx + hood_l * 0.40, s * (hood_w * 0.5 - wall_t * 0.5), wz, 0.52 * sc, wall_t * 1.18, hood_h * 0.92, BA, bevel=0.05 * sc)
    b.box(cx + 0.15 * sc, 0.0, base_top + hood_h - wall_t * 0.5, hood_l * 0.96, hood_w, wall_t, BS, bevel=0.08 * sc)
    b.box(cx + 0.15 * sc, 0.0, base_top + hood_h + 0.12 * sc, hood_l * 0.58, hood_w * 0.56, 0.24 * sc, BA, bevel=0.04 * sc)

    # Tilted translucent OpticGlass lens pane inside the open window
    glass_xf = Matrix.Translation((cx + 0.35 * sc, 0.0, wz - 0.06 * sc)) @ Matrix.Rotation(radians(-14.0), 4, 'Y')
    b.box_xf(glass_xf, 0.16 * sc, hood_w - wall_t * 2.1, hood_h - wall_t * 1.9, OG, bevel=0.02 * sc)

    # Crisp glowing Ion holographic reticle dot + 4 micro cross-ticks centered in window
    rx = cx + 0.32 * sc
    rz = wz - 0.06 * sc
    b.cyl(rx, 0.0, rz, 0.18 * sc, 0.18 * sc, 0.18 * sc, IO, segs=12, axis='X', bevel=0.01 * sc)
    b.box(rx,  0.46 * sc, rz, 0.14 * sc, 0.34 * sc, 0.09 * sc, IO, bevel=0.01 * sc)
    b.box(rx, -0.46 * sc, rz, 0.14 * sc, 0.34 * sc, 0.09 * sc, IO, bevel=0.01 * sc)
    b.box(rx, 0.0, rz + 0.44 * sc, 0.14 * sc, 0.09 * sc, 0.32 * sc, IO, bevel=0.01 * sc)
    b.box(rx, 0.0, rz - 0.44 * sc, 0.14 * sc, 0.09 * sc, 0.32 * sc, IO, bevel=0.01 * sc)

    # BrassCopper windage turret on +Y and elevation turret on top
    b.cyl(cx - 0.2 * sc, hood_w * 0.56, wz - 0.25 * sc, 0.55 * sc, 0.36 * sc, 0.34 * sc, BC, segs=12, axis='Y', bevel=0.02 * sc)
    b.cyl(cx - 0.4 * sc, 0.0, base_top + hood_h + 0.28 * sc, 0.48 * sc, 0.36 * sc, 0.34 * sc, BC, segs=12, axis='Z', bevel=0.02 * sc)

    # Tiny rear-facing LEDGreen battery-alive indicator facing shooter
    xf_pip = Matrix.Translation((cx - hood_l * 0.50, -hood_w * 0.26, base_top + 0.24 * sc)) @ Matrix.Rotation(radians(-90.0), 4, 'Z')
    b.domed_led(xf_pip, 0.16 * sc, LG, side=-1)
    return True


def add_energy_conduits(b, obj, bvh, name):
    """Glowing Ion energy conduit tubes wrapped in twin OpticGlass sleeve strips & BrassCopper C-clamps."""
    if name not in CONDUIT_WEAPONS:
        return False
    _, kind, _, length, muzzle_cm, _, _ = TARGETS[name]
    (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
    y_bound = max(abs(y0), abs(y1))
    is_compact = name in COMPACT_WEAPONS
    sc = 0.68 if is_compact else (1.05 if kind in ('heavy', 'sniper') else 0.94)

    xa = x0 + length * (0.43 if not is_compact else 0.42)
    xb = x0 + length * (0.80 if not is_compact else 0.80)
    n_clamps = 3 if is_compact else 4
    placed_any = False

    for side in (-1, 1):
        stations = []
        # Target slightly above/on barrel axis for clean sci-fi conduit lines.
        z_target = muzzle_cm[2] - 0.35 * sc
        for i in range(n_clamps):
            t = i / max(1, n_clamps - 1)
            sx = xa + (xb - xa) * t
            hit = probe_flank_patch(bvh, sx, z_target, side=side, x_half=1.2, z_half=0.85, y_bound=y_bound)
            if hit is None:
                z_lo_s, z_hi_s = slice_z_bounds(obj, sx, half_w=3.2)
                hit = scan_best_flank_z(bvh, sx, z_lo_s + 0.5, z_hi_s - 0.5, side=side, y_bound=y_bound, steps=9)
            if hit is not None:
                stations.append((sx, hit[0], hit[2]))
        if len(stations) < 2:
            continue

        # Run conduit along outermost line between endpoints so it stays clean and proud of bumps
        outer_y = min(s[1] for s in stations) if side < 0 else max(s[1] for s in stations)
        avg_z = sum(s[2] for s in stations) / len(stations)
        tube_y = outer_y + side * (0.50 * sc)
        x_start = stations[0][0]
        x_end = stations[-1][0]
        p0 = (x_start, tube_y, avg_z)
        p1 = (x_end, tube_y, avg_z)

        # Sleek precision glowing central Ion plasma conduit tube + dark backing rail
        tube_r = 0.27 * sc
        span_len = x_end - x_start
        mid_x = 0.5 * (x_start + x_end)
        b.box(mid_x, tube_y - side * 0.22 * sc, avg_z, span_len * 0.96, 0.26 * sc, 0.72 * sc, BS, bevel=0.05 * sc)
        b.rod_between(p0, p1, tube_r, IO, segs=14, smooth=True)

        # Twin OpticGlass protective sleeve rails above & below glowing core (reveals core clearly!)
        for sz in (-1.0, 1.0):
            b.box(mid_x, tube_y + side * 0.14 * sc, avg_z + sz * 0.29 * sc, span_len * 0.94, 0.18 * sc, 0.20 * sc, OG, bevel=0.03 * sc)

        # Solid BluedSteel end-manifold blocks deeply buried into weapon body at both ends!
        for sx, hy, hz in (stations[0], stations[-1]):
            span_in = abs(tube_y - hy) + 1.05 * sc
            foot_y = tube_y - side * (span_in * 0.5 - 0.30 * sc)
            b.box(sx, foot_y, avg_z, 1.18 * sc, span_in, 1.16 * sc, BS, bevel=0.08 * sc)
            b.cyl(sx, tube_y, avg_z, 0.68 * sc, tube_r * 1.55, tube_r * 1.55, BA, segs=14, axis='X', bevel=0.03 * sc)

        # BrassCopper C-clamp brackets spanning ALL the way into each hit surface (zero float!)
        for sx, hy, hz in stations:
            span_in = abs(tube_y - hy) + 0.95 * sc
            foot_y = tube_y - side * (span_in * 0.5 - 0.28 * sc)
            b.box(sx, foot_y, avg_z, 0.62 * sc, span_in, 1.02 * sc, BC, bevel=0.05 * sc)
            # Outer retaining ring strap wrapping the tube
            b.box(sx, tube_y + side * 0.22 * sc, avg_z, 0.58 * sc, 0.24 * sc, 1.08 * sc, BA, bevel=0.04 * sc)

        placed_any = True
    return placed_any


def add_muzzle_crown(b, obj, name):
    """Machined flared BrushedAlloy muzzle crown + BrassCopper collar + glowing recessed Ion bore."""
    if name not in MUZZLE_RING_WEAPONS:
        return False
    _, kind, _, _, muzzle_cm, _, _ = TARGETS[name]
    (x0, x1), _, _ = mesh_bounds(obj)
    is_compact = name in COMPACT_WEAPONS

    if name in TWIN_BARREL_Y:
        y_off = TWIN_BARREL_Y[name]
        barrel_specs = []
        for s in (-1.0, 1.0):
            sl = probe_muzzle_slices(obj, x1, slice_depth=3.2, y_filter=(lambda y, s=s: y * s > 0.25))
            if sl is not None:
                cy, cz, r, _, _ = sl
                barrel_specs.append((cy, cz, min(r, 1.95)))
            else:
                barrel_specs.append((s * y_off, muzzle_cm[2], 1.25))
    else:
        sl = probe_muzzle_slices(obj, x1, slice_depth=3.0)
        if sl is not None:
            cy, cz, r, _, _ = sl
            # Snap centered single-barrel weapons cleanly toward y=0 when near symmetry
            if abs(cy) < 0.9:
                cy = 0.0
            barrel_specs = [(cy, cz, r)]
        else:
            barrel_specs = [(muzzle_cm[1], muzzle_cm[2], 1.65)]

    placed = False
    for cy, cz, r_b in barrel_specs:
        r_b = max(0.82, min(4.2, r_b))
        if is_compact:
            r_b = min(r_b, 1.65)
        elif kind == 'heavy':
            r_b = min(r_b, 4.4)
        else:
            r_b = min(r_b, 2.85)

        crown_len = 2.05 if not is_compact else 1.45
        cx_crown = x1 - crown_len * 0.56  # recessed cleanly inside barrel shroud
        r_out = r_b * 1.06
        r_flare = r_b * 1.15
        r_in = max(0.45, r_b * 0.68)

        # Hollow flared BrushedAlloy machined muzzle crown
        b.tube_hollow(cx_crown, cy, cz, crown_len, r_out, r_in, BA, segs=24, axis='X', r_outer_front=r_flare, smooth=True)
        # Rear BrassCopper locking collar gripping barrel tip
        b.tube_hollow(x1 - crown_len * 0.96, cy, cz, 0.65 if not is_compact else 0.44, r_out * 1.05, r_b * 0.78, BC, segs=24, axis='X', smooth=True)
        # Recessed glowing Ion inner-bore accelerator ring tucked cleanly INSIDE the hollow bore!
        ion_len = crown_len * 0.64
        b.tube_hollow(x1 - crown_len * 0.42, cy, cz, ion_len, r_in * 1.04, r_in * 0.80, IO, segs=22, axis='X', smooth=True)
        placed = True
    return placed


# ---------------------------------------------------------------------------
# Materials (Wired to Real Meshy PBR Maps for Preview + Exact UE5 Slot Names)
# ---------------------------------------------------------------------------
def _load_image(path_str, colorspace):
    if not path_str:
        return None
    p = Path(path_str)
    if not p.is_file():
        return None
    img = bpy.data.images.load(str(p), check_existing=True)
    try:
        img.colorspace_settings.name = colorspace
    except Exception:
        pass
    return img


def make_materials(signal_rgb, ion_rgb, tex_paths=None, embedded_imgs=None):
    """Create the 9 exact material slots. Wires Signal directly to Meshy PBR textures."""
    tex_paths = tex_paths or {}
    # Fallback: classify any embedded images if disk textures were absent
    if (not tex_paths.get('base_color')) and embedded_imgs:
        for img in embedded_imgs:
            nm = img.name.lower()
            if 'normal' in nm or '_nrm' in nm:
                tex_paths.setdefault('_emb_normal', img)
            elif 'rough' in nm:
                tex_paths.setdefault('_emb_roughness', img)
            elif 'metal' in nm:
                tex_paths.setdefault('_emb_metallic', img)
            elif '_emb_base_color' not in tex_paths:
                tex_paths['_emb_base_color'] = img

    mats = []
    for name in MAT_NAMES:
        rgb, metal, rough, glow, coat, alpha = MAT_SPECS[name]
        if name == 'Signal':
            rgb = signal_rgb
        elif name == 'Ion':
            rgb = ion_rgb

        mat = bpy.data.materials.new(name)
        mat.use_nodes = True
        mat.diffuse_color = (*rgb, alpha)
        nt = mat.node_tree
        bsdf = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
        bsdf.inputs['Base Color'].default_value = (*rgb, 1.0)
        bsdf.inputs['Metallic'].default_value = metal
        bsdf.inputs['Roughness'].default_value = rough
        if 'Coat Weight' in bsdf.inputs:
            bsdf.inputs['Coat Weight'].default_value = coat
        if glow > 0.0:
            bsdf.inputs['Emission Color'].default_value = (*rgb, 1.0)
            bsdf.inputs['Emission Strength'].default_value = glow
        if alpha < 0.99 and 'Alpha' in bsdf.inputs:
            bsdf.inputs['Alpha'].default_value = alpha
            if hasattr(mat, 'surface_render_method'):
                try:
                    mat.surface_render_method = 'BLENDED'
                except Exception:
                    pass

        # Wire Meshy PBR texture maps onto the Signal slot for photoreal EEVEE preview
        if name == 'Signal':
            bc_img = _load_image(tex_paths.get('base_color'), 'sRGB') or tex_paths.get('_emb_base_color')
            mt_img = _load_image(tex_paths.get('metallic'), 'Non-Color') or tex_paths.get('_emb_metallic')
            rg_img = _load_image(tex_paths.get('roughness'), 'Non-Color') or tex_paths.get('_emb_roughness')
            nm_img = _load_image(tex_paths.get('normal'), 'Non-Color') or tex_paths.get('_emb_normal')

            if bc_img is not None:
                tex = nt.nodes.new('ShaderNodeTexImage')
                tex.image = bc_img
                tex.location = (-480, 260)
                nt.links.new(tex.outputs['Color'], bsdf.inputs['Base Color'])
            if mt_img is not None:
                tex = nt.nodes.new('ShaderNodeTexImage')
                tex.image = mt_img
                tex.location = (-480, -20)
                nt.links.new(tex.outputs['Color'], bsdf.inputs['Metallic'])
            if rg_img is not None:
                tex = nt.nodes.new('ShaderNodeTexImage')
                tex.image = rg_img
                tex.location = (-480, -300)
                nt.links.new(tex.outputs['Color'], bsdf.inputs['Roughness'])
            if nm_img is not None:
                tex = nt.nodes.new('ShaderNodeTexImage')
                tex.image = nm_img
                tex.location = (-680, -580)
                nrm_node = nt.nodes.new('ShaderNodeNormalMap')
                nrm_node.inputs['Strength'].default_value = 1.0
                nrm_node.location = (-360, -580)
                nt.links.new(tex.outputs['Color'], nrm_node.inputs['Color'])
                nt.links.new(nrm_node.outputs['Normal'], bsdf.inputs['Normal'])
        mats.append(mat)
    return mats


def assign_materials_and_box_uv(obj, b, mats):
    mesh = obj.data
    mesh.materials.clear()
    for mat in mats:
        mesh.materials.append(mat)
    uv = mesh.uv_layers.new(name='UV0')
    mesh.uv_layers.active = uv
    uv.active_render = True
    for poly, mi, sm in zip(mesh.polygons, b.mats, b.smooth):
        poly.material_index = mi
        poly.use_smooth = sm
        ax = max(range(3), key=lambda k: abs(poly.normal[k]))
        for li in poly.loop_indices:
            co = mesh.vertices[mesh.loops[li].vertex_index].co
            uv.data[li].uv = (co[1 if ax == 0 else 0] / 42.0, co[1 if ax == 2 else 2] / 42.0)


def prune_unused_material_slots(obj):
    """Drop material slots with zero polygons while keeping Signal and Ion guaranteed."""
    mesh = obj.data
    poly_names = [mesh.materials[p.material_index].name for p in mesh.polygons]
    used_names = set(poly_names)
    keep_names = [m.name for m in mesh.materials if m is not None and (m.name in ('Signal', 'Ion') or m.name in used_names)]
    name_to_new = {n: i for i, n in enumerate(keep_names)}
    keep_objs = {m.name: m for m in mesh.materials if m is not None}
    mesh.materials.clear()
    for n in keep_names:
        mesh.materials.append(keep_objs[n])
    for p, pn in zip(mesh.polygons, poly_names):
        p.material_index = name_to_new[pn]


# ---------------------------------------------------------------------------
# Process & Export One Weapon
# ---------------------------------------------------------------------------
def build_and_export_weapon(name, out_dir, ready_manifest):
    src = find_weapon_source(name, out_dir)
    if src is None:
        say(f'SKIP {name:14s} (no Batch151 or Ready FBX found)')
        return None

    _, kind, rear_x, target_len, muzzle_cm, sig_rgb, ion_rgb = TARGETS[name]
    reset_scene()
    base_obj, embedded_imgs = import_fbx_as_single_mesh(src['fbx'], f'SM_{name}')
    ensure_uv0_and_decimate(base_obj, max_tris=42000, target_tris=40000)

    if src['source_kind'] == 'ready':
        normalize_ready_transform(base_obj, name, ready_manifest.get(name))
    else:
        orient_and_scale_batch151(base_obj, name)

    # Clear imported Meshy materials & remove orphaned names so canonical slots never get .001 suffixes
    base_obj.data.materials.clear()
    for old_mat in list(bpy.data.materials):
        if old_mat.users == 0:
            bpy.data.materials.remove(old_mat)
    mats = make_materials(sig_rgb, ion_rgb, tex_paths=src['textures'], embedded_imgs=embedded_imgs)
    for mat in mats:
        base_obj.data.materials.append(mat)
    for p in base_obj.data.polygons:
        p.material_index = SG

    # Build BVH in exact normalized cm space & snap all hard-surface kitbash details!
    bvh = build_bvh_from_obj(base_obj)
    b = Builder()
    attachments = []
    if add_charge_gauge(b, base_obj, bvh, name):
        attachments.append('charge_gauge')
    if add_q3a_thermal_plate(b, base_obj, bvh, name):
        attachments.append('q3a_thermal_plate')
    if add_ut99_heat_strip(b, base_obj, bvh, name):
        attachments.append('ut99_heat_strip')
    if add_tfc_pressure_collar(b, base_obj, bvh, name):
        attachments.append('tfc_pressure_collar')
    if add_diagnostic_leds(b, base_obj, bvh, name):
        attachments.append('diag_leds')
    if add_laser_pod(b, base_obj, bvh, name):
        attachments.append('laser_pod')
    if add_holo_optic(b, base_obj, bvh, name):
        attachments.append('holo_optic')
    if add_energy_conduits(b, base_obj, bvh, name):
        attachments.append('energy_conduits')
    if add_muzzle_crown(b, base_obj, name):
        attachments.append('muzzle_crown')

    if b.faces:
        kit_mesh = bpy.data.meshes.new(f'Kit_{name}')
        kit_mesh.from_pydata(b.verts, [], b.faces)
        kit_mesh.validate(clean_customdata=False)
        kit_mesh.update()
        kit_obj = bpy.data.objects.new(f'Kit_{name}', kit_mesh)
        assign_materials_and_box_uv(kit_obj, b, mats)
        bpy.context.scene.collection.objects.link(kit_obj)

        # Join kitbash into base weapon mesh (both use UV0 -> merged cleanly into one channel!)
        bpy.ops.object.select_all(action='DESELECT')
        base_obj.select_set(True)
        kit_obj.select_set(True)
        bpy.context.view_layer.objects.active = base_obj
        bpy.ops.object.join()

    # Keep clean canonical slots actually used on this mesh
    prune_unused_material_slots(base_obj)
    used_slots = sorted({base_obj.data.materials[p.material_index].name for p in base_obj.data.polygons})
    if 'Signal' not in used_slots or 'Ion' not in used_slots:
        raise RuntimeError(f'SM_{name} missing mandatory Signal/Ion slot: {used_slots}')

    # Record post-scale final mesh bounding-box front tip so muzzle X never drifts on SCALE_OVERRIDE resizes.
    out_muzzle = list(ready_manifest[name]['muzzle_cm']) if (src['source_kind'] == 'ready' and name in ready_manifest and 'muzzle_cm' in ready_manifest[name]) else list(muzzle_cm)
    if abs(out_muzzle[0] - x1) > 0.25:
        out_muzzle[0] = round(x1, 2)
        if name in SCALE_OVERRIDE:
            out_muzzle[2] = round(muzzle_cm[2] * SCALE_OVERRIDE[name], 2)

    # Export FBX matching ForgePBR.py exact flags for UE5 ImportPBR.py compatibility
    bpy.ops.object.select_all(action='DESELECT')
    base_obj.select_set(True)
    bpy.context.view_layer.objects.active = base_obj
    bpy.context.view_layer.update()
    fbx_path = out_dir / f'SM_{name}.fbx'
    bpy.ops.export_scene.fbx(
        filepath=str(fbx_path),
        use_selection=True,
        apply_unit_scale=True,
        mesh_smooth_type='FACE',
        axis_forward='-Y',
        axis_up='Z',
        add_leaf_bones=False,
        bake_anim=False,
        embed_textures=False,
    )
    digest = hashlib.sha256(fbx_path.read_bytes()).hexdigest()

    entry = {
        'name': f'SM_{name}',
        'fbx': str(fbx_path),
        'source_fbx': str(src['fbx']),
        'source_kind': src['source_kind'],
        'source_textures': {k: v for k, v in src['textures'].items() if not k.startswith('_')},
        'group': TARGETS[name][0],
        'kind': kind,
        'triangles': tris,
        'vertices': verts,
        'materials': used_slots,
        'attachments': attachments,
        'signal_rgb': list(sig_rgb),
        'ion_rgb': list(ion_rgb),
        'muzzle_cm': [round(v, 2) for v in out_muzzle],
        'bounds_cm': [
            [round(x0, 2), round(x1, 2)],
            [round(y0, 2), round(y1, 2)],
            [round(z0, 2), round(z1, 2)],
        ],
        'size_cm': [
            round(x1 - x0, 2),
            round(y1 - y0, 2),
            round(z1 - z0, 2),
        ],
        'sha256': digest,
    }
    has_bc = 'TEX' if entry['source_textures'].get('base_color') else 'NO-TEX'
    say(
        f'POLISH_MESHY {name:13s} [{src["source_kind"]:8s}|{has_bc:6s}] '
        f'tris={tris:6d} slots={len(used_slots)} kit={",".join(attachments)} size={entry["size_cm"]}'
    )
    return entry


# ---------------------------------------------------------------------------
# High-Contrast EEVEE Studio Renderer (Re-imports Exact Exported FBX!)
# ---------------------------------------------------------------------------
def setup_studio(scene, res_x, res_y, ortho_scale=None, cam_loc=(64, -96, 26), target=(22, 0, -1)):
    for eng in ('BLENDER_EEVEE', 'BLENDER_EEVEE_NEXT', 'CYCLES'):
        try:
            scene.render.engine = eng
            break
        except Exception:
            pass
    scene.render.resolution_x = res_x
    scene.render.resolution_y = res_y
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = 'PNG'
    if hasattr(scene, 'eevee') and hasattr(scene.eevee, 'taa_render_samples'):
        scene.eevee.taa_render_samples = 24
    scene.view_settings.view_transform = 'AgX'
    try:
        scene.view_settings.look = 'AgX - Medium High Contrast'
    except Exception:
        pass
    scene.view_settings.exposure = 0.0

    world = bpy.data.worlds.new('Studio151')
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get('Background')
    if bg:
        bg.inputs['Color'].default_value = (0.048, 0.060, 0.078, 1.0)
        bg.inputs['Strength'].default_value = 0.92

    def add_area(label, loc, energy, size, color, look_at):
        ld = bpy.data.lights.new(label, type='AREA')
        ld.energy = energy
        ld.size = size
        ld.color = color
        lo = bpy.data.objects.new(label, ld)
        lo.location = loc
        lo.rotation_euler = (Vector(look_at) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
        scene.collection.objects.link(lo)

    # Inverse-square distance scaling so distant ortho contact sheets match hero exposure cleanly!
    dist = max(90.0, (Vector(cam_loc) - Vector(target)).length)
    k_pow = (dist / 120.0) ** 2
    s_mul = max(1.0, (ortho_scale / 140.0) if ortho_scale is not None else 1.0)
    add_area('Key',  (cam_loc[0] + 35 * s_mul, cam_loc[1] - 10, cam_loc[2] + 68 * s_mul), 185000 * k_pow, 96 * s_mul,  (1.00, 0.96, 0.91), target)
    add_area('Fill', (cam_loc[0] - 85 * s_mul, cam_loc[1] - 25, cam_loc[2] + 22 * s_mul),  95000 * k_pow, 130 * s_mul, (0.76, 0.88, 1.00), target)
    add_area('Rim',  (target[0] - 12,          target[1] + 92 * s_mul, target[2] + 56 * s_mul), 165000 * k_pow, 88 * s_mul, (0.62, 0.85, 1.00), target)
    if ortho_scale is not None:
        # Broad frontal soft fill keeps dark blued-steel & walnut flats legible across wide grids.
        add_area('FrontFill', (target[0], -140.0 * s_mul, target[2] + 8.0), 130000 * ((140.0 * s_mul / 120.0) ** 2), 240 * s_mul, (0.94, 0.96, 1.00), target)

    cd = bpy.data.cameras.new('Cam')
    if ortho_scale is not None:
        cd.type = 'ORTHO'
        cd.ortho_scale = ortho_scale
    else:
        cd.lens = 52.0
    cam = bpy.data.objects.new('Cam', cd)
    cam.location = cam_loc
    cam.rotation_euler = (Vector(target) - Vector(cam_loc)).to_track_quat('-Z', 'Y').to_euler()
    scene.collection.objects.link(cam)
    scene.camera = cam


def load_polished_for_render(entry):
    """Re-import exported FBX and re-wire its exact material palette + Signal PBR textures."""
    obj, embedded_imgs = import_fbx_as_single_mesh(Path(entry['fbx']), entry['name'])
    # Clear imported placeholder materials BEFORE creating fresh shader node graphs (prevents .001 rename!)
    slot_names = [m.name.split('.')[0] if m is not None else '' for m in obj.data.materials]
    saved_mat_indices = [p.material_index for p in obj.data.polygons]
    obj.data.materials.clear()
    for old_mat in list(bpy.data.materials):
        if old_mat.users == 0:
            bpy.data.materials.remove(old_mat)
    mats = make_materials(
        tuple(entry['signal_rgb']),
        tuple(entry['ion_rgb']),
        tex_paths=dict(entry.get('source_textures', {})),
        embedded_imgs=embedded_imgs,
    )
    by_name = dict(zip(MAT_NAMES, mats))
    for sname in slot_names:
        obj.data.materials.append(by_name.get(sname, by_name['BluedSteel']))
    for p, mi in zip(obj.data.polygons, saved_mat_indices):
        p.material_index = min(mi, len(slot_names) - 1) if slot_names else 0
    return obj


def render_hero(out_dir, filename, manifest, names, offsets, cam_loc, target):
    active = [(n, off) for n, off in zip(names, offsets) if n in manifest]
    if not active:
        return
    scene = reset_scene()
    for n, off in active:
        obj = load_polished_for_render(manifest[n])
        obj.location = off
    setup_studio(scene, 1600, 900, cam_loc=cam_loc, target=target)
    out_path = out_dir / filename
    scene.render.filepath = str(out_path)
    bpy.ops.render.render(write_still=True)
    say(f'RENDERED {out_path}')


def render_sheet(out_dir, filename, manifest, names, rows, cols):
    present = [n for n in names if n in manifest]
    if not present:
        return
    scene = reset_scene()
    cell_x, cell_z = 88.0, 42.0
    for idx, n in enumerate(names):
        if n not in manifest:
            continue
        r = idx // cols
        c = idx % cols
        obj = load_polished_for_render(manifest[n])
        (x0, x1), (y0, y1), (z0, z1) = mesh_bounds(obj)
        # Center each weapon accurately by its bounding-box center inside its grid cell!
        bcx = 0.5 * (x0 + x1)
        bcy = 0.5 * (y0 + y1)
        bcz = 0.5 * (z0 + z1)
        apply_matrix_to_verts(obj, Matrix.Translation((-bcx, -bcy, -bcz)))
        cx = (c - (cols - 1) * 0.5) * cell_x
        cz = ((rows - 1) * 0.5 - r) * cell_z
        obj.location = (cx, 0.0, cz)
        # Slight -14 deg Z yaw angles the -Y flank AND glowing hollow muzzle bore toward the camera!
        obj.rotation_euler = Euler((radians(6.0), radians(-4.0), radians(-14.0)), 'XYZ')
    w = cols * cell_x + 26.0
    h = rows * cell_z + 20.0
    ortho = max(w, h * (16.0 / 9.0))
    setup_studio(scene, 1920, 1080, ortho_scale=ortho, cam_loc=(18, -245, 22), target=(0, 0, 0))
    out_path = out_dir / filename
    scene.render.filepath = str(out_path)
    bpy.ops.render.render(write_still=True)
    say(f'RENDERED {out_path}')


# ---------------------------------------------------------------------------
# Entry Point
# ---------------------------------------------------------------------------
def parse_cli():
    args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    out_dir = Path(args[0]) if len(args) >= 1 and args[0] else DEFAULT_OUT_DIR
    names_arg = args[1] if len(args) >= 2 and args[1] else 'all'
    skip_renders = len(args) >= 3 and args[2].lower() in ('skip_renders', 'skip', '1', 'true')
    if names_arg.lower() == 'all':
        names = list(TARGETS.keys())
    else:
        names = [s.strip() for s in names_arg.split(',') if s.strip()]
        for n in names:
            if n in MODERN_STRIKE:
                raise ValueError(f'Modern Strike weapon {n} is strictly excluded!')
            if n not in TARGETS:
                raise ValueError(f'Unknown weapon name: {n}')
    return out_dir, names, skip_renders


def main():
    global LOG_FILE
    out_dir, names, skip_renders = parse_cli()
    out_dir.mkdir(parents=True, exist_ok=True)
    LOG_FILE = out_dir / 'PolishMeshyPBR.log'
    LOG_FILE.write_text('', encoding='utf-8')
    say(f'POLISH_MESHY_START out={out_dir} count={len(names)} skip_renders={skip_renders} blender={bpy.app.version_string}')

    ready_manifest = load_ready_manifest()
    manifest_path = out_dir / 'manifest.json'
    # Preserve prior manifest entries when running a targeted subset of names
    manifest = {}
    if manifest_path.is_file() and len(names) < len(TARGETS):
        try:
            manifest = json.loads(manifest_path.read_text(encoding='utf-8'))
        except Exception:
            manifest = {}

    ok_count = 0
    for name in names:
        try:
            entry = build_and_export_weapon(name, out_dir, ready_manifest)
            if entry is not None:
                manifest[name] = entry
                ok_count += 1
        except Exception:
            say(f'ERROR processing {name}:\n{traceback.format_exc()}')

    manifest_path.write_text(json.dumps(manifest, indent=2), encoding='utf-8')
    say(f'MANIFEST_WRITTEN {manifest_path} exported={ok_count}/{len(names)} total_entries={len(manifest)}')

    if ok_count == 0:
        raise RuntimeError('No weapons were successfully exported!')

    if not skip_renders:
        render_hero(
            out_dir, 'Hero_Railgun_151.png', manifest,
            ['Prism', 'Lance'], [(0.0, 0.0, 14.0), (0.0, 14.0, -15.0)],
            cam_loc=(98.0, -148.0, 26.0), target=(26.0, 2.0, -2.0),
        )
        render_hero(
            out_dir, 'Hero_FlakCannon_151.png', manifest,
            ['Bloom'], [(0.0, 0.0, 0.0)],
            cam_loc=(64.0, -82.0, 22.0), target=(18.0, 0.0, -1.0),
        )
        render_sheet(
            out_dir, 'Sheet_Q3A_151.png', manifest,
            ['Vortex', 'Tide', 'Comet', 'Arc', 'Eclipse', 'Nova', 'Flux', 'Pulse'],
            rows=2, cols=4,
        )
        render_sheet(
            out_dir, 'Sheet_UT99_151.png', manifest,
            ['Bloom', 'Wisp', 'Nexus', 'Vault', 'Loop', 'Chorus', 'Needle', 'Duet', 'Crown'],
            rows=3, cols=3,
        )
        render_sheet(
            out_dir, 'Sheet_TFC_151.png', manifest,
            ['Swift', 'Bastion', 'Mender', 'Anchor', 'Kite', 'Weaver'],
            rows=2, cols=3,
        )
        render_sheet(
            out_dir, 'Sheet_Expansion_151.png', manifest,
            ['Rime', 'Surge', 'ImpactHammer', 'Minigun', 'Translocator',
             'Flamethrower', 'Incendiary', 'Tranquilizer', 'Wrench', 'RailPistol'],
            rows=3, cols=4,
        )

    say('POLISH_MESHY_READY')


if __name__ == '__main__':
    try:
        main()
    except Exception:
        say(traceback.format_exc())
        sys.exit(1)
