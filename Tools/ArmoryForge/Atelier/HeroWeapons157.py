"""ModArena v1.5.7 — P0 Hero Weapons AAA Hard-Surface Rebuild & 2K PBR Bake Pipeline.

Rebuilds all 6 P0 hero weapons in pure, razor-sharp hard-surface Blender 5.3.1 geometry
with exact ArenaViewModel.cpp muzzle positions, ArenaGripPose.cpp hand grips, matching
_Action moving sub-assemblies (ArmoryProfiles.inl), unified non-overlapping UVs, and
baked 2048x2048 PBR texture sets (BaseColor, ORM [AO/Rough/Metal], DirectX Normal,
Emissive), followed by an empty-scene FBX re-import audit and 8-angle Cycles contact
sheets rendered from the ACTUAL baked 2K PBR textures.

Weapons:
  SM_Knot   (EForm::Knot)   - M9 Bayonet / Backstab Combat Knife (NO pistol grip!)
  SM_Wrench (EForm::Wrench) - TFC Engineer Heavy Pipe Wrench (NO pistol grip!)
  SM_Bloom  (EForm::Bloom)  - UT99 Industrial Hazard-Yellow Flak Cannon
  SM_Prism  (EForm::Prism)  - Q3A Heavy Open-Rail Railgun (Cyan/Teal)
  SM_Lance  (EForm::Beam)   - Q3A Instagib Hyper-Railgun (Violet/Magenta)
  SM_BFG10K (EForm::BFG10K) - Q3A Heavy Multi-Plate Armored Super-Cannon (Emerald)

CLI Usage (Windows Blender 5.3.1 headless):
  blender-launcher.exe -b --factory-startup --python HeroWeapons157.py -- \
      --out C:\\MA-Work\\Art157_Armory --round 1 [--only Knot,Bloom] [--res 2048] [--samples 16]
"""
import sys
sys.dont_write_bytecode = True

import argparse
import hashlib
import json
import math
import os
import traceback
from contextlib import contextmanager
from math import atan2, cos, degrees, pi, radians, sin, sqrt, tau
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector

# ---------------------------------------------------------------------------
# Exact Authoritative ModArena Coordinates (cm, +X forward, +Z up)
# Verified directly against Source/ModArena/ArenaViewModel.cpp,
# ArenaGripPose.cpp, and ArmoryProfiles.inl.
# ---------------------------------------------------------------------------
WEAPON_SPECS = {
    'Knot': {
        'form': 'Knot',
        'muzzle_cm': (27.61, 0.0, 6.53),
        'grip_r_cm': (0.0, 0.0, -5.0),
        'grip_l_cm': None,
        'action': {'axis': 0, 'stroke': 2.0, 'period': 0.24, 'pivot': (0.0, 0.0, 0.0)},
        'ion_hex': 'ff5a22',
        'ion_strength': 3.2,
        'pov_offset': (3.0, -0.8 + 1.3, -0.3),
        'pov_tilt': (0.0, -1.0, 5.0),
        'pov_lens': 74.0,
    },
    'Wrench': {
        'form': 'Wrench',
        'muzzle_cm': (32.00, 0.0, 0.00),
        'grip_r_cm': (0.0, 0.0, -5.0),
        'grip_l_cm': None,
        'action': {'axis': 4, 'stroke': 1.7, 'period': 0.37, 'pivot': (0.0, 0.0, 0.0)},
        'ion_hex': 'ffba42',
        'ion_strength': 3.0,
        'pov_offset': (3.0, -0.8 + 1.3, -0.3),
        'pov_tilt': (0.0, -1.0, 5.0),
        'pov_lens': 74.0,
    },
    'Bloom': {
        'form': 'Bloom',
        'muzzle_cm': (43.00, 0.0, 0.07),
        'grip_r_cm': (1.0, 0.0, -9.0),
        'grip_l_cm': (18.0, 0.0, -6.5),
        'action': {'axis': 0, 'stroke': 4.6, 'period': 0.47, 'pivot': (0.0, 0.0, 0.0)},
        'ion_hex': 'ff6f14',
        'ion_strength': 4.2,
        'pov_offset': (4.5, 5.0, 0.75),
        'pov_tilt': (-1.8, 8.0, 4.0),
        'pov_lens': 74.0,
    },
    'Prism': {
        'form': 'Prism',
        'muzzle_cm': (62.35, 0.0, -2.42),
        'grip_r_cm': (4.0, 0.0, -14.84),
        'grip_l_cm': (18.0, 0.0, -13.37),
        'action': {'axis': 0, 'stroke': 5.0, 'period': 0.72, 'pivot': (0.0, 0.0, 0.0)},
        'ion_hex': '14f2ff',
        'ion_strength': 4.5,
        'pov_offset': (3.75, -1.2, -1.25),
        'pov_tilt': (-3.2, 0.25, 5.5),
        'pov_lens': 76.0,
    },
    'Lance': {
        'form': 'Beam',
        'muzzle_cm': (65.12, 0.0, -1.31),
        'grip_r_cm': (3.0, 0.0, -13.73),
        'grip_l_cm': (22.0, 0.0, -12.26),
        'action': {'axis': 0, 'stroke': 6.0, 'period': 0.64, 'pivot': (0.0, 0.0, 0.0)},
        'ion_hex': 'e02eff',
        'ion_strength': 4.8,
        'pov_offset': (3.75, -1.2, -1.25),
        'pov_tilt': (-3.2, 0.25, 5.5),
        'pov_lens': 76.0,
    },
    'BFG10K': {
        'form': 'BFG10K',
        'muzzle_cm': (52.00, 0.0, -0.40),
        'grip_r_cm': (3.0, 0.0, -10.0),
        'grip_l_cm': (21.0, 0.0, -8.5),
        'action': {'axis': 0, 'stroke': 5.5, 'period': 0.20, 'pivot': (0.0, 0.0, 0.0)},
        'ion_hex': '1aff58',
        'ion_strength': 4.8,
        'pov_offset': (4.75, -1.8, -0.75),
        'pov_tilt': (-6.5, 1.5, 4.0),
        'pov_lens': 76.0,
    },
}

# ---------------------------------------------------------------------------
# Logging
# ---------------------------------------------------------------------------
LOG_PATH = None


def log(msg):
    line = str(msg)
    print(line, flush=True)
    if LOG_PATH is not None:
        with open(LOG_PATH, 'a', encoding='utf-8') as f:
            f.write(line + '\n')


def srgb_to_lin(rgb):
    return tuple(((c + 0.055) / 1.055) ** 2.4 if c > 0.04045 else c / 12.92 for c in rgb)


def hex_to_lin(h):
    h = h.lstrip('#')
    return srgb_to_lin([int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)])


# ---------------------------------------------------------------------------
# Procedural Cycles Materials (Rich Multi-Layer Wear, Grime, Brushing, Stripes)
# Baked down to clean 2K BaseColor/ORM/Normal/Emissive PNGs!
# ---------------------------------------------------------------------------
# Key -> (base_srgb, metallic, rough_lo, rough_hi, wear_srgb, noise_scale,
#         brush_axis, emissive_rgb_lin, emissive_strength, bump_strength, style)
MAT_DEFS = {
    'Gunmetal':       ((0.54, 0.58, 0.64), 0.84, 0.28, 0.42, (0.82, 0.86, 0.90), 1.8, (1.0, 12.0, 1.0), (0, 0, 0), 0.0, 0.05, 'metal'),
    'DarkSteel':      ((0.42, 0.46, 0.52), 0.78, 0.34, 0.48, (0.72, 0.76, 0.80), 2.0, (1.0, 10.0, 1.0), (0, 0, 0), 0.0, 0.06, 'metal'),
    'RawSteel':       ((0.68, 0.71, 0.74), 0.96, 0.18, 0.28, (0.90, 0.92, 0.94), 2.4, (0.5, 16.0, 1.0), (0, 0, 0), 0.0, 0.04, 'blade'),
    'BladeEdge':      ((0.86, 0.88, 0.90), 0.98, 0.10, 0.16, (0.96, 0.97, 0.98), 2.6, (0.4, 20.0, 1.0), (0, 0, 0), 0.0, 0.02, 'blade'),
    'Chrome':         ((0.82, 0.85, 0.88), 0.98, 0.10, 0.16, (0.95, 0.96, 0.98), 2.0, (1.0, 14.0, 1.0), (0, 0, 0), 0.0, 0.02, 'metal'),
    'Copper':         ((0.80, 0.43, 0.22), 0.94, 0.22, 0.34, (0.95, 0.68, 0.44), 2.2, (1.0, 10.0, 1.0), (0, 0, 0), 0.0, 0.05, 'metal'),
    'Brass':          ((0.76, 0.60, 0.30), 0.92, 0.26, 0.38, (0.92, 0.78, 0.48), 2.4, (1.0, 8.0, 1.0), (0, 0, 0), 0.0, 0.07, 'metal'),
    'HazardYellow':   ((0.92, 0.68, 0.07), 0.08, 0.34, 0.48, (0.28, 0.30, 0.33), 2.8, (1.8, 1.8, 1.8), (0, 0, 0), 0.0, 0.07, 'paint'),
    'HazardStripe':   ((0.90, 0.66, 0.07), 0.08, 0.35, 0.49, (0.26, 0.28, 0.31), 2.8, (1.8, 1.8, 1.8), (0, 0, 0), 0.0, 0.06, 'stripe'),
    'RedEnamel':      ((0.82, 0.12, 0.08), 0.10, 0.32, 0.46, (0.42, 0.45, 0.48), 3.0, (2.2, 2.2, 2.2), (0, 0, 0), 0.0, 0.09, 'cast'),
    'ODPolymer':      ((0.34, 0.40, 0.24), 0.02, 0.58, 0.74, (0.46, 0.51, 0.35), 4.2, (2.6, 2.6, 2.6), (0, 0, 0), 0.0, 0.14, 'grip'),
    'BlackRubber':    ((0.18, 0.19, 0.21), 0.02, 0.62, 0.78, (0.30, 0.31, 0.34), 5.0, (3.0, 3.0, 3.0), (0, 0, 0), 0.0, 0.18, 'knurl'),
    'ArmorSlate':     ((0.44, 0.50, 0.58), 0.55, 0.32, 0.46, (0.74, 0.79, 0.84), 2.4, (1.4, 8.0, 1.4), (0, 0, 0), 0.0, 0.05, 'paint'),
    'PrismTeal':      ((0.16, 0.50, 0.56), 0.42, 0.36, 0.52, (0.56, 0.72, 0.76), 2.4, (1.4, 7.0, 1.4), (0, 0, 0), 0.0, 0.05, 'paint'),
    'LanceIndigo':    ((0.38, 0.18, 0.52), 0.48, 0.32, 0.46, (0.68, 0.54, 0.78), 2.4, (1.4, 8.0, 1.4), (0, 0, 0), 0.0, 0.05, 'paint'),
    'BFGOlive':       ((0.32, 0.52, 0.34), 0.34, 0.36, 0.50, (0.64, 0.76, 0.66), 2.4, (1.4, 7.0, 1.4), (0, 0, 0), 0.0, 0.06, 'paint'),
    'OpticGlass':     ((0.06, 0.24, 0.34), 0.35, 0.04, 0.08, (0.14, 0.36, 0.46), 2.0, (1.0, 1.0, 1.0), (0.04, 0.26, 0.36), 0.55, 0.01, 'glass'),
    'ShellBrass':     ((0.78, 0.59, 0.24), 0.92, 0.22, 0.34, (0.94, 0.78, 0.42), 2.4, (1.0, 8.0, 1.0), (0, 0, 0), 0.0, 0.04, 'metal'),
    'Ion':            ((0.15, 0.90, 1.00), 0.06, 0.14, 0.22, (0.60, 0.98, 1.00), 1.0, (1.0, 1.0, 1.0), (0.10, 0.85, 1.00), 4.0, 0.0, 'ion'),
    'IonPeak':        ((1.00, 0.58, 0.12), 0.06, 0.14, 0.22, (1.00, 0.82, 0.35), 1.0, (1.0, 1.0, 1.0), (1.00, 0.44, 0.05), 4.0, 0.0, 'ion'),
    'IonHot':         ((1.00, 0.80, 0.38), 0.06, 0.12, 0.20, (1.00, 0.94, 0.75), 1.0, (1.0, 1.0, 1.0), (1.00, 0.58, 0.10), 4.8, 0.0, 'ion'),
    'IonMagenta':     ((0.95, 0.24, 0.88), 0.06, 0.14, 0.22, (1.00, 0.60, 0.96), 1.0, (1.0, 1.0, 1.0), (0.92, 0.18, 0.85), 4.4, 0.0, 'ion'),
    'LEDGreen':       ((0.14, 0.96, 0.38), 0.05, 0.14, 0.22, (0.45, 1.00, 0.60), 1.0, (1.0, 1.0, 1.0), (0.08, 0.92, 0.28), 3.6, 0.0, 'ion'),
    'LEDAmber':       ((1.00, 0.56, 0.08), 0.05, 0.14, 0.22, (1.00, 0.78, 0.32), 1.0, (1.0, 1.0, 1.0), (1.00, 0.42, 0.04), 3.8, 0.0, 'ion'),
}


def make_mix_rgba(nodes, links, fac_out, col_a, col_b, blend='MIX', loc=(0, 0)):
    n = nodes.new('ShaderNodeMix')
    n.data_type = 'RGBA'
    n.blend_type = blend
    n.clamp_factor = True
    n.location = loc
    if isinstance(fac_out, (int, float)):
        n.inputs[0].default_value = float(fac_out)
    else:
        links.new(fac_out, n.inputs[0])
    if isinstance(col_a, (tuple, list)):
        n.inputs[6].default_value = (*col_a[:3], 1.0)
    else:
        links.new(col_a, n.inputs[6])
    if isinstance(col_b, (tuple, list)):
        n.inputs[7].default_value = (*col_b[:3], 1.0)
    else:
        links.new(col_b, n.inputs[7])
    return n.outputs[2]


def build_procedural_materials(ion_hex, ion_strength):
    ion_lin = hex_to_lin(ion_hex)
    mats = {}
    for name, spec in MAT_DEFS.items():
        (base_srgb, met, r_lo, r_hi, wear_srgb, nscale, brush_axis, em_rgb, em_str, bump_str, style) = spec
        if name == 'Ion':
            base_lin = ion_lin
            wear_lin = tuple(min(1.0, c * 1.15 + 0.12) for c in ion_lin)
            em_rgb = ion_lin
            em_str = ion_strength
        else:
            base_lin = srgb_to_lin(base_srgb)
            wear_lin = srgb_to_lin(wear_srgb)

        mat = bpy.data.materials.new(name)
        mat.use_nodes = True
        nt = mat.node_tree
        nodes = nt.nodes
        links = nt.links
        nodes.clear()

        out = nodes.new('ShaderNodeOutputMaterial')
        out.location = (780, 0)
        bsdf = nodes.new('ShaderNodeBsdfPrincipled')
        bsdf.location = (450, 0)
        links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])

        if style == 'ion':
            bsdf.inputs['Base Color'].default_value = (*base_lin, 1.0)
            bsdf.inputs['Metallic'].default_value = met
            bsdf.inputs['Roughness'].default_value = r_lo
            bsdf.inputs['Emission Color'].default_value = (*em_rgb, 1.0)
            bsdf.inputs['Emission Strength'].default_value = em_str
            mats[name] = mat
            continue

        # Object-space coords in cm (weapon is ~35-70 units long)
        tc = nodes.new('ShaderNodeTexCoord')
        tc.location = (-1200, 0)
        mp = nodes.new('ShaderNodeMapping')
        mp.location = (-1000, 0)
        mp.inputs['Scale'].default_value = brush_axis
        links.new(tc.outputs['Object'], mp.inputs['Vector'])

        # Fine directional brush / micro-grain noise (NO blurry camo blotches!)
        n_fine = nodes.new('ShaderNodeTexNoise')
        n_fine.location = (-780, 120)
        n_fine.inputs['Scale'].default_value = nscale * 1.4
        n_fine.inputs['Detail'].default_value = 8.0
        n_fine.inputs['Roughness'].default_value = 0.58
        links.new(mp.outputs['Vector'], n_fine.inputs['Vector'])

        # High-frequency micro-wear mask (fine scratches & patina, NEVER cow-spot clouds!)
        n_macro = nodes.new('ShaderNodeTexNoise')
        n_macro.location = (-780, -160)
        n_macro.inputs['Scale'].default_value = 1.65
        n_macro.inputs['Detail'].default_value = 9.0
        n_macro.inputs['Roughness'].default_value = 0.66
        links.new(tc.outputs['Object'], n_macro.inputs['Vector'])

        # Geometry Pointiness + AO for crisp edge-wear chipping & crevice depth
        geo = nodes.new('ShaderNodeNewGeometry')
        geo.location = (-980, 380)
        ao = nodes.new('ShaderNodeAmbientOcclusion')
        ao.location = (-780, 420)
        ao.samples = 8
        ao.inputs['Distance'].default_value = 2.2

        # Sharp razor-thin edge wear STRICTLY on real geometric bevel edges!
        edge_add = nodes.new('ShaderNodeMath')
        edge_add.operation = 'SUBTRACT'
        edge_add.location = (-600, 340)
        edge_add.inputs[1].default_value = 0.538
        links.new(geo.outputs['Pointiness'], edge_add.inputs[0])

        edge_pos = nodes.new('ShaderNodeMath')
        edge_pos.operation = 'MAXIMUM'
        edge_pos.inputs[1].default_value = 0.0
        edge_pos.location = (-480, 340)
        links.new(edge_add.outputs[0], edge_pos.inputs[0])

        edge_mod = nodes.new('ShaderNodeMath')
        edge_mod.operation = 'MULTIPLY'
        edge_mod.location = (-360, 340)
        links.new(edge_pos.outputs[0], edge_mod.inputs[0])
        links.new(n_macro.outputs['Fac'], edge_mod.inputs[1])

        edge_ramp = nodes.new('ShaderNodeValToRGB')
        edge_ramp.location = (-230, 340)
        el = edge_ramp.color_ramp.elements
        if style in ('paint', 'stripe', 'cast'):
            el[0].position = 0.015
            el[1].position = 0.028
        elif style in ('knurl', 'grip'):
            el[0].position = 0.025
            el[1].position = 0.050
        else:
            el[0].position = 0.012
            el[1].position = 0.032
        links.new(edge_mod.outputs[0], edge_ramp.inputs['Fac'])

        # Clean subtle albedo breakup (NO harsh dark blotches!)
        col_dark = tuple(c * 0.88 for c in base_lin)
        col_light = tuple(min(1.0, c * 1.09) for c in base_lin)
        base_var = make_mix_rgba(nodes, links, n_fine.outputs['Fac'], col_dark, col_light, loc=(-320, 120))

        # Diagonal hazard stripes on HazardStripe slots!
        if style == 'stripe':
            sep = nodes.new('ShaderNodeSeparateXYZ')
            sep.location = (-980, -400)
            links.new(tc.outputs['Object'], sep.inputs['Vector'])
            add_xz = nodes.new('ShaderNodeMath')
            add_xz.operation = 'ADD'
            add_xz.location = (-780, -420)
            links.new(sep.outputs['X'], add_xz.inputs[0])
            links.new(sep.outputs['Z'], add_xz.inputs[1])
            wave = nodes.new('ShaderNodeMath')
            wave.operation = 'PINGPONG'
            wave.inputs[1].default_value = 1.60
            wave.location = (-600, -420)
            links.new(add_xz.outputs[0], wave.inputs[0])
            sramp = nodes.new('ShaderNodeValToRGB')
            sramp.location = (-440, -420)
            sramp.color_ramp.interpolation = 'CONSTANT'
            sramp.color_ramp.elements[0].position = 0.0
            sramp.color_ramp.elements[1].position = 0.80
            links.new(wave.outputs[0], sramp.inputs['Fac'])
            black_lin = srgb_to_lin((0.085, 0.09, 0.095))
            base_var = make_mix_rgba(nodes, links, sramp.outputs['Color'], base_var, black_lin, loc=(-120, 140))

        # Very subtle micro-dust patina (never turns bright yellow/red into camo!)
        grime_col = tuple(c * 0.80 for c in base_lin)
        grime_ramp = nodes.new('ShaderNodeValToRGB')
        grime_ramp.location = (-400, -140)
        grime_ramp.color_ramp.elements[0].position = 0.66
        grime_ramp.color_ramp.elements[1].position = 0.88
        links.new(n_macro.outputs['Fac'], grime_ramp.inputs['Fac'])
        base_grime = make_mix_rgba(nodes, links, grime_ramp.outputs['Color'], base_var, grime_col, loc=(-40, 40))

        # Gentle crevice AO darkening (keeps rear plates readable in 1P!)
        ao_ramp = nodes.new('ShaderNodeMapRange')
        ao_ramp.location = (-400, 520)
        ao_ramp.inputs['From Min'].default_value = 0.15
        ao_ramp.inputs['From Max'].default_value = 1.0
        ao_ramp.inputs['To Min'].default_value = 0.76
        ao_ramp.inputs['To Max'].default_value = 1.0
        links.new(ao.outputs['AO'], ao_ramp.inputs['Value'])
        base_ao = make_mix_rgba(nodes, links, 1.0, base_grime, ao_ramp.outputs['Result'], blend='MULTIPLY', loc=(100, 100))

        # Apply chipped / burnished edge wear
        final_col = make_mix_rgba(nodes, links, edge_ramp.outputs['Color'], base_ao, wear_lin, loc=(260, 160))
        links.new(final_col, bsdf.inputs['Base Color'])

        # Metallic: chipped paint exposes bare metal!
        if style in ('paint', 'stripe', 'cast'):
            m_map = nodes.new('ShaderNodeMapRange')
            m_map.location = (220, -20)
            m_map.inputs['To Min'].default_value = met
            m_map.inputs['To Max'].default_value = 0.90
            links.new(edge_ramp.outputs['Color'], m_map.inputs['Value'])
            links.new(m_map.outputs['Result'], bsdf.inputs['Metallic'])
        else:
            bsdf.inputs['Metallic'].default_value = met

        # Roughness variation from fine noise + macro grime + burnished edges
        r_map = nodes.new('ShaderNodeMapRange')
        r_map.location = (40, -180)
        r_map.inputs['To Min'].default_value = r_lo
        r_map.inputs['To Max'].default_value = r_hi
        links.new(n_fine.outputs['Fac'], r_map.inputs['Value'])
        r_edge = nodes.new('ShaderNodeMix')
        r_edge.data_type = 'FLOAT'
        r_edge.location = (240, -180)
        links.new(edge_ramp.outputs['Color'], r_edge.inputs[0])
        links.new(r_map.outputs['Result'], r_edge.inputs[2])
        r_edge.inputs[3].default_value = max(0.14, r_lo * 0.72)
        links.new(r_edge.outputs[0], bsdf.inputs['Roughness'])

        # Clearcoat slightly on painted metal / glass
        if 'Coat Weight' in bsdf.inputs:
            if style == 'glass':
                bsdf.inputs['Coat Weight'].default_value = 1.0
                bsdf.inputs['Coat Roughness'].default_value = 0.04
            elif style in ('paint', 'cast'):
                bsdf.inputs['Coat Weight'].default_value = 0.25
                bsdf.inputs['Coat Roughness'].default_value = 0.28

        if em_str > 0.0:
            bsdf.inputs['Emission Color'].default_value = (*em_rgb, 1.0)
            bsdf.inputs['Emission Strength'].default_value = em_str

        # Bump map (knurled grip, cast iron, brushed grain, blade lines)
        if bump_str > 0.0:
            bump = nodes.new('ShaderNodeBump')
            bump.location = (250, -360)
            bump.inputs['Strength'].default_value = bump_str
            bump.inputs['Distance'].default_value = 0.08
            if style == 'knurl':
                vor = nodes.new('ShaderNodeTexVoronoi')
                vor.location = (-440, -360)
                vor.inputs['Scale'].default_value = 3.2
                vor.inputs['Randomness'].default_value = 0.08
                links.new(tc.outputs['Object'], vor.inputs['Vector'])
                links.new(vor.outputs['Distance'], bump.inputs['Height'])
            else:
                links.new(n_fine.outputs['Fac'], bump.inputs['Height'])
            links.new(bump.outputs['Normal'], bsdf.inputs['Normal'])

        mats[name] = mat
    return mats


# ---------------------------------------------------------------------------
# Clean Hard-Surface Manifold Geometry Builder (cm, +X forward, +Z up)
# Every primitive is a closed manifold with optional sharp chamfer bevels!
# ---------------------------------------------------------------------------
class GeoBuilder:
    def __init__(self):
        self.v = []
        self.f = []
        self.m = []

    def add_bm(self, bm, mat, edge_bevel=0.0, segs=2, angle_min=0.52):
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        if edge_bevel > 0.0:
            edges = [e for e in bm.edges if e.is_manifold and e.calc_face_angle(0.0) > angle_min]
            if edges:
                bmesh.ops.bevel(
                    bm, geom=edges, offset=edge_bevel, segments=segs,
                    profile=0.55, affect='EDGES', clamp_overlap=True,
                )
        bm.verts.ensure_lookup_table()
        bm.verts.index_update()
        base = len(self.v)
        self.v.extend([tuple(v.co) for v in bm.verts])
        for poly in bm.faces:
            if poly.calc_area() > 1e-8:
                self.f.append(tuple(base + v.index for v in poly.verts))
                self.m.append(mat)
        bm.free()

    def box(self, cx, cy, cz, sx, sy, sz, mat, bevel=0.12, segs=2, rot=None):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        mat_x = Matrix.Diagonal((sx, sy, sz, 1.0))
        if rot is not None:
            mat_x = Euler(rot, 'XYZ').to_matrix().to_4x4() @ mat_x
        mat_x = Matrix.Translation((cx, cy, cz)) @ mat_x
        bmesh.ops.transform(bm, matrix=mat_x, verts=bm.verts[:])
        self.add_bm(bm, mat, edge_bevel=bevel, segs=segs)

    def prism_xz(self, pts_xz, y0, y1, mat, bevel=0.10, segs=2, xform=None):
        """Extrude a 2D (x, z) polygon from y0 to y1 as a clean closed solid."""
        bm = bmesh.new()
        n = len(pts_xz)
        v0 = [bm.verts.new((x, y0, z)) for (x, z) in pts_xz]
        v1 = [bm.verts.new((x, y1, z)) for (x, z) in pts_xz]
        bm.faces.new(v0)
        bm.faces.new(list(reversed(v1)))
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new([v0[i], v0[j], v1[j], v1[i]])
        if xform is not None:
            bmesh.ops.transform(bm, matrix=xform, verts=bm.verts[:])
        self.add_bm(bm, mat, edge_bevel=bevel, segs=segs)

    def loft_x(self, sections, mat, bevel=0.06, segs=1, cap=True):
        """Loft a list of (x, ring_yz_pts) cross-sections along +X (equal vertex count)."""
        bm = bmesh.new()
        rings = [[bm.verts.new((x, y, z)) for (y, z) in pts] for (x, pts) in sections]
        n = len(rings[0])
        for a, b in zip(rings[:-1], rings[1:]):
            for i in range(n):
                j = (i + 1) % n
                bm.faces.new([a[i], b[i], b[j], a[j]])
        if cap:
            bm.faces.new(list(reversed(rings[0])))
            bm.faces.new(rings[-1])
        self.add_bm(bm, mat, edge_bevel=bevel, segs=segs)

    def cyl(self, cx, cy, cz, length, r_outer, r_inner=0.0, mat='Gunmetal',
            n=28, axis='X', bevel=0.05, segs=1, phase=0.0, r_outer2=None, r_inner2=None, rot=None):
        """Solid cylinder OR true hollow tube along X/Y/Z axis (supports taper!)."""
        r_o2 = r_outer if r_outer2 is None else r_outer2
        r_i2 = r_inner if r_inner2 is None else r_inner2
        half = length * 0.5
        bm = bmesh.new()
        angs = [phase + tau * i / n for i in range(n)]
        if r_inner <= 1e-5 and r_i2 <= 1e-5:
            r0 = [bm.verts.new((-half, r_outer * cos(a), r_outer * sin(a))) for a in angs]
            r1 = [bm.verts.new((half, r_o2 * cos(a), r_o2 * sin(a))) for a in angs]
            for i in range(n):
                j = (i + 1) % n
                bm.faces.new([r0[i], r1[i], r1[j], r0[j]])
            bm.faces.new(list(reversed(r0)))
            bm.faces.new(r1)
        else:
            ri0 = max(0.02, r_inner)
            ri1 = max(0.02, r_i2)
            o0 = [bm.verts.new((-half, r_outer * cos(a), r_outer * sin(a))) for a in angs]
            o1 = [bm.verts.new((half, r_o2 * cos(a), r_o2 * sin(a))) for a in angs]
            i0 = [bm.verts.new((-half, ri0 * cos(a), ri0 * sin(a))) for a in angs]
            i1 = [bm.verts.new((half, ri1 * cos(a), ri1 * sin(a))) for a in angs]
            for i in range(n):
                j = (i + 1) % n
                bm.faces.new([o0[i], o1[i], o1[j], o0[j]])
                bm.faces.new([i1[i], i0[i], i0[j], i1[j]])
                bm.faces.new([o0[i], o0[j], i0[j], i0[i]])
                bm.faces.new([o1[j], o1[i], i1[i], i1[j]])

        xf = Matrix.Identity(4)
        if axis == 'Y':
            xf = Matrix.Rotation(pi * 0.5, 4, 'Z')
        elif axis == 'Z':
            xf = Matrix.Rotation(-pi * 0.5, 4, 'Y')
        if rot is not None:
            xf = Euler(rot, 'XYZ').to_matrix().to_4x4() @ xf
        xf = Matrix.Translation((cx, cy, cz)) @ xf
        bmesh.ops.transform(bm, matrix=xf, verts=bm.verts[:])
        self.add_bm(bm, mat, edge_bevel=bevel, segs=segs, angle_min=0.72)

    def arc_band(self, cx, cy, cz, length, r_in, r_out, a0_deg, a1_deg, mat, n=12, bevel=0.04, axis='X'):
        """Extruded circular arc segment (great for shrouds, emitter petals, ribs)."""
        half = length * 0.5
        bm = bmesh.new()
        a0, a1 = radians(a0_deg), radians(a1_deg)
        angs = [a0 + (a1 - a0) * i / n for i in range(n + 1)]
        o0 = [bm.verts.new((-half, r_out * cos(a), r_out * sin(a))) for a in angs]
        o1 = [bm.verts.new((half, r_out * cos(a), r_out * sin(a))) for a in angs]
        i0 = [bm.verts.new((-half, r_in * cos(a), r_in * sin(a))) for a in angs]
        i1 = [bm.verts.new((half, r_in * cos(a), r_in * sin(a))) for a in angs]
        for i in range(n):
            bm.faces.new([o0[i], o1[i], o1[i + 1], o0[i + 1]])
            bm.faces.new([i1[i], i0[i], i0[i + 1], i1[i + 1]])
            bm.faces.new([o0[i], o0[i + 1], i0[i + 1], i0[i]])
            bm.faces.new([o1[i + 1], o1[i], i1[i], i1[i + 1]])
        bm.faces.new([o0[0], i0[0], i1[0], o1[0]])
        bm.faces.new([o1[-1], i1[-1], i0[-1], o0[-1]])
        xf = Matrix.Identity(4)
        if axis == 'Y':
            xf = Matrix.Rotation(pi * 0.5, 4, 'Z')
        elif axis == 'Z':
            xf = Matrix.Rotation(-pi * 0.5, 4, 'Y')
        xf = Matrix.Translation((cx, cy, cz)) @ xf
        bmesh.ops.transform(bm, matrix=xf, verts=bm.verts[:])
        self.add_bm(bm, mat, edge_bevel=bevel, segs=1, angle_min=0.72)

    def pipe(self, pts, r, mat, n=12):
        """Swept solid cylindrical hose/strut along a polyline of 3D points."""
        bm = bmesh.new()
        rings = []
        for idx, p in enumerate(pts):
            pv = Vector(p)
            if idx == 0:
                t = (Vector(pts[1]) - pv).normalized()
            elif idx == len(pts) - 1:
                t = (pv - Vector(pts[-2])).normalized()
            else:
                t = (Vector(pts[idx + 1]) - Vector(pts[idx - 1])).normalized()
            up = Vector((0, 0, 1)) if abs(t.z) < 0.9 else Vector((0, 1, 0))
            b1 = t.cross(up).normalized()
            b2 = t.cross(b1).normalized()
            rings.append([bm.verts.new(pv + (b1 * cos(tau * k / n) + b2 * sin(tau * k / n)) * r) for k in range(n)])
        for a, b in zip(rings[:-1], rings[1:]):
            for k in range(n):
                j = (k + 1) % n
                bm.faces.new([a[k], b[k], b[j], a[j]])
        bm.faces.new(list(reversed(rings[0])))
        bm.faces.new(rings[-1])
        self.add_bm(bm, mat, edge_bevel=0.0, segs=1)

    def rod(self, p0, p1, r, mat, n=14):
        """Straight structural strut/rod between two exact 3D points."""
        v0, v1 = Vector(p0), Vector(p1)
        d = v1 - v0
        ln = d.length
        if ln < 1e-4:
            return
        mid = (v0 + v1) * 0.5
        t = d.normalized()
        q = Vector((1, 0, 0)).rotation_difference(t)
        bm = bmesh.new()
        angs = [tau * i / n for i in range(n)]
        r0 = [bm.verts.new((-ln * 0.5, r * cos(a), r * sin(a))) for a in angs]
        r1 = [bm.verts.new((ln * 0.5, r * cos(a), r * sin(a))) for a in angs]
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new([r0[i], r1[i], r1[j], r0[j]])
        bm.faces.new(list(reversed(r0)))
        bm.faces.new(r1)
        xf = Matrix.Translation(mid) @ q.to_matrix().to_4x4()
        bmesh.ops.transform(bm, matrix=xf, verts=bm.verts[:])
        self.add_bm(bm, mat, edge_bevel=0.0, segs=1)

    def bolt(self, cx, cy, cz, r=0.34, h=0.28, axis='Y', mat='DarkSteel', n=6):
        self.cyl(cx, cy, cz, h, r, 0.0, mat=mat, n=n, axis=axis, bevel=0.04, segs=1)

    def to_object(self, name, mats, pivot=(0.0, 0.0, 0.0)):
        me = bpy.data.meshes.new(name)
        pv = Vector(pivot)
        me.from_pydata([Vector(p) - pv for p in self.v], [], self.f)
        me.update()
        used = []
        seen = set()
        for mname in self.m:
            if mname not in seen:
                seen.add(mname)
                used.append(mname)
        idx_map = {k: i for i, k in enumerate(used)}
        for k in used:
            me.materials.append(mats[k])
        for poly, mname in zip(me.polygons, self.m):
            poly.material_index = idx_map[mname]
            poly.use_smooth = True
        me.set_sharp_from_angle(angle=radians(46))
        obj = bpy.data.objects.new(name, me)
        obj.location = pv
        bpy.context.scene.collection.objects.link(obj)
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        wn = obj.modifiers.new('WN', 'WEIGHTED_NORMAL')
        wn.keep_sharp = True
        wn.weight = 60
        bpy.ops.object.modifier_apply(modifier=wn.name)
        return obj


# ---------------------------------------------------------------------------
# Reusable Hard-Surface Sub-Assemblies
# ---------------------------------------------------------------------------
def add_pistol_grip(g, gx, gz_top, gz_bot, width=3.8, frame_mat='DarkSteel',
                    grip_mat='BlackRubber', accent_mat=None, angle_deg=16.0):
    """Chunky weapon-scaled ergonomic molded grip + gusseted trigger guard + trigger shoe."""
    h = gz_top - gz_bot
    ang = radians(angle_deg)
    # Beefy sculpted angled grip spine (real rifle/heavy-cannon heft, never a skinny stick!)
    pts = []
    for i in range(7):
        t = i / 6.0
        z = gz_top - t * h
        back_swell = -0.35 * sin(t * pi)
        x = gx - t * h * math.tan(ang) - 3.35 + back_swell
        pts.append((x, z))
    pts.append((gx - h * math.tan(ang) + 2.65, gz_bot))
    for i in range(5, 0, -1):
        t = i / 6.0
        z = gz_top - t * h
        groove = 0.34 * sin(i * pi * 0.95)
        x = gx - t * h * math.tan(ang) + 2.35 + groove
        pts.append((x, z))
    pts.append((gx + 2.45, gz_top))
    g.prism_xz(pts, -width * 0.50, width * 0.50, grip_mat, bevel=0.45, segs=2)

    # Molded frame backstrap collar + flared heel cap
    hx = gx - h * math.tan(ang) - 0.35
    g.box(hx, 0.0, gz_bot + 0.55, 6.6, width * 1.12, 1.25, accent_mat or frame_mat, bevel=0.18, rot=(0, ang, 0))
    # Rear gusset connecting grip backstrap solidly into receiver underside
    gusset = [
        (gx - 4.2, gz_top + 0.8),
        (gx - 1.2, gz_top + 0.8),
        (gx - 2.2, gz_top - 2.6),
        (gx - 3.4, gz_top - 1.2),
    ]
    g.prism_xz(gusset, -width * 0.42, width * 0.42, frame_mat, bevel=0.12, segs=1)
    # Side grip reinforcement cheek plates & brass rivets
    for s in (-1, 1):
        g.box(gx - 0.40 * h * math.tan(ang) - 0.4, s * width * 0.50, gz_top - 0.48 * h, 2.8, 0.32, h * 0.66,
              frame_mat, bevel=0.08, rot=(0, ang, 0))
        g.bolt(gx - 0.72 * h * math.tan(ang) - 0.4, s * width * 0.58, gz_bot + 1.8, r=0.28, h=0.24, mat='Brass')
    # Heavy solid trigger housing block & gusseted trigger guard
    g.box(gx + 2.2, 0.0, gz_top - 0.35, 7.8, width * 0.96, 2.1, frame_mat, bevel=0.16)
    guard = [
        (gx + 0.6, gz_top - 4.6),
        (gx + 5.2, gz_top - 4.6),
        (gx + 6.3, gz_top - 3.0),
        (gx + 6.3, gz_top - 0.6),
        (gx + 5.3, gz_top - 0.6),
        (gx + 5.3, gz_top - 2.7),
        (gx + 4.6, gz_top - 3.6),
        (gx + 0.6, gz_top - 3.6),
    ]
    g.prism_xz(guard, -1.05, 1.05, frame_mat, bevel=0.12, segs=1)
    # Curved brass trigger shoe
    trig = [
        (gx + 2.75, gz_top - 0.6),
        (gx + 3.55, gz_top - 0.6),
        (gx + 3.05, gz_top - 3.1),
        (gx + 2.35, gz_top - 2.9),
    ]
    g.prism_xz(trig, -0.50, 0.50, 'Brass', bevel=0.06, segs=1)


def add_charge_gauge_5bar(g, x, y, z, side=1, bars_on=5, mat_bar='Ion', mat_peak='IonPeak', scale=1.0):
    """Recessed beveled 5-bar glowing charge gauge bezel on left/right flank or rear."""
    bw = 5.2 * scale
    bh = 1.9 * scale
    bd = 0.55 * scale
    if side in (-1, 1):
        yc = y + side * bd * 0.4
        g.box(x, yc, z, bw + 0.8 * scale, bd, bh + 0.7 * scale, 'DarkSteel', bevel=0.10 * scale, segs=1)
        g.box(x, yc + side * 0.08 * scale, z, bw + 0.1 * scale, bd * 0.7, bh + 0.05 * scale, 'Gunmetal', bevel=0.05 * scale, segs=1)
        for i in range(5):
            bx = x - bw * 0.4 + i * (bw * 0.2)
            bm = mat_peak if (i == 4 and bars_on >= 5) else (mat_bar if i < bars_on else 'DarkSteel')
            g.box(bx, yc + side * 0.28 * scale, z, bw * 0.135, 0.24 * scale, bh * 0.68, bm, bevel=0.03 * scale, segs=1)
    else:
        # Rear-facing gauge (visible straight in 1P POV!)
        xc = x - bd * 0.4
        g.box(xc, y, z, bd, bw + 0.8 * scale, bh + 0.7 * scale, 'DarkSteel', bevel=0.10 * scale, segs=1)
        for i in range(5):
            by = y - bw * 0.4 + i * (bw * 0.2)
            bm = mat_peak if (i == 4 and bars_on >= 5) else (mat_bar if i < bars_on else 'DarkSteel')
            g.box(xc - 0.28 * scale, by, z, 0.24 * scale, bw * 0.135, bh * 0.68, bm, bevel=0.03 * scale, segs=1)


def add_picatinny_rail(g, x0, x1, y, z, width=2.2, mat='DarkSteel', pitch=1.15):
    """Crisp machined Picatinny top rail with evenly spaced slots."""
    cx = (x0 + x1) * 0.5
    ln = x1 - x0
    g.box(cx, y, z, ln, width, 0.46, mat, bevel=0.06, segs=1)
    n = max(2, int(ln / pitch))
    step = ln / n
    for i in range(n):
        rx = x0 + (i + 0.5) * step
        g.box(rx, y, z + 0.42, step * 0.56, width * 1.12, 0.40, mat, bevel=0.05, segs=1)


# ---------------------------------------------------------------------------
# 1. SM_Knot — Authentic M9 Bayonet / Backstab Combat Knife (NO PISTOL GRIP!)
# ---------------------------------------------------------------------------
def build_knot(body, act):
    mx, my, mz = WEAPON_SPECS['Knot']['muzzle_cm']
    gx, gy, gz = WEAPON_SPECS['Knot']['grip_r_cm']  # (0, 0, -5.0)
    # Build knife in local frame where s=0 is mid-handle (grip center), +s goes to blade tip!
    tip_vec = Vector((mx - gx, my - gy, mz - gz))
    s_tip = tip_vec.length  # ~29.92 cm exact M9 length from palm center!
    pitch = -atan2(tip_vec.z, tip_vec.x)  # rotate around Y so local +X points directly to tip_vec
    xf = Matrix.Translation((gx, gy, gz)) @ Matrix.Rotation(pitch, 4, 'Y')

    def t_box(sx, sy, sz, lx, ly, lz, mat, bevel=0.06, segs=2, lrot=None):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        m = Matrix.Diagonal((sx, sy, sz, 1.0))
        if lrot:
            m = Euler(lrot, 'XYZ').to_matrix().to_4x4() @ m
        m = xf @ Matrix.Translation((lx, ly, lz)) @ m
        bmesh.ops.transform(bm, matrix=m, verts=bm.verts[:])
        body.add_bm(bm, mat, edge_bevel=bevel, segs=segs)

    def t_cyl(lx, ly, lz, ln, ro, ri, mat, n=28, axis='X', target=body, bevel=0.04):
        bm = bmesh.new()
        angs = [tau * i / n for i in range(n)]
        half = ln * 0.5
        if ri <= 1e-4:
            r0 = [bm.verts.new((-half, ro * cos(a), ro * sin(a))) for a in angs]
            r1 = [bm.verts.new((half, ro * cos(a), ro * sin(a))) for a in angs]
            for i in range(n):
                j = (i + 1) % n
                bm.faces.new([r0[i], r1[i], r1[j], r0[j]])
            bm.faces.new(list(reversed(r0)))
            bm.faces.new(r1)
        else:
            o0 = [bm.verts.new((-half, ro * cos(a), ro * sin(a))) for a in angs]
            o1 = [bm.verts.new((half, ro * cos(a), ro * sin(a))) for a in angs]
            i0 = [bm.verts.new((-half, ri * cos(a), ri * sin(a))) for a in angs]
            i1 = [bm.verts.new((half, ri * cos(a), ri * sin(a))) for a in angs]
            for i in range(n):
                j = (i + 1) % n
                bm.faces.new([o0[i], o1[i], o1[j], o0[j]])
                bm.faces.new([i1[i], i0[i], i0[j], i1[j]])
                bm.faces.new([o0[i], o0[j], i0[j], i0[i]])
                bm.faces.new([o1[j], o1[i], i1[i], i1[j]])
        am = Matrix.Identity(4)
        if axis == 'Y':
            am = Matrix.Rotation(pi * 0.5, 4, 'Z')
        elif axis == 'Z':
            am = Matrix.Rotation(-pi * 0.5, 4, 'Y')
        bmesh.ops.transform(bm, matrix=xf @ Matrix.Translation((lx, ly, lz)) @ am, verts=bm.verts[:])
        target.add_bm(bm, mat, edge_bevel=bevel, segs=1, angle_min=0.72)

    # 1. Ergonomic oval ribbed olive-drab & black tactical M9 handle (s = -6.8 .. +7.0)
    # ZERO pistol grip — pure straight cylindrical-oval combat knife handle!
    handle_secs = []
    for k in range(13):
        t = k / 12.0
        s = -6.8 + t * 13.8
        # Ergonomic swell at palm center + slight taper near pommel & guard
        swell = 1.0 + 0.14 * sin(t * pi)
        # Ribbed grooves carved directly into geometry!
        rib = 0.88 if (k % 2 == 1 and 1 < k < 11) else 1.0
        ry = 1.48 * swell * rib
        rz = 1.98 * swell * rib
        pts = [(ry * cos(tau * i / 20), rz * sin(tau * i / 20)) for i in range(20)]
        handle_secs.append((s, pts))
    bm_h = bmesh.new()
    rings = [[bm_h.verts.new((s, y, z)) for (y, z) in pts] for (s, pts) in handle_secs]
    for a, b in zip(rings[:-1], rings[1:]):
        for i in range(20):
            j = (i + 1) % 20
            bm_h.faces.new([a[i], b[i], b[j], a[j]])
    bm_h.faces.new(list(reversed(rings[0])))
    bm_h.faces.new(rings[-1])
    bmesh.ops.transform(bm_h, matrix=xf, verts=bm_h.verts[:])
    body.add_bm(bm_h, 'ODPolymer', edge_bevel=0.04, segs=1, angle_min=0.65)

    # Full-tang dark steel spine recessed completely inside the oval handle (no clipping!)
    t_box(12.2, 0.38, 2.40, 0.0, 0.0, 0.0, 'DarkSteel', bevel=0.05, segs=1)

    # 2. Profiled chamfered steel bayonet pommel & latching lug (s = -9.1 .. -6.8)
    t_box(2.3, 3.05, 4.10, -7.95, 0.0, -0.05, 'DarkSteel', bevel=0.34, segs=2)
    t_box(0.85, 3.25, 4.45, -9.10, 0.0, -0.08, 'Gunmetal', bevel=0.22, segs=2)
    # Rear bayonet lug ears + integrated lanyard bar
    for s in (-1, 1):
        t_box(1.3, 0.50, 1.85, -9.35, s * 0.95, 0.85, 'Gunmetal', bevel=0.10, segs=1)
    t_cyl(-9.75, 0.0, -1.15, 0.46, 0.72, 0.40, 'DarkSteel', n=16, axis='Y', bevel=0.04)
    # Action: sliding bayonet latch collar + release button!
    t_box(1.15, 3.38, 1.95, -7.85, 0.0, 1.45, 'Gunmetal', bevel=0.12, segs=1)
    bm_act = bmesh.new()
    bmesh.ops.create_cube(bm_act, size=1.0)
    bmesh.ops.transform(
        bm_act,
        matrix=xf @ Matrix.Translation((-7.05, 0.0, 0.0)) @ Matrix.Diagonal((0.62, 3.32, 4.25, 1.0)),
        verts=bm_act.verts[:],
    )
    act.add_bm(bm_act, 'Gunmetal', edge_bevel=0.12, segs=1)
    # Clean flush recessed Ion tactical bar on crossguard collar (satisfies mandatory Ion slot!)
    t_box(0.45, 0.14, 0.85, 7.65, 1.66, 0.85, 'Ion', bevel=0.02, segs=1)
    t_box(0.45, 0.14, 0.85, 7.65, -1.66, 0.85, 'Ion', bevel=0.02, segs=1)

    # 3. Profiled beveled steel crossguard + authentic upper barrel mounting ring (s = 7.0 .. 8.3)
    t_box(1.22, 3.22, 8.20, 7.65, 0.0, 0.55, 'DarkSteel', bevel=0.28, segs=2)
    # Lower rounded quillon finger guard stop
    t_box(1.45, 2.75, 1.25, 7.75, 0.0, -3.20, 'Gunmetal', bevel=0.22, segs=2)
    # Upper hollow circular bayonet muzzle ring (iconic M9 silhouette!)
    t_cyl(7.65, 0.0, 4.45, 1.18, 1.68, 1.12, 'DarkSteel', n=24, bevel=0.08)

    # 4. Clip-point fullered & serrated M9 steel blade (s = 8.3 .. s_tip = 29.92)
    # Single continuous closed-manifold loft (ZERO internal dividing caps or material jump seams!)
    # Material is assigned per grind-plane face: RawSteel flats/spine, BladeEdge honed cutting bevel.
    blade_len = s_tip - 8.3  # ~21.62 cm
    s_clip = 8.3 + blade_len * 0.56   # ~20.4 cm where clip-point swedge begins sloping smoothly
    s_belly = 8.3 + blade_len * 0.60  # smooth upward belly sweep into needle point

    def smooth01(t):
        t = max(0.0, min(1.0, t))
        return t * t * (3.0 - 2.0 * t)

    def blade_station(s):
        # Smooth continuous dorsal spine profile
        if s <= s_clip:
            tc = (s - 8.3) / (s_clip - 8.3)
            z_top = 2.05 - 0.07 * tc
        else:
            tc = (s - s_clip) / (s_tip - s_clip)
            # Gentle concave-to-straight clip-point dive meeting tip cleanly at z=0.018
            z_top = 1.98 * (1.0 - tc ** 1.08) + 0.018 * (tc ** 1.08)

        # Smooth continuous cutting-edge belly profile
        if s <= s_belly:
            tb = (s - 8.3) / (s_belly - 8.3)
            z_bot = -2.20 - 0.06 * sin(tb * pi)
        else:
            tb = (s - s_belly) / (s_tip - s_belly)
            z_bot = -2.20 * (1.0 - smooth01(tb) * 0.65 - tb * 0.35) - 0.018 * tb

        # Grind shoulder line rides smoothly midway up the blade, converging proportionally to tip
        h_span = z_top - z_bot
        z_mid = z_bot + h_span * 0.28

        # Cross-section thickness stays planar along body, then tapers monotonically (smooth cosine) to tip
        if s <= s_clip:
            tt = 0.0
        else:
            tt = (s - s_clip) / (s_tip - s_clip)
        taper = 0.5 * (1.0 + cos(pi * (tt ** 1.35)))
        th_sh = max(0.018, 0.34 * (0.05 + 0.95 * taper))
        th_sp = max(0.014, 0.33 * (0.04 + 0.96 * taper))
        th_ed = max(0.008, 0.016 * (0.50 + 0.50 * taper))

        # 6-point symmetric flat-ground blade ring:
        # 0:spine_L, 1:spine_R, 2:shoulder_R, 3:edge_R, 4:edge_L, 5:shoulder_L
        return [
            Vector((s, -th_sp, z_top)),
            Vector((s,  th_sp, z_top)),
            Vector((s,  th_sh, z_mid)),
            Vector((s,  th_ed, z_bot)),
            Vector((s, -th_ed, z_bot)),
            Vector((s, -th_sh, z_mid)),
        ]

    # Sample evenly along main blade + denser smooth stations through clip-point tip taper
    blade_s = [8.3, 12.0, 16.0, s_clip]
    for k in range(1, 10):
        blade_s.append(s_clip + (s_tip - s_clip) * (k / 10.0))
    blade_s.append(s_tip)

    bm_b = bmesh.new()
    b_rings = [[bm_b.verts.new(p) for p in blade_station(s)] for s in blade_s]
    # Face material map: 0-1 spine (RawSteel), 1-2 right flat (RawSteel),
    # 2-3 right bevel (BladeEdge), 3-4 edge micro-flat (BladeEdge),
    # 4-5 left bevel (BladeEdge), 5-0 left flat (RawSteel)
    face_mats = ['RawSteel', 'RawSteel', 'BladeEdge', 'BladeEdge', 'BladeEdge', 'RawSteel']
    b_face_mat = []
    for a, b in zip(b_rings[:-1], b_rings[1:]):
        for i in range(6):
            j = (i + 1) % 6
            bm_b.faces.new([a[i], b[i], b[j], a[j]])
            b_face_mat.append(face_mats[i])
    # Only end-caps at ricasso base and non-degenerate tip micro-face
    bm_b.faces.new(list(reversed(b_rings[0])))
    b_face_mat.append('RawSteel')
    bm_b.faces.new(b_rings[-1])
    b_face_mat.append('BladeEdge')

    bmesh.ops.transform(bm_b, matrix=xf, verts=bm_b.verts[:])
    bmesh.ops.recalc_face_normals(bm_b, faces=bm_b.faces[:])
    bm_b.verts.ensure_lookup_table()
    bm_b.verts.index_update()
    base_idx = len(body.v)
    body.v.extend([tuple(v.co) for v in bm_b.verts])
    for poly, mn in zip(bm_b.faces, b_face_mat):
        if poly.calc_area() > 1e-8:
            body.f.append(tuple(base_idx + v.index for v in poly.verts))
            body.m.append(mn)
    bm_b.free()

    # Raised machined twin fuller guide ribs framing a proud non-coplanar dark trough + wire-cutter bezel!
    for side in (-1, 1):
        t_box(11.4, 0.08, 0.24, 14.8, side * 0.39, 1.06, 'RawSteel', bevel=0.03, segs=1)
        t_box(11.4, 0.08, 0.24, 14.8, side * 0.39, 0.30, 'RawSteel', bevel=0.03, segs=1)
        t_box(10.8, 0.05, 0.54, 14.8, side * 0.36, 0.68, 'DarkSteel', bevel=0.02, segs=1)
        # Raised chamfered steel wire-cutter keyhole ring frame
        t_cyl(21.4, side * 0.26, 0.05, 0.28, 0.58, 0.30, 'Gunmetal', n=18, axis='Y', bevel=0.03)

    # 13 crisp serrated sawback spine teeth along dorsal edge!
    for i in range(13):
        st = 9.5 + i * 0.76
        tooth = [
            (st, 2.00),
            (st + 0.52, 2.00),
            (st + 0.34, 2.52),
            (st + 0.10, 2.48),
        ]
        body.prism_xz(tooth, -0.32, 0.32, 'Gunmetal', bevel=0.02, segs=1, xform=xf)

    # Subtle ricasso plunge grind block against crossguard
    t_box(1.15, 0.74, 4.35, 8.85, 0.0, -0.05, 'Gunmetal', bevel=0.05, segs=1)


# ---------------------------------------------------------------------------
# 2. SM_Wrench — Authentic TFC Engineer Heavy Pipe Wrench (NO PISTOL GRIP!)
# ---------------------------------------------------------------------------
def build_wrench(body, act):
    mx, my, mz = WEAPON_SPECS['Wrench']['muzzle_cm']  # (32.0, 0.0, 0.0)
    gx, gy, gz = WEAPON_SPECS['Wrench']['grip_r_cm']  # (0.0, 0.0, -5.0)
    # Forged Stillson heavy pipe wrench canted gently so handle passes straight through (0,0,-5)
    # while the heavy serrated jaws sit centered around z=0 and nose hits EXACTLY (32.0, 0.0, 0.0)!
    ang = -atan2(4.2, 22.0)  # ~ -10.8° so rear handle sits near z=-6.3, head sits around z=-0.4
    xf_h = Matrix.Translation((0.0, 0.0, -4.6)) @ Matrix.Rotation(ang, 4, 'Y')

    def h_box(sx, sy, sz, lx, ly, lz, mat, bevel=0.08, segs=2, target=body):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        m = xf_h @ Matrix.Translation((lx, ly, lz)) @ Matrix.Diagonal((sx, sy, sz, 1.0))
        bmesh.ops.transform(bm, matrix=m, verts=bm.verts[:])
        target.add_bm(bm, mat, edge_bevel=bevel, segs=segs)

    # 1. Forged red-enamel I-beam wrench handle (local x = -9.5 .. +21.5)
    # Central thickened web (avoids thin coplanar/dark pocket slits in bake)
    h_box(30.5, 1.65, 3.05, 6.0, 0.0, 0.0, 'RedEnamel', bevel=0.08, segs=1)
    # Top & bottom rounded heavy I-beam flanges
    for z_off in (-1.75, 1.75):
        h_box(31.2, 2.38, 1.05, 6.0, 0.0, z_off, 'RedEnamel', bevel=0.28, segs=2)
    # Raised cast strengthening ribs along web (thickened cleanly)
    for lx in (8.5, 11.5, 14.5, 17.5):
        h_box(0.95, 1.88, 2.35, lx, 0.0, 0.0, 'RedEnamel', bevel=0.08, segs=1)
    # Rear rounded hanging eye / butt loop with true through-hole!
    bm_eye = bmesh.new()
    angs = [tau * i / 20 for i in range(20)]
    o0 = [bm_eye.verts.new((-10.2 + 2.35 * cos(a), -1.15, 2.35 * sin(a))) for a in angs]
    o1 = [bm_eye.verts.new((-10.2 + 2.35 * cos(a), 1.15, 2.35 * sin(a))) for a in angs]
    i0 = [bm_eye.verts.new((-10.2 + 1.05 * cos(a), -1.15, 1.05 * sin(a))) for a in angs]
    i1 = [bm_eye.verts.new((-10.2 + 1.05 * cos(a), 1.15, 1.05 * sin(a))) for a in angs]
    for i in range(20):
        j = (i + 1) % 20
        bm_eye.faces.new([o0[i], o0[j], o1[j], o1[i]])
        bm_eye.faces.new([i1[i], i1[j], i0[j], i0[i]])
        bm_eye.faces.new([o0[i], i0[i], i0[j], o0[j]])
        bm_eye.faces.new([o1[j], i1[j], i1[i], o1[i]])
    bmesh.ops.transform(bm_eye, matrix=xf_h, verts=bm_eye.verts[:])
    body.add_bm(bm_eye, 'RedEnamel', edge_bevel=0.06, segs=1, angle_min=0.72)

    # Tactile knurled rubber grip sleeve directly around right-hand palm position (0, 0, -5)!
    h_box(11.4, 2.75, 4.95, 0.2, 0.0, 0.0, 'BlackRubber', bevel=0.45, segs=2)
    for k in range(7):
        h_box(0.45, 2.94, 5.12, -4.0 + k * 1.4, 0.0, 0.0, 'DarkSteel', bevel=0.06, segs=1)
    # Brass ferrule collar bands framing the grip
    h_box(0.85, 2.90, 5.05, -5.6, 0.0, 0.0, 'Brass', bevel=0.10, segs=1)
    h_box(0.85, 2.90, 5.05, 6.0, 0.0, 0.0, 'Brass', bevel=0.10, segs=1)

    # 2. Forged Heavy Steel Jaw Frame / Housing (world space around x = 19..26, z = -3..4)
    # Upper & lower frame cheeks enclosing the adjustment nut window!
    body.box(22.4, 0.0, -2.55, 7.6, 3.65, 2.45, 'RedEnamel', bevel=0.22, segs=2)
    body.box(22.4, 0.0, 3.05, 6.2, 3.50, 1.85, 'RedEnamel', bevel=0.20, segs=2)
    # Rear cheek connecting frame
    body.box(19.4, 0.0, 0.25, 2.2, 3.55, 5.20, 'RedEnamel', bevel=0.18, segs=2)
    # Side steel frame strap plates cleanly framing (NOT covering!) the brass thumbwheel window
    for s in (-1, 1):
        body.box(22.4, s * 1.82, -2.55, 1.85, 0.35, 2.35, 'DarkSteel', bevel=0.08, segs=1)
        body.box(22.4, s * 1.82, 3.05, 1.85, 0.35, 1.75, 'DarkSteel', bevel=0.08, segs=1)
        body.bolt(22.4, s * 2.02, -2.45, r=0.40, h=0.32, mat='Brass')
        body.bolt(22.4, s * 2.02, 2.95, r=0.40, h=0.32, mat='Brass')

    # 3. Satin Knurled Brass Adjustment Thumbwheel (iconic protruding pipe wrench nut!)
    body.cyl(23.1, 0.0, 0.25, 2.55, 2.40, 0.95, mat='Brass', n=20, axis='Z', bevel=0.10, segs=1)
    # 16 crisp axial diamond-knurl ribs around thumbwheel perimeter
    for i in range(16):
        a = tau * i / 16.0
        body.box(23.1 + 2.40 * cos(a), 2.40 * sin(a), 0.25, 0.30, 0.30, 2.28,
                 'Brass', bevel=0.04, segs=1, rot=(0, 0, a))
    # Subtle micro recessed brass-bezeled amber torque-indicator pip (satisfies mandatory Ion slot!)
    body.box(20.1, 1.88, 2.95, 0.85, 0.18, 0.36, 'DarkSteel', bevel=0.02, segs=1)
    body.box(20.1, 1.94, 2.95, 0.62, 0.12, 0.22, 'Ion', bevel=0.01, segs=1)
    body.box(20.1, -1.88, 2.95, 0.85, 0.18, 0.36, 'DarkSteel', bevel=0.02, segs=1)
    body.box(20.1, -1.94, 2.95, 0.62, 0.12, 0.22, 'Ion', bevel=0.01, segs=1)

    # 4. Authentic Forged Curved Lower Heel Jaw (NO fake black decal patches or flat shark teeth!)
    lower_pts = [
        (23.8, -4.35),
        (28.6, -4.25),
        (30.9, -3.15),
        (31.55, -2.05),
        (31.40, -1.40),
        (24.4, -1.40),
    ]
    body.prism_xz(lower_pts, -1.52, 1.52, 'RawSteel', bevel=0.20, segs=3)
    # 7 thick beveled transverse pipe-wrench grip teeth (authentic forged Ridgid profile!)
    for i in range(7):
        tx = 25.0 + i * 0.88
        tooth = [
            (tx, -1.44),
            (tx + 0.68, -1.44),
            (tx + 0.36, -0.78),
            (tx + 0.08, -0.78),
        ]
        body.prism_xz(tooth, -1.44, 1.44, 'Gunmetal', bevel=0.04, segs=1)

    # 5. Moving Action: Authentic Curved Forged Upper Hook Jaw (axis=4, slides along -Z on hit!)
    act.cyl(23.1, 0.0, 1.45, 7.20, 0.94, 0.0, mat='DarkSteel', n=14, axis='Z', bevel=0.04)
    for k in range(6):
        act.cyl(23.1, 0.0, -1.6 + k * 0.72, 0.28, 1.12, 0.85, mat='Gunmetal', n=14, axis='Z', bevel=0.02)
    # Curved forged hook jaw — rounded outer arch & anvil striking boss EXACTLY at (32.00, 0.0, 0.0)!
    upper_pts = [
        (21.4, 3.85),
        (21.6, 5.75),
        (24.5, 6.45),
        (28.6, 6.20),
        (31.15, 4.45),
        (31.65, 2.35),
        (31.45, 0.65),
        (32.00, 0.00),
        (31.05, -0.15),
        (30.85, 1.80),
        (24.6, 1.80),
        (24.6, 3.85),
    ]
    act.prism_xz(upper_pts, -1.56, 1.56, 'RawSteel', bevel=0.20, segs=3)
    # 7 thick beveled downward-facing transverse serrations!
    for i in range(7):
        tx = 25.0 + i * 0.85
        tooth = [
            (tx, 1.84),
            (tx + 0.66, 1.84),
            (tx + 0.56, 1.14),
            (tx + 0.28, 1.14),
        ]
        act.prism_xz(tooth, -1.44, 1.44, 'Gunmetal', bevel=0.04, segs=1)


# ---------------------------------------------------------------------------
# 3. SM_Bloom — UT99 Industrial Hazard-Yellow Flak Cannon
# Inspired by Hero_FlakCannon_151.png, razor-sharp hard-surface with OPEN mouth!
# ---------------------------------------------------------------------------
def build_bloom(body, act):
    mx, my, mz = WEAPON_SPECS['Bloom']['muzzle_cm']  # (43.0, 0.0, 0.07)
    gx, gy, gz = WEAPON_SPECS['Bloom']['grip_r_cm']  # (1.0, 0.0, -9.0)
    lx, ly, lz = WEAPON_SPECS['Bloom']['grip_l_cm']  # (18.0, 0.0, -6.5)

    # 1. Ergonomic Pistol Grip & Forend Support Saddle
    add_pistol_grip(body, gx, -6.8, -19.2, width=3.6, frame_mat='HazardYellow',
                    grip_mat='BlackRubber', accent_mat='HazardYellow', angle_deg=15.0)
    # Heavy ribbed forend support bar connected solidly under rotary breech cage
    body.box(lx, 0.0, -7.8, 9.5, 4.6, 3.0, 'DarkSteel', bevel=0.22, segs=2)
    for k in range(5):
        body.box(lx - 3.2 + k * 1.6, 0.0, -9.2, 0.82, 4.9, 0.85, 'BlackRubber', bevel=0.08, segs=1)

    # 2. Heavy Brutalist Hazard-Yellow Rear Breech Receiver (x = -13.0 .. +10.2)
    recv_pts = [
        (-13.0, -4.5),
        (-13.0, 6.2),
        (-9.8, 8.8),
        (10.2, 8.8),
        (10.2, -7.5),
        (-9.6, -7.5),
    ]
    body.prism_xz(recv_pts, -6.8, 6.8, 'HazardYellow', bevel=0.42, segs=2)
    # Lower angled diagonal hazard-stripe flank armor panels!
    for s in (-1, 1):
        body.box(-3.8, s * 7.05, -2.5, 11.8, 0.72, 6.2, 'HazardStripe', bevel=0.14, segs=1)
        body.box(-6.8, s * 7.18, 4.2, 5.2, 0.52, 3.8, 'DarkSteel', bevel=0.10, segs=1)
        # Vent louver slats inside rear side intake
        for k in range(4):
            body.box(-6.8, s * 7.50, 3.1 + k * 0.78, 4.0, 0.25, 0.34, 'Gunmetal', bevel=0.03, segs=1)
        # Heavy forged armor bolts around receiver perimeter
        for bx, bz in [(-10.2, 6.2), (-3.5, 7.6), (4.5, 7.6), (8.6, 6.8), (8.6, -6.0), (-8.4, -5.8)]:
            body.bolt(bx, s * 7.05, bz, r=0.48, h=0.42, mat='DarkSteel')

    # Rear dark-steel maintenance hatch + bolts + glowing orange 5-bar heat/ammo gauge (visible in 1P!)
    body.box(-13.5, 0.0, 0.8, 1.5, 10.6, 11.8, 'Gunmetal', bevel=0.28, segs=2)
    body.box(-14.2, 0.0, -1.6, 0.6, 7.6, 6.2, 'DarkSteel', bevel=0.14, segs=1)
    for by in (-3.2, 3.2):
        for bz in (-4.1, 0.9):
            body.bolt(-14.55, by, bz, r=0.34, h=0.26, axis='X', mat='Brass')
    add_charge_gauge_5bar(body, -14.2, 0.0, 4.8, side=0, bars_on=5, mat_bar='Ion', mat_peak='IonHot', scale=1.08)
    # Side recessed glowing industrial status bar (matches Hero_FlakCannon_151.png!)
    for s in (-1, 1):
        add_charge_gauge_5bar(body, -2.8, s * 7.12, 4.6, side=s, bars_on=4, mat_bar='Ion', mat_peak='IonHot', scale=0.76)
        body.box(16.0, s * 9.85, -3.8, 11.2, 0.72, 1.05, 'DarkSteel', bevel=0.08, segs=1)
        body.box(16.0, s * 10.22, -3.8, 9.8, 0.24, 0.48, 'Ion', bevel=0.02, segs=1)

    # 3. Iconic Top Bolted Industrial Carry Handle (x = -7.0 .. +25.0, z = 8.6 .. 13.0)
    handle_pts = [
        (-7.0, 8.2),
        (-3.2, 12.6),
        (20.6, 12.6),
        (25.2, 8.2),
        (22.2, 8.2),
        (19.4, 10.9),
        (-1.8, 10.9),
        (-4.0, 8.2),
    ]
    body.prism_xz(handle_pts, -2.35, 2.35, 'HazardYellow', bevel=0.22, segs=2)
    # Top dark rubber grip pad & lightening rivets
    body.box(8.8, 0.0, 12.65, 16.5, 3.1, 0.85, 'BlackRubber', bevel=0.14, segs=1)
    for hx in (-1.2, 3.4, 8.8, 14.2, 18.8):
        for s in (-1, 1):
            body.bolt(hx, s * 2.42, 11.75, r=0.34, h=0.30, mat='DarkSteel')

    # 4. Open Breech Cage Framing the Rotary Glowing Flak Drum (x = 10.2 .. 27.6)
    # Rear & front octagonal hazard-yellow bulkheads
    body.cyl(10.8, 0.0, mz, 2.2, 9.6, 5.8, mat='HazardYellow', n=16, bevel=0.22, segs=2)
    body.cyl(26.8, 0.0, mz, 2.4, 9.9, 6.2, mat='HazardYellow', n=16, bevel=0.22, segs=2)
    # 4 heavy structural cage ribs leaving WIDE open side windows into the molten drum!
    for deg in (0, 90, 180, 270):
        a = radians(deg)
        ry = 9.05 * cos(a)
        rz = mz + 9.05 * sin(a)
        body.box(18.8, ry, rz, 15.8, 2.25 if deg in (90, 270) else 2.0,
                 2.0 if deg in (90, 270) else 2.25, 'HazardYellow', bevel=0.18, segs=1)
        body.bolt(11.0, ry * 1.07, rz if deg in (90, 270) else mz + 9.5 * sin(a),
                  r=0.42, h=0.34, axis='Y' if deg in (0, 180) else 'Z', mat='DarkSteel')
        body.bolt(26.6, ry * 1.07, rz if deg in (90, 270) else mz + 9.5 * sin(a),
                  r=0.42, h=0.34, axis='Y' if deg in (0, 180) else 'Z', mat='DarkSteel')

    # Exposed Heavy 6-Chamber Rotary Flak Shell Drum (clearly visible from sides & open muzzle!)
    body.cyl(18.8, 0.0, mz, 13.8, 3.2, 1.4, mat='DarkSteel', n=18, bevel=0.10)
    body.cyl(12.8, 0.0, mz, 1.4, 7.6, 2.8, mat='DarkSteel', n=24, bevel=0.10)
    body.cyl(24.6, 0.0, mz, 1.2, 7.6, 3.2, mat='DarkSteel', n=24, bevel=0.10)
    for k in range(6):
        ang = tau * k / 6.0 + pi / 6.0
        sy = 5.25 * cos(ang)
        sz = mz + 5.25 * sin(ang)
        # Fluted dark-steel flak canister + brass rim + pointed molten conical nose!
        body.cyl(14.3, sy, sz, 2.4, 2.12, 0.0, mat='ShellBrass', n=14, bevel=0.06)
        body.cyl(19.0, sy, sz, 6.8, 2.18, 0.0, mat='DarkSteel', n=14, bevel=0.08)
        for rx in (16.8, 18.8, 20.8):
            body.cyl(rx, sy, sz, 0.45, 2.34, 2.0, mat='Gunmetal', n=14, bevel=0.03)
        body.cyl(23.7, sy, sz, 2.6, 1.98, 0.0, mat='DarkSteel', n=14, r_outer2=1.18, bevel=0.04)
        body.cyl(25.2, sy, sz, 0.9, 1.08, 0.0, mat='IonHot', n=12, r_outer2=0.38, bevel=0.02)

    # 5. Massive Flared Armored Hazard-Yellow Shrapnel Chute & TRUE HOLLOW Muzzle (x = 27.6 .. 43.00)
    # ZERO coplanar Z-fighting: barrel bell stops at 41.4, front muzzle collar runs 41.4..43.00!
    body.cyl(34.5, 0.0, mz, 13.8, 10.6, 7.2, mat='HazardYellow', n=28,
             r_outer2=11.35, r_inner2=7.85, bevel=0.22, segs=2)
    # Dark gunmetal inner blast liner with 8 internal longitudinal baffle ribs (real hollow barrel depth!)
    body.cyl(34.5, 0.0, mz, 13.6, 7.18, 6.20, mat='DarkSteel', n=24,
             r_outer2=7.82, r_inner2=6.72, bevel=0.10, segs=1)
    for k in range(8):
        a = tau * k / 8.0
        body.box(34.8, 6.52 * cos(a), mz + 6.52 * sin(a), 11.8, 0.45, 0.68,
                 'Gunmetal', bevel=0.05, segs=1, rot=(a, 0, 0))
    # Heavy stepped machined front muzzle flange collar + 8 perimeter armor bolts (41.4..43.00)
    body.cyl(42.2, 0.0, mz, 1.6, 11.65, 7.65, mat='Gunmetal', n=28, bevel=0.16, segs=2)
    for k in range(8):
        a = tau * k / 8.0 + pi / 8.0
        body.bolt(42.65, 9.85 * cos(a), mz + 9.85 * sin(a), r=0.46, h=0.38, axis='X', mat='Brass')
    # Side vertical caution stripe band wrapped cleanly around outer chute
    body.cyl(31.2, 0.0, mz, 3.6, 11.18, 10.55, mat='HazardStripe', n=28, bevel=0.08, segs=1)
    # Deep recessed molten breech ring far back inside open chute (NO flat bull's-eye target!)
    body.cyl(28.2, 0.0, mz, 1.0, 4.95, 3.95, mat='Ion', n=24, bevel=0.05, segs=1)

    # 6. Dual Side Hydraulic Cylinders (mounted firmly onto rear receiver!)
    for s in (-1, 1):
        for dz in (3.6, -2.8):
            body.cyl(0.6, s * 8.15, mz + dz, 11.2, 1.95, 1.15, mat='DarkSteel', n=18, bevel=0.12)
            body.cyl(5.8, s * 8.15, mz + dz, 1.6, 2.28, 1.45, mat='Gunmetal', n=18, bevel=0.08)
            body.box(-3.6, s * 7.2, mz + dz, 3.4, 1.8, 2.2, 'HazardYellow', bevel=0.10, segs=1)
        # Curved black hydraulic hose linking cylinder rear ports
        body.pipe([(-4.6, s * 8.4, mz + 3.6), (-6.8, s * 9.0, mz + 2.0),
                   (-6.8, s * 9.0, mz - 1.2), (-4.6, s * 8.4, mz - 2.8)], 0.56, 'BlackRubber', n=10)

    # 7. Action Moving Sub-Assembly: Twin Reciprocating Chrome Pistons & Shroud Clamp! (axis=0, -4.6 cm kick)
    for s in (-1, 1):
        for dz in (3.6, -2.8):
            # Chrome pneumatic piston rod telescoping out of the dark cylinder!
            act.cyl(17.2, s * 8.15, mz + dz, 21.0, 0.88, 0.0, mat='Chrome', n=16, bevel=0.04)
            # Heavy steel front piston bracket bolted into side of barrel bell
            act.box(27.2, s * 9.1, mz + dz, 2.8, 2.8, 2.4, 'Gunmetal', bevel=0.12, segs=1)
        # Reciprocating side hydraulic tie-bar linking upper & lower pistons
        act.box(26.6, s * 10.3, mz + 0.4, 2.2, 0.85, 8.8, 'DarkSteel', bevel=0.10, segs=1)
        act.bolt(26.6, s * 10.85, mz + 3.6, r=0.45, h=0.35, mat='Brass')
        act.bolt(26.6, s * 10.85, mz - 2.8, r=0.45, h=0.35, mat='Brass')
    # Upper sliding breech collar ring on front chute
    act.cyl(37.6, 0.0, mz, 2.6, 11.45, 10.35, mat='Gunmetal', n=28, bevel=0.14, segs=1)


# ---------------------------------------------------------------------------
# 4. SM_Prism — Q3A Heavy Industrial Open-Rail Railgun (Cyan/Teal)
# Inspired by Hero_Railgun_151.png (top weapon!) — TRUE OPEN PARALLEL RAILS!
# ---------------------------------------------------------------------------
def build_prism(body, act):
    mx, my, mz = WEAPON_SPECS['Prism']['muzzle_cm']  # (62.35, 0.0, -2.42)
    gx, gy, gz = WEAPON_SPECS['Prism']['grip_r_cm']  # (4.0, 0.0, -14.84)
    lx, ly, lz = WEAPON_SPECS['Prism']['grip_l_cm']  # (18.0, 0.0, -13.37)

    # 1. Grips & Heavy Connected Lower Forend Chassis
    add_pistol_grip(body, gx, -9.2, -20.2, width=3.4, frame_mat='ArmorSlate',
                    grip_mat='BlackRubber', accent_mat='PrismTeal', angle_deg=15.0)
    # Structural lower truss rail extending solidly from rear receiver to left-hand forend saddle
    body.box(15.2, 0.0, -12.6, 16.5, 4.4, 3.6, 'ArmorSlate', bevel=0.22, segs=2)
    body.box(lx, 0.0, -14.3, 10.2, 4.8, 2.0, 'BlackRubber', bevel=0.22, segs=2)
    for k in range(5):
        body.box(lx - 3.6 + k * 1.8, 0.0, -15.2, 0.85, 5.0, 0.65, 'DarkSteel', bevel=0.06, segs=1)
    # Chunky bolted steel gusset brackets anchoring lower forend flush to main barrel receiver!
    body.box(11.0, 0.0, -9.4, 3.6, 4.6, 4.6, 'DarkSteel', bevel=0.18, segs=2)
    body.box(22.0, 0.0, -9.8, 4.2, 4.6, 4.4, 'DarkSteel', bevel=0.18, segs=2)
    for s in (-1, 1):
        body.bolt(11.0, s * 2.38, -9.6, r=0.34, h=0.24, mat='Brass')
        body.bolt(22.0, s * 2.38, -10.0, r=0.34, h=0.24, mat='Brass')

    # 2. Bulky Rear Capacitor Housing (x = -13.6 .. +15.0) with TRUE EXPOSED glass capacitor bay!
    # Built as top/bottom/rear/front bulkheads around the glowing cyan capacitor drum (NO blocking slab!)
    body.box(-10.2, 0.0, -0.3, 6.8, 11.4, 17.8, 'ArmorSlate', bevel=0.38, segs=2)
    body.box(10.8, 0.0, -0.3, 8.2, 11.4, 18.2, 'ArmorSlate', bevel=0.38, segs=2)
    body.box(0.2, 0.0, 6.2, 14.2, 11.4, 5.2, 'ArmorSlate', bevel=0.30, segs=2)
    body.box(0.2, 0.0, -6.8, 14.2, 11.4, 5.2, 'ArmorSlate', bevel=0.30, segs=2)
    # Teal industrial flank armor framing the open capacitor window + hex bolts!
    for s in (-1, 1):
        body.box(9.8, s * 6.0, 0.2, 6.8, 0.95, 13.8, 'PrismTeal', bevel=0.20, segs=2)
        body.box(-9.8, s * 6.0, 0.2, 5.4, 0.95, 13.2, 'PrismTeal', bevel=0.20, segs=2)
        body.box(0.0, s * 6.0, 6.0, 14.0, 0.95, 3.4, 'PrismTeal', bevel=0.16, segs=1)
        body.box(0.0, s * 6.0, -5.8, 14.0, 0.95, 3.4, 'PrismTeal', bevel=0.16, segs=1)
        for bx, bz in [(-11.4, 5.0), (-8.2, -4.6), (7.6, 5.8), (12.2, 5.8), (12.2, -5.2)]:
            body.bolt(bx, s * 6.55, bz, r=0.44, h=0.35, mat='DarkSteel')
        # 5-bar glowing charge gauge (cyan + amber peak!)
        add_charge_gauge_5bar(body, 2.2, s * 6.42, -5.8, side=s, bars_on=5, mat_bar='Ion', mat_peak='IonPeak', scale=1.0)
    # TRUE EXPOSED glowing cyan glass capacitor cylinder + copper containment bands inside bay!
    body.cyl(-0.4, 0.0, 0.2, 14.2, 4.40, 0.0, mat='Ion', n=24, bevel=0.10)
    body.cyl(-0.4, 0.0, 0.2, 13.8, 5.05, 4.55, mat='OpticGlass', n=24, bevel=0.06)
    for cx in (-4.4, -0.4, 3.6):
        body.cyl(cx, 0.0, 0.2, 1.35, 5.55, 4.95, mat='Copper', n=24, bevel=0.06)
    # Stepped bolted rear maintenance hatch + 1P rear-facing 5-bar charge gauge!
    body.box(-14.0, 0.0, -0.6, 1.4, 10.6, 14.0, 'Gunmetal', bevel=0.28, segs=2)
    body.box(-14.7, 0.0, -2.2, 0.65, 7.6, 7.2, 'DarkSteel', bevel=0.14, segs=1)
    for by in (-3.2, 3.2):
        for bz in (-5.0, 0.6):
            body.bolt(-15.05, by, bz, r=0.34, h=0.26, axis='X', mat='Brass')
    add_charge_gauge_5bar(body, -14.7, 0.0, 3.8, side=0, bars_on=5, mat_bar='Ion', mat_peak='IonPeak', scale=1.15)
    # Top Picatinny rail + sculpted beveled reflex optic sight (hood + turrets + clamps + glass!)
    add_picatinny_rail(body, -8.5, 19.0, 0.0, 8.95, width=2.8, mat='DarkSteel', pitch=1.35)
    body.box(1.5, 0.0, 10.0, 6.8, 3.4, 1.2, 'DarkSteel', bevel=0.12, segs=1)
    body.cyl(1.5, 1.85, 10.0, 0.5, 0.62, 0.0, mat='Brass', n=10, axis='Y', bevel=0.04)
    body.cyl(1.5, -1.85, 10.0, 0.5, 0.62, 0.0, mat='Brass', n=10, axis='Y', bevel=0.04)
    hood_pts = [(-1.8, 10.5), (-1.4, 13.4), (4.6, 13.4), (5.0, 10.5), (4.2, 10.5), (3.8, 12.6), (-0.8, 12.6), (-1.0, 10.5)]
    for s in (-1, 1):
        body.prism_xz(hood_pts, s * 1.25, s * 1.85, 'PrismTeal', bevel=0.10, segs=1)
    body.box(1.6, 0.0, 13.3, 6.0, 3.7, 0.65, 'ArmorSlate', bevel=0.14, segs=2)
    body.box(1.6, 0.0, 11.75, 0.35, 2.45, 1.95, 'OpticGlass', bevel=0.02, segs=1)
    body.box(1.65, 0.0, 11.75, 0.14, 0.50, 0.50, 'Ion', bevel=0.01, segs=1)

    # 3. Heavy Mid-Breech Magnetic Collar (x = 14.5 .. 22.8)
    body.cyl(18.6, 0.0, mz, 8.2, 6.8, 3.2, mat='DarkSteel', n=20, bevel=0.18, segs=2)
    for cx in (15.8, 18.6, 21.4):
        body.cyl(cx, 0.0, mz, 1.15, 7.28, 6.3, mat='Copper', n=20, bevel=0.06)

    # 4. OPEN PARALLEL ELECTROMAGNETIC RAILS (x = 22.5 .. 59.8) — TRUE SEE-THROUGH AIR GAP!
    # Upper rail beam (z = +3.3 .. +6.4) & Lower rail beam (z = -11.2 .. -8.1)
    for rz, mat_r in [(4.85, 'ArmorSlate'), (-9.65, 'ArmorSlate')]:
        body.box(41.2, 0.0, rz, 37.6, 4.4, 3.0, mat_r, bevel=0.22, segs=2)
        # Inner brushed gunmetal rail face (accelerator track!)
        face_z = rz - 1.60 if rz > mz else rz + 1.60
        body.box(41.2, 0.0, face_z, 36.2, 3.1, 0.65, 'RawSteel', bevel=0.06, segs=1)
        # Bolted rail clamp brackets + lightening pockets
        for kx in (25.5, 34.5, 43.5, 52.5):
            body.box(kx, 0.0, rz, 2.4, 5.1, 3.45, 'PrismTeal', bevel=0.14, segs=1)
            for s in (-1, 1):
                body.bolt(kx, s * 2.65, rz, r=0.36, h=0.28, mat='DarkSteel')
    # Outer lateral copper busbars flanking the open rail cavity (leaves central top-to-bottom view wide open!)
    for s in (-1, 1):
        body.cyl(40.2, s * 3.85, mz + 2.8, 35.4, 0.52, 0.0, mat='Copper', n=12, bevel=0.03)
        body.cyl(40.2, s * 3.85, mz - 2.8, 35.4, 0.52, 0.0, mat='Copper', n=12, bevel=0.03)

    # 5. Exposed Pulsing Cyan Plasma Slug Core & 10 Chamfered Copper/Tungsten Coils!
    body.cyl(40.8, 0.0, mz, 36.6, 1.48, 0.0, mat='Ion', n=20, bevel=0.06)
    for k in range(10):
        cx = 25.0 + k * 3.35
        mat_c = 'Copper' if k % 2 == 0 else 'Gunmetal'
        body.cyl(cx, 0.0, mz, 1.35, 3.15, 1.75, mat=mat_c, n=20, bevel=0.08)
        # Small top/bottom dielectric standoff pins bridging coil to rails
        if k in (1, 4, 7, 9):
            body.box(cx, 0.0, mz + 4.3, 0.95, 1.3, 2.6, 'DarkSteel', bevel=0.06, segs=1)
            body.box(cx, 0.0, mz - 4.3, 0.95, 1.3, 2.6, 'DarkSteel', bevel=0.06, segs=1)

    # 6. Segmented Hollow Flared Muzzle Crown — ZERO coplanar Z-fighting (exact tip x = 62.35!)
    crown_pts = [
        (56.8, -11.4),
        (56.8, 6.6),
        (60.6, 6.6),
        (61.5, 4.8),
        (61.5, -9.6),
        (60.6, -11.4),
    ]
    for s in (-1, 1):
        body.prism_xz(crown_pts, s * 2.55, s * 4.45, 'ArmorSlate', bevel=0.18, segs=2)
        body.bolt(59.0, s * 4.55, 3.4, r=0.40, h=0.32, mat='Brass')
        body.bolt(59.0, s * 4.55, -8.2, r=0.40, h=0.32, mat='Brass')
    # Stepped non-coplanar muzzle collar rings!
    body.cyl(60.4, 0.0, mz, 2.20, 4.35, 2.65, mat='Gunmetal', n=24, bevel=0.12, segs=2)
    body.cyl(61.92, 0.0, mz, 0.86, 4.42, 2.95, mat='Brass', n=24, bevel=0.06, segs=1)
    body.cyl(60.9, 0.0, mz, 1.00, 2.62, 1.95, mat='Ion', n=20, bevel=0.04, segs=1)

    # 7. Action Moving Sub-Assembly: Reciprocating Induction Rail Sleeve (axis=0, -5.0 cm kick!)
    for s in (-1, 1):
        act.box(31.5, s * 3.15, 4.85, 8.8, 1.15, 3.85, 'PrismTeal', bevel=0.12, segs=1)
        act.box(31.5, s * 3.15, -9.65, 8.8, 1.15, 3.85, 'PrismTeal', bevel=0.12, segs=1)
        act.box(31.5, s * 4.10, mz, 4.2, 1.25, 11.4, 'Gunmetal', bevel=0.12, segs=1)
    act.cyl(31.5, 0.0, mz, 3.2, 4.30, 3.25, mat='Copper', n=24, bevel=0.08)


# ---------------------------------------------------------------------------
# 5. SM_Lance — Q3A Instagib Hyper-Railgun (Violet/Magenta, Sleeker Silhouette!)
# Inspired by Hero_Railgun_151.png (bottom weapon!) — distinct scope & twin pods!
# ---------------------------------------------------------------------------
def build_lance(body, act):
    mx, my, mz = WEAPON_SPECS['Lance']['muzzle_cm']  # (65.12, 0.0, -1.31)
    gx, gy, gz = WEAPON_SPECS['Lance']['grip_r_cm']  # (3.0, 0.0, -13.73)
    lx, ly, lz = WEAPON_SPECS['Lance']['grip_l_cm']  # (22.0, 0.0, -12.26)

    # 1. Sleek Ergonomic Grips & SOLID Integrated Lower Handguard Truss (NO dangling block!)
    add_pistol_grip(body, gx, -8.2, -19.2, width=3.5, frame_mat='LanceIndigo',
                    grip_mat='BlackRubber', accent_mat='ArmorSlate', angle_deg=17.0)
    body.box(16.8, 0.0, -9.8, 19.6, 4.2, 4.4, 'ArmorSlate', bevel=0.22, segs=2)
    body.box(lx, 0.0, -12.6, 10.6, 4.6, 2.0, 'BlackRubber', bevel=0.22, segs=2)
    for s in (-1, 1):
        body.box(16.8, s * 2.25, -8.2, 16.0, 0.65, 5.2, 'LanceIndigo', bevel=0.10, segs=1)

    # 2. Faceted Stealth Rear Receiver (x = -13.8 .. +13.2)
    recv_pts = [
        (-13.8, -5.8),
        (-13.8, 4.8),
        (-9.6, 7.6),
        (12.8, 7.6),
        (13.8, -7.8),
        (-10.8, -7.8),
    ]
    body.prism_xz(recv_pts, -4.4, 4.4, 'LanceIndigo', bevel=0.35, segs=2)
    for s in (-1, 1):
        # Angular stealth cheek plates & rear turbine vent gills
        body.box(-3.6, s * 4.55, 0.4, 14.5, 0.85, 9.8, 'ArmorSlate', bevel=0.18, segs=2)
        body.cyl(-5.8, s * 4.95, 1.2, 0.65, 2.45, 1.25, mat='DarkSteel', n=18, axis='Y', bevel=0.05)
        body.cyl(-5.8, s * 5.20, 1.2, 0.35, 1.15, 0.0, mat='Ion', n=16, axis='Y', bevel=0.02)
        # 5-bar VIOLET/MAGENTA charge gauge (NO clashing lime green!)
        add_charge_gauge_5bar(body, 2.8, s * 5.10, -2.6, side=s, bars_on=5, mat_bar='Ion', mat_peak='IonMagenta', scale=0.92)
    # Rear beveled machined cap + recessed glowing violet ring + 1P charge gauge!
    body.box(-14.1, 0.0, -0.5, 1.2, 8.2, 11.4, 'Gunmetal', bevel=0.22, segs=2)
    body.cyl(-14.75, 0.0, -0.5, 0.72, 2.85, 2.25, mat='DarkSteel', n=20, bevel=0.06)
    body.cyl(-14.95, 0.0, -0.5, 0.42, 2.15, 1.65, mat='Ion', n=20, bevel=0.03)
    for by in (-3.0, 3.0):
        for bz in (-4.8, 1.2):
            body.bolt(-14.8, by, bz, r=0.28, h=0.24, axis='X', mat='Brass')
    add_charge_gauge_5bar(body, -14.8, 0.0, 3.6, side=0, bars_on=5, mat_bar='Ion', mat_peak='IonMagenta', scale=1.0)

    # 3. Detailed Precision Sniper Optic Scope (mount rings + turrets + beveled bell + eyecup!)
    body.box(4.5, 0.0, 8.1, 18.0, 2.4, 1.1, 'DarkSteel', bevel=0.10, segs=1)
    for rx in (-0.8, 9.8):
        body.cyl(rx, 0.0, 10.6, 1.6, 2.35, 1.65, mat='DarkSteel', n=18, bevel=0.06)
        body.box(rx, 0.0, 8.9, 1.8, 2.8, 1.6, 'Gunmetal', bevel=0.08, segs=1)
    body.cyl(5.2, 0.0, 10.6, 21.0, 1.62, 0.0, mat='ArmorSlate', n=20, bevel=0.06)
    # Elevation & windage adjustment turret drums!
    body.cyl(4.5, 0.0, 12.6, 1.6, 0.85, 0.0, mat='Gunmetal', n=16, axis='Z', bevel=0.06)
    body.cyl(4.5, 2.0, 10.6, 1.2, 0.80, 0.0, mat='Gunmetal', n=16, axis='Y', bevel=0.06)
    # Objective bell hood + rubber eyecup + recessed glass lenses (smooth 32-seg bell)
    body.cyl(17.2, 0.0, 10.6, 5.2, 1.68, 1.45, mat='LanceIndigo', n=32, r_outer2=2.55, r_inner2=2.15, bevel=0.08)
    body.cyl(18.6, 0.0, 10.6, 0.5, 2.15, 0.0, mat='OpticGlass', n=32, bevel=0.02)
    body.cyl(-5.8, 0.0, 10.6, 1.8, 2.08, 1.62, mat='BlackRubber', n=24, bevel=0.06)
    body.cyl(-6.2, 0.0, 10.6, 0.4, 1.55, 0.0, mat='OpticGlass', n=24, bevel=0.02)

    # 4. Twin Cylindrical Side Accelerator Pods (x = 9.0 .. 24.5, Y = ±4.8)
    for s in (-1, 1):
        for dz in (2.8, -2.8):
            body.cyl(16.8, s * 4.85, mz + dz, 14.2, 2.25, 0.85, mat='LanceIndigo', n=20, bevel=0.14)
            body.cyl(23.8, s * 4.85, mz + dz, 1.4, 2.42, 1.25, mat='Copper', n=20, bevel=0.06)
            body.cyl(24.4, s * 4.85, mz + dz, 0.5, 1.20, 0.0, mat='Ion', n=16, bevel=0.02)
            body.box(12.2, s * 3.8, mz + dz, 4.6, 2.0, 1.8, 'DarkSteel', bevel=0.10, segs=1)

    # 5. Ultra-Long Slim Open Parallel Magnetic Rails (x = 22.0 .. 63.0)
    for rz in (mz + 6.2, mz - 6.2):
        # Tapered razor-sharp twin accelerator rails
        body.box(42.8, 0.0, rz, 41.2, 3.0, 2.15, 'ArmorSlate', bevel=0.18, segs=2)
        inner_z = rz - 1.15 if rz > mz else rz + 1.15
        body.box(42.8, 0.0, inner_z, 39.8, 2.0, 0.52, 'Chrome', bevel=0.04, segs=1)
        for kx in (28.0, 41.0, 54.0):
            body.box(kx, 0.0, rz, 2.0, 3.6, 2.45, 'LanceIndigo', bevel=0.10, segs=1)

    # 6. Exposed Violet/Magenta Plasma Core & Sleek Glass Sleeve + 8 Thin Focus Rings!
    body.cyl(43.2, 0.0, mz, 41.0, 1.08, 0.0, mat='Ion', n=20, bevel=0.04)
    # Translucent outer dark-glass waveguide segments framing inner glow
    for cx in (29.5, 42.5, 55.5):
        body.cyl(cx, 0.0, mz, 6.2, 1.65, 1.28, mat='OpticGlass', n=20, bevel=0.04)
    # 8 sharp thin copper/gunmetal focusing rings
    for k in range(8):
        cx = 25.4 + k * 4.95
        body.cyl(cx, 0.0, mz, 0.85, 2.48, 1.48, mat='Copper' if k % 2 == 0 else 'Gunmetal', n=20, bevel=0.05)
        if k in (0, 3, 7):
            body.box(cx, 0.0, mz + 3.6, 0.72, 0.95, 3.8, 'DarkSteel', bevel=0.04, segs=1)
            body.box(cx, 0.0, mz - 3.6, 0.72, 0.95, 3.8, 'DarkSteel', bevel=0.04, segs=1)

    # Twin slim lateral fiber-optic micro accelerator conduits
    for s in (-1, 1):
        body.cyl(43.0, s * 2.95, mz, 38.0, 0.34, 0.0, mat='Chrome', n=10, bevel=0.02)

    # 7. Angular Precision Hollow Muzzle Crown — ZERO coplanar Z-fighting (exact tip x = 65.12!)
    for s in (-1, 1):
        pts_m = [
            (60.8, mz - 7.2),
            (60.8, mz + 7.2),
            (63.6, mz + 7.2),
            (64.45, mz + 5.0),
            (64.45, mz - 5.0),
            (63.6, mz - 7.2),
        ]
        body.prism_xz(pts_m, s * 1.9, s * 3.1, 'LanceIndigo', bevel=0.14, segs=2)
    body.cyl(63.3, 0.0, mz, 2.20, 3.35, 2.05, mat='Gunmetal', n=24, bevel=0.10, segs=2)
    body.cyl(64.76, 0.0, mz, 0.72, 3.45, 2.25, mat='Brass', n=24, bevel=0.05, segs=1)
    body.cyl(63.6, 0.0, mz, 0.90, 2.08, 1.48, mat='Ion', n=20, bevel=0.04, segs=1)

    # 8. Action Moving Sub-Assembly: Twin Reciprocating Magnetic Accelerator Collars! (axis=0, -6.0 cm kick!)
    for s in (-1, 1):
        act.box(35.0, s * 2.35, mz + 6.2, 7.6, 0.95, 2.85, 'LanceIndigo', bevel=0.10, segs=1)
        act.box(35.0, s * 2.35, mz - 6.2, 7.6, 0.95, 2.85, 'LanceIndigo', bevel=0.10, segs=1)
        act.box(35.0, s * 3.30, mz, 3.2, 0.95, 13.8, 'Gunmetal', bevel=0.10, segs=1)
    act.cyl(35.0, 0.0, mz, 2.4, 3.25, 2.20, mat='Copper', n=24, bevel=0.06)


# ---------------------------------------------------------------------------
# 6. SM_BFG10K — Q3A Heavy Multi-Plate Armored Super-Cannon (DISTINCT Silhouette!)
# Broad splayed cooling fins + twin stabilizer struts + recessed emerald chamber!
# ---------------------------------------------------------------------------
def build_bfg10k(body, act):
    mx, my, mz = WEAPON_SPECS['BFG10K']['muzzle_cm']  # (52.00, 0.0, -0.40)
    gx, gy, gz = WEAPON_SPECS['BFG10K']['grip_r_cm']  # (3.0, 0.0, -10.0)
    lx, ly, lz = WEAPON_SPECS['BFG10K']['grip_l_cm']  # (21.0, 0.0, -8.5)

    # 1. Heavy Ergonomic Grips & Armored Box-Truss Forend Saddle
    add_pistol_grip(body, gx, -7.8, -19.2, width=3.8, frame_mat='ArmorSlate',
                    grip_mat='BlackRubber', accent_mat='BFGOlive', angle_deg=14.0)
    body.box(16.8, 0.0, -9.2, 16.2, 5.2, 3.4, 'ArmorSlate', bevel=0.22, segs=2)
    body.box(lx, 0.0, -10.8, 10.6, 5.6, 2.2, 'BlackRubber', bevel=0.24, segs=2)
    for k in range(5):
        body.box(lx - 3.8 + k * 1.9, 0.0, -11.9, 0.9, 5.8, 0.72, 'DarkSteel', bevel=0.06, segs=1)
    for s in (-1, 1):
        body.rod((10.5, s * 2.5, -8.2), (11.5, s * 4.5, -4.2), 0.85, 'DarkSteel', n=10)
        body.rod((22.5, s * 2.5, -8.6), (25.0, s * 4.6, -4.6), 0.85, 'DarkSteel', n=10)

    # 2. Broad Multi-Plate Armored Rear Super-Cannon Receiver (x = -14.8 .. +13.0)
    recv_pts = [
        (-14.8, -6.4),
        (-14.8, 5.8),
        (-10.8, 9.6),
        (12.2, 9.6),
        (13.6, -7.8),
        (-11.2, -7.8),
    ]
    body.prism_xz(recv_pts, -7.8, 7.8, 'ArmorSlate', bevel=0.45, segs=2)
    # Chunky angled outer olive-emerald armor sponsons (gives HUGE heavy shoulder width!)
    for s in (-1, 1):
        sponson_pts = [
            (-11.5, -5.0),
            (-11.5, 5.6),
            (-7.5, 7.8),
            (10.5, 7.8),
            (12.2, 4.0),
            (12.2, -5.0),
        ]
        body.prism_xz(sponson_pts, s * 7.4, s * 9.8, 'BFGOlive', bevel=0.28, segs=2)
        # Side intake vent louvers
        for k in range(4):
            body.box(-4.2, s * 9.95, -2.2 + k * 1.45, 7.2, 0.35, 0.62, 'DarkSteel', bevel=0.04, segs=1)
        for bx, bz in [(-9.8, 5.8), (2.2, 6.2), (10.4, 5.8), (10.4, -3.8), (-9.6, -3.8)]:
            body.bolt(bx, s * 9.95, bz, r=0.52, h=0.40, mat='DarkSteel')
        # 5-bar glowing emerald charge gauge
        add_charge_gauge_5bar(body, 5.8, s * 9.95, 1.8, side=s, bars_on=5, mat_bar='Ion', mat_peak='IonHot', scale=1.02)

    # Dorsal armored bridge / carrying spine spanning rear receiver to mid-frame!
    bridge_pts = [
        (-9.0, 9.2),
        (-5.5, 12.6),
        (24.5, 12.6),
        (29.0, 8.8),
        (26.0, 8.8),
        (23.0, 10.9),
        (-4.2, 10.9),
        (-6.2, 9.2),
    ]
    body.prism_xz(bridge_pts, -3.2, 3.2, 'ArmorSlate', bevel=0.24, segs=2)
    body.box(9.5, 0.0, 12.7, 22.0, 4.2, 0.85, 'BFGOlive', bevel=0.14, segs=1)
    # Glowing emerald dorsal status strip running down spine
    body.box(10.5, 0.0, 13.18, 16.5, 0.85, 0.25, 'Ion', bevel=0.04, segs=1)

    # Heavy rear armor hatch + corner bolts + hazard strip + crisp 1P 5-bar emerald gauge!
    body.box(-15.2, 0.0, 0.6, 1.6, 13.4, 13.6, 'Gunmetal', bevel=0.30, segs=2)
    body.box(-16.0, 0.0, -1.8, 0.72, 9.6, 6.8, 'DarkSteel', bevel=0.16, segs=1)
    for by in (-4.1, 4.1):
        for bz in (-4.6, 1.0):
            body.bolt(-16.4, by, bz, r=0.40, h=0.28, axis='X', mat='Brass')
    add_charge_gauge_5bar(body, -16.0, 0.0, 4.6, side=0, bars_on=5, mat_bar='Ion', mat_peak='LEDGreen', scale=1.25)

    # 3. Recessed Emerald Plasma Containment Chamber & Helical Copper Coils (x = 12.6 .. 35.8)
    # Heavy rear & front octagonal containment bulkheads
    body.cyl(13.2, 0.0, mz, 2.4, 9.2, 4.6, mat='DarkSteel', n=16, bevel=0.20, segs=2)
    body.cyl(34.8, 0.0, mz, 2.8, 9.8, 5.2, mat='DarkSteel', n=16, bevel=0.20, segs=2)
    # Large glowing emerald plasma core visible deep inside recessed chamber!
    body.cyl(24.0, 0.0, mz, 20.6, 4.45, 0.0, mat='Ion', n=24, bevel=0.16)
    # Translucent tinted outer plasma containment glass cylinder
    body.cyl(24.0, 0.0, mz, 19.6, 5.45, 4.85, mat='OpticGlass', n=24, bevel=0.06)
    # 5 heavy chamfered copper & steel containment coil rings wrapping the glowing chamber!
    for k in range(5):
        cx = 16.6 + k * 3.70
        body.cyl(cx, 0.0, mz, 1.55, 6.75, 5.35, mat='Copper' if k % 2 == 0 else 'Gunmetal', n=20, bevel=0.10)
    # 4 heavy axial armored containment cage bars (X-configuration leaving wide open side viewports!)
    for deg in (45, 135, 225, 315):
        a = radians(deg)
        ry = 7.45 * cos(a)
        rz = mz + 7.45 * sin(a)
        body.box(24.0, ry, rz, 20.8, 1.85, 1.85, 'DarkSteel', bevel=0.14, segs=1, rot=(a, 0, 0))

    # 4. SIGNATURE SPLAYED RADIAL COOLING FINS (unmistakable BFG10K X-wing profile!)
    for deg in (32, 148, 212, 328):
        a = radians(deg)
        for j in range(2):
            # Twin staggered armored cooling fins radiating sharply outward!
            x_f = 20.0 + j * 8.2
            r_in = 6.8
            r_out = 12.6 + (1.2 if j == 0 else 0.0)
            bm_f = bmesh.new()
            # Angled trapezoidal fin blade
            pts_fin = [
                (x_f - 3.0, r_in),
                (x_f + 3.2, r_in),
                (x_f + 1.8, r_out),
                (x_f - 2.6, r_out),
            ]
            v0 = [bm_f.verts.new((px, -0.78, pr)) for (px, pr) in pts_fin]
            v1 = [bm_f.verts.new((px, 0.78, pr)) for (px, pr) in pts_fin]
            bm_f.faces.new(v0)
            bm_f.faces.new(list(reversed(v1)))
            for i in range(4):
                k2 = (i + 1) % 4
                bm_f.faces.new([v0[i], v0[k2], v1[k2], v1[i]])
            xf_f = Matrix.Translation((0.0, 0.0, mz)) @ Matrix.Rotation(a - pi * 0.5, 4, 'X')
            bmesh.ops.transform(bm_f, matrix=xf_f, verts=bm_f.verts[:])
            body.add_bm(bm_f, 'BFGOlive' if j == 0 else 'ArmorSlate', edge_bevel=0.14, segs=1)
        # Edge copper heatpipe running cleanly along fin root
        body.rod((15.0, 8.8 * cos(a), mz + 8.8 * sin(a)), (34.0, 8.8 * cos(a), mz + 8.8 * sin(a)), 0.56, 'Copper', n=10)

    # 5. Twin Heavy Structural Stabilizer Struts Bracing Giant Front Collimator! (x = 33.8 .. 49.0)
    for s in (-1, 1):
        body.box(41.2, s * 8.95, mz, 14.8, 2.35, 3.65, 'ArmorSlate', bevel=0.20, segs=2)
        body.box(41.2, s * 10.25, mz, 12.2, 0.65, 1.85, 'BFGOlive', bevel=0.08, segs=1)
        body.rod((34.5, s * 7.6, mz + 5.2), (46.8, s * 7.8, mz + 4.4), 0.78, 'DarkSteel', n=12)
        body.rod((34.5, s * 7.6, mz - 5.2), (46.8, s * 7.8, mz - 4.4), 0.78, 'DarkSteel', n=12)
        body.bolt(36.0, s * 10.35, mz, r=0.48, h=0.35, mat='Brass')
        body.bolt(46.2, s * 10.35, mz, r=0.48, h=0.35, mat='Brass')

    # 6. Massive Front Circular Collimator Ring — DEEP stepped chamber, ZERO flat green disc, ZERO Z-fighting!
    body.cyl(47.2, 0.0, mz, 6.6, 9.65, 5.85, mat='ArmorSlate', n=28,
             r_outer2=10.25, r_inner2=6.10, bevel=0.24, segs=2)
    body.cyl(51.25, 0.0, mz, 1.5, 10.55, 6.15, mat='Gunmetal', n=28, bevel=0.14, segs=2)
    # 6 heavy segmented emitter petals + internal dark radial focusing vanes!
    for k in range(6):
        deg = k * 60.0
        a = radians(deg)
        body.arc_band(48.8, 0.0, mz, 4.6, 9.8, 11.45, deg - 18.0, deg + 18.0, 'BFGOlive', n=6, bevel=0.12)
        body.arc_band(49.6, 0.0, mz, 2.8, 5.65, 6.55, deg - 12.0, deg + 12.0, 'Copper', n=5, bevel=0.06)
        # Angled interior dark collimator vane reaching toward central plasma core!
        body.box(46.8, 4.45 * cos(a), mz + 4.45 * sin(a), 3.6, 0.55, 2.45,
                 'DarkSteel', bevel=0.06, segs=1, rot=(a + pi * 0.5, 0, 0))
    # Deep recessed hollow emerald aperture ring + dark interior bore depth (NO flat flashlight disc!)
    body.cyl(44.2, 0.0, mz, 1.4, 5.80, 4.10, mat='DarkSteel', n=24, bevel=0.06)
    body.cyl(45.2, 0.0, mz, 1.2, 4.35, 3.15, mat='Ion', n=24, bevel=0.05)
    body.cyl(49.6, 0.0, mz, 0.8, 6.18, 5.58, mat='Ion', n=24, bevel=0.04)

    # 7. Action Moving Sub-Assembly: Reciprocating Front Collimator Piston Ring & Side Lock Bars! (axis=0, -5.5 cm)
    act.cyl(46.2, 0.0, mz, 2.8, 10.15, 8.45, mat='Copper', n=28, bevel=0.10)
    for s in (-1, 1):
        act.cyl(39.8, s * 8.95, mz + 3.2, 11.0, 0.85, 0.0, mat='Chrome', n=14, bevel=0.04)
        act.cyl(39.8, s * 8.95, mz - 3.2, 11.0, 0.85, 0.0, mat='Chrome', n=14, bevel=0.04)
        act.box(45.5, s * 9.85, mz, 2.2, 1.65, 8.2, 'Gunmetal', bevel=0.12, segs=1)


BUILDERS = {
    'Knot': build_knot,
    'Wrench': build_wrench,
    'Bloom': build_bloom,
    'Prism': build_prism,
    'Lance': build_lance,
    'BFG10K': build_bfg10k,
}


# ---------------------------------------------------------------------------
# Unified Non-Overlapping UV0 Unwrap + Cycles 2K PBR Texture Baking
# ---------------------------------------------------------------------------
def configure_cycles(scene, samples=16, use_gpu=True):
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = samples
    scene.cycles.use_denoising = False
    scene.cycles.max_bounces = 2
    scene.cycles.diffuse_bounces = 1
    scene.cycles.glossy_bounces = 1
    if use_gpu:
        try:
            prefs = bpy.context.preferences.addons['cycles'].preferences
            prefs.compute_device_type = 'OPTIX'
            prefs.get_devices()
            gpus = [d for d in prefs.devices if d.type == 'OPTIX']
            if not gpus:
                prefs.compute_device_type = 'CUDA'
                prefs.get_devices()
                gpus = [d for d in prefs.devices if d.type == 'CUDA']
            if gpus:
                for d in prefs.devices:
                    d.use = (d in gpus)
                scene.cycles.device = 'GPU'
                return f'GPU({gpus[0].name})'
        except Exception as exc:
            log(f'WARN GPU init failed, using CPU: {exc}')
    scene.cycles.device = 'CPU'
    return 'CPU'


def unwrap_combined_uv0(objs):
    """Multi-object Smart UV Project + Pack Islands into a single non-overlapping [0,1] atlas."""
    for o in objs:
        me = o.data
        while len(me.uv_layers) > 0:
            me.uv_layers.remove(me.uv_layers[0])
        uv = me.uv_layers.new(name='UV0')
        me.uv_layers.active = uv
        uv.active_render = True

    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=radians(66.0), island_margin=0.004, area_weight=0.0,
                             correct_aspect=True, scale_to_bounds=False)
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(margin=0.0025, rotate=True)
    bpy.ops.object.mode_set(mode='OBJECT')


def bake_pass_to_array(objs, img, bake_type, pass_filter=None, samples=16, margin=8, use_clear=True):
    """Add an active unconnected Image Texture node to every material on objs and bake."""
    scene = bpy.context.scene
    scene.cycles.samples = samples
    scene.render.bake.margin = margin
    scene.render.bake.margin_type = 'EXTEND'
    scene.render.bake.use_clear = use_clear
    scene.render.bake.use_selected_to_active = False

    temp_nodes = []
    seen_mats = set()
    for o in objs:
        for slot in o.material_slots:
            mat = slot.material
            if mat is None or mat in seen_mats or not mat.use_nodes:
                continue
            seen_mats.add(mat)
            nt = mat.node_tree
            node = nt.nodes.new('ShaderNodeTexImage')
            node.image = img
            for n in nt.nodes:
                n.select = False
            node.select = True
            nt.nodes.active = node
            temp_nodes.append((nt, node))

    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]

    kwargs = {'type': bake_type}
    if pass_filter is not None:
        kwargs['pass_filter'] = pass_filter
    bpy.ops.object.bake(**kwargs)

    # Read linear RGBA pixels (H, W, 4)
    w, h = img.size
    arr = np.array(img.pixels[:], dtype=np.float32).reshape((h, w, 4))

    for nt, node in temp_nodes:
        nt.nodes.remove(node)
    return arr


def bake_scalar_input_as_emit(objs, img, input_name, default_val, samples=4, margin=8):
    """Temporarily wire a Principled BSDF scalar input (Metallic/Roughness) to Emission & bake pure EMIT."""
    saved = []
    seen = set()
    for o in objs:
        for slot in o.material_slots:
            mat = slot.material
            if mat is None or mat in seen or not mat.use_nodes:
                continue
            seen.add(mat)
            nt = mat.node_tree
            out = next((n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL'), None)
            bsdf = next((n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'), None)
            if out is None or bsdf is None:
                continue
            orig_links = [(l.from_socket, l.to_socket) for l in list(out.inputs['Surface'].links)]
            for l in list(out.inputs['Surface'].links):
                nt.links.remove(l)
            emit = nt.nodes.new('ShaderNodeEmission')
            inp = bsdf.inputs.get(input_name)
            if inp is not None and inp.is_linked:
                src = inp.links[0].from_socket
                nt.links.new(src, emit.inputs['Color'])
            else:
                v = float(inp.default_value) if inp is not None else float(default_val)
                emit.inputs['Color'].default_value = (v, v, v, 1.0)
            nt.links.new(emit.outputs['Emission'], out.inputs['Surface'])
            saved.append((nt, out, emit, orig_links))

    try:
        arr = bake_pass_to_array(objs, img, 'EMIT', samples=samples, margin=margin)
    finally:
        for nt, out, emit, orig_links in saved:
            nt.nodes.remove(emit)
            for fs, ts in orig_links:
                nt.links.new(fs, ts)
    return arr


def save_image_array(arr_rgb, path, colorspace='sRGB'):
    """Write float32 [0..1] (H, W, 3) numpy array via Blender image writer (exact PNG colorspace!)."""
    h, w, _ = arr_rgb.shape
    rgba = np.ones((h, w, 4), dtype=np.float32)
    rgba[:, :, :3] = np.clip(arr_rgb, 0.0, 1.0)
    img = bpy.data.images.new('_tmp_save', width=w, height=h, alpha=False, float_buffer=False)
    img.colorspace_settings.name = colorspace
    img.pixels.foreach_set(rgba.ravel())
    img.filepath_raw = str(path)
    img.file_format = 'PNG'
    img.save()
    bpy.data.images.remove(img)


def bake_weapon_pbr(name, objs, tex_dir, res=2048, samples=16):
    """Bake 2K BaseColor, ORM (AO/Rough/Metal), DirectX Normal, and Emissive PNGs."""
    t_bc = tex_dir / f'T_{name}_BaseColor.png'
    t_orm = tex_dir / f'T_{name}_ORM.png'
    t_nrm = tex_dir / f'T_{name}_Normal.png'
    t_em = tex_dir / f'T_{name}_Emissive.png'

    img_col = bpy.data.images.new(f'_bake_{name}_col', width=res, height=res, alpha=False, float_buffer=True)
    img_col.colorspace_settings.name = 'Non-Color'

    log(f'  [{name}] Baking {res}x{res} BaseColor...')
    # Note: pure conductors (metallic=1) bake black in DIFFUSE COLOR under Cycles; bake Base Color via Emission pass!
    bc = bake_color_input_as_emit(objs, img_col, samples=max(4, samples // 2), margin=18)
    save_image_array(bc[:, :, :3], t_bc, colorspace='sRGB')

    log(f'  [{name}] Baking {res}x{res} Emissive...')
    em = bake_pass_to_array(objs, img_col, 'EMIT', samples=4, margin=8)
    # Normalize emissive slightly so AgX bloom values map cleanly into 0..1 PNG (save linear-ish sRGB)
    em_max = float(np.max(em[:, :, :3]))
    em_scale = max(1.0, em_max)
    save_image_array(em[:, :, :3] / em_scale, t_em, colorspace='sRGB')

    log(f'  [{name}] Baking {res}x{res} Roughness & Metallic...')
    rgh = bake_scalar_input_as_emit(objs, img_col, 'Roughness', 0.45, samples=4, margin=18)
    met = bake_scalar_input_as_emit(objs, img_col, 'Metallic', 0.0, samples=4, margin=18)

    log(f'  [{name}] Baking {res}x{res} AO...')
    ao = bake_pass_to_array(objs, img_col, 'AO', samples=max(12, samples), margin=18)
    # Floor AO at 0.48 so moving _Action parts never reveal pitch-black cutouts when recoiling!
    ao_clean = np.clip(ao[:, :, 0] * 0.52 + 0.48, 0.48, 1.0)
    orm = np.stack([ao_clean, np.clip(rgh[:, :, 0], 0.06, 1.0), np.clip(met[:, :, 0], 0.0, 1.0)], axis=-1)
    save_image_array(orm, t_orm, colorspace='Non-Color')

    log(f'  [{name}] Baking {res}x{res} Normal (DirectX G-down for UE5)...')
    # Ensure normal bake writes straight tangent-space normals
    nrm = bake_pass_to_array(objs, img_col, 'NORMAL', samples=4, margin=18)
    nrm_dx = nrm[:, :, :3].copy()
    nrm_dx[:, :, 1] = 1.0 - nrm_dx[:, :, 1]  # Flip Green channel OpenGL -> DirectX (UE5 native!)
    save_image_array(nrm_dx, t_nrm, colorspace='Non-Color')

    bpy.data.images.remove(img_col)
    return {
        'base_color': str(t_bc),
        'orm': str(t_orm),
        'normal': str(t_nrm),
        'emissive': str(t_em),
        'emissive_scale': round(em_scale, 3),
        'resolution': res,
    }


def bake_color_input_as_emit(objs, img, samples=4, margin=10):
    """Bake exact Principled BSDF 'Base Color' (works correctly for pure metals too!)."""
    saved = []
    seen = set()
    for o in objs:
        for slot in o.material_slots:
            mat = slot.material
            if mat is None or mat in seen or not mat.use_nodes:
                continue
            seen.add(mat)
            nt = mat.node_tree
            out = next((n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL'), None)
            bsdf = next((n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'), None)
            if out is None or bsdf is None:
                continue
            orig_links = [(l.from_socket, l.to_socket) for l in list(out.inputs['Surface'].links)]
            for l in list(out.inputs['Surface'].links):
                nt.links.remove(l)
            emit = nt.nodes.new('ShaderNodeEmission')
            inp = bsdf.inputs['Base Color']
            if inp.is_linked:
                nt.links.new(inp.links[0].from_socket, emit.inputs['Color'])
            else:
                emit.inputs['Color'].default_value = inp.default_value
            nt.links.new(emit.outputs['Emission'], out.inputs['Surface'])
            saved.append((nt, out, emit, orig_links))
    try:
        arr = bake_pass_to_array(objs, img, 'EMIT', samples=samples, margin=margin)
    finally:
        for nt, out, emit, orig_links in saved:
            nt.nodes.remove(emit)
            for fs, ts in orig_links:
                nt.links.new(fs, ts)
    return arr


def assign_baked_slots_for_export(name, objs, tex_info, ion_hex, ion_strength):
    """Replace procedural multi-slots with clean UE5-ready slots:
       1) Chassis_<Name> (single unified 2K baked PBR texture set — immune to FinishShell overrides!)
       2) Ion            (MANDATORY slot checked by ArenaViewModel::CollectorMesh() & pulsing in ArenaMechanism.cpp!)
    """
    # Read Ion polygon flags BEFORE renaming any existing 'Ion' material!
    ion_names = {'Ion', 'IonPeak', 'IonHot', 'IonMagenta', 'LEDGreen', 'LEDAmber'}
    obj_ion_flags = []
    for o in objs:
        me = o.data
        flags = []
        for p in me.polygons:
            m = me.materials[p.material_index] if p.material_index < len(me.materials) else None
            mbase = m.name.split('.')[0] if m is not None else ''
            flags.append(mbase in ion_names)
        obj_ion_flags.append(flags)

    # Rename any pre-existing Chassis_<name> or Ion materials so exported slots are EXACT (NO .001 suffixes!)
    chassis_name = f'Chassis_{name}'
    for old_name in (chassis_name, 'Ion'):
        existing = bpy.data.materials.get(old_name)
        if existing is not None:
            existing.name = f'_old_{old_name}'
    mat_chassis = bpy.data.materials.new(chassis_name)
    mat_chassis.use_nodes = True
    nt = mat_chassis.node_tree
    nodes = nt.nodes
    links = nt.links
    nodes.clear()
    out = nodes.new('ShaderNodeOutputMaterial')
    out.location = (620, 0)
    bsdf = nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.location = (280, 0)
    links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])

    img_bc = bpy.data.images.load(tex_info['base_color'], check_existing=True)
    img_bc.colorspace_settings.name = 'sRGB'
    img_orm = bpy.data.images.load(tex_info['orm'], check_existing=True)
    img_orm.colorspace_settings.name = 'Non-Color'
    img_nrm = bpy.data.images.load(tex_info['normal'], check_existing=True)
    img_nrm.colorspace_settings.name = 'Non-Color'
    img_em = bpy.data.images.load(tex_info['emissive'], check_existing=True)
    img_em.colorspace_settings.name = 'sRGB'

    n_bc = nodes.new('ShaderNodeTexImage'); n_bc.image = img_bc; n_bc.location = (-420, 260)
    n_orm = nodes.new('ShaderNodeTexImage'); n_orm.image = img_orm; n_orm.location = (-420, 0)
    n_nrm = nodes.new('ShaderNodeTexImage'); n_nrm.image = img_nrm; n_nrm.location = (-420, -280)
    n_em = nodes.new('ShaderNodeTexImage'); n_em.image = img_em; n_em.location = (-420, -560)

    # AO multiply subtly on BaseColor for Cycles preview
    sep = nodes.new('ShaderNodeSeparateColor'); sep.location = (-120, 20)
    links.new(n_orm.outputs['Color'], sep.inputs['Color'])
    links.new(sep.outputs['Green'], bsdf.inputs['Roughness'])
    links.new(sep.outputs['Blue'], bsdf.inputs['Metallic'])
    links.new(n_bc.outputs['Color'], bsdf.inputs['Base Color'])

    # Convert DirectX Normal (G-down) back to OpenGL (G-up) for accurate Blender Cycles preview!
    sep_n = nodes.new('ShaderNodeSeparateColor'); sep_n.location = (-160, -280)
    inv_g = nodes.new('ShaderNodeMath'); inv_g.operation = 'SUBTRACT'; inv_g.inputs[0].default_value = 1.0; inv_g.location = (0, -280)
    com_n = nodes.new('ShaderNodeCombineColor'); com_n.location = (130, -280)
    nm = nodes.new('ShaderNodeNormalMap'); nm.location = (130, -430)
    links.new(n_nrm.outputs['Color'], sep_n.inputs['Color'])
    links.new(sep_n.outputs['Red'], com_n.inputs['Red'])
    links.new(sep_n.outputs['Green'], inv_g.inputs[1])
    links.new(inv_g.outputs[0], com_n.inputs['Green'])
    links.new(sep_n.outputs['Blue'], com_n.inputs['Blue'])
    links.new(com_n.outputs['Color'], nm.inputs['Color'])
    links.new(nm.outputs['Normal'], bsdf.inputs['Normal'])

    links.new(n_em.outputs['Color'], bsdf.inputs['Emission Color'])
    bsdf.inputs['Emission Strength'].default_value = float(tex_info['emissive_scale'])

    # Separate Ion material slot (preserves exact UV0 + runtime UE5 pulse control!)
    mat_ion = bpy.data.materials.new('Ion')
    mat_ion.use_nodes = True
    nt_i = mat_ion.node_tree
    bsdf_i = nt_i.nodes.get('Principled BSDF')
    il = hex_to_lin(ion_hex)
    bsdf_i.inputs['Base Color'].default_value = (*il, 1.0)
    bsdf_i.inputs['Metallic'].default_value = 0.05
    bsdf_i.inputs['Roughness'].default_value = 0.14
    bsdf_i.inputs['Emission Color'].default_value = (*il, 1.0)
    bsdf_i.inputs['Emission Strength'].default_value = ion_strength

    for o, poly_is_ion in zip(objs, obj_ion_flags):
        me = o.data
        me.materials.clear()
        me.materials.append(mat_chassis)
        has_ion = any(poly_is_ion)
        if has_ion:
            me.materials.append(mat_ion)
        for p, is_i in zip(me.polygons, poly_is_ion):
            p.material_index = 1 if (has_ion and is_i) else 0


# ---------------------------------------------------------------------------
# Export FBX (identical axis/unit conventions to Atelier/BuildArsenal.py)
# ---------------------------------------------------------------------------
def export_fbx(objs, path):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    bpy.ops.export_scene.fbx(
        filepath=str(path),
        use_selection=True,
        apply_unit_scale=True,
        mesh_smooth_type='FACE',
        axis_forward='-Y',
        axis_up='Z',
        add_leaf_bones=False,
        bake_anim=False,
        use_triangles=True,
    )
    h = hashlib.sha256(Path(path).read_bytes()).hexdigest()
    return h


# ---------------------------------------------------------------------------
# Empty-Scene Re-Import Audit (bounds, muzzle delta, non-manifold, normals, UV)
# ---------------------------------------------------------------------------
def audit_exported_weapon(name, fbx_body, fbx_act, tex_info):
    spec = WEAPON_SPECS[name]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(fbx_body), use_custom_normals=True, use_anim=False)
    bpy.ops.import_scene.fbx(filepath=str(fbx_act), use_custom_normals=True, use_anim=False)

    meshes = [o for o in bpy.data.objects if o.type == 'MESH']
    body_obj = next((o for o in meshes if not o.name.endswith('_Action')), None)
    act_obj = next((o for o in meshes if o.name.endswith('_Action')), None)

    all_pts_cm = []
    body_tris = act_tris = body_verts = act_verts = 0
    nm_total = 0
    inv_shells = 0
    slots = set()
    body_slots = set()
    act_slots = set()
    uv_layers = set()

    # Rasterize UV coverage & overlap check at 512x512!
    grid_n = 512
    uv_hits = np.zeros((grid_n, grid_n), dtype=np.int32)

    for o in meshes:
        me = o.data
        is_act = (o == act_obj)
        tris = sum(max(1, len(p.vertices) - 2) for p in me.polygons)
        if is_act:
            act_tris += tris
            act_verts += len(me.vertices)
            for m in me.materials:
                if m:
                    act_slots.add(m.name.split('.')[0])
        else:
            body_tris += tris
            body_verts += len(me.vertices)
            for m in me.materials:
                if m:
                    body_slots.add(m.name.split('.')[0])
        for m in me.materials:
            if m:
                slots.add(m.name.split('.')[0])
        for u in me.uv_layers:
            uv_layers.add(u.name)
        # Convert FBX re-imported meters back to cm! (scale=0.01 in Blender means 1m = 100cm!)
        pts = [o.matrix_world @ v.co * 100.0 for v in me.vertices]
        all_pts_cm.extend(pts)

        bm = bmesh.new()
        bm.from_mesh(me)
        bm.edges.ensure_lookup_table()
        nm_total += sum(1 for e in bm.edges if not e.is_manifold)
        # Signed volume test for normal orientation on closed components
        bm.transform(o.matrix_world)
        vol = bm.calc_volume(signed=True)
        if vol < -1e-9:
            inv_shells += 1
        bm.free()

        # Rasterize triangle bboxes for quick UV coverage + overlap estimate
        if len(me.uv_layers) > 0:
            uv_data = me.uv_layers[0].data
            for p in me.polygons:
                uvs = [uv_data[li].uv for li in p.loop_indices]
                if len(uvs) < 3:
                    continue
                us = [u[0] for u in uvs]
                vs = [u[1] for u in uvs]
                u0 = max(0, min(grid_n - 1, int(min(us) * grid_n)))
                u1 = max(0, min(grid_n - 1, int(max(us) * grid_n)))
                v0 = max(0, min(grid_n - 1, int(min(vs) * grid_n)))
                v1 = max(0, min(grid_n - 1, int(max(vs) * grid_n)))
                if u1 > u0 and v1 > v0:
                    # Mark interior centroid + sample points
                    cx = (u0 + u1) // 2
                    cy = (v0 + v1) // 2
                    uv_hits[cy, cx] += 1
                    uv_hits[v0:v1, u0:u1] = np.maximum(uv_hits[v0:v1, u0:u1], 1)

    uv_cov_pct = round(float(np.count_nonzero(uv_hits)) / float(grid_n * grid_n) * 100.0, 2)
    mn = [round(min(p[i] for p in all_pts_cm), 3) for i in range(3)]
    mx = [round(max(p[i] for p in all_pts_cm), 3) for i in range(3)]
    sz = [round(mx[i] - mn[i], 3) for i in range(3)]

    # Measure exact muzzle tip vertex (forward-most X point(s) in assembly!)
    max_x = max(p.x for p in all_pts_cm)
    tip_pts = [p for p in all_pts_cm if p.x >= max_x - 0.15]
    tip_x = round(max_x, 3)
    tip_y = round(sum(p.y for p in tip_pts) / len(tip_pts), 3)
    tip_z = round(sum(p.z for p in tip_pts) / len(tip_pts), 3)

    exp_mx, exp_my, exp_mz = spec['muzzle_cm']
    muzzle_delta_cm = [
        round(tip_x - exp_mx, 3),
        round(tip_y - (-exp_my), 3),
        round(tip_z - exp_mz, 3),
    ]
    muzzle_err = round(sqrt(sum(d * d for d in muzzle_delta_cm)), 3)

    has_ion = any(s == 'Ion' for s in slots)
    # Measure TRUE baked UV atlas occupancy from T_<name>_BaseColor.png (non-background pixels!)
    if tex_info and Path(tex_info.get('base_color', '')).is_file():
        tmp_i = bpy.data.images.load(str(tex_info['base_color']), check_existing=False)
        tw_b, th_b = tmp_i.size
        px = np.array(tmp_i.pixels[:], dtype=np.float32).reshape((th_b, tw_b, 4))[:, :, :3]
        bpy.data.images.remove(tmp_i)
        uv_cov_pct = round(float(np.count_nonzero(np.max(px, axis=2) > 0.005)) / float(tw_b * th_b) * 100.0, 2)
    return {
        'name': name,
        'form': spec['form'],
        'body_tris': body_tris,
        'action_tris': act_tris,
        'total_tris': body_tris + act_tris,
        'body_verts': body_verts,
        'action_verts': act_verts,
        'bounds_min_cm': mn,
        'bounds_max_cm': mx,
        'size_cm': sz,
        'expected_muzzle_cm': list(spec['muzzle_cm']),
        'measured_tip_cm': [tip_x, tip_y, tip_z],
        'muzzle_delta_cm': muzzle_delta_cm,
        'muzzle_err_cm': muzzle_err,
        'non_manifold_edges': nm_total,
        'inverted_volume_objects': inv_shells,
        'materials': sorted(slots),
        'body_materials': sorted(body_slots),
        'action_materials': sorted(act_slots),
        'has_mandatory_ion_slot': ('Ion' in body_slots),
        'uv_layers': sorted(uv_layers),
        'uv_coverage_pct': uv_cov_pct,
        'textures': tex_info,
    }


# ---------------------------------------------------------------------------
# 8-Angle Cycles Studio Contact Sheet + Hero & 1P POV Closeups (FROM BAKED PNGs!)
# ---------------------------------------------------------------------------
def setup_studio_scene(gpu=True):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.unit_settings.system = 'METRIC'
    sc.unit_settings.scale_length = 0.01
    configure_cycles(sc, samples=24, use_gpu=gpu)
    sc.cycles.use_denoising = True
    sc.cycles.max_bounces = 4
    sc.cycles.diffuse_bounces = 2
    sc.cycles.glossy_bounces = 2
    sc.view_settings.view_transform = 'AgX'
    sc.view_settings.look = 'AgX - Medium High Contrast'
    sc.view_settings.exposure = 0.15

    # Better brighter balanced 3-point + soft dome lighting for accurate PBR evaluation
    world = bpy.data.worlds.new('StudioWorld')
    world.use_nodes = True
    bg = world.node_tree.nodes.get('Background')
    bg.inputs['Color'].default_value = (0.14, 0.16, 0.19, 1.0)
    bg.inputs['Strength'].default_value = 1.15
    sc.world = world

    # 3-point + rim studio area lighting (values scaled for cm world!)
    lights = [
        ('Key',  (28, -95, 78),  95, 65, (1.00, 0.97, 0.92), 92000),
        ('Fill', (-55, 85, 42),  110, 65, (0.78, 0.88, 1.00), 65000),
        ('Rim',  (85, 55, 55),   60, 40, (0.88, 0.94, 1.00), 62000),
        ('Kick', (-35, -75, -55), 85, 42, (1.00, 0.90, 0.78), 42000),
    ]
    for lname, loc, sx, sy, col, energy in lights:
        ld = bpy.data.lights.new(lname, type='AREA')
        ld.shape = 'RECTANGLE'
        ld.size = sx
        ld.size_y = sy
        ld.color = col
        ld.energy = energy
        lo = bpy.data.objects.new(lname, ld)
        lo.location = loc
        lo.rotation_euler = (Vector((18, 0, -2)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
        sc.collection.objects.link(lo)

    cam_d = bpy.data.cameras.new('Cam')
    cam_d.clip_start = 0.5
    cam_d.clip_end = 5000.0
    cam = bpy.data.objects.new('Cam', cam_d)
    sc.collection.objects.link(cam)
    sc.camera = cam
    return sc, cam, world


def point_camera(cam, eye, target, lens=45.0, ortho_scale=None):
    cam.location = Vector(eye)
    direction = Vector(target) - Vector(eye)
    cam.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()
    if ortho_scale is not None:
        cam.data.type = 'ORTHO'
        cam.data.ortho_scale = ortho_scale
    else:
        cam.data.type = 'PERSP'
        cam.data.lens = lens


def load_png_rgb(path):
    img = bpy.data.images.load(str(path), check_existing=False)
    w, h = img.size
    arr = np.array(img.pixels[:], dtype=np.float32).reshape((h, w, 4))[:, :, :3]
    bpy.data.images.remove(img)
    return arr


def render_weapon_review_pack(name, fbx_body, fbx_act, tex_info, review_dir):
    spec = WEAPON_SPECS[name]
    review_dir.mkdir(parents=True, exist_ok=True)
    sc, cam, world = setup_studio_scene(gpu=True)

    # Re-import EXPORTED FBXs (exact UE5 geometry!)
    bpy.ops.import_scene.fbx(filepath=str(fbx_body), use_custom_normals=True, use_anim=False)
    bpy.ops.import_scene.fbx(filepath=str(fbx_act), use_custom_normals=True, use_anim=False)
    objs = [o for o in bpy.data.objects if o.type == 'MESH']
    bpy.context.view_layer.update()

    # Wire ACTUAL baked 2K PBR PNGs (exact textures UE5 loads!)
    assign_baked_slots_for_export(name, objs, tex_info, spec['ion_hex'], spec['ion_strength'])
    # Re-verify scale after import_scene.fbx (source scene scale_length=0.01 exports meters, scale=0.01)
    raw_pts = [o.matrix_world @ v.co for o in objs for v in o.data.vertices]
    raw_span = max(max(p[i] for p in raw_pts) - min(p[i] for p in raw_pts) for i in range(3))
    mul = 100.0 if raw_span < 5.0 else 1.0
    for o in objs:
        o.scale = o.scale * mul
    bpy.context.view_layer.update()
    pts = [o.matrix_world @ v.co for o in objs for v in o.data.vertices]
    mn = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    mx = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    center = (mn + mx) * 0.5
    ext = mx - mn
    span = max(ext.x, ext.y, ext.z)

    # Reposition lights around actual weapon center (bright neutral PBR studio!)
    for lname, rel, energy in [
        ('Key',  (0.45, -1.65, 1.15), 115000 * (span / 60.0) ** 1.6),
        ('Fill', (-0.85, 1.55, 0.85),  82000 * (span / 60.0) ** 1.6),
        ('Rim',  (1.25, 0.95, 0.92),   72000 * (span / 60.0) ** 1.6),
        ('Kick', (-0.45, -1.15, -0.95), 48000 * (span / 60.0) ** 1.6),
    ]:
        lo = bpy.data.objects[lname]
        lo.location = center + Vector(rel) * span
        lo.rotation_euler = (center - lo.location).to_track_quat('-Z', 'Y').to_euler()
        lo.data.energy = energy

    # Properly framed hero & 1P POV cameras (melee weapons slightly angled for clear blade/jaw 1P read!)
    hero_eye = center + Vector((span * 0.62, -span * 1.48, span * 0.42))
    if name in ('Knot', 'Wrench'):
        pov_eye = Vector((mn.x - span * 0.42, -span * 0.62, center.z + span * 0.38))
        pov_tgt = Vector((center.x + span * 0.16, 0.0, center.z + span * 0.06))
    else:
        pov_eye = Vector((mn.x - span * 0.56, -span * 0.34, center.z + span * 0.32))
        pov_tgt = Vector((center.x + span * 0.20, 0.0, center.z + span * 0.02))

    # 1. High-res Hero 3/4 Render (1280x720)
    sc.render.resolution_x = 1280
    sc.render.resolution_y = 720
    sc.render.image_settings.file_format = 'PNG'
    sc.cycles.samples = 32
    hero_path = review_dir / f'{name}_hero.png'
    point_camera(cam, hero_eye, center, lens=45.0)
    sc.render.filepath = str(hero_path)
    bpy.ops.render.render(write_still=True)

    # 2. High-res 1P POV Render (1280x720)
    pov_path = review_dir / f'{name}_1p.png'
    point_camera(cam, pov_eye, pov_tgt, lens=32.0)
    sc.render.filepath = str(pov_path)
    bpy.ops.render.render(write_still=True)

    # 3. 8-Angle Contact Sheet (4x2 tiles @ 640x480 = 2560x960)
    tw, th = 640, 480
    sc.render.resolution_x = tw
    sc.render.resolution_y = th
    sc.cycles.samples = 18
    tmp_tile = review_dir / f'_tile_{name}.png'
    ortho_w = span * 1.24
    ortho_end = max(ext.y, ext.z) * 1.65

    views = [
        ('left',       center + Vector((0.0, -span * 1.8, 0.0)),           center, ortho_w,   None, False),
        ('right',      center + Vector((0.0,  span * 1.8, 0.0)),           center, ortho_w,   None, False),
        ('front',      center + Vector((span * 1.8, 0.0, 0.0)),            center, ortho_end, None, False),
        ('rear',       center + Vector((-span * 1.8, 0.0, 0.0)),           center, ortho_end, None, False),
        ('top',        center + Vector((0.0, 0.0, span * 1.8)),            center, ortho_w,   None, False),
        ('hero',       hero_eye,                                           center, None,      45.0, False),
        ('1p_pov',     pov_eye,                                            pov_tgt, None,     32.0, False),
        ('silhouette', center + Vector((0.0, -span * 1.8, 0.0)),           center, ortho_w,   None, True),
    ]
    sheet = np.zeros((th * 2, tw * 4, 3), dtype=np.float32)
    saved_mats = {}
    black_mat = bpy.data.materials.new('_SilhouetteBlack')
    black_mat.use_nodes = True
    bsdf_b = black_mat.node_tree.nodes.get('Principled BSDF')
    bsdf_b.inputs['Base Color'].default_value = (0.0, 0.0, 0.0, 1.0)
    bsdf_b.inputs['Roughness'].default_value = 1.0
    bsdf_b.inputs['Specular IOR Level'].default_value = 0.0
    bg = world.node_tree.nodes.get('Background')

    for idx, (label, eye, tgt, oscale, lens, is_sil) in enumerate(views):
        if is_sil:
            bg.inputs['Color'].default_value = (0.86, 0.88, 0.90, 1.0)
            bg.inputs['Strength'].default_value = 1.0
            for o in objs:
                saved_mats[o.name] = [m for m in o.data.materials]
                o.data.materials.clear()
                o.data.materials.append(black_mat)
        point_camera(cam, eye, tgt, lens=lens or 48.0, ortho_scale=oscale)
        sc.render.filepath = str(tmp_tile)
        bpy.ops.render.render(write_still=True)
        tile = load_png_rgb(tmp_tile)
        row = idx // 4
        col = idx % 4
        # Blender image array is bottom-up: put row 0 at top half (th:2*th), row 1 at bottom half (0:th)
        y0 = (1 - row) * th
        x0 = col * tw
        sheet[y0:y0 + th, x0:x0 + tw, :] = tile
        if is_sil:
            for o in objs:
                o.data.materials.clear()
                for m in saved_mats[o.name]:
                    o.data.materials.append(m)

    if tmp_tile.exists():
        tmp_tile.unlink()

    sheet_path = review_dir / f'{name}_sheet.png'
    save_image_array(sheet, sheet_path, colorspace='sRGB')
    return {
        'sheet': str(sheet_path),
        'hero': str(hero_path),
        'pov': str(pov_path),
    }


# ---------------------------------------------------------------------------
# Main Weapon Build Orchestrator
# ---------------------------------------------------------------------------
def build_weapon(name, out_dir, round_num, res=2048, samples=16, skip_renders=False):
    log(f'=== BUILDING SM_{name} (Round {round_num}) ===')
    spec = WEAPON_SPECS[name]
    fbx_dir = out_dir / 'FBX'
    blend_dir = out_dir / 'Blend'
    tex_dir = out_dir / 'Textures'
    rev_dir = out_dir / f'Review_R{round_num}'
    for d in (fbx_dir, blend_dir, tex_dir, rev_dir):
        d.mkdir(parents=True, exist_ok=True)

    # Clean cm scene
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.unit_settings.system = 'METRIC'
    sc.unit_settings.scale_length = 0.01
    bpy.context.preferences.filepaths.save_version = 0
    dev = configure_cycles(sc, samples=samples, use_gpu=True)
    log(f'  [{name}] Cycles device: {dev}')

    mats = build_procedural_materials(spec['ion_hex'], spec['ion_strength'])
    body_geo = GeoBuilder()
    act_geo = GeoBuilder()
    BUILDERS[name](body_geo, act_geo)

    obj_body = body_geo.to_object(f'SM_{name}', mats, pivot=(0.0, 0.0, 0.0))
    obj_act = act_geo.to_object(f'SM_{name}_Action', mats, pivot=spec['action']['pivot'])
    objs = [obj_body, obj_act]

    log(f'  [{name}] Body polys={len(obj_body.data.polygons)}, Action polys={len(obj_act.data.polygons)}')
    log(f'  [{name}] Smart UV unwrapping + packing combined atlas...')
    unwrap_combined_uv0(objs)

    tex_info = bake_weapon_pbr(name, objs, tex_dir, res=res, samples=samples)
    assign_baked_slots_for_export(name, objs, tex_info, spec['ion_hex'], spec['ion_strength'])

    fbx_body = fbx_dir / f'SM_{name}.fbx'
    fbx_act = fbx_dir / f'SM_{name}_Action.fbx'
    sha_body = export_fbx([obj_body], fbx_body)
    sha_act = export_fbx([obj_act], fbx_act)

    blend_path = blend_dir / f'SM_{name}.blend'
    bpy.ops.wm.save_as_mainfile(filepath=str(blend_path), compress=True)
    log(f'  [{name}] Exported FBX + saved {blend_path.name}')

    audit = audit_exported_weapon(name, fbx_body, fbx_act, tex_info)
    audit['fbx_body'] = str(fbx_body)
    audit['fbx_action'] = str(fbx_act)
    audit['sha256_body'] = sha_body
    audit['sha256_action'] = sha_act
    audit['action_profile'] = spec['action']
    log(f'  [{name}] Audit: tris={audit["total_tris"]} muzzle_err={audit["muzzle_err_cm"]}cm '
        f'nm={audit["non_manifold_edges"]} ion={audit["has_mandatory_ion_slot"]} uv={audit["uv_coverage_pct"]}%')

    if not skip_renders:
        log(f'  [{name}] Rendering 8-angle Cycles sheet + hero/1P from baked PBR PNGs...')
        renders = render_weapon_review_pack(name, fbx_body, fbx_act, tex_info, rev_dir)
        audit['renders'] = renders
    return audit


def parse_cli():
    argv = sys.argv
    if '--' in argv:
        argv = argv[argv.index('--') + 1:]
    else:
        argv = []
    p = argparse.ArgumentParser()
    p.add_argument('--out', default=r'C:\MA-Work\Art157_Armory')
    p.add_argument('--round', type=int, default=1)
    p.add_argument('--only', default='all')
    p.add_argument('--res', type=int, default=2048)
    p.add_argument('--samples', type=int, default=16)
    p.add_argument('--skip-renders', action='store_true')
    return p.parse_args(argv)


def main():
    global LOG_PATH
    args = parse_cli()
    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)
    LOG_PATH = out_dir / f'build_r{args.round}.log'
    if LOG_PATH.exists():
        LOG_PATH.unlink()
    done_file = out_dir / f'build_r{args.round}.done'
    err_file = out_dir / f'build_r{args.round}.err'
    for f in (done_file, err_file):
        if f.exists():
            f.unlink()

    try:
        names = list(WEAPON_SPECS.keys()) if args.only == 'all' else [n.strip() for n in args.only.split(',') if n.strip()]
        log(f'HeroWeapons157.py Round {args.round}: targets={names} res={args.res} samples={args.samples}')
        manifest_path = out_dir / 'manifest.json'
        manifest = json.loads(manifest_path.read_text(encoding='utf-8')) if manifest_path.exists() else {}
        for name in names:
            manifest[name] = build_weapon(
                name, out_dir, args.round, res=args.res, samples=args.samples, skip_renders=args.skip_renders,
            )
        manifest_path.write_text(json.dumps(manifest, indent=2), encoding='utf-8')
        audit_path = out_dir / f'audit_r{args.round}.json'
        audit_path.write_text(json.dumps({k: manifest[k] for k in names}, indent=2), encoding='utf-8')
        log(f'ALL DONE! Wrote {audit_path}')
        done_file.write_text('OK', encoding='utf-8')
    except Exception:
        tb = traceback.format_exc()
        log('FATAL:\n' + tb)
        err_file.write_text(tb, encoding='utf-8')
        done_file.write_text('ERR', encoding='utf-8')


if __name__ == '__main__':
    main()
