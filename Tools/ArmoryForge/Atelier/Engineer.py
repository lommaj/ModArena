"""Engineer deployables. Blender cm, +X forward, each file at its mechanical pivot.
Wave 1 AAA overhaul:
- Proper PBR shaders via af.shader() + procedural AO crevice darkening, edge wear,
  grime roughness breakup + baked UV-mapped caution stripes, Dispenser UI, and gauges.
- Lv1 SM_Rig_Cannon VISIBLE & inspected alongside Lv2/Lv3!
- Sentry Lv2/3 curved armored ammo feed chutes connecting receiver to rotary drums.
- Sentry Lv3 SM_Rig_Pods heavy mounting struts, gusset brackets & hydraulic recoil housing.
- Dispenser SM_Rig_Station deeply recessed monitor bezel (T_CW_DispenserUI.png — no
  overlapping 3D Ion cross boxes!), distinct health/ammo/metal bays, hoses & manifold.
- Teleporter SM_Rig_Inbound/Outbound clean chamfered non-intersecting chevron reliefs
  (no overlapping cylinder rods!) + NEW separate spinning rotor ring mesh (SM_Rig_Rotor).
"""
import sys, os, json, math, bpy, bmesh
from pathlib import Path
from math import sin, cos, pi, radians
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).parent))
import BuildArsenal as af
from BuildArsenal import box, tube, hull, rod, loft, spline, hose, OUT, O, S, N, B, C, G, D, A, I, W, L

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
sc = bpy.context.scene
sc.unit_settings.system = 'METRIC'
sc.unit_settings.scale_length = 0.01
(OUT / 'FBX').mkdir(exist_ok=True, parents=True)

af.finishes[A] = ((0.70, 0.040, 0.012), 0.36, 0.30)
af.finishes[I] = ((0.05, 0.84, 1.0), 0.12, 0.18)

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
        bs.inputs['Emission Strength'].default_value = 3.8
        bs.inputs['Roughness'].default_value = 0.16
        return mat

    if key == L:
        bs.inputs['Base Color'].default_value = (0.72, 0.90, 0.96, 1.0)
        bs.inputs['Metallic'].default_value = 0.0
        bs.inputs['Roughness'].default_value = 0.06
        bs.inputs['IOR'].default_value = 1.48
        if 'Transmission Weight' in bs.inputs:
            bs.inputs['Transmission Weight'].default_value = 0.84
        return mat

    # AO crevice darkening (8 cm industrial scale)
    ao = nodes.new('ShaderNodeAmbientOcclusion')
    ao.samples = 8
    ao.inputs['Distance'].default_value = 9.0
    ao.location = (-600, 560)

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

    bc_inp = bs.inputs['Base Color']
    if bc_inp.is_linked:
        src_bc = bc_inp.links[0].from_socket
    else:
        rgb = nodes.new('ShaderNodeRGB')
        rgb.outputs[0].default_value = (*color, 1)
        src_bc = rgb.outputs[0]

    ao_pow = nodes.new('ShaderNodeMapRange')
    ao_pow.clamp = True
    ao_pow.inputs['From Min'].default_value = 0.0
    ao_pow.inputs['From Max'].default_value = 1.0
    ao_pow.inputs['To Min'].default_value = 0.36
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

    edge_mix = nodes.new('ShaderNodeMix')
    edge_mix.data_type = 'RGBA'
    edge_mix.blend_type = 'MIX'
    edge_mix.inputs['B'].default_value = (0.28, 0.30, 0.33, 1.0) if key in (A, O) else (0.60, 0.64, 0.68, 1.0)
    edge_mix.location = (-20, 460)
    links.new(ramp.outputs['Result'], edge_mix.inputs['Factor'])
    links.new(ao_mix.outputs['Result'], edge_mix.inputs['A'])
    links.new(edge_mix.outputs['Result'], bc_inp)

    # Industrial grime & oil roughness breakup
    tc = nodes.new('ShaderNodeTexCoord')
    tc.location = (-1080, 120)
    noise = nodes.new('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value = 0.24
    noise.inputs['Detail'].default_value = 7.0
    noise.inputs['Roughness'].default_value = 0.65
    noise.location = (-860, 120)
    links.new(tc.outputs['Object'], noise.inputs['Vector'])

    grime_map = nodes.new('ShaderNodeMapRange')
    grime_map.clamp = True
    grime_map.inputs['From Min'].default_value = 0.24
    grime_map.inputs['From Max'].default_value = 0.78
    grime_map.inputs['To Min'].default_value = 0.76
    grime_map.inputs['To Max'].default_value = 1.32
    grime_map.location = (-620, 120)
    links.new(noise.outputs['Fac'], grime_map.inputs['Value'])

    r_inp = bs.inputs['Roughness']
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


def _make_image_mat(name, filename, emission=0.0, rough=0.38, metal=0.12):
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
for name, (color, metal, rough) in af.finishes.items():
    if has_af_tex:
        m = af.shader(name, (color, metal, rough))
    else:
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        bs = m.node_tree.nodes.get('Principled BSDF')
        bs.inputs['Base Color'].default_value = (*color, 1)
        bs.inputs['Metallic'].default_value = metal
        bs.inputs['Roughness'].default_value = rough
    materials[name] = _enhance_material(name, m, (color, metal, rough))

materials['Screen_Dispenser'] = _make_image_mat('Screen_Dispenser', 'T_CW_DispenserUI.png', emission=2.4, rough=0.10, metal=0.0)
materials['Pressure_Gauge'] = _make_image_mat('Pressure_Gauge', 'T_CW_PressureGauge.png', emission=0.12, rough=0.16, metal=0.0)
materials['Caution'] = _make_image_mat('Caution', 'T_CW_Caution.png', emission=0.0, rough=0.48, metal=0.16)

_pending_decals = []


def add_uv_quad(corners, mat_key, uvs=((0, 0), (1, 0), (1, 1), (0, 1))):
    _pending_decals.append(('quad', mat_key, [tuple(c) for c in corners], list(uvs)))


def add_uv_disk(center, normal, r, mat_key, up_hint=(0, 0, 1), n=28):
    _pending_decals.append(('disk', mat_key, tuple(center), tuple(normal), r, tuple(up_hint), n))


def add_caution_strip(center, axis_u, axis_v, length, height, u_tiles=3.0):
    c = Vector(center)
    u = Vector(axis_u).normalized() * (length * 0.5)
    v = Vector(axis_v).normalized() * (height * 0.5)
    add_uv_quad([c - u - v, c + u - v, c + u + v, c - u + v], 'Caution',
                [(0, 0), (u_tiles, 0), (u_tiles, 1), (0, 1)])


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
parts = {}


def start():
    af.dest = af.Geometry()
    _pending_decals.clear()


def finish(key):
    label = 'SM_Rig_' + key
    obj = af.dest.object(label, materials)
    _apply_decals(obj)
    manifest.append(af.fbx([obj], label))
    parts[key] = obj


def disk(z, h, r, m, hole=0, x=0, y=0, n=48):
    tube(x, y, z, h, r, m, hole, n, 'Z', 0.16)


def radial(a, r, z):
    return (r * cos(a), r * sin(a), z)


def arc(z, h, ri, ro, a, b, m, segs=16, e=0.10):
    loft([[(r * cos(t), r * sin(t), v) for r, v in [(ri, z), (ro, z), (ro, z + h), (ri, z + h)]]
          for t in [a + (b - a) * i / segs for i in range(segs + 1)]], m, e)


def ringbolts(z, r, n):
    for j in range(n):
        x, y, _ = radial(j * 2 * pi / n, r, z)
        disk(z, 0.72, 0.88, N, x=x, y=y, n=6)


# ==============================================================================
# 1. SM_Rig_Stand (Tripod Base with Hydraulic Dampeners & Caution Collar)
# ==============================================================================
start()
for j in range(4):
    a = pi * (0.25 + j * 0.5)
    x, y, _ = radial(a, 35, 0)
    disk(2, 4, 7.9, G, x=x, y=y, n=16)
    disk(5, 3, 6.5, S, x=x, y=y, n=16)
    disk(7, 2, 4.1, A, x=x, y=y, n=16)
    # Outrigger rubber traction pads on outer edge
    for t in (-1, 1):
        px, py, _ = radial(a + t * 0.16, 38.2, 1.5)
        box(px, py, 1.4, 2.2, 3.0, 2.4, G, 0.18, 0, math.degrees(a))
    rod(radial(a, 35, 8), radial(a, 23, 18), 4.8, O, n=10, e=0.55)
    rod(radial(a, 28, 14), radial(a, 12, 27), 5.5, A, n=10, e=0.65)
    for k in (-1, 1):
        v = Vector((-sin(a) * k * 5.6, cos(a) * k * 5.6, 1))
        rod(Vector(radial(a, 15, 21)) + v, Vector(radial(a, 33, 7)) + v, 1.25, N, n=12)
        rod(Vector(radial(a, 15, 21)) + v, Vector(radial(a, 25, 13)) + v, 1.75, O, n=12)
for z, h, r, m in [
    (13, 8, 13, O), (17, 2, 16, S), (22, 8, 17, G), (27, 4, 19, S), (30, 2, 19, B),
    (32, 2, 18, O), (36, 6, 16, A), (40, 3, 17, O), (43, 3, 15, S), (45, 1, 14, I), (47, 2, 15, O),
]:
    disk(z, h, r, m)
ringbolts(29, 17, 12)
for j in range(12):
    a = pi * j / 6
    arc(34, 4, 15, 16.6, a, a + 0.19, O, segs=6)
# Caution hazard plates around base collar
for j in range(4):
    a = j * pi * 0.5
    cx, cy, _ = radial(a, 17.25, 22.0)
    tang = (-sin(a), cos(a), 0)
    add_caution_strip((cx, cy, 22.0), tang, (0, 0, 1), 8.2, 3.2, u_tiles=2.5)
finish('Stand')

# ==============================================================================
# 2. SM_Rig_Cradle (Yaw Yoke + Elevation Pistons)
# ==============================================================================
start()
disk(2, 4, 19, O)
disk(4, 2, 17, A)
for k in (-1, 1):
    y = k * 17
    box(0, y, 15, 15, 5, 26, S, 1.35)
    tube(0, y, 25, 6, 9.6, O, axis='Y', n=40, e=0.42)
    for r, d, m in [(8, 3, A), (5.3, 4, S), (4.5, 5, G), (2.7, 5.5, B), (1, 6, I)]:
        tube(0, k * 19.5, 25, d, r, m, axis='Y', n=32, e=0.14)
    for j in range(6):
        a = j * pi / 3
        tube(6.7 * cos(a), k * 21, 25 + 6.7 * sin(a), 1, 0.59, N, n=6, axis='Y')
    # Elevation hydraulic actuator strut connecting cradle deck to trunnion housing
    rod((-8.5, k * 13.5, 6.0), (-2.5, k * 13.5, 21.0), 1.6, O, n=16, e=0.06)
    rod((-4.5, k * 13.5, 15.8), (-1.8, k * 13.5, 22.8), 0.95, N, n=16, e=0.04)
finish('Cradle')

# ==============================================================================
# 3. SM_Rig_Receiver (Sentry Core Housing + Side Ammo Boxes for Feed Chutes)
# ==============================================================================
start()
hull([(-24, 0, 9, 7), (-19, 0, 14, 11), (6, 0, 14, 11), (15, 0, 11, 8)], O, 0.72)
hull([(-23, 6, 9, 4), (-16, 8, 14.6, 6), (4, 8, 14.6, 6), (13, 5, 11, 4)], A, 0.58)
for k in (-1, 1):
    for j in range(5):
        box(-17 + 2.5 * j, 11 * k, 13.9, 1.28, 4, 0.46, G, 0.12)
    # Armored side drum / ammo feed supply ports (feeds Lv2/3 rotary chutes!)
    tube(-16, k * 12, -1, 4.4, 7.4, S, axis='Y', n=32, e=0.32)
    tube(-16, k * 14, -1, 1.5, 6.0, O, axis='Y', n=32)
    tube(-16, k * 15, -1, 0.82, 4.8, B, 3.9, axis='Y', n=32)
    # Side ammo canister box feeding rotary weapons cleanly
    box(-6.0, k * 15.5, 1.0, 14.0, 6.2, 10.5, O, 0.65)
    box(-6.0, k * 18.8, 1.0, 10.4, 1.1, 7.8, A, 0.25)
    for bx in (-10.0, -2.0):
        tube(bx, k * 19.35, 1.0, 0.5, 0.55, N, n=6, axis='Y')
    # Feed chute exit collar on front of side ammo box
    box(1.5, k * 15.2, 1.0, 2.2, 4.8, 6.4, S, 0.22)
    # EXPOSED CURVED ARMORED AMMO FEED CHUTE arching cleanly out to Lv2/3 rotary breech!
    ch_pts = list(spline([
        (1.6,  k * 16.5, 1.2),
        (5.8,  k * 18.6, 2.6),
        (10.8, k * 17.8, 2.0),
        (14.5, k * 13.5, 0.6),
    ], 4))
    ch_fl, ch_t, ch_b = [], [], []
    for i, pt in enumerate(ch_pts):
        t = (ch_pts[min(i + 1, len(ch_pts) - 1)] - ch_pts[max(i - 1, 0)]).normalized()
        up = Vector((0, 0, 1))
        out = t.cross(up).normalized()
        if out.y * k < 0:
            out = -out
        hh = 2.15
        ch_fl.append([
            tuple(pt - up * hh - out * 0.48),
            tuple(pt + up * hh - out * 0.48),
            tuple(pt + up * hh + out * 0.22),
            tuple(pt - up * hh + out * 0.22),
        ])
        ch_t.append([
            tuple(pt + up * (hh - 0.15) - out * 0.48),
            tuple(pt + up * (hh + 0.52) - out * 0.48),
            tuple(pt + up * (hh + 0.52) + out * 1.48),
            tuple(pt + up * (hh - 0.15) + out * 1.48),
        ])
        ch_b.append([
            tuple(pt - up * (hh + 0.52) - out * 0.48),
            tuple(pt - up * (hh - 0.15) - out * 0.48),
            tuple(pt - up * (hh - 0.15) + out * 1.48),
            tuple(pt - up * (hh + 0.52) + out * 1.48),
        ])
    loft(ch_fl, G, 0.06)
    loft(ch_t, S, 0.05)
    loft(ch_b, S, 0.05)
    for i in range(1, len(ch_pts) - 1, 2):
        pt = ch_pts[i]
        t = (ch_pts[min(i + 1, len(ch_pts) - 1)] - ch_pts[max(i - 1, 0)]).normalized()
        out = t.cross(Vector((0, 0, 1))).normalized()
        if out.y * k < 0:
            out = -out
        cc = pt + out * 0.85
        tube(cc.x, cc.y, cc.z, 3.6, 0.56, B, n=12, axis='Z', e=0.04)
        tube(cc.x, cc.y, cc.z, 1.0, 0.66, O, n=10, axis='Z', e=0.02)
    for j in range(4):
        box(-24, k * 5, 4 - j * 2, 0.9, 6, 1, G, 0.20)
    add_caution_strip((-5.8, k * 14.3, -5.8), (1, 0, 0), (0, 0, 1), 11.0, 2.4, u_tiles=3.0)
# Top turret saddle plate (anchoring Lv3 Pods struts squarely)
box(1, 0, 15.2, 20, 14, 4.2, S, 0.95)
box(6, 0, 18.2, 14, 10, 5.2, G, 0.95)
for k in (-1, 1):
    tube(13, k * 2.3, 18.8, 2.2, 1.97, N, n=24)
    tube(14, k * 2.3, 18.8, 1.1, 1.52, L, n=24)
    tube(14.5, k * 2.3, 18.8, 0.55, 0.99, I, n=24)
tube(6, 0, -9, 20, 2.2, O, n=28)
tube(16, 0, -9, 2, 1.45, I, n=24)
finish('Receiver')

# ==============================================================================
# 4. SM_Rig_Cannon (Lv1 Single-Barrel Sentry — VISIBLE & INSPECTED!)
# ==============================================================================
start()
for x, l, r, m in [(2, 9.5, 6.4, O), (6.5, 3.2, 6.0, S), (9.5, 3.2, 4.3, B), (19.5, 20.0, 3.45, S), (29.5, 6.2, 4.65, O)]:
    tube(x, 0, 0, l, r, m, n=36, e=0.20)
# Perforated cooling jacket shroud & radial ribs
tube(18.5, 0, 0, 15.5, 4.25, O, bore=3.55, n=32, e=0.10)
for j in range(6):
    tube(12.2 + j * 2.2, 0, 0, 0.95, 4.55, S, bore=3.6, n=32, e=0.06)
# Recoil guide rods anchored solidly by a machined FORWARD barrel clamp collar!
for sy in (-1, 1):
    rod((4.0, sy * 5.0, -3.0), (24.5, sy * 4.5, -2.5), 0.72, N, n=12, e=0.04)
    # Rear & forward support lugs tying guide rod firmly into barrel jacket
    box(24.5, sy * 4.0, -2.0, 2.2, 2.6, 3.6, O, 0.14)
tube(24.5, 0, 0, 2.4, 4.95, O, bore=3.55, n=32, e=0.12)
tube(33.5, 0, 0, 4.2, 4.35, S, bore=2.72, n=36, e=0.14)
tube(32.5, 0, 0, 3.6, 2.68, D, bore=1.88, n=28)
# Top tactical sight rail seated FLUSH on a wide bolted barrel saddle (zero undercut!)
box(10.5, 0, 5.2, 13.0, 4.2, 2.6, O, 0.20)
box(10.5, 0, 6.4, 12.2, 3.1, 1.0, S, 0.12)
for j in range(4):
    box(6.0 + j * 2.8, 0, 7.1, 1.4, 3.2, 0.65, O, 0.08)
# Side ammo feed chute stub matching Receiver right/left port
box(4.5, 6.2, 0.5, 4.2, 4.2, 4.6, S, 0.20)
box(4.5, 6.2, 0.5, 3.2, 3.4, 3.4, D, 0.08)
for k in (-1, 1):
    tube(4.5, 6.2, 0.5 + k * 0.72, 2.2, 0.45, B, n=10, axis='Y', e=0.02)
finish('Cannon')

# ==============================================================================
# 5. SM_Rig_Rotary (Lv2/3 Minigun Pod + Curved Armored Ammo Feed Chute!)
#    Note: mounted at (13, -9, 73) and (13, +9, 73). Chute lives on inner side?
#    Place a symmetric twin-side breech housing + curved chute bracket cleanly
#    into Receiver's side box when mounted at y = ±9!
# ==============================================================================
start()
for x, l, r, m in [(0, 8.2, 6.85, S), (5, 3.2, 6.3, O), (7, 1.2, 6.45, B), (10, 3.2, 5.85, O),
                   (22, 2.6, 6.25, S), (24, 1.1, 6.3, A), (29.5, 3.2, 6.1, O)]:
    tube(x, 0, 0, l, r, m, n=36, e=0.15)
# 5 heavy rotary barrels with chamfered muzzle crowns & dark hollow bores
for j in range(5):
    t = j * pi * 2 / 5
    by, bz = 3.95 * sin(t), 3.95 * cos(t)
    tube(19.5, by, bz, 28.0, 1.54, S, n=20, e=0.05)
    tube(33.2, by, bz, 3.2, 1.72, N, bore=1.10, n=20, e=0.08)
    tube(32.8, by, bz, 3.0, 1.10, D, bore=0.72, n=18)
tube(33.0, 0, 0, 3.4, 1.76, B, n=10, e=0.06)

# Machined breech feed intake flange matching Receiver's exposed curved ammo chute!
tube(2.2, 0, 0.4, 2.2, 7.15, S, bore=6.20, n=32, e=0.08)
for j in range(6):
    a = j * pi / 3
    tube(2.2, 6.72 * cos(a), 0.4 + 6.72 * sin(a), 2.5, 0.42, N, n=6)
finish('Rotary')

# ==============================================================================
# 6. SM_Rig_Pods (Lv3 Twin Rocket Pods + Heavy Mounting Struts & Recoil Housing)
# ==============================================================================
start()
# Central hydraulic recoil housing / shock damper block linking pods to receiver top
box(-5.5, 0, 16.5, 16.0, 11.2, 5.2, O, 0.55)
tube(1.5, 0, 17.5, 12.0, 2.25, S, n=28, axis='X', e=0.10)
tube(4.5, 0, 17.5, 6.2, 1.45, N, n=24, axis='X', e=0.06)
box(-11.0, 0, 17.8, 4.2, 12.8, 5.8, S, 0.35)
# Central armored dual-optic tracking pod
box(5.0, 0, 20.6, 11.2, 8.8, 5.8, O, 0.50)
for sy in (-1, 1):
    tube(10.6, sy * 2.1, 20.6, 1.8, 1.85, N, n=24)
    tube(11.4, sy * 2.1, 20.6, 0.9, 1.42, L, n=24)
    tube(11.8, sy * 2.1, 20.6, 0.45, 0.85, I, n=20)

for k in (-1, 1):
    y = k * 12.8
    # Heavy slanted structural mounting struts & triangular gusset brackets!
    rod((-11.0, k * 5.6, 14.5), (-11.0, y, 20.2), 1.95, S, n=12, e=0.10)
    rod((1.0, k * 5.6, 14.5), (1.0, y, 20.2), 1.95, S, n=12, e=0.10)
    rod((-11.0, k * 5.6, 17.2), (-2.0, y, 20.2), 1.25, O, n=10, e=0.06)
    # Bolted side gusset plates
    box(-5.0, k * 6.8, 16.2, 13.5, 1.6, 5.4, S, 0.22)
    box(-5.0, k * 12.8, 14.2, 12.2, 5.6, 4.8, G, 0.40)

    mark = len(af.dest.v)
    hull([(-21.5, 21.5, 4.9, 4.2), (-18.2, 21.5, 7.6, 5.9), (6.2, 21.5, 7.6, 5.9), (9.5, 21.5, 6.8, 5.2)], A, 0.45)
    for n in range(mark, len(af.dest.v)):
        x, b, z = af.dest.v[n]
        af.dest.v[n] = (x, b + y, z)
    # Front twin recessed rocket launch tubes with copper warhead cones
    for d in (-3.15, 3.15):
        tube(9.5, y + d, 21.5, 5.2, 3.05, O, 2.28, n=32)
        tube(10.5, y + d, 21.5, 2.3, 2.26, N, 1.94, n=28)
        tube(10.5, y + d, 21.5, 2.1, 1.94, D, n=28)
        tube(10.8, y + d, 21.5, 1.6, 1.22, C, n=20)
        # Deep hollow rear exhaust nozzle cones with chamfered steel shrouds!
        tube(-21.6, y + d, 21.5, 3.8, 2.75, S, 2.02, n=28, e=0.10)
        tube(-22.2, y + d, 21.5, 3.2, 2.02, O, 1.55, n=24, e=0.04)
        tube(-21.1, y + d, 21.5, 2.6, 1.58, D, n=20)
    # Side recoil rail + hazard plate + status LEDs
    box(-6.0, y + k * 7.55, 21.5, 20.0, 1.15, 6.4, O, 0.35)
    add_caution_strip((-5.5, y + k * 8.18, 21.5), (1, 0, 0), (0, 0, 1), 12.0, 2.4, u_tiles=3.0)
    for x in (-14.2, 2.6):
        tube(x, y + k * 8.22, 21.5, 0.55, 0.72, N, n=6, axis='Y')
    for j in range(4):
        box(-14.5 + 3.2 * j, y, 27.4, 1.5, 8.6, 0.72, O, 0.14)
finish('Pods')

# ==============================================================================
# 7. SM_Rig_Station (Dispenser — Recessed Monitor UI, Distinct Bays, Manifold!)
# ==============================================================================
start()
for z, h, r, m in [(3, 6, 30, G), (7, 5, 29, S), (10, 2, 27, A), (12, 2, 27, O), (14, 1, 26, I)]:
    disk(z, h, r, m, hole=24 if m == I else 0, n=12)
disk(14.2, 1, 23.8, O, n=12)
# Hazard caution skirt panels around octagonal base
for j in range(4):
    a = j * pi * 0.5
    cx, cy, _ = radial(a, 28.4, 6.8)
    add_caution_strip((cx, cy, 6.8), (-sin(a), cos(a), 0), (0, 0, 1), 12.0, 3.2, u_tiles=3.0)

box(-4, 0, 40, 33, 43, 58, O, 3.2)

# Twin side METAL / PRESSURE FLASKS with braided crossover hoses, brass T-manifold & gauges!
for k in (-1, 1):
    y = k * 22.5
    for z, h, r, m in [(20, 9, 8.2, O), (39, 36, 7.2, S), (54, 6, 8.2, B), (61, 9, 6.2, O), (67, 4, 4.5, N), (69, 3, 3.1, C)]:
        disk(z, h, r, m, x=-5, y=y, n=28)
    for z in (26, 46):
        disk(z, 3, 7.85, A, x=-5, y=y, n=28)
    # Recessed clear glass fluid sight gauge on front flank of each flask (glowing liquid inside!)
    box(2.0, y, 36.5, 1.4, 3.8, 14.8, G, 0.32)
    box(2.55, y, 35.8, 0.65, 1.85, 11.4, I, 0.06)
    box(3.05, y, 36.5, 0.32, 2.55, 12.6, L, 0.06)
    # Top brass manifold piping & analog pressure dial facing +X!
    rod((-5, y, 69), (-5, k * 8.5, 69), 1.65, C, n=16)
    rod((-5, k * 8.5, 69), (6.5, k * 8.5, 69), 1.35, B, n=14)
    tube(7.4, k * 11.5, 69.0, 1.4, 3.2, S, n=28, axis='X', e=0.10)
    add_uv_disk((8.2, k * 11.5, 69.0), (1, 0, 0), 2.7, 'Pressure_Gauge', (0, 0, 1), 28)
    # Valve wheel on flask shoulder
    tube(-5, y + k * 6.2, 54.0, 1.6, 2.6, A, bore=1.8, n=20, axis='Y', e=0.06)
    # Front armored pillar guards
    box(13, k * 17.5, 40, 9, 6, 52, A, 1.6)
    for z in range(22, 59, 9):
        tube(18, k * 17.5, z, 1, 1.0, N, n=6)
    # Side braided flexible dispenser supply hose
    hose([(-5, y + k * 6.5, 24), (2, y + k * 8.2, 18), (9, y + k * 4.5, 15.5), (12.5, k * 17.5, 20)], 1.05, G, n=12)

# HEALTH BAY (upper front): DEEPLY recessed Steel monitor bezel + T_CW_DispenserUI.png!
box(14.0, 0, 50.0, 10.2, 29.5, 28.5, S, 2.2)
box(18.8, 0, 50.0, 3.2, 26.2, 25.2, G, 0.9)
box(19.9, 0, 50.0, 1.2, 23.0, 22.0, D, 0.35)
# Clean flat UV-mapped screen quad facing +X (NO overlapping 3D Ion boxes!)
add_uv_quad(
    [(20.68, -10.8, 39.6), (20.68, 10.8, 39.6), (20.68, 10.8, 60.4), (20.68, -10.8, 60.4)],
    'Screen_Dispenser',
    [(0, 0), (1, 0), (1, 1), (0, 1)],
)

# AMMO BAY (lower front): recessed armored drawer bay with brass shell strip behind guard bars!
box(13.5, 0, 26.0, 10.0, 30.0, 17.5, G, 1.1)
box(17.8, 0, 26.0, 2.4, 24.6, 13.0, D, 0.35)
# Brass ammo shells neatly stacked behind protective steel louver bars
for j in range(6):
    tube(18.2, -9.5 + j * 3.8, 26.0, 8.6, 1.15, B, n=16, axis='Z', e=0.05)
    tube(18.2, -9.5 + j * 3.8, 30.8, 1.4, 0.95, C, n=14, axis='Z', e=0.04)
for j in range(4):
    box(19.3, 0, 21.8 + j * 2.8, 0.85, 25.2, 0.95, S, 0.20)
# Top overhang hood & heat sink vents
box(-2, 0, 69, 38, 34, 6, A, 1.8)
for j in range(6):
    box(-12 + j * 4, 0, 72.1, 2.0, 15.0, 0.72, G, 0.14)
# Rear industrial service bay, radiator louver bank, twin copper manifolds & caution strip!
box(-20.6, 0, 40.5, 2.2, 34.0, 46.0, S, 0.9)
box(-21.4, 0, 40.5, 1.2, 29.0, 40.0, O, 0.45)
# Upper cooling radiator louvers
for j in range(6):
    box(-22.1, 0, 56.5 - j * 2.5, 0.85, 22.0, 1.15, S, 0.18, 18)
# Rear twin vertical copper supply pipes + steel clamp collars
for sy in (-1, 1):
    rod((-22.2, sy * 12.2, 16.5), (-22.2, sy * 12.2, 61.5), 1.35, C, n=14, e=0.05)
    for cz in (26.0, 42.0, 56.0):
        tube(-22.2, sy * 12.2, cz, 1.6, 1.85, S, n=14, axis='Z', e=0.06)
    # Recessed door hinges along outer rear edge
    for hz in (28.0, 52.0):
        box(-21.9, sy * 15.6, hz, 1.1, 1.8, 3.6, N, 0.14)
# Central rear access handle & caution stencil
box(-22.2, 0, 36.5, 1.2, 7.6, 1.4, N, 0.16)
box(-22.1, 0, 30.2, 0.9, 14.5, 2.8, G, 0.14)
for j in range(4):
    box(-22.58, -4.5 + j * 3.0, 30.2, 0.3, 1.8, 1.4, I if j < 3 else A, 0.04)
add_caution_strip((-22.18, 0, 22.8), (0, 1, 0), (0, 0, 1), 22.0, 3.4, u_tiles=4.0)
finish('Station')

# ==============================================================================
# 8. SM_Rig_Pad (Heavy Teleporter Base with Track Channel & Power Junction)
# ==============================================================================
start()
disk(2, 4, 39.5, G)
disk(4.5, 3.5, 38.5, S)
# Recessed dark channel track between r = 22.5 and 32.8 where SM_Rig_Rotor spins!
disk(7.0, 3.0, 22.6, O)
disk(8.2, 2.0, 21.5, S)
disk(9.1, 1.5, 19.8, G)
for j in range(8):
    a = j * pi / 4
    arc(6.0, 4.2, 33.2, 39.0, a + 0.03, a + 0.74, A, segs=12)
    arc(10.1, 0.9, 34.6, 37.4, a + 0.24, a + 0.52, O, segs=8)
ringbolts(10.2, 35.8, 8)
# Power junction box & conduit plug on -X rim
box(-39.5, 0, 5.2, 8.2, 13.5, 7.6, O, 0.55)
tube(-43.6, 0, 5.2, 1.8, 2.35, C, n=20, axis='X', e=0.06)
add_caution_strip((-43.7, 0, 8.2), (0, -1, 0), (0, 0, 1), 11.2, 1.8, u_tiles=3.0)
finish('Pad')

# ==============================================================================
# 9. NEW: SM_Rig_Rotor (Separate Spinning Rotor Ring Mesh centered at (0,0,0)!)
#    Fits cleanly inside SM_Rig_Pad channel (r = 23.0 .. 32.4, z = 0 .. 4.5)!
# ==============================================================================
start()
# Machined outer structural bearing ring + copper induction winding core
disk(1.8, 3.2, 32.3, O, hole=23.2, n=64)
disk(2.0, 2.4, 30.8, C, hole=24.8, n=48)
disk(2.4, 1.8, 29.5, S, hole=25.8, n=48)
# 8 angled aerodynamic glowing field vanes / turbine arcs around the ring
for j in range(8):
    a = j * pi / 4
    arc(2.6, 1.65, 24.0, 31.6, a + 0.08, a + 0.52, A if j % 2 == 0 else S, segs=12, e=0.08)
    arc(3.0, 1.50, 26.2, 29.6, a + 0.14, a + 0.46, I, segs=10, e=0.06)
    # Leading edge lug bolt
    bx, by, _ = radial(a + 0.04, 31.3, 3.55)
    disk(3.55, 0.72, 0.72, N, x=bx, y=by, n=6)
finish('Rotor')

# ==============================================================================
# 10. SM_Rig_Inbound & SM_Rig_Outbound
#     CLEAN CONTINUOUS CHAMFERED NON-INTERSECTING CHEVRON RELIEFS
#     (ZERO overlapping cylinder rods!)
# ==============================================================================
def make_chevron_solid(a_center, r_tip, r_back, half_ang, thickness, z0, z1, m):
    """Single clean continuous V-arrow loft pointing along a_center
    (inward if r_tip < r_back, outward if r_tip > r_back). ZERO overlap!
    """
    sign = 1.0 if r_tip > r_back else -1.0
    p_tip_out = radial(a_center, r_tip, 0)
    p_tip_in = radial(a_center, r_tip - sign * thickness * 1.35, 0)
    p_l_out = radial(a_center + half_ang, r_back + sign * thickness * 0.45, 0)
    p_l_in = radial(a_center + half_ang, r_back - sign * thickness * 0.55, 0)
    p_r_out = radial(a_center - half_ang, r_back + sign * thickness * 0.45, 0)
    p_r_in = radial(a_center - half_ang, r_back - sign * thickness * 0.55, 0)
    poly = [
        (p_l_out[0], p_l_out[1]),
        (p_tip_out[0], p_tip_out[1]),
        (p_r_out[0], p_r_out[1]),
        (p_r_in[0], p_r_in[1]),
        (p_tip_in[0], p_tip_in[1]),
        (p_l_in[0], p_l_in[1]),
    ]
    loft([[(x, y, z) for x, y in poly] for z in (z0, z1)], m, 0.14)


for key, k in [('Inbound', 1), ('Outbound', -1)]:
    start()
    # Dark recessed backing ring seated cleanly below chevrons
    disk(0.15, 0.85, 19.2, G, hole=0, n=48)
    for j in range(4):
        a = j * pi / 2
        arc(0.1, 1.15, 17.0, 20.4, a + 0.06, a + 1.50, B, segs=16, e=0.08)
    if k == 1:
        # INBOUND: 3 crisp non-intersecting converging V-chevrons pointing IN toward center!
        for j in range(3):
            a = j * 2 * pi / 3
            make_chevron_solid(a, r_tip=4.2, r_back=12.6, half_ang=0.44, thickness=2.6, z0=0.4, z1=1.85, m=I)
        disk(1.05, 1.35, 2.2, A, n=24)
    else:
        # OUTBOUND: 4 crisp non-intersecting expanding V-chevrons pointing OUT + glowing core!
        for j in range(4):
            a = j * pi / 2 + pi / 4
            make_chevron_solid(a, r_tip=15.0, r_back=8.2, half_ang=0.38, thickness=2.4, z0=0.4, z1=1.85, m=I)
        disk(1.10, 1.45, 3.6, I, n=32)
        disk(1.65, 0.55, 2.2, S, n=24)
    finish(key)

(OUT / 'Engineer.json').write_text(json.dumps(manifest, indent=2))
for key, obj in parts.items():
    print(key, len(obj.data.loop_triangles), flush=True)

# ==============================================================================
# MATCHED CYCLES INSPECTION RENDERS (Lv1, Lv2, Lv3 Sentry ALL VISIBLE!)
# ==============================================================================
# Position workshop hero cluster:
#   Lv3 Sentry at (0, 0, 0)
#   Lv1 Sentry clone at (-92, 0, 0) — VISIBLE & INSPECTED!
#   Dispenser at (0, 96, 0)
#   Teleporter Inbound at (84, 72, 0) with spinning SM_Rig_Rotor seated in channel!
#   Teleporter Outbound at (84, -72, 0) with cloned SM_Rig_Rotor seated in channel!
for key, obj in parts.items():
    obj.location = {
        'Cradle': (0, 0, 48),
        'Receiver': (0, 0, 73),
        'Pods': (0, 0, 73),
        'Cannon': (-92, 0, 73),       # Lv1 VISIBLE!
        'Rotary': (13, -9, 73),
        'Station': (0, 96, 0),
        'Pad': (84, 72, 0),
        'Rotor': (84, 72, 6.2),
        'Inbound': (84, 72, 9.8),
        'Outbound': (84, -72, 9.8),
    }.get(key, (0, 0, 0))


def clone(key, at):
    o = parts[key].copy()
    sc.collection.objects.link(o)
    o.location = at
    return o


# Complete Lv3 second rotary gun
clone('Rotary', (13, 9, 73))
# Complete Lv1 Sentry stand/cradle/receiver around visible SM_Rig_Cannon!
clone('Stand', (-92, 0, 0))
clone('Cradle', (-92, 0, 48))
clone('Receiver', (-92, 0, 73))
parts['Cannon'].location = (-79, 0, 73)
parts['Cannon'].hide_render = False
parts['Cannon'].hide_set(False)
# Complete Teleporter Outbound pad & spinning rotor!
clone('Pad', (84, -72, 0))
clone('Rotor', (84, -72, 6.2))

sc.world = bpy.data.worlds.new('Hangar')
sc.world.use_nodes = True
wn = sc.world.node_tree.nodes.get('Background')
if wn:
    wn.inputs['Color'].default_value = (0.14, 0.17, 0.23, 1.0)
    wn.inputs['Strength'].default_value = 0.70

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
sc.view_settings.view_transform = 'AgX'
sc.view_settings.look = 'AgX - Medium High Contrast'
sc.render.resolution_percentage = 100
sc.render.resolution_x = 1280
sc.render.resolution_y = 720

bpy.ops.mesh.primitive_plane_add(size=3200, location=(0, 0, -0.02))
fl = bpy.context.object
mat_fl = bpy.data.materials.new('Floor')
mat_fl.use_nodes = True
bs_fl = mat_fl.node_tree.nodes.get('Principled BSDF')
bs_fl.inputs['Base Color'].default_value = (0.022, 0.028, 0.038, 1.0)
bs_fl.inputs['Roughness'].default_value = 0.44
fl.data.materials.append(mat_fl)


def aim(o, at):
    o.rotation_euler = (Vector(at) - o.location).to_track_quat('-Z', 'Y').to_euler()


for loc, power, size, c in [
    ((180, -150, 230), 1450000, 175, (1.0, 0.87, 0.72)),
    ((-170, 90, 200),  1750000, 145, (0.60, 0.79, 1.0)),
    ((130, 240, 165),  1050000, 145, (0.82, 0.92, 1.0)),
    ((-140, -180, 120), 950000, 140, (0.95, 0.82, 0.70)),
]:
    bpy.ops.object.light_add(type='AREA', location=loc)
    o = bpy.context.object
    o.data.energy = power
    o.data.shape = 'DISK'
    o.data.size = size
    o.data.color = c
    aim(o, (0, 15, 42))

bpy.ops.object.camera_add()
sc.camera = bpy.context.object
sc.camera.data.lens = 48

REVIEW_DIR = Path(os.environ.get("MA_REVIEW_DIR", str(OUT / "Review_R1")))
REVIEW_DIR.mkdir(parents=True, exist_ok=True)

views = [
    ('rig_overview_all',        (315, -245, 195), (2, 14, 38),     42),
    ('rig_sentry_lv3_hero',     (145, -120, 118), (0, 0, 52),      50),
    ('rig_sentry_lv3_rear',     (-130, 98, 122),  (0, 0, 62),      50),
    ('rig_sentry_lv1_hero',     (18, -110, 112),  (-88, 0, 52),    48),
    ('rig_dispenser_hero',      (148, 38, 92),    (0, 96, 40),     50),
    ('rig_dispenser_rear',      (-122, 152, 92),  (0, 96, 46),     46),
    ('rig_teleporters_closeup', (265, 0, 178),    (84, 0, 8),      34),
]

bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'Engineer.blend'), compress=True)
for name, pos, target, lens in views:
    sc.camera.location = pos
    sc.camera.data.lens = lens
    aim(sc.camera, target)
    sc.render.filepath = str(REVIEW_DIR / (name + '.png'))
    bpy.ops.render.render(write_still=True)
