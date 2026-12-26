"""Original Squad Fortress equipment in cm for Blender 5.3.
Set MA_ATELIER to a scratch directory. Generate the FBXs there and render studies.
Wave 1 AAA overhaul:
- SM_Crew_Medic: zero-overlap split ceramic/oxide shell, real glass syringe vial,
  recessed UV-mapped ECG monitor (no 3D rod ECG), refined metallic needle nozzle.
- SM_Crew_Weaver: authentic Heavy scale (80 cm), top chainsaw carry handle,
  under-slung/side ammo drum + curved cartridge feed chute into receiver,
  crisp multi-barrel muzzle clamp rings.
- All 9 Class Backpacks (including NEW SM_Crew_EngineerPack) with sculpted
  torso harness & shoulder straps; fixed WeaverPack drum/chute, AnchorPack chevron,
  CourierPack fins, WardenPack caution strips.
- 5 smoothed grenades (lofted curved spoon levers + true 32x12 torus pull rings)
  + SM_Crew_Detpipe + NEW SM_Crew_Detpack (twin charges, 5/20/50s timer dial,
  LED bezel, carry handle & shoulder strap).
"""
from pathlib import Path
import math, sys, os, json
import bpy, bmesh
from math import cos, sin, pi, radians
from mathutils import Vector, Matrix

sys.path.insert(0, str(Path(__file__).parent))
import BuildArsenal as af
from BuildArsenal import box, tube, rod, hull, loft, shell, oval, hose, pin_pair, spline, panel, OUT
from BuildArsenal import O, S, N, C, B, G, W, L, D, A, I

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
sc = bpy.context.scene
sc.unit_settings.system = 'METRIC'
sc.unit_settings.scale_length = 0.01
(OUT / 'FBX').mkdir(exist_ok=True, parents=True)

af.finishes[A] = ((0.64, 0.036, 0.010), 0.36, 0.32)
af.finishes[I] = ((0.054, 0.88, 0.97), 0.12, 0.16)

TEX_DIR = OUT / 'Textures'


def _load_tex(filename, colorspace='sRGB'):
    p = TEX_DIR / filename
    if not p.exists():
        return None
    img = bpy.data.images.load(str(p), check_existing=True)
    img.colorspace_settings.name = colorspace
    if not img.packed_file:
        try:
            img.pack()
        except RuntimeError:
            pass
    return img


def _enhance_material(key, mat, finish):
    """Add procedural AO crevice darkening, subtle edge wear, grime roughness breakup,
    and real translucent refractive Glass for Cycles renders matching UE5 PBR intent.
    """
    color, metal, rough = finish
    nt = mat.node_tree
    nodes = nt.nodes
    links = nt.links
    bs = nodes.get('Principled BSDF')
    if not bs:
        return mat

    if key == I:
        bs.inputs['Base Color'].default_value = (*color, 1)
        bs.inputs['Emission Color'].default_value = (*color, 1)
        bs.inputs['Emission Strength'].default_value = 3.4
        bs.inputs['Roughness'].default_value = 0.16
        return mat

    if key == L:
        # Real clear medical/optical glass with thickness refraction in Cycles
        bs.inputs['Base Color'].default_value = (0.72, 0.91, 0.96, 1.0)
        bs.inputs['Metallic'].default_value = 0.0
        bs.inputs['Roughness'].default_value = 0.055
        bs.inputs['IOR'].default_value = 1.48
        if 'Transmission Weight' in bs.inputs:
            bs.inputs['Transmission Weight'].default_value = 0.88
        if 'Coat Weight' in bs.inputs:
            bs.inputs['Coat Weight'].default_value = 0.35
        return mat

    # Ambient Occlusion crevice darkening
    ao = nodes.new('ShaderNodeAmbientOcclusion')
    ao.samples = 8
    ao.inputs['Distance'].default_value = 4.5
    ao.location = (-600, 560)

    # Edge-wear highlight using Pointiness — strictly on sharp ridges only!
    geom = nodes.new('ShaderNodeNewGeometry')
    geom.location = (-860, 740)
    ramp = nodes.new('ShaderNodeMapRange')
    ramp.clamp = True
    ramp.inputs['From Min'].default_value = 0.535
    ramp.inputs['From Max'].default_value = 0.600
    ramp.inputs['To Min'].default_value = 0.0
    ramp.inputs['To Max'].default_value = 0.0 if key in (G, D, L) else (0.28 if key in (A, O) else 0.22)
    ramp.location = (-620, 740)
    links.new(geom.outputs['Pointiness'], ramp.inputs['Value'])

    # Grab existing Base Color input link if af.shader() wired one
    bc_inp = bs.inputs['Base Color']
    if bc_inp.is_linked:
        src_bc = bc_inp.links[0].from_socket
    else:
        rgb = nodes.new('ShaderNodeRGB')
        rgb.outputs[0].default_value = (*color, 1)
        src_bc = rgb.outputs[0]

    # Multiply AO subtly into base color (crevice darkening)
    ao_pow = nodes.new('ShaderNodeMapRange')
    ao_pow.clamp = True
    ao_pow.inputs['From Min'].default_value = 0.0
    ao_pow.inputs['From Max'].default_value = 1.0
    ao_pow.inputs['To Min'].default_value = 0.38
    ao_pow.inputs['To Max'].default_value = 1.0
    ao_pow.location = (-380, 560)
    links.new(ao.outputs['AO'], ao_pow.inputs['Value'])

    ao_mix = nodes.new('ShaderNodeMix')
    ao_mix.data_type = 'RGBA'
    ao_mix.blend_type = 'MULTIPLY'
    ao_mix.inputs['Factor'].default_value = 0.88
    ao_mix.location = (-180, 440)
    links.new(src_bc, ao_mix.inputs['A'])
    links.new(ao_pow.outputs['Result'], ao_mix.inputs['B'])

    # Blend subtle worn bare-metal tint ONLY along razor-sharp chamfered corners
    edge_mix = nodes.new('ShaderNodeMix')
    edge_mix.data_type = 'RGBA'
    edge_mix.blend_type = 'MIX'
    edge_col = (0.26, 0.28, 0.31, 1.0) if key in (A, O, W) else (0.58, 0.62, 0.66, 1.0)
    edge_mix.inputs['B'].default_value = edge_col
    edge_mix.location = (-20, 460)
    links.new(ramp.outputs['Result'], edge_mix.inputs['Factor'])
    links.new(ao_mix.outputs['Result'], edge_mix.inputs['A'])
    links.new(edge_mix.outputs['Result'], bc_inp)

    # Subtle grime/roughness breakup via procedural noise (world/object coords)
    tc = nodes.new('ShaderNodeTexCoord')
    tc.location = (-1080, 120)
    noise = nodes.new('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value = 0.55
    noise.inputs['Detail'].default_value = 6.0
    noise.inputs['Roughness'].default_value = 0.62
    noise.location = (-860, 120)
    links.new(tc.outputs['Object'], noise.inputs['Vector'])

    r_inp = bs.inputs['Roughness']
    grime_map = nodes.new('ShaderNodeMapRange')
    grime_map.clamp = True
    grime_map.inputs['From Min'].default_value = 0.25
    grime_map.inputs['From Max'].default_value = 0.78
    grime_map.inputs['To Min'].default_value = 0.80
    grime_map.inputs['To Max'].default_value = 1.24
    grime_map.location = (-620, 120)
    links.new(noise.outputs['Fac'], grime_map.inputs['Value'])

    if r_inp.is_linked:
        src_r = r_inp.links[0].from_socket
        rmul = nodes.new('ShaderNodeMath')
        rmul.operation = 'MULTIPLY'
        rmul.use_clamp = True
        rmul.location = (-160, 140)
        links.new(src_r, rmul.inputs[0])
        links.new(grime_map.outputs['Result'], rmul.inputs[1])
        links.new(rmul.outputs[0], r_inp)
    else:
        rmul = nodes.new('ShaderNodeMath')
        rmul.operation = 'MULTIPLY'
        rmul.use_clamp = True
        rmul.inputs[0].default_value = rough
        rmul.location = (-160, 140)
        links.new(grime_map.outputs['Result'], rmul.inputs[1])
        links.new(rmul.outputs[0], r_inp)

    return mat


def _make_image_mat(name, filename, emission=0.0, rough=0.35, metal=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nodes = nt.nodes
    links = nt.links
    bs = nodes.get('Principled BSDF')
    bs.inputs['Roughness'].default_value = rough
    bs.inputs['Metallic'].default_value = metal
    img = _load_tex(filename, 'sRGB')
    if img:
        tex = nodes.new('ShaderNodeTexImage')
        tex.image = img
        tex.location = (-420, 260)
        links.new(tex.outputs['Color'], bs.inputs['Base Color'])
        if emission > 0.0:
            links.new(tex.outputs['Color'], bs.inputs['Emission Color'])
            bs.inputs['Emission Strength'].default_value = emission
    return m


materials = {}
has_af_tex = (TEX_DIR / 'T_AF_Brush.tga').exists()
for k, p in af.finishes.items():
    if has_af_tex:
        m = af.shader(k, p)
    else:
        m = bpy.data.materials.new(k)
        m.use_nodes = True
        bs = m.node_tree.nodes.get('Principled BSDF')
        bs.inputs['Base Color'].default_value = (*p[0], 1)
        bs.inputs['Metallic'].default_value = p[1]
        bs.inputs['Roughness'].default_value = p[2]
    materials[k] = _enhance_material(k, m, p)

materials['Screen_ECG'] = _make_image_mat('Screen_ECG', 'T_CW_ECG.png', emission=2.6, rough=0.08, metal=0.0)
materials['Timer_Dial'] = _make_image_mat('Timer_Dial', 'T_CW_TimerDial.png', emission=1.15, rough=0.48, metal=0.04)
materials['Pressure_Gauge'] = _make_image_mat('Pressure_Gauge', 'T_CW_PressureGauge.png', emission=0.22, rough=0.22, metal=0.0)
materials['Caution'] = _make_image_mat('Caution', 'T_CW_Caution.png', emission=0.0, rough=0.46, metal=0.18)

# Pending UV-mapped decal patches for the current geometry being built
_pending_decals = []


def add_uv_quad(corners, mat_key, uvs=((0, 0), (1, 0), (1, 1), (0, 1))):
    """Queue an exact UV-mapped quad patch attached when emit() builds the mesh."""
    _pending_decals.append(('quad', mat_key, [tuple(c) for c in corners], list(uvs)))


def add_uv_disk(center, normal, r, mat_key, up_hint=(0, 0, 1), n=32):
    """Queue an exact UV-mapped circular dial/gauge face oriented along normal."""
    _pending_decals.append(('disk', mat_key, tuple(center), tuple(normal), r, tuple(up_hint), n))


def add_caution_strip(center, axis_u, axis_v, length, height, u_tiles=2.0):
    """Add a clean rectangular UV-mapped hazard caution stripe quad."""
    c = Vector(center)
    u = Vector(axis_u).normalized() * (length * 0.5)
    v = Vector(axis_v).normalized() * (height * 0.5)
    corners = [c - u - v, c + u - v, c + u + v, c - u + v]
    uvs = [(0, 0), (u_tiles, 0), (u_tiles, 1), (0, 1)]
    add_uv_quad(corners, 'Caution', uvs)


def _apply_decals(obj):
    if not _pending_decals:
        return
    me = obj.data
    bm = bmesh.new()
    bm.from_mesh(me)
    uv_layer = bm.loops.layers.uv.get('UV0') or bm.loops.layers.uv.new('UV0')

    mat_index_map = {m.name: i for i, m in enumerate(me.materials)}

    def ensure_mat(key):
        if key not in mat_index_map:
            me.materials.append(materials[key])
            mat_index_map[key] = len(me.materials) - 1
        return mat_index_map[key]

    for item in _pending_decals:
        if item[0] == 'quad':
            _, key, corners, uvs = item
            mi = ensure_mat(key)
            mi_back = ensure_mat('Oxide')
            p0, p1, p2, p3 = [Vector(c) for c in corners]
            nrm = (p1 - p0).cross(p3 - p0).normalized()
            depth = 0.08
            fvs = [bm.verts.new(p + nrm * (depth * 0.5)) for p in (p0, p1, p2, p3)]
            bvs = [bm.verts.new(p - nrm * (depth * 0.5)) for p in (p0, p1, p2, p3)]
            ff = bm.faces.new(fvs)
            ff.material_index = mi
            ff.smooth = False
            for loop, uv in zip(ff.loops, uvs):
                loop[uv_layer].uv = uv
            bf = bm.faces.new(list(reversed(bvs)))
            bf.material_index = mi
            bf.smooth = False
            for loop, uv in zip(bf.loops, reversed(uvs)):
                loop[uv_layer].uv = uv
            for idx in range(4):
                ni = (idx + 1) % 4
                sf = bm.faces.new([fvs[ni], fvs[idx], bvs[idx], bvs[ni]])
                sf.material_index = mi_back
                sf.smooth = False
        elif item[0] == 'disk':
            _, key, center, normal, r, up_hint, n = item
            mi = ensure_mat(key)
            mi_back = ensure_mat('Oxide')
            ctr = Vector(center)
            nrm = Vector(normal).normalized()
            up = Vector(up_hint)
            if abs(up.dot(nrm)) > 0.95:
                up = Vector((1, 0, 0)) if abs(nrm.x) < 0.9 else Vector((0, 1, 0))
            right = up.cross(nrm).normalized()
            up = nrm.cross(right).normalized()
            depth = 0.08
            fvs, bvs, uvs = [], [], []
            for j in range(n):
                a = j * 2 * pi / n
                ca, sa = cos(a), sin(a)
                pt = ctr + (right * ca + up * sa) * r
                fvs.append(bm.verts.new(pt))
                bvs.append(bm.verts.new(pt - nrm * depth))
                uvs.append((0.5 + 0.48 * ca, 0.5 + 0.48 * sa))
            ff = bm.faces.new(fvs)
            ff.material_index = mi
            ff.smooth = False
            for loop, uv in zip(ff.loops, uvs):
                loop[uv_layer].uv = uv
            bf = bm.faces.new(list(reversed(bvs)))
            bf.material_index = mi_back
            bf.smooth = False
            for idx in range(n):
                ni = (idx + 1) % n
                sf = bm.faces.new([fvs[ni], fvs[idx], bvs[idx], bvs[ni]])
                sf.material_index = mi_back
                sf.smooth = False

    bm.to_mesh(me)
    bm.free()
    me.update()
    _pending_decals.clear()


manifest = []
objects = {}
af.dest = af.Geometry()


def emit(key):
    label = 'SM_Crew_' + key
    assert I in af.dest.s and A in af.dest.s, (key, set(af.dest.s))
    obj = af.dest.object(label, materials)
    _apply_decals(obj)
    # Remove any zero-area degenerate faces before FBX export
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.dissolve_degenerate(bm, dist=1e-4, edges=bm.edges[:])
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()
    obj.select_set(False)
    manifest.append(af.fbx([obj], label))
    objects[key] = obj
    af.dest = af.Geometry()


def disk(z, l, r, m, x=0, y=0, n=32, bore=0):
    tube(x, y, z, l, r, m, bore, n, 'Z', 0.08)


def vessel(st, m, x=0, y=0, n=32):
    loft([[(x + w * cos(j * 2 * pi / n), y + w * sin(j * 2 * pi / n), z)
           for j in range(n)] for z, w in spline(st, 3)], m)


def pod(st, m, x=0, y=0, style=0.65, n=24):
    loft([[(x + dx, y + dy, z) for dx, dy in oval(w, r, style, n)]
          for z, w, r in spline(st, 3)], m)


def bolt(x, y, z, r=0.43, axis='X'):
    tube(x, y, z, 0.34, r, N, n=6, axis=axis, e=0.02)
    off = {'X': (-0.18, 0, 0), 'Y': (0, 0.18, 0), 'Z': (0, 0, 0.18)}[axis]
    tube(x + off[0], y + off[1], z + off[2], 0.08, 0.50 * r, D, n=6, axis=axis, e=0.01)


def spoke(z, r, a):
    return (r * cos(a), r * sin(a), z)


def tiles(z, h, r, delta, c, m, offset=0):
    for j in range(c):
        a = (j + offset) * 2 * pi / c
        loft([[spoke(v, w, t) for v, w in [(z - h / 2, r), (z - h / 2, r + delta), (z + h / 2, r + delta), (z + h / 2, r)]]
              for t in [a + (i / 4 - 0.5) * 5.66 / c for i in range(5)]], m, 0.10)


def ridge(x, y, z, r, m, axis='X'):
    if axis == 'X':
        tube(x, y, z, 1.09, r, m, n=32, e=0.12)
        tube(x - 0.51, y, z, 0.34, r * 0.79, G, n=32)
        tube(x - 0.69, y, z, 0.29, r * 0.59, L, n=32)
        tube(x - 0.85, y, z, 0.13, r * 0.34, I, n=24)
    else:
        tube(x, y, z, 1.09, r, m, n=32, axis=axis, e=0.12)


def cross(x, y, z, size):
    """Single continuous beveled emissive cross, zero coplanar overlaps."""
    p = [(-1, -3), (1, -3), (1, -1), (3, -1), (3, 1), (1, 1),
         (1, 3), (-1, 3), (-1, 1), (-3, 1), (-3, -1), (-1, -1)]
    loft([[(v, y + j * size / 6, z + k * size / 6) for j, k in p]
          for v in [x - 0.22, x + 0.12]], I, 0.07)


def torus(center, major_r, minor_r, m, axis='X', major_n=32, minor_n=12):
    """True closed manifold torus (used for smooth grenade pull rings & cable collars)."""
    cx, cy, cz = center
    ctr = Vector((cx, cy, cz))
    if axis == 'X':
        u, v, w = Vector((0, 1, 0)), Vector((0, 0, 1)), Vector((1, 0, 0))
    elif axis == 'Y':
        u, v, w = Vector((1, 0, 0)), Vector((0, 0, 1)), Vector((0, 1, 0))
    else:
        u, v, w = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))
    verts = []
    for i in range(major_n):
        th = 2 * pi * i / major_n
        radial = u * cos(th) + v * sin(th)
        ring_c = ctr + radial * major_r
        for j in range(minor_n):
            ph = 2 * pi * j / minor_n
            verts.append(tuple(ring_c + radial * (minor_r * cos(ph)) + w * (minor_r * sin(ph))))
    faces = []
    for i in range(major_n):
        ni = (i + 1) % major_n
        for j in range(minor_n):
            nj = (j + 1) % minor_n
            a = i * minor_n + j
            b = i * minor_n + nj
            c = ni * minor_n + nj
            d = ni * minor_n + j
            faces.append((a, b, c, d))
    af.dest.solid(verts, faces, m, 0)


def half_arch_shell(stations, m, top=True, p=0.62, n_arc=16):
    """Clean non-overlapping half-shell (upper cowl OR lower chassis) so split
    surfaces NEVER intersect or z-fight!
    stations: list of (x, z_split, half_width, arch_height)
    """
    rings = []
    for x, zs, w, h in spline(stations, 3):
        pts = []
        for i in range(n_arc + 1):
            t = i / n_arc
            ang = t * pi  # 0 .. pi
            dy = w * math.copysign(abs(cos(ang)) ** p, cos(ang))
            dz = h * (sin(ang) ** p)
            pts.append((x, dy, zs + dz if top else zs - dz))
        # Close flat split face cleanly with subtle bevel inset
        if top:
            rings.append(pts)
        else:
            rings.append(list(reversed(pts)))
    loft(rings, m, 0.06)


# ==============================================================================
# 1. SM_Crew_Medic & SM_Crew_Medic_Action (Bio-Injector)
#    Grip anchor (1, 0, -8.0), bore z = 1.15, muzzle x = 43.0
#    ZERO z-fighting split shell, real glass syringe vial + liquid,
#    recessed UV-mapped ECG screen, refined metallic injector needle/nozzle.
# ==============================================================================
af.kind = 'syringe'
af.sci = True
af.grip(1, -8)

# Strictly separated LOWER dark receiver chassis (top face at z = +2.05)
half_arch_shell([
    (-8.8, 1.95, 2.35, 3.30),
    (-7.0, 2.05, 3.65, 4.45),
    (1.0,  2.05, 3.95, 4.75),
    (9.5,  2.05, 3.80, 4.55),
    (13.2, 2.05, 3.40, 4.05),
    (14.0, 2.05, 2.80, 3.25),
], O, top=False, p=0.62, n_arc=18)

# Crisp recessed dark rubber gasket reveal strip cleanly BETWEEN lower and upper shells
box(2.6, 0, 2.22, 22.4, 7.10, 0.36, G, 0.05)

# Strictly separated UPPER white ceramic fairing (bottom face at z = +2.42 — 0.37 cm gap filled by gasket!)
half_arch_shell([
    (-8.4, 2.40, 2.45, 1.95),
    (-6.6, 2.40, 3.78, 2.55),
    (1.0,  2.40, 4.02, 2.75),
    (9.8,  2.40, 3.72, 2.50),
    (13.2, 2.40, 3.05, 1.95),
    (14.0, 2.40, 2.25, 1.30),
], W, top=True, p=0.58, n_arc=18)

# Rear-mid chamfered steel structural spine ring + forward barrel receiver neck
shell([
    (12.2, 1.15, 3.45, 3.45),
    (14.5, 1.15, 3.55, 3.55),
    (24.5, 1.15, 3.15, 3.15),
    (26.6, 1.15, 2.95, 2.95),
], O, p=0.88, n=32)

# Fastener bosses along upper ceramic cowl
for k in (-1, 1):
    for bx in (-5.2, 7.6, 11.4):
        tube(bx, k * 3.72, 3.05, 0.28, 0.30, N, n=6, axis='Y', e=0.02)

# Rear patient monitor with DEEP recessed steel bezel and LARGE balanced UV-mapped ECG glass screen!
box(-8.60, 0, 1.85, 1.50, 6.85, 6.35, S, 0.35, -8)
box(-9.28, 0, 1.85, 0.44, 6.20, 5.55, O, 0.14, -8)
# Recessed dark backing cavity
box(-9.38, 0, 1.98, 0.24, 5.65, 4.70, D, 0.04, -8)
# Enlarged vertically-centered screen quad mapped [0..1, 0..1] to T_CW_ECG.png (exact -8° bezel tilt!)
tilt_rad = radians(8)
c_scr = Vector((-9.64, 0.0, 1.98))
u_scr = Vector((0.0, -1.0, 0.0)) * 2.66
v_scr = Vector((-sin(tilt_rad), 0.0, cos(tilt_rad))) * 2.18
add_uv_quad(
    [c_scr - u_scr - v_scr, c_scr + u_scr - v_scr, c_scr + u_scr + v_scr, c_scr - u_scr + v_scr],
    'Screen_ECG',
    [(0, 0), (1, 0), (1, 1), (0, 1)],
)
# Four crisp recessed status LED pips below screen
for j in range(4):
    box(-9.36, -1.86 + j * 1.24, -0.58, 0.28, 0.72, 0.26, I if j < 3 else A, 0.04, -8)

# Side medical cross medallions & coolant hoses seated cleanly OUTSIDE the split shell
for k in (-1, 1):
    # Flat side mounting plinth bridging the lower chassis cleanly
    tube(1.2, k * 4.08, 1.15, 0.90, 2.95, A, n=32, axis='Y', e=0.14)
    tube(1.2, k * 4.58, 1.15, 0.28, 2.50, O, n=32, axis='Y', e=0.05)
    mark = len(af.dest.v)
    cross(0, 0, 0, 3.65)
    for idx in range(mark, len(af.dest.v)):
        x, y, z = af.dest.v[idx]
        af.dest.v[idx] = (1.2 + y, k * (4.76 - x), 1.15 + z)
    # Recessed side louvers
    for j in range(3):
        box(6.2 + j * 1.05, k * 3.88, 0.95, 0.56, 0.68, 2.05, G, 0.09, 18)
    # Braided fluid line with brass banjo fittings
    tube(-5.0, k * 2.15, -1.75, 0.75, 0.62, C, n=12, axis='Y')
    tube(11.8, k * 2.15, -1.65, 0.75, 0.62, C, n=12, axis='Y')
    hose([(-5.0, k * 2.2, -1.75), (-3.0, k * 4.15, -3.25), (3.0, k * 4.0, -3.15),
          (9.8, k * 2.95, -2.75), (11.8, k * 2.2, -1.65)], 0.36, C, n=12)

# Top pressurized CLEAR GLASS syringe barrel + inner glowing bio-fluid vial + plunger piston!
# Plunger rod + chamfered thumb-cap flange & collar ring!
tube(8.0, 0, 6.20, 6.2, 0.85, N, n=24, e=0.05)
tube(4.85, 0, 6.20, 0.52, 1.55, S, n=28, e=0.08)
tube(4.52, 0, 6.20, 0.36, 1.38, G, n=28, e=0.06)
# Rear & front precision collars holding the glass barrel
tube(13.0, 0, 6.20, 1.10, 2.38, N, n=32, e=0.10)
tube(13.7, 0, 6.20, 0.55, 2.22, A, n=32, e=0.06)
tube(23.1, 0, 6.20, 0.90, 2.36, N, n=32, e=0.10)
tube(24.0, 0, 6.20, 1.85, 2.62, A, n=32, e=0.12)
tube(25.4, 0, 6.20, 1.40, 2.05, O, n=32, e=0.08)
# Syringe saddle pedestals anchored solidly to the upper receiver spine
for px in (13.1, 23.6):
    box(px, 0, 4.35, 1.65, 2.60, 2.10, S, 0.16)
# Rubber plunger stopper inside barrel + glowing bio-liquid column (80% full!) + meniscus cap
tube(14.55, 0, 6.20, 0.92, 1.56, G, n=32, e=0.06)
tube(18.95, 0, 6.20, 7.60, 1.38, I, n=32, e=0.08)
tube(22.65, 0, 6.20, 0.25, 1.46, I, n=32, e=0.04)  # luminous meniscus edge
# Real HOLLOW clear Glass syringe tube surrounding the liquid (wall thickness 0.20 cm)
tube(18.10, 0, 6.20, 9.60, 1.92, L, bore=1.68, n=36, e=0.03)
# Top steel protective cage rail + crisp external dosing ticks
for k in (-1, 1):
    box(18.1, k * 1.58, 7.72, 10.6, 0.56, 0.56, N, 0.10)
    for j in range(9):
        box(14.0 + j * 1.0, k * 2.02, 5.95, 0.13, 0.10, 0.48 if j % 3 else 0.96, O, 0.01)

# Forward ergonomic grip / bio-compressor pod underneath barrel
box(18.0, 0, -3.95, 12.6, 4.65, 3.55, G, 0.55)
for k in (-1, 1):
    for j in range(7):
        box(13.7 + j * 1.38, k * 2.38, -3.88, 0.44, 0.30, 2.15, S, 0.08, 22)
    # Protective fluid manifold bridge
    box(18.0, k * 2.0, -2.55, 10.0, 0.85, 1.15, O, 0.12)

# Refined metallic injector barrel, cooling fins & precision needle nozzle (NO fat rubber cap!)
for x, r, l, m in [
    (25.2, 3.58, 1.45, W),
    (26.4, 3.68, 0.72, A),
    (28.0, 3.12, 2.65, S),
    (30.8, 2.28, 4.80, O),
    (33.7, 2.46, 1.70, S),
    (34.7, 2.32, 0.44, I),
    (36.2, 1.98, 2.80, S),
    (38.6, 1.52, 2.40, N),
    (40.6, 1.24, 2.00, S),
]:
    tube(x, 0, 1.15, l, r, m, n=32, e=0.09)
# Copper/brass cooling radiator fins
for j in range(5):
    tube(29.0 + j * 0.82, 0, 1.15, 0.30, 2.62, C, n=32, e=0.03)
# Precision tapered injector needle tip & glowing emitter bore at x = 43.0
tube(42.20, 0, 1.15, 1.60, 1.12, N, bore=0.68, n=32, e=0.04)
tube(42.82, 0, 1.15, 0.36, 0.92, I, bore=0.58, n=32, e=0.02)
tube(42.05, 0, 1.15, 1.45, 0.54, D, n=24, e=0.0)
# Sculpted ceramic forward side-guards / stabilizer tines
for k in (-1, 1):
    panel([(23.2, 4.05), (26.6, 4.25), (33.8, 2.55), (35.8, 2.08), (30.8, 1.60), (24.0, 2.20)], k * 2.86, 0.78, W, 0.14)
    pin_pair(25.35, 3.30, 3.12, 0.42)
emit('Medic')

# Sliding cartridge collar, powered indicators and pump saddle (cleanly outside r = 1.92 glass!)
for x, l, r, m in [
    (8.35, 1.32, 2.38, S),
    (9.40, 0.74, 2.52, I),
    (10.85, 2.15, 2.74, A),
    (12.15, 0.46, 2.46, O),
]:
    tube(x, 0, 6.20, l, r, m, bore=2.02 if x > 10 else 0, n=32, e=0.08)
for k in (-1, 1):
    box(9.85, k * 2.66, 6.08, 2.68, 0.62, 1.62, O, 0.18)
    for j in range(3):
        box(9.12 + j * 0.72, k * 2.98, 6.10, 0.28, 0.14, 0.84, I if j == 1 else S, 0.03)
emit('Medic_Action')


# ==============================================================================
# 2. SM_Crew_Weaver & SM_Crew_Weaver_Action (Heavy Assault Cannon)
#    AUTHENTIC HEAVY SCALE: x = -22.0 .. +58.0 = 80.0 cm total length!
#    Top chainsaw carry handle, under-slung/side ammo drum + curved cartridge
#    feed chute into receiver (NO cartridges glued radially outside a closed drum!),
#    crisp 3x multi-barrel muzzle clamp rings.
#    Grip anchor (2, 0, -9.5), rotor axis (0, 0, -0.59).
# ==============================================================================
af.kind = 'rotor'
af.grip(2, -9.5)
zz = -0.59

# Heavy armored receiver housing (-21.0 .. +21.0)
shell([
    (-20.2, zz, 3.85, 4.65),
    (-17.0, zz, 6.55, 6.45),
    (-9.0,  zz, 7.55, 7.15),
    (4.0,   zz, 7.65, 7.25),
    (13.5,  zz, 7.35, 7.10),
    (16.8,  zz, 6.60, 6.45),
], O, p=0.72, n=32)

# Rear electric drive motor housing & heavy rubberized hip/shoulder buffer
shell([
    (-22.0, zz, 2.95, 3.60),
    (-20.4, zz, 5.15, 5.35),
    (-18.6, zz, 5.65, 5.85),
    (-17.0, zz, 5.45, 5.65),
], G, p=0.66, n=28)
tube(-21.2, 0, zz, 1.35, 3.95, S, n=32, e=0.14)
ridge(-21.95, 0, zz, 2.85, O)
# Player-facing spin-up pressure dial mounted cleanly on an outboard cylindrical boss
# forward of the rounded butt-cap so it is NEVER sliced or clipped!
box(-14.6, -6.5, zz + 4.3, 4.4, 3.0, 3.6, O, 0.22)
tube(-16.6, -6.7, zz + 4.4, 1.15, 1.72, S, n=28, axis='X', e=0.08)
add_uv_disk((-17.24, -6.7, zz + 4.4), (-1, 0, 0), 1.46, 'Pressure_Gauge', (0, 0, 1), 28)

# Heavy armored side cheek plates, vents, warning stripes & insulated power conduits
for k in (-1, 1):
    # On left side (-1), shorten red cheek plate rear of feed port so chute enters an OPEN port!
    panel([(-15.6, 3.1), (-11.8, 5.1), (3.5, 5.6), (11.5, 4.1), (12.8, 0.0),
           (8.8, -1.8), (-10.2, -1.2), (-15.8, 1.5)], k * 6.55, 2.25, A, 0.30)
    panel([(-14.2, 2.8), (-8.5, 4.2), (1.8, 3.6), (3.8, 0.6), (-11.0, 0.4)], k * 7.62, 0.55, O, 0.12)
    for j in range(6):
        box(-11.2 + 2.0 * j, k * 7.98, 2.25, 0.85, 0.42, 2.35, I if j == 0 else G, 0.10, -20)
    # Armored lower conduit pipes with SOLID outboard flanged junction blocks encapsulating BOTH ends!
    if k == 1:
        hose([(-14.2, 6.8, -2.8), (-10.0, 7.6, -3.6), (-2.6, 8.1, -4.0),
              (7.8, 7.6, -4.1), (11.6, 6.8, -2.8)], 0.60, B, n=12)
        for cx, cy, cz in ((-14.2, 6.8, -2.8), (11.6, 6.8, -2.8)):
            box(cx, cy, cz, 2.8, 2.8, 2.6, O, 0.28)
            box(cx, cy + 0.6, cz, 1.8, 1.8, 1.8, S, 0.16)
        for cx, cy, cz in ((-9.5, 7.6, -3.8), (0.5, 8.0, -4.0), (7.8, 7.6, -4.1)):
            tube(cx, cy, cz, 1.15, 0.96, S, n=14, e=0.06)
    else:
        # Left conduit cleanly encapsulated in matching outboard steel junction blocks behind ammo drum!
        hose([(-14.2, -6.8, -2.8), (-11.2, -7.5, -3.5), (-7.2, -7.6, -3.7)], 0.60, B, n=12)
        for cx, cy, cz in ((-14.2, -6.8, -2.8), (-7.2, -7.6, -3.7)):
            box(cx, cy, cz, 2.8, 2.8, 2.6, O, 0.28)
            box(cx, cy - 0.6, cz, 1.8, 1.8, 1.8, S, 0.16)
        tube(-11.2, -7.5, -3.5, 1.15, 0.96, S, n=14, e=0.06)
    # Clean hazard caution stripe panel completely clear of left feed chute!
    cx_warn = -6.8 if k == -1 else -1.5
    add_caution_strip((cx_warn, k * 7.98, -0.35), (1, 0, 0), (0, 0, 1), 5.6, 1.25, u_tiles=2.5)

for x in (-12.5, -1.5, 9.0):
    pin_pair(x, 8.02, 2.35, 0.44)

# Forward heavy bearing bulkhead & radial-vented transition shroud (x = 13.0 .. 22.8)
for x, l, r, m in [
    (13.8, 3.6, 8.25, O),
    (15.9, 1.25, 8.05, S),
    (17.1, 1.45, 7.92, B),
    (18.0, 0.72, 7.72, I),
    (20.1, 3.6, 8.12, O),
    (21.9, 1.35, 7.88, A),
    (22.65, 0.78, 7.45, S),
    (23.1, 0.55, 6.85, D),
]:
    tube(x, 0, zz, l, r, m, n=36, e=0.18)
af.fold_around(16, 20.1, zz, 3.1, 8.05, 1.02, 0.65, S)
for j in range(12):
    a = j * pi / 6
    tube(23.18, 6.32 * cos(a), zz + 6.32 * sin(a), 0.36, 0.36, N, n=6)

# Top accessory rail + ICONIC HEAVY CHAINSAW CARRY HANDLE (sculpted forged yokes)!
box(4.0, 0, 7.15, 22.0, 4.4, 1.35, O, 0.22)
for j in range(10):
    box(-5.5 + j * 2.0, 0, 7.95, 1.15, 4.7, 0.65, S, 0.10)
for k in (-1, 1):
    # Bolted forged rear & forward stanchion arms with smooth beveled outer edges
    panel([(-3.2, 7.0), (2.4, 7.0), (5.6, 15.8), (1.4, 15.8)], k * 4.55, 1.45, O, 0.20)
    panel([(17.6, 7.0), (22.4, 7.0), (21.6, 15.8), (18.0, 15.8)], k * 4.55, 1.45, O, 0.20)
    # Recessed metallic lightening ribs on side arms
    box(11.4, k * 4.55, 15.6, 20.8, 1.68, 2.15, S, 0.28)
    box(11.4, k * 4.55, 16.82, 17.0, 1.20, 0.52, A, 0.12)
    for bx in (2.8, 19.8):
        bolt(bx, k * 5.42, 15.6, 0.48, axis='Y')
# Transverse rubberized knurled chainsaw grab bar (spans cleanly INSIDE side arms!)
tube(11.4, 0, 15.6, 8.2, 1.42, G, n=28, axis='Y', e=0.10)
for j in range(5):
    tube(11.4, -2.8 + j * 1.4, 15.6, 0.36, 1.56, O, n=20, axis='Y', e=0.04)
# Front knuckle guard, safety bar & RECESSED steel bezel housing around cyan status strip!
box(19.9, 0, 15.6, 2.2, 10.6, 2.2, A, 0.28)
box(19.9, 0, 16.82, 1.95, 6.2, 0.52, O, 0.08)
box(19.9, 0, 16.96, 1.25, 5.2, 0.34, I, 0.04)

# Underslung / Left-Offset Heavy Ammo Drum (CLOSED armored drum — NO glued radial cartridges!)
drum_x, drum_y, drum_z = 3.8, -10.8, -9.8
# Sturdy forged cradle bracket anchoring drum squarely into receiver belly
box(drum_x, -6.2, -7.8, 9.6, 5.2, 6.2, S, 0.35)
box(drum_x, -8.5, -14.2, 10.4, 7.6, 1.8, O, 0.24)
for k in (-1, 1):
    box(drum_x + k * 4.4, -9.6, -10.4, 1.1, 6.8, 8.2, S, 0.18)
# Drum body cylinders
for y, h, r, m in [
    (-6.0, 2.6, 7.2, G),
    (-9.4, 7.2, 8.5, O),
    (-13.4, 1.6, 8.85, A),
    (-14.6, 1.0, 8.05, S),
    (-15.3, 0.55, 6.85, G),
    (-15.8, 0.50, 3.65, B),
    (-16.15, 0.42, 2.15, I),
]:
    tube(drum_x, y, drum_z, h, r, m, n=36, axis='Y', e=0.14)
# Radial stiffening ribs & perimeter flange bolts on closed drum face
for j in range(10):
    a = j * pi * 2 / 10
    rc = 5.45
    tube(drum_x + rc * cos(a), -15.48, drum_z + rc * sin(a), 0.52, 0.52, S, n=6, axis='Y', e=0.04)
    p0 = Vector((drum_x + 3.8 * cos(a), -15.35, drum_z + 3.8 * sin(a)))
    p1 = Vector((drum_x + 6.9 * cos(a), -15.35, drum_z + 6.9 * sin(a)))
    rod(p0, p1, 0.34, O, n=8, e=0.03)
add_caution_strip((drum_x, -14.3, drum_z - 6.6), (1, 0, 0), (0, 0, 1), 6.2, 1.25, u_tiles=2.5)

# CURVED ARMORED CARTRIDGE FEED CHUTE arching from drum top port into receiver side feed tray!
# Framed recessed FEED-PORT TUNNEL opening into receiver side wall so cartridges feed IN!
box(drum_x, -8.35, 1.35, 10.2, 2.8, 5.6, O, 0.26)
box(drum_x, -8.95, 1.35, 9.2, 1.8, 4.6, S, 0.18)
box(drum_x, -9.45, 1.35, 7.9, 1.2, 3.6, D, 0.10)
# Spline centerline arching cleanly outward from drum top port to receiver side feed tray
chute_pts = list(spline([
    (drum_x, -10.8, -1.8),
    (drum_x, -13.0, -0.1),
    (drum_x, -12.6, 1.7),
    (drum_x, -8.3, 1.7),
], 4))
# Build solid chute floor (inner side) + twin side guard rails (outer face OPEN showing linked brass belt!)
floor_rings = []
rail_l_rings = []
rail_r_rings = []
for i, pt in enumerate(chute_pts):
    t = (chute_pts[min(i + 1, len(chute_pts) - 1)] - chute_pts[max(i - 1, 0)]).normalized()
    side = Vector((1, 0, 0))
    nrm = side.cross(t).normalized()  # outward away from receiver (-Y / +Z)
    if nrm.y > 0.2:
        nrm = -nrm
    w_in = 3.9
    floor_rings.append([
        tuple(pt - side * w_in - nrm * 0.55),
        tuple(pt + side * w_in - nrm * 0.55),
        tuple(pt + side * w_in + nrm * 0.25),
        tuple(pt - side * w_in + nrm * 0.25),
    ])
    rail_l_rings.append([
        tuple(pt - side * (w_in + 0.65) - nrm * 0.55),
        tuple(pt - side * (w_in - 0.15) - nrm * 0.55),
        tuple(pt - side * (w_in - 0.15) + nrm * 1.65),
        tuple(pt - side * (w_in + 0.65) + nrm * 1.65),
    ])
    rail_r_rings.append([
        tuple(pt + side * (w_in - 0.15) - nrm * 0.55),
        tuple(pt + side * (w_in + 0.65) - nrm * 0.55),
        tuple(pt + side * (w_in + 0.65) + nrm * 1.65),
        tuple(pt + side * (w_in - 0.15) + nrm * 1.65),
    ])
loft(floor_rings, G, 0.08)
loft(rail_l_rings, S, 0.06)
loft(rail_r_rings, S, 0.06)
# Properly linked gleaming brass cartridges nestled clearly visible INSIDE the open chute rails!
for i in range(1, len(chute_pts) - 1, 2):
    pt = chute_pts[i]
    t = (chute_pts[min(i + 1, len(chute_pts) - 1)] - chute_pts[max(i - 1, 0)]).normalized()
    nrm = Vector((1, 0, 0)).cross(t).normalized()
    if nrm.y > 0.2:
        nrm = -nrm
    cc = pt + nrm * 0.92
    tube(cc.x - 0.55, cc.y, cc.z, 4.4, 0.64, B, n=14, axis='X', e=0.04)
    tube(cc.x + 2.05, cc.y, cc.z, 1.35, 0.48, C, n=12, axis='X', e=0.04)
    tube(cc.x - 2.85, cc.y, cc.z, 0.36, 0.70, N, n=12, axis='X', e=0.02)
    tube(cc.x - 0.15, cc.y, cc.z, 1.15, 0.74, O, n=10, axis='X', e=0.03)

# Forward armored hand-rest shroud under receiver
hull([(11.5, -7.2, 2.75, 1.55), (15.5, -8.3, 3.65, 2.15), (21.2, -8.2, 3.55, 2.10),
      (23.8, -7.4, 2.65, 1.55)], G, 0.42)
for j in range(5):
    box(14.5 + j * 1.65, 0, -9.65, 0.85, 6.8, 1.10, O, 0.14, -18)
emit('Weaver')

# Spinning 6-barrel cluster (SM_Crew_Weaver_Action): x = +20.0 .. +58.0 (38 cm long rotor!)
tube(39.0, 0, zz, 36.0, 1.58, O, n=28, e=0.08)
tube(57.1, 0, zz, 1.45, 1.42, N, n=12, e=0.05)
tube(57.7, 0, zz, 0.70, 0.88, I, n=12, e=0.03)

# Rear vented rotor collar
for x, l, r, m in [
    (22.2, 2.4, 6.25, O),
    (24.0, 1.4, 6.12, A),
    (25.4, 1.1, 5.95, S),
]:
    tube(x, 0, zz, l, r, m, n=36, e=0.14)

# 3 CRISP MULTI-BARREL MUZZLE CLAMP RINGS wrapping all 6 barrels cleanly
for cx, cl, m_ring, m_band in [
    (31.5, 2.6, O, S),
    (43.0, 2.8, O, B),
    (53.4, 3.1, S, A),
]:
    tube(cx, 0, zz, cl, 6.22, m_ring, bore=2.05, n=36, e=0.14)
    tube(cx, 0, zz, cl * 0.42, 6.42, m_band, bore=5.95, n=36, e=0.06)

# 6 thick rotary barrels (axis radius 4.18 cm, total length extending to x = +58.0!)
for j in range(6):
    a = j * pi / 3
    by, bz = 4.18 * cos(a), zz + 4.18 * sin(a)
    tube(40.2, by, bz, 32.8, 1.54, S, n=20, e=0.06)
    # Recessed heat-collar flutes near rear breech
    for m_idx in range(3):
        tube(27.0 + m_idx * 1.15, by, bz, 0.50, 1.69, O, n=18, e=0.03)
    # Chamfered muzzle crown & deep hollow bore at x = 58.0
    tube(56.6, by, bz, 2.80, 1.82, N, bore=1.22, n=24, e=0.10)
    tube(56.0, by, bz, 3.20, 1.24, D, bore=0.86, n=20, e=0.0)
    tube(55.4, by, bz, 0.65, 0.88, G, n=16, e=0.0)
    # Crisp clamp saddle lugs, BEZELED cyan emitter housings & perimeter bolts!
    af.band(31.5, zz, 2.2, 6.32, 2.85, 0.58, S, a)
    af.band(43.0, zz, 2.4, 6.38, 3.05, 0.62, A, a)
    if j % 3 == 0:
        af.band(53.4, zz, 2.8, 6.35, 3.05, 0.60, O, a)
        af.band(53.4, zz, 2.1, 6.52, 2.35, 0.34, I, a)
    else:
        af.band(53.4, zz, 2.5, 6.40, 2.65, 0.52, O, a)
    tube(53.4, 6.08 * cos(a + pi / 6), zz + 6.08 * sin(a + pi / 6), 3.25, 0.34, N, n=6, e=0.02)
emit('Weaver_Action')


# ==============================================================================
# 3. ORDNANCE: Detpipe + 5 Smoothed Grenades + NEW SM_Crew_Detpack
# ==============================================================================
for x, l, r, m in [(0, 13.5, 3.82, G), (0, 5.4, 4.08, A), (-6.9, 2.95, 4.48, O), (6.9, 2.95, 4.48, O)]:
    tube(x, 0, 0, l, r, m, n=36, e=0.20)
for s in (-1, 1):
    for x, r, l, m in [(3.21, 4.22, 0.84, N), (4.63, 3.97, 0.67, I), (6.21, 4.56, 0.77, B), (8.1, 4.66, 0.89, S), (8.71, 3.85, 0.52, G)]:
        tube(s * x, 0, 0, l, r, m, n=36, e=0.10)
    for j in range(8):
        a = pi * j / 4
        tube(s * 8.95, 2.77 * cos(a), 2.77 * sin(a), 0.42, 0.54, N, n=8, e=0.03)
    tube(s * 8.98, 0, 0, 0.54, 1.65, I, 1.13, n=32)
af.fold_around(8, 0, 0, 3.75, 4.04, 0.92, 0.62, S)
emit('Detpipe')


def trigger(height, body_r=4.2):
    """Smooth high-segment striker assembly with lofted curved spoon lever
    and TRUE 32x12 torus pull ring!
    """
    disk(height, 0.84, 2.32, S, n=24)
    disk(height + 0.60, 0.76, 1.78, O, n=24)
    box(0.42, 0, height + 1.12, 4.45, 1.60, 1.24, S, 0.24)
    # Machined brass cotter-pin boss & hinge pin
    tube(-1.42, 0, height + 1.12, 2.55, 0.72, B, axis='Y', n=24, e=0.06)
    tube(-1.42, 0, height + 1.12, 2.85, 0.26, N, axis='Y', n=16, e=0.02)
    # TRUE smooth 32x12 torus pull ring threaded cleanly through pin eyelet!
    torus((-2.85, -1.55, height + 0.78), 1.38, 0.165, N, axis='Y', major_n=32, minor_n=12)
    # Smoothly lofted curved steel spoon/lever with rolled side flanges (zero kink!)
    lever_pts = list(spline([
        (1.65, height + 1.62),
        (3.45, height + 1.28),
        (body_r + 0.88, height - 0.15),
        (body_r + 1.05, height - 2.35),
        (body_r + 0.92, height - 4.75),
    ], 4))
    rings = []
    hw = 0.84
    th = 0.26
    for i, (lx, lz) in enumerate(lever_pts):
        p_prev = lever_pts[max(0, i - 1)]
        p_next = lever_pts[min(len(lever_pts) - 1, i + 1)]
        tx, tz = p_next[0] - p_prev[0], p_next[1] - p_prev[1]
        ll = math.hypot(tx, tz) + 1e-9
        nx, nz = -tz / ll, tx / ll  # outward normal
        # Rolled U-channel cross-section for authentic stamped steel spoon feel
        rings.append([
            (lx - nx * th, -hw, lz - nz * th),
            (lx - nx * th,  hw, lz - nz * th),
            (lx + nx * (th + 0.22),  hw, lz + nz * (th + 0.22)),
            (lx + nx * (th + 0.22),  hw - 0.24, lz + nz * (th + 0.22)),
            (lx + nx * th,  hw - 0.24, lz + nz * th),
            (lx + nx * th, -hw + 0.24, lz + nz * th),
            (lx + nx * (th + 0.22), -hw + 0.24, lz + nz * (th + 0.22)),
            (lx + nx * (th + 0.22), -hw, lz + nz * (th + 0.22)),
        ])
    loft(rings, S, 0.04)


vessel([(-6.17, 2), (-5.74, 3.12), (-3.2, 3.99), (1, 4.17), (3.8, 3.05), (4.67, 2.03)], G, n=32)
for j, r in enumerate((3.7, 4.04, 4.26, 4.29, 4.24, 3.76)):
    tiles(-4.79 + j * 1.55, 1.38, r - 0.33, 0.72, 12, A if j == 2 else S, j * 0.07)
disk(3.8, 0.45, 3.25, I, n=32)
trigger(4.52, 4.25)
emit('Frag')

vessel([(-6, 2), (-4.62, 3.46), (-2.6, 3.88), (2.6, 3.88), (4.46, 2.55)], S, n=32)
for s in (-1, 1):
    for z, r, l, m in [(4.07, 3.42, 0.87, A), (3.29, 3.93, 0.55, O), (2, 4.1, 1.4, I), (0.92, 4.82, 0.7, S)]:
        disk(z * s, l, r, m, n=32)
disk(0, 1.25, 4.6, L, n=32)
tiles(0, 0.89, 4.43, 0.37, 12, N)
trigger(4.56, 4.65)
emit('Conc')

disk(0, 11.5, 3.52, O, n=32)
for j in range(6):
    a = j * pi / 3
    x, y = 3.91 * cos(a), 3.91 * sin(a)
    for z, l, r, m in [(0, 8.65, 1.85, S), (0, 6.3, 1.93, A), (4.17, 1.14, 1.45, B), (-4.27, 1.4, 1.56, O)]:
        disk(z, l, r, m, x, y, n=20)
    disk(0, 1.1, 1.99, I, x, y, n=20)
for s in (-1, 1):
    disk(s * 3.47, 1.12, 5.82, O, n=32, bore=4.87)
    disk(s * 5.52, 1.34, 3.63, S, n=32)
disk(-6.42, 0.72, 3.4, G, n=32)
trigger(6.58, 5.65)
emit('MIRV')

disk(-1, 10, 3.15, L, n=32)
for k in (-1, 1):
    disk(-1 + k * 4.84, 2.75, 4.12, A, n=32)
    disk(-1 + k * 3.27, 0.6, 4.19, S, n=32)
    disk(-1 + k * 5.91, 0.8, 4.22, O, n=32)
disk(-1, 6, 3.41, I, n=32)
for j in range(6):
    disk(-3.42 + j * 0.96, 0.69, 4.12, C, bore=3.26, n=32)
for j in range(4):
    rod(spoke(-5, 4, j * pi / 2), spoke(3, 4, j * pi / 2), 0.45, S, n=12)
trigger(5.28, 4.20)
emit('EMP')

vessel([(-7.11, 3.06), (-6.48, 3.51), (2.18, 3.52), (3.96, 2.32), (4.8, 1.96)], A, n=32)
for z, l, r, m in [(-6.36, 1.35, 3.77, O), (-5.41, 0.48, 3.71, N), (-1.31, 4.98, 3.7, B),
                   (-1.31, 3.73, 3.76, G), (2.24, 0.61, 3.7, S), (4.1, 0.94, 2.69, S)]:
    disk(z, l, r, m, n=32)
tiles(-1.31, 3.68, 3.67, 0.28, 12, A)
for j in range(4):
    disk(-4 + j * 1.08, 0.41, 4.17, I, bore=3.47, n=32)
trigger(4.96, 4.12)
emit('Napalm')

# NEW: SM_Crew_Detpack — Demoman Heavy Satchel Charge (compact, max abs <= 15 cm)
# Twin cylindrical/boxed main charges strapped onto steel frame, 5/20/50s armed timer dial,
# blinking LED bezel, flip-cover arming switch, padded top handle & draped shoulder strap!
# Keep centered near (0,0,0) with bottom resting cleanly near z = -6.0
box(0, 0, -4.6, 15.6, 19.6, 1.9, O, 0.35)
# Rubber shock corner bumpers
for sx in (-1, 1):
    for sy in (-1, 1):
        box(sx * 7.5, sy * 9.5, -4.5, 2.4, 2.4, 2.3, G, 0.40)

# Twin main explosive charges seated side-by-side along Y
for k in (-1, 1):
    cy = k * 4.95
    # Heavy wrapped cylindrical charge body + end-caps
    tube(0, cy, -0.35, 13.8, 3.95, A, n=32, axis='X', e=0.22)
    for sx in (-1, 1):
        tube(sx * 7.1, cy, -0.35, 1.45, 4.18, S, n=32, axis='X', e=0.14)
        tube(sx * 7.9, cy, -0.35, 0.55, 3.25, O, n=28, axis='X', e=0.06)
        # Brass blasting cap well on front (+X) end
        if sx > 0:
            tube(8.25, cy, -0.35, 0.72, 1.15, B, n=20, axis='X', e=0.06)
            tube(8.55, cy, -0.35, 0.30, 0.58, C, n=16, axis='X', e=0.03)
    # Heavy dark webbing harness straps clamping each charge to base frame
    for sx in (-4.4, 4.4):
        tube(sx, cy, -0.35, 1.45, 4.26, G, n=32, axis='X', e=0.08)
        box(sx, cy, -3.55, 1.55, 8.65, 1.85, G, 0.14)
        # Nickel buckle on top side of each strap
        box(sx, cy, 4.02, 1.75, 2.20, 0.45, N, 0.06)
    # Caution stripe wraps on outward flank
    add_caution_strip((0.0, cy + k * 3.98, 0.25), (1, 0, 0), (0, 0, 1), 8.2, 1.5, u_tiles=2.5)

# Top-mounted Arming Control Module (centered cleanly across both twin charges!)
box(0, 0, 3.95, 7.6, 11.4, 3.0, O, 0.42)
box(0, 0, 5.55, 6.6, 10.4, 0.55, S, 0.16)
# Circular ARMED TIMER DIAL (T_CW_TimerDial.png: 5s / 20s / 50s!) with 3D pointer needle
tube(0, -1.75, 5.95, 0.62, 2.85, N, n=32, axis='Z', e=0.08)
tube(0, -1.75, 6.18, 0.32, 2.48, O, bore=2.24, n=32, axis='Z', e=0.03)
add_uv_disk((0, -1.75, 6.32), (0, 0, 1), 2.38, 'Timer_Dial', (-1, 0, 0), 32)
# 3D raised timer selector needle pointing cleanly at 12s (straight up — 5s, 20s & 50s ALL unobstructed!)
box(-1.05, -1.75, 6.46, 2.15, 0.24, 0.16, A, 0.03, 0, 0)
tube(0, -1.75, 6.46, 0.26, 0.36, B, n=16, axis='Z', e=0.03)

# Blinking LED Bezel + Guarded Toggle Switch on right half of control module
tube(1.65, 3.05, 6.08, 0.85, 1.15, S, n=24, axis='Z', e=0.06)
tube(1.65, 3.05, 6.42, 0.42, 0.78, A, n=24, axis='Z', e=0.06)
tube(1.65, 3.05, 6.58, 0.30, 0.52, I, n=24, axis='Z', e=0.05)  # bright armed LED core
# Arming flip switch guard & lever
box(-1.55, 3.15, 6.28, 2.25, 1.45, 0.95, A, 0.10)
rod((-1.55, 3.15, 5.85), (-0.85, 3.15, 7.05), 0.22, N, n=12, e=0.02)
# Braided copper detonator wires cleanly routing from control module into BOTH front blasting caps!
for k in (-1, 1):
    hose([(3.6, k * 2.2, 4.15), (6.4, k * 3.1, 3.55), (8.4, k * 4.4, 1.95), (8.35, k * 4.95, -0.15)], 0.28, C, n=10)

# Reinforced side carry handle (mounted to -X face) & draped shoulder strap with swivel hooks!
for k in (-1, 1):
    box(-8.2, k * 4.2, 0.5, 1.8, 1.3, 1.8, S, 0.16)
hose([(-8.9, -4.2, 0.5), (-10.8, -3.5, 1.2), (-11.0, 0.0, 1.5), (-10.8, 3.5, 1.2), (-8.9, 4.2, 0.5)], 0.52, G, n=14)
# Draped shoulder strap anchored via Nickel swivel D-rings CLEAR of rubber corner bumpers!
for k in (-1, 1):
    box(-7.8, k * 10.1, -1.8, 1.4, 1.2, 1.6, S, 0.14)
    torus((-8.6, k * 10.3, -1.8), 0.72, 0.15, N, axis='X', major_n=20, minor_n=10)
hose([
    (-8.8, -10.3, -1.8),
    (-10.4, -9.8, -3.2),
    (-11.2, -4.8, -4.3),
    (-11.4, 0.0, -4.5),
    (-11.2, 4.8, -4.3),
    (-10.4, 9.8, -3.2),
    (-8.8, 10.3, -1.8),
], 0.42, G, n=12)
emit('Detpack')


# ==============================================================================
# 4. ALL 9 CLASS BACKPACKS (with sculpted torso harness & shoulder straps!)
#    Backplate sits at X = 0.0; pack body extends into -X;
#    padded torso harness & shoulder straps wrap cleanly forward into +X!
# ==============================================================================
def rail(h=24, w=17):
    box(-1.67, 0, 0, 3.32, w, h, G, 0.72)
    for k in (-1, 1):
        box(-3.0, k * w * 0.405, 0, 2.0, 2.18, h + 2, O, 0.42)
        for j in (-1, 1):
            box(-3.28, k * w * 0.405, j * h * 0.45, 3.1, 3.34, 3.2, S, 0.42)
            bolt(-4.91, k * w * 0.405, j * h * 0.45)
    # Contoured breathable lumbar back-pads sitting flush at x = 0
    for k in (-1, 1):
        box(-0.22, k * w * 0.25, h * 0.12, 0.75, w * 0.34, h * 0.48, G, 0.22)
        box(-0.22, k * w * 0.25, -h * 0.24, 0.75, w * 0.34, h * 0.30, G, 0.18)


def harness(h=24, w=17):
    """Believable sculpted padded torso harness: shoulder yoke straps,
    quick-release chest buckles, D-rings, and lower waist stabilizer wings!
    """
    sy = max(7.2, w * 0.44)
    # Twin padded shoulder straps arcing cleanly over trapezius forward (+X) and down chest
    for k in (-1, 1):
        pts = [
            (-1.6, k * sy, h * 0.38),
            (0.4,  k * (sy + 0.5), h * 0.52),
            (5.2,  k * (sy + 1.0), h * 0.54),
            (9.6,  k * (sy + 1.1), h * 0.36),
            (10.6, k * (sy + 0.8), h * 0.04),
            (9.4,  k * (sy + 1.3), -h * 0.26),
            (4.8,  k * (sy + 2.0), -h * 0.36),
            (-1.5, k * (sy + 1.2), -h * 0.36),
        ]
        s_pts = list(spline(pts, 4))
        rings = []
        hw = 1.65
        ht = 0.62
        for i, v in enumerate(s_pts):
            t = (s_pts[min(i + 1, len(s_pts) - 1)] - s_pts[max(i - 1, 0)]).normalized()
            lat = Vector((0, 1, 0))
            if abs(t.dot(lat)) > 0.9:
                lat = Vector((1, 0, 0))
            nrm = t.cross(lat).normalized()
            lat = nrm.cross(t).normalized()
            rings.append([
                tuple(v - lat * hw - nrm * ht),
                tuple(v + lat * hw - nrm * ht),
                tuple(v + lat * hw + nrm * ht),
                tuple(v - lat * hw + nrm * ht),
            ])
        loft(rings, G, 0.14)
        # Curved team-color webbing stripe flush along top strap arch (zero floating!)
        web_rings = []
        for i in range(4, 14):
            v = s_pts[i]
            t = (s_pts[min(i + 1, len(s_pts) - 1)] - s_pts[max(i - 1, 0)]).normalized()
            lat = Vector((0, 1, 0))
            if abs(t.dot(lat)) > 0.9:
                lat = Vector((1, 0, 0))
            nrm = t.cross(lat).normalized()
            lat = nrm.cross(t).normalized()
            web_rings.append([
                tuple(v - lat * 0.72 + nrm * (ht - 0.05)),
                tuple(v + lat * 0.72 + nrm * (ht - 0.05)),
                tuple(v + lat * 0.72 + nrm * (ht + 0.18)),
                tuple(v - lat * 0.72 + nrm * (ht + 0.18)),
            ])
        loft(web_rings, A, 0.05)
        # Nickel quick-release shoulder buckle + brass D-ring
        box(9.8, k * (sy + 1.0), h * 0.26, 1.35, 3.65, 1.45, N, 0.14, 18)
        torus((10.9, k * (sy + 0.9), h * 0.02), 0.78, 0.15, B, axis='Y', major_n=18, minor_n=8)
        # Lower waist/kidney stabilizer pad wrapping forward
        box(3.2, k * (w * 0.52 + 1.25), -h * 0.36, 7.6, 1.15, 4.25, G, 0.35, 0, -k * 8)
        box(6.6, k * (w * 0.52 + 1.45), -h * 0.36, 1.65, 1.35, 2.55, S, 0.15)


def can(x, y, z, r, h, m):
    t = h / 2
    vessel([(-t, 0.69 * r), (-t + 1.3, 0.98 * r), (-t + 2, r), (t - 3, r), (t - 1, 0.86 * r), (t, 0.54 * r)], m, x, y, 24) if z == 0 else disk(z, h, r, m, x, y, n=24)
    for k in (-1, 1):
        disk(z + k * (t - 2.81), 1.52, r + 0.24, O, x, y, n=24)


def shutter(x, y, z, width, n):
    box(x, y, z, 0.47, width + 1.17, n * 1.26 + 0.83, G, 0.20)
    for j in range(n):
        box(x - 0.39, y, z + (j - (n - 1) * 0.5) * 1.26, 0.69, width, 0.62, S, 0.12, 14)


# 4a. CourierPack (Scout)
rail(17, 14)
harness(17, 14)
for k in (-1, 1):
    y = 6.44 * k
    pod([(-10, 2.88, 3.17), (-7, 4.53, 4.46), (2, 4.82, 5.62), (9, 4.31, 4.78), (13, 1.4, 1.7)], A, -7.2, y, n=24)
    for z, r, h, m in [(-9, 3.56, 2, S), (-10.62, 3.31, 1.54, O), (-11.44, 3.22, 0.72, I), (-12.54, 3.71, 1.48, S)]:
        disk(z, h, r, m, -7.2, y, n=24)
    disk(-13.28, 0.5, 2.62, D, -7.2, y, n=24)
    disk(-13.49, 0.35, 1.67, I, -7.2, y, n=24)
    for j in range(4):
        box(-11.62, y, 4.72 - j * 1.82, 0.82, 6.20, 0.94, O, 0.20, -18)
    rod((-9, 0, 5), (-9, 8 * k, 11), 0.82, S, n=12)
# Clean contoured spine with flush recessed glowing chevron insets (NO floating rods!)
box(-10.0, 0, -0.41, 4.9, 5.6, 12.6, O, 0.85)
for j in range(2):
    cz = 3.2 - j * 4.4
    for k in (-1, 1):
        box(-12.58, k * 1.35, cz, 0.35, 2.65, 0.92, I, 0.08, 0, k * 36)
# Clean bolted aerodynamic winglet fins (NO floating diagonal rods!)
for k in (-1, 1):
    panel([(-4.6, 7.2), (-6.2, 10.6), (-8.4, 8.6), (-11.0, 1.0), (-11.8, -6.5), (-8.2, -4.8)], k * 10.8, 1.35, O, 0.28)
    box(-8.5, k * 10.6, 0.5, 1.6, 0.8, 6.2, S, 0.14)
    bolt(-9.35, k * 10.8, 2.2, 0.34)
    bolt(-9.35, k * 10.8, -1.8, 0.34)
emit('CourierPack')

# 4b. WardenPack (Demoman) — crisp UV caution hazard strips replacing blocky tilted bars!
rail(24, 20)
harness(24, 20)
box(-6.3, 0, 0, 7.26, 26, 22, O, 1.4)
for y in (-11.1, -3.7, 3.7, 11.1):
    can(-9.2, y, 0, 3.48, 29, A)
    for k in (-1, 1):
        disk(k * 14.77, 1.44, 2.93, S, -9.2, y, n=20)
        disk(k * 15.63, 0.52, 2.1, I, -9.2, y, n=20, bore=1.2)
for k in (-1, 1):
    box(-12.17, 0, k * 8.83, 3.23, 30.24, 3.58, S, 0.55)
    add_caution_strip((-13.84, 0, k * 8.83), (0, -1, 0), (0, 0, 1), 27.6, 2.35, u_tiles=6.0)
box(-13.2, 0, 0, 4.41, 14.41, 14.7, O, 1.05)
box(-15.48, 0, 1.88, 1.10, 11.68, 6.91, S, 0.42)
box(-15.86, 0, 1.88, 0.45, 10.45, 5.55, D, 0.14)
for j in range(5):
    box(-16.16, (j - 2) * 1.90, 1.88, 0.35, 1.24, 3.30, I if j < 4 else A, 0.10)
for j in (-1, 0, 1):
    tube(-15.68, 3.4 * j, -4.0, 1.45, 1.12, B if not j else S, n=18, e=0.06)
hose([(-4, 10, 8), (-6, 16.28, 6), (-11, 16.03, 2), (-15.1, 12, 0.32), (-14.4, 6, -1)], 0.54, C, n=12)
emit('WardenPack')

# 4c. MenderPack (Medic)
rail(27, 17)
harness(27, 17)
pod([(-16, 3.8, 6.42), (-14, 5.62, 8.97), (-8, 6.37, 10.16), (10, 6.37, 10.16), (14, 5.4, 9.23), (16.18, 3.93, 7.64)], W, -8, n=28)
for k in (-1, 1):
    y = 12.63 * k
    can(-7.32, y, 0, 3.61, 24, L)
    # Glowing internal reagent vial inside clear glass flask!
    disk(0, 19.5, 2.75, I, -7.32, y, n=24)
    disk(0, 12.5, 3.84, A, -7.32, y, n=28)
    box(-11.25, y, 0, 0.53, 2.77, 12.21, O, 0.18)
    disk(12, 2.34, 2.05, N, -7.32, y, n=20)
    hose([(-7.32, y, 12.42), (-7.32, y, 15.21), (-7.32, k * 9, 17.42), (-7.32, k * 6, 15)], 0.69, G, n=12)
    for j in (-1, 1):
        bolt(-13.33, 7 * k, j * 10)
tube(-14.1, 0, 2, 2.42, 8.09, A, n=32, e=0.36)
tube(-15.36, 0, 2, 1.1, 6.9, O, n=32, e=0.14)
cross(-16.01, 0, 2, 10.4)
shutter(-14.32, 0, -9.75, 10, 3)
emit('MenderPack')

# 4d. AnchorPack (Soldier) — FIXED clipping chevron! Crisp flush non-intersecting raised bevel!
rail(31, 21)
harness(31, 21)
for k in (-1, 1):
    y = 7.87 * k
    can(-9, y, 0, 7.23, 35, O)
    for z, r, h, m in [(-17.06, 7.1, 2.22, A), (-18.71, 6.05, 1.46, N), (-19.56, 5.7, 0.81, O),
                       (12, 7.65, 4.05, S), (16, 7.19, 4.3, A), (18.84, 6.11, 1.68, G), (20.11, 5.88, 1.13, N)]:
        disk(z, h, r, m, -9, y, n=24)
    disk(21.02, 0.74, 4.15, D, -9, y, n=24)
    for j in range(3):
        disk(-9.08 + j * 1.7, 0.79, 7.62, S, -9, y, n=24)
    box(-16.04, y, 3, 1.37, 6.37, 14, A, 0.50)
    for j in range(3):
        box(-16.87, y, 6 - j * 2, 0.5, 4.4, 0.9, I if j == 0 else G, 0.14)
box(-14, 0, 0, 4.81, 4.61, 22, S, 0.65)
for j in range(5):
    bolt(-16.53, 0, 8 - 4 * j)
# Flush beveled cross-plate housing (front face strictly at x = -17.55)
box(-16.38, 0, -2.0, 2.30, 22.0, 10.6, G, 0.60)
# Single clean continuous non-overlapping V-chevron loft proud of plate face (-17.55 .. -18.08)
for z_off, col_m in ((1.85, A), (-1.45, N)):
    chev_pts = [(-8.0, 1.8), (0.0, -2.2), (8.0, 1.8), (8.0, 0.0), (0.0, -4.0), (-8.0, 0.0)]
    loft([[(vx, py, -2.0 + z_off + pz) for py, pz in chev_pts] for vx in (-18.12, -17.50)], col_m, 0.10)
for k in (-1, 1):
    bolt(-17.56, k * 9.3, -1.7, 0.44)
emit('AnchorPack')

# 4e. KitePack (Sniper)
rail(22, 15)
harness(22, 15)
pod([(-14, 2, 4), (-10, 4.69, 7.1), (4, 4.69, 7.1), (9, 3.9, 6.32), (12, 2.59, 4.4)], A, -7.3, 1, n=24)
box(-11, 0, 1, 4.1, 12, 12, O, 0.9)
ridge(-13.7, 0, 1, 5.83, S)
for j in range(6):
    a = pi * j / 3
    bolt(-14.35, 4.91 * cos(a), 1 + 4.91 * sin(a), 0.37)
shutter(-12.14, 1, -8, 6.94, 3)
can(-6.41, 9.12, 0, 3.27, 22, S)
disk(7, 4.5, 3.44, A, -6.41, 9.12, 24)
disk(12, 5.4, 2.34, O, -6.41, 9.12, 24)
disk(16, 6, 0.94, N, -6.41, 9.12, 16)
disk(19, 2, 0.71, I, -6.41, 9.12, 16)
for j in range(3):
    y = -6 - j * 2.5
    rod((-5.71, y, -14.3), (-5.71, y, 12), 0.91, G, n=16)
    rod((-5.71, y, 8.12), (-5.71, y, 11.62), 1.16, S, n=16)
for k in (-1, 1):
    box(-6, -9.3, k * 6, 4, 8, 3, O, 0.6)
    bolt(-8.12, -9.3, k * 6)
emit('KitePack')

# 4f. WeaverPack (Heavy) — FIXED! Removed floating radial brass wheel;
#     added armored drum end-cap, radial ribs, caution trim & enclosed curved feed chute stub!
rail(28, 23)
harness(28, 23)
box(-5.61, 0, -0.2, 8.68, 28, 26, G, 2.0)
for x, r, l, m in [
    (-9.0, 14.8, 8.4, O),
    (-12.6, 15.2, 2.2, A),
    (-14.1, 14.2, 1.1, S),
    (-15.0, 11.6, 1.4, G),
    (-16.0, 7.6, 1.8, A),
    (-17.0, 5.6, 1.2, S),
    (-18.0, 4.0, 1.0, O),
    (-18.5, 2.4, 0.45, I),
]:
    tube(x, 0, 0, l, r, m, n=36, e=0.28)
for j in range(12):
    a = j * pi / 6
    bolt(-14.85, 13.1 * cos(a), 13.1 * sin(a))
    v = Vector((0, cos(a), sin(a)))
    rod(Vector((-15.75, 0, 0)) + v * 8.2, Vector((-15.75, 0, 0)) + v * 11.2, 0.68, S, n=10)
# Armored top-right TRUE OPEN U-CHANNEL feed chute exiting cleanly off the drum rim!
# NO brass cartridges clipping through a closed wall — real recessed dark trough + twin side rails!
box(-9.2, 10.2, 12.1, 8.2, 8.6, 1.35, O, 0.24, 0, -28)  # bottom floor tray
for fx in (-12.75, -5.65):
    box(fx, 10.2, 13.7, 1.15, 8.6, 2.85, S, 0.18, 0, -28)  # side guide rails leaving outer top OPEN!
# Flexible ribbed exit collar cuff at outer end of chute
box(-9.2, 14.0, 10.9, 8.6, 1.9, 3.6, G, 0.26, 0, -28)
# Linked brass cartridges resting cleanly INSIDE the open U-channel (well clear of both side rails!)
for i in range(4):
    ty = 7.6 + i * 1.62
    tz = 14.9 - i * 0.86
    tube(-9.2, ty, tz, 4.9, 0.68, B, n=16, axis='X', e=0.04)
    tube(-11.95, ty, tz, 0.90, 0.56, C, n=12, axis='X', e=0.03)
    tube(-6.60, ty, tz, 0.34, 0.72, N, n=12, axis='X', e=0.02)
    tube(-9.2, ty, tz, 1.15, 0.78, O, n=10, axis='X', e=0.03)
add_caution_strip((-14.65, 0, -10.5), (0, -1, 0), (0, 0, 1), 10.0, 2.0, u_tiles=3.0)
emit('WeaverPack')

# 4g. PyroPack (Pyro)
rail(30, 23)
harness(30, 23)
for k in (-1, 1):
    y = k * 7.82
    can(-9.86, y, 0, 7.14, 34, A)
    disk(17, 2.76, 3.56, B, -9.86, y, n=20)
    disk(19.21, 3, 1.62, S, -9.86, y, n=20)
    disk(20.76, 1.5, 4.16, O, -9.86, y, n=24, bore=3.18)
    for j in range(3):
        a = j * 2 * pi / 3
        rod((-9.86, y, 20.7), (-9.86 + 3.8 * cos(a), y + 3.8 * sin(a), 20.7), 0.58, B, n=10)
    for j in (-1, 1):
        disk(j * 9, 2.34, 7.57, S, -9.86, y, n=28)
        bolt(-17.51, y, 9 * j, 0.61)
    disk(0, 7.16, 7.25, B, -9.86, y, n=28)
    for j in (-1, 0, 1):
        box(-17.22, y + j * 2, 0, 0.62, 1.06, 5.1, G, 0.21, 0, 28)
    hose([(-9, y, 17), (-7, k * 4, 18.3), (-8, k * 2, 16), (-12, k * 1, 13), (-13, k * 1, 3)], 0.78, C, n=12)
box(-12, 0, 0, 5, 5.01, 22, O, 0.75)
# Crisp analog pressure dial mounted on central regulator
tube(-14.75, 0, 5.24, 0.9, 3.15, S, n=28, axis='X', e=0.10)
add_uv_disk((-15.26, 0, 5.24), (-1, 0, 0), 2.65, 'Pressure_Gauge', (0, 0, 1), 28)
for j in range(5):
    box(-14.67, 0, -2 - j * 1.56, 1.01, 2.72, 0.84, I if j < 3 else B, 0.12)
emit('PyroPack')

# 4h. SpyPack (Spy)
rail(17, 14)
harness(17, 14)
pod([(-11, 2.4, 3.6), (-6.7, 4.28, 9.81), (5, 4.12, 10.77), (9.5, 2.14, 6.78)], O, -6.67, n=28)
for k in (-1, 1):
    rod((-10.75, 0, -8.8), (-10.76, k * 8.1, -2.91), 0.91, A, n=12)
    rod((-10.76, k * 8.1, -2.91), (-9.66, k * 9.4, 5.12), 0.87, S, n=12)
    ridge(-10.84, k * 5.67, 2.6, 2.22, G)
    for j in range(3):
        box(-11.18, k * (5.8 - j * 0.73), -1 - j * 1.26, 0.69, 3, 0.77, S, 0.13, 0, k * 14)
ridge(-11.55, 0, 2.42, 3.54, S)
emit('SpyPack')

# 4i. NEW: EngineerPack (9th Backpack!)
# Welded industrial steel toolbox, right metal/ammo canister with sight glass,
# left coiled jumper cable with alligator clamps, front-right wrench holster + wrench,
# hazard caution strip, metal readout bar, full torso harness!
rail(26, 20)
harness(26, 20)
# Welded main toolbox body (lifted brushed Steel) + reinforced lid (Signal) + crisp Nickel trim/seams
# Uses bright diffuse-capable Signal rear service panel & brushed Steel/Copper holster so D3D12 rear shadows never crush black.
box(-8.4, 0, -1.5, 10.8, 19.6, 18.8, S, 0.95)
box(-8.4, 0, 9.0, 11.4, 20.6, 4.6, A, 0.80)
# Crisp recessed shadow seam groove & raised Nickel bezel lip separating lid from box
box(-8.4, 0, 6.45, 11.15, 20.1, 0.35, O, 0.06)
box(-8.4, 0, 6.95, 11.6, 20.9, 0.72, N, 0.14)
# Framed rear service access panel around lower wrench holder & LED readout (Signal catches diffuse fill!)
box(-13.68, 0, -0.1, 0.34, 17.6, 12.2, O, 0.06)
box(-13.80, 0, -0.1, 0.28, 16.8, 11.4, A, 0.10)
for sy in (-8.15, 8.15):
    for sz in (5.25, -5.45):
        bolt(-13.98, sy, sz, 0.28, axis='X')
for k in (-1, 1):
    box(-14.25, k * 5.8, 6.8, 0.95, 2.2, 4.2, N, 0.14)
    box(-14.62, k * 5.8, 7.6, 0.55, 1.4, 1.8, S, 0.08)
    # Corner gusset weld brackets
    for sz in (-9.6, 5.2):
        box(-13.7, k * 9.4, sz, 1.4, 1.6, 2.8, N, 0.16)
# Top carry handle on toolbox lid
for k in (-1, 1):
    box(-8.4, k * 4.8, 11.8, 1.6, 1.4, 1.8, S, 0.16)
hose([(-8.4, -4.8, 12.6), (-8.4, -3.5, 14.3), (-8.4, 0.0, 14.6), (-8.4, 3.5, 14.3), (-8.4, 4.8, 12.6)], 0.72, G, n=14)
# Hazard caution stripe plate across lower toolbox back framed cleanly in Nickel + glowing metal-level LED bar
box(-13.82, 0, -7.8, 0.22, 16.4, 3.35, O, 0.05)
box(-13.86, 0, -6.12, 0.28, 16.5, 0.30, N, 0.05)
box(-13.86, 0, -9.48, 0.28, 16.5, 0.30, N, 0.05)
add_caution_strip((-13.98, 0, -7.8), (0, -1, 0), (0, 0, 1), 15.8, 2.85, u_tiles=4.0)
box(-14.00, -2.5, 1.8, 0.42, 8.5, 3.5, O, 0.08)
box(-14.10, -2.5, 1.8, 0.48, 8.1, 3.1, N, 0.14)
for j in range(5):
    box(-14.38, -5.0 + j * 1.25, 1.8, 0.26, 0.82, 1.85, I if j < 4 else B, 0.05)

# RIGHT FLANK (+Y): External Metal / Ammo Canister with clear sight glass & brass cap
can(-8.2, 13.6, 0, 3.85, 21.5, S)
disk(10.8, 1.6, 2.65, B, -8.2, 13.6, n=20)
disk(11.9, 1.2, 1.45, N, -8.2, 13.6, n=16)
for bz in (-6.5, 4.5):
    disk(bz, 1.4, 4.22, A, -8.2, 13.6, n=24)
# Sight-glass tube showing glowing metal reserve level
box(-11.85, 13.6, -1.0, 1.15, 2.25, 10.5, L, 0.14)
box(-11.65, 13.6, -1.8, 0.65, 1.35, 8.2, I, 0.08)
box(-6.8, 10.5, -1.0, 3.6, 3.4, 15.5, O, 0.22)  # bolted canister cradle

# LEFT FLANK (-Y): Coiled Jumper Cable hung on steel J-hook + twin alligator clamps!
box(-8.0, -10.8, 4.8, 3.4, 2.8, 1.8, S, 0.18)
box(-8.0, -12.6, 4.0, 2.4, 1.2, 3.4, S, 0.16)
# 3 neat helical coils of copper/insulated jumper cable hanging cleanly down
for loop_i in range(3):
    ly = -11.9 - loop_i * 1.05
    torus((-8.0, ly, -0.5), 4.6, 0.56, C if loop_i % 2 == 0 else G, axis='Y', major_n=28, minor_n=10)
# Twin alligator clamp jaws connected by distinct curved insulated jumper lead-outs!
hose([(-8.0, -11.9, -4.9), (-8.4, -11.8, -5.8), (-8.1, -11.8, -6.5), (-7.4, -11.8, -6.4)], 0.44, A, n=12)
hose([(-8.0, -14.0, -4.9), (-8.4, -14.1, -5.8), (-8.1, -14.1, -6.5), (-7.4, -14.1, -6.4)], 0.44, G, n=12)
for cy_off, cm in ((-11.8, A), (-14.1, O)):
    box(-6.9, cy_off, -6.3, 3.6, 1.05, 1.35, cm, 0.12, 22)
    box(-5.1, cy_off, -7.2, 1.8, 0.85, 0.95, N, 0.08, 32)

# FRONT-LOWER RIGHT WRENCH HOLSTER (warm Bronze pouch + Nickel backplate/collars/rivets + Copper strap) + real sculpted hollow U-JAW open-end wrench!
box(-14.08, 5.2, -0.8, 0.42, 4.2, 10.0, N, 0.08)
box(-14.32, 5.2, -0.8, 1.48, 3.8, 9.6, B, 0.22)
box(-14.38, 5.2, -1.95, 1.56, 3.92, 1.35, C, 0.08)
box(-14.36, 5.2, -5.45, 1.66, 4.05, 0.72, N, 0.12)
box(-14.88, 5.2, 3.2, 1.1, 4.15, 1.35, N, 0.12)
for rz in (-4.2, 1.65):
    for ry in (3.75, 6.65):
        bolt(-15.08, ry, rz, 0.22, axis='X')
# Sculpted steel wrench shaft & REAL hollow U-shaped C-jaw head!
box(-14.68, 5.2, 4.2, 0.72, 1.38, 7.6, N, 0.12)
jaw_poly = [
    (-1.35, 7.4), (-2.25, 8.8), (-2.10, 10.6), (-0.95, 11.35),
    (-0.78, 9.45), (0.78, 9.45), (0.95, 11.35), (2.10, 10.6),
    (2.25, 8.8), (1.35, 7.4),
]
loft([[(-15.08, 5.2 + py, pz) for py, pz in jaw_poly],
      [(-14.28, 5.2 + py, pz) for py, pz in jaw_poly]], N, 0.08)
emit('EngineerPack')

for key, obj in objects.items():
    print(key, len(obj.data.loop_triangles), flush=True)
assert len(manifest) == 20, len(manifest)  # 18 original + EngineerPack + Detpack!
(OUT / 'Crew.json').write_text(json.dumps(manifest, indent=2))


# ==============================================================================
# MATCHED CYCLES INSPECTION RENDERS (Round 1 Studio Lighting)
# ==============================================================================
sc.render.engine = 'CYCLES'
sc.cycles.samples = 24
sc.cycles.max_bounces = 6
sc.cycles.transmission_bounces = 6
sc.cycles.use_denoising = True
prefs = bpy.context.preferences.addons['cycles'].preferences
try:
    prefs.compute_device_type = 'OPTIX'
    prefs.get_devices()
    if any(d.type == 'OPTIX' for d in prefs.devices):
        for d in prefs.devices:
            d.use = (d.type == 'OPTIX')
        sc.cycles.device = 'GPU'
except Exception:
    pass

sc.render.resolution_percentage = 100
sc.render.resolution_x = 1280
sc.render.resolution_y = 720
sc.world = bpy.data.worlds.new('Service bay')
sc.world.use_nodes = True
wn = sc.world.node_tree.nodes.get('Background')
if wn:
    wn.inputs['Color'].default_value = (0.14, 0.17, 0.22, 1.0)
    wn.inputs['Strength'].default_value = 0.75
sc.view_settings.view_transform = 'AgX'
sc.view_settings.look = 'AgX - Medium High Contrast'

bpy.ops.object.camera_add()
sc.camera = bpy.context.object
sc.camera.data.type = 'PERSP'
sc.camera.data.lens = 52


def look(o, at):
    o.rotation_euler = (Vector(at) - o.location).to_track_quat('-Z', 'Y').to_euler()


for loc, power, size, c in [
    ((-140, 170, 175), 1150000, 150, (0.98, 0.92, 0.85)),
    ((55, -80, 165),   1350000, 140, (0.76, 0.88, 1.0)),
    ((-160, -135, 55), 820000,  110, (0.60, 0.84, 1.0)),
    ((145, -100, 90),  780000,  120, (1.0, 0.74, 0.45)),
]:
    bpy.ops.object.light_add(type='AREA', location=loc)
    o = bpy.context.object
    o.data.energy = power
    o.data.shape = 'DISK'
    o.data.size = size
    o.data.color = c
    look(o, (0, 0, 0))

for o in objects.values():
    o.hide_render = True

bpy.ops.mesh.primitive_plane_add(size=3200, location=(0, 0, -22))
floor = bpy.context.object
mat_fl = bpy.data.materials.new('Floor')
mat_fl.use_nodes = True
bs_fl = mat_fl.node_tree.nodes.get('Principled BSDF')
bs_fl.inputs['Base Color'].default_value = (0.018, 0.024, 0.032, 1.0)
bs_fl.inputs['Roughness'].default_value = 0.46
floor.data.materials.append(mat_fl)

REVIEW_DIR = Path(os.environ.get("MA_REVIEW_DIR", str(OUT / "Review_R1")))
REVIEW_DIR.mkdir(parents=True, exist_ok=True)


def render(name, eye, aim, lens=52, ortho_w=None):
    sc.camera.location = eye
    look(sc.camera, aim)
    if ortho_w:
        sc.camera.data.type = 'ORTHO'
        sc.camera.data.ortho_scale = ortho_w
    else:
        sc.camera.data.type = 'PERSP'
        sc.camera.data.lens = lens
    sc.render.filepath = str(REVIEW_DIR / (name + '.png'))
    bpy.ops.render.render(write_still=True)


# --- MEDIC multi-angle renders ---
objects['Medic'].hide_render = objects['Medic_Action'].hide_render = False
floor.location.z = -15
render('crew_medic_1p_rear', (-58, -28, 12), (10, 0, 1.8), lens=48)
render('crew_medic_34_hero', (-52, -78, 28), (15, 0, 1.5), lens=50)
render('crew_medic_right', (16, 88, 6), (16, 0, 1.5), ortho_w=64)
objects['Medic'].hide_render = objects['Medic_Action'].hide_render = True

# --- WEAVER (80 cm Heavy Assault Cannon!) multi-angle renders ---
objects['Weaver'].hide_render = objects['Weaver_Action'].hide_render = False
floor.location.z = -24
render('crew_weaver_34_hero', (-72, -118, 42), (18, -2, 0.5), lens=45)
render('crew_weaver_1p_rear', (-78, -32, 22), (16, -2, 1.0), lens=42)
render('crew_weaver_right', (18, 145, 8), (18, 0, 0.5), ortho_w=96)
render('crew_weaver_front_chute', (82, -76, 16), (12, -6, -2.5), lens=45)
objects['Weaver'].hide_render = objects['Weaver_Action'].hide_render = True

# --- ORDNANCE + DETPACK ---
ord_list = ['Frag', 'MIRV', 'Conc', 'Napalm', 'EMP', 'Detpipe', 'Detpack']
floor.location.z = 0
for j, key in enumerate(ord_list):
    o = objects[key]
    o.hide_render = False
    if key == 'Detpack':
        o.location = (0, -28, -min(v.co.z for v in o.data.vertices))
        o.rotation_euler.z = 0.35
    else:
        col = j % 3
        row = j // 3
        o.location = ((col - 1) * 19 + row * 4, (0.5 - row) * 24 + 14, -min(v.co.z for v in o.data.vertices))
        if key != 'Detpipe':
            o.rotation_euler.z = -0.52
render('crew_ordnance_overview', (22, -108, 72), (0, 2, 5), lens=48)
for key in ord_list:
    objects[key].hide_render = True
# Close-up of smoothed grenade levers & rings
for j, key in enumerate(['Frag', 'Conc', 'MIRV']):
    o = objects[key]
    o.hide_render = False
    o.location = ((j - 1) * 15, 0, -min(v.co.z for v in o.data.vertices))
    o.rotation_euler.z = -0.78
render('crew_grenades_close', (18, -56, 26), (0, 0, 7.5), lens=55)
for key in ['Frag', 'Conc', 'MIRV']:
    objects[key].hide_render = True
# Hero close-up of NEW Demoman Detpack
objects['Detpack'].hide_render = False
objects['Detpack'].location = (0, 0, -min(v.co.z for v in objects['Detpack'].data.vertices))
objects['Detpack'].rotation_euler.z = -0.42
render('crew_detpack_hero', (28, -42, 34), (0, 0, 6.5), lens=48)
render('crew_detpack_rear', (-38, 30, 24), (0, 0, 6.5), lens=48)
objects['Detpack'].hide_render = True

# --- ALL 9 CLASS BACKPACKS (with torso harnesses!) ---
floor.hide_render = True
packs = ['CourierPack', 'WardenPack', 'MenderPack', 'AnchorPack', 'KitePack',
         'WeaverPack', 'PyroPack', 'SpyPack', 'EngineerPack']
for j, key in enumerate(packs):
    o = objects[key]
    o.hide_render = False
    row = j // 3
    col = j % 3
    o.location = (0, (1 - col) * 48, (1 - row) * 48)
    o.rotation_euler.z = 0.52
render('crew_packs_all9', (-320, -28, 42), (-2, 0, 0), ortho_w=238)
# Back/side angled harness verification of NEW EngineerPack + WeaverPack + AnchorPack
for key in packs:
    objects[key].hide_render = True
for j, key in enumerate(['EngineerPack', 'WeaverPack', 'AnchorPack']):
    o = objects[key]
    o.hide_render = False
    o.location = (0, (1 - j) * 46, 0)
    o.rotation_euler.z = -0.95  # reveal straps/harness wrapping forward (+X)!
render('crew_packs_hero_harness', (-92, -135, 38), (-2, 0, 2), ortho_w=145)
for key in ['EngineerPack', 'WeaverPack', 'AnchorPack']:
    objects[key].hide_render = True
# Dedicated close-up of NEW EngineerPack (back & side)
objects['EngineerPack'].hide_render = False
objects['EngineerPack'].location = (0, 0, 0)
objects['EngineerPack'].rotation_euler.z = 0.0
render('crew_engineerpack_back', (-68, -44, 24), (-4, 0, 1), lens=50)
render('crew_engineerpack_side', (24, -72, 22), (-1, 0, 1), lens=50)
objects['EngineerPack'].hide_render = True
# Dedicated close-up of fixed WeaverPack & WardenPack
objects['WeaverPack'].hide_render = False
objects['WeaverPack'].location = (0, 0, 0)
objects['WeaverPack'].rotation_euler.z = 0.0
render('crew_weaverpack_close', (-70, 44, 24), (-4, 0, 2), lens=50)
objects['WeaverPack'].hide_render = True

# Restore all meshes in nice layout for .blend archive
for o in objects.values():
    o.hide_render = False
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'Crew.blend'), compress=True)
