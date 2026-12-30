"""ModArena 1.5.1 Open-Source Multi-Material PBR Weapon Forge (Blender 5.3).

Generates 25 original, freely redistributable, beveled multi-piece firearms
with 12 PBR material slots (including mandatory Ion and Signal slots) matching
ModArena's UE5 collector bounds, grip coordinates, and muzzle anchors:
  - Railguns (RAIL-1):           Prism, Lance
  - Squad Fortress TFC/Q3F (6):  Swift, Bastion, Mender, Anchor, Kite, Weaver
  - Base Arena Q3A (8):          Vortex, Tide, Comet, Arc, Eclipse, Nova, Flux, Pulse
  - Unreal Shooter UT99 (9):     Bloom, Wisp, Nexus, Vault, Loop, Chorus, Needle, Duet, Crown

Also renders studio contact sheets and hero shots via EEVEE into the output directory.
Usage: blender --background --factory-startup --python ForgePBR.py -- <out_dir> [skip_renders]
"""
import sys
sys.dont_write_bytecode = True
import json
import math
import hashlib
import traceback
from pathlib import Path
from math import sin, cos, pi, tau, radians

import bpy
import bmesh
from mathutils import Vector, Matrix

# ---------------------------------------------------------------------------
# Material Palette (12 distinct PBR slots; mandatory Ion + Signal for UE5)
# Format: (base_rgb, metallic, roughness, emission_strength, clearcoat)
# ---------------------------------------------------------------------------
BASE_MATS = {
    'BluedSteel':   ((0.11, 0.13, 0.16), 0.90, 0.30, 0.0, 0.12),
    'BrushedAlloy': ((0.56, 0.60, 0.64), 0.92, 0.24, 0.0, 0.08),
    'Polymer':      ((0.06, 0.065, 0.075), 0.08, 0.62, 0.0, 0.0),
    'ODPolymer':    ((0.17, 0.21, 0.14), 0.10, 0.56, 0.0, 0.0),
    'Hardwood':     ((0.28, 0.14, 0.065), 0.02, 0.44, 0.0, 0.25),
    'BrassCopper':  ((0.72, 0.48, 0.20), 0.92, 0.28, 0.0, 0.10),
    'HazardYellow': ((0.84, 0.58, 0.05), 0.18, 0.42, 0.0, 0.15),
    'HazardOlive':  ((0.24, 0.27, 0.17), 0.32, 0.48, 0.0, 0.0),
    'OpticGlass':   ((0.08, 0.38, 0.48), 0.25, 0.06, 0.35, 0.95),
    'RubberGrip':   ((0.035, 0.038, 0.042), 0.02, 0.86, 0.0, 0.0),
    'Signal':       ((0.20, 0.45, 0.65), 0.42, 0.36, 0.0, 0.12),
    'Ion':          ((0.14, 0.82, 1.00), 0.05, 0.16, 2.4, 0.20),
}
MAT_NAMES = list(BASE_MATS.keys())
M = {name: i for i, name in enumerate(MAT_NAMES)}

BS = M['BluedSteel']
BA = M['BrushedAlloy']
PL = M['Polymer']
OD = M['ODPolymer']
WD = M['Hardwood']
BC = M['BrassCopper']
HY = M['HazardYellow']
HO = M['HazardOlive']
OG = M['OpticGlass']
RG = M['RubberGrip']
SG = M['Signal']
IO = M['Ion']


# ---------------------------------------------------------------------------
# Fast Beveled Procedural Geometry Builder
# ---------------------------------------------------------------------------
class Builder:
    def __init__(self):
        self.verts = []
        self.faces = []
        self.mats = []

    def _add_bm(self, bm, mat_idx, bevel=0.0, segs=1, xform=None, smooth=False):
        if bevel > 0.0:
            edges = [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0.0) > 0.22]
            if edges:
                try:
                    bmesh.ops.bevel(
                        bm, geom=edges, offset=bevel, offset_type='OFFSET',
                        segments=segs, profile=0.5, affect='EDGES', clamp_overlap=True
                    )
                except Exception:
                    pass
        bmesh.ops.triangulate(bm, faces=bm.faces[:])
        if xform is not None:
            bmesh.ops.transform(bm, matrix=xform, verts=bm.verts[:])
        base = len(self.verts)
        for v in bm.verts:
            self.verts.append((float(v.co.x), float(v.co.y), float(v.co.z)))
        for f in bm.faces:
            if f.calc_area() > 1e-7:
                self.faces.append(tuple(base + v.index for v in f.verts))
                self.mats.append(mat_idx)
        bm.free()

    def box(self, cx, cy, cz, sx, sy, sz, mat, bevel=0.14, segs=1, ry=0.0, rz=0.0, rx=0.0):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        bmesh.ops.scale(bm, vec=(max(0.05, sx), max(0.05, sy), max(0.05, sz)), verts=bm.verts)
        b = min(bevel, min(sx, sy, sz) * 0.28)
        rot = Matrix.Rotation(rz, 4, 'Z') @ Matrix.Rotation(ry, 4, 'Y') @ Matrix.Rotation(rx, 4, 'X')
        xf = Matrix.Translation((cx, cy, cz)) @ rot
        self._add_bm(bm, mat, bevel=b, segs=segs, xform=xf)

    def pair_box(self, cx, ay, cz, sx, sy, sz, mat, bevel=0.10, segs=1, ry=0.0):
        for s in (-1.0, 1.0):
            self.box(cx, s * ay, cz, sx, sy, sz, mat, bevel=bevel, segs=segs, ry=ry)

    def cyl(self, cx, cy, cz, length, r1, r2=None, mat=BS, segs=20, axis='X', bevel=0.06, ry=0.0, rz=0.0):
        if r2 is None:
            r2 = r1
        bm = bmesh.new()
        bmesh.ops.create_cone(
            bm, cap_ends=True, cap_tris=False, segments=segs,
            radius1=max(0.04, r1), radius2=max(0.04, r2), depth=max(0.05, length)
        )
        if axis == 'X':
            orient = Matrix.Rotation(pi * 0.5, 4, 'Y')
        elif axis == 'Y':
            orient = Matrix.Rotation(-pi * 0.5, 4, 'X')
        else:
            orient = Matrix.Identity(4)
        rot = Matrix.Rotation(rz, 4, 'Z') @ Matrix.Rotation(ry, 4, 'Y')
        xf = Matrix.Translation((cx, cy, cz)) @ rot @ orient
        b = min(bevel, min(r1, r2, length) * 0.22)
        self._add_bm(bm, mat, bevel=b, segs=1, xform=xf)

    def tube_hollow(self, cx, cy, cz, length, r_outer, r_inner, mat=BS, segs=20, axis='X'):
        """Hollow machined barrel/muzzle bore so muzzles look genuinely bored out."""
        r_in = max(0.05, min(r_inner, r_outer * 0.88))
        half = length * 0.5
        bm = bmesh.new()
        ring_o0, ring_o1, ring_i0, ring_i1 = [], [], [], []
        for k in range(segs):
            a = tau * k / segs
            ca, sa = cos(a), sin(a)
            ring_o0.append(bm.verts.new((ca * r_outer, sa * r_outer, -half)))
            ring_o1.append(bm.verts.new((ca * r_outer, sa * r_outer, half)))
            ring_i0.append(bm.verts.new((ca * r_in, sa * r_in, -half)))
            ring_i1.append(bm.verts.new((ca * r_in, sa * r_in, half)))
        for k in range(segs):
            nk = (k + 1) % segs
            bm.faces.new((ring_o0[k], ring_o0[nk], ring_o1[nk], ring_o1[k]))
            bm.faces.new((ring_i0[nk], ring_i0[k], ring_i1[k], ring_i1[nk]))
            bm.faces.new((ring_o1[k], ring_o1[nk], ring_i1[nk], ring_i1[k]))
            bm.faces.new((ring_i0[k], ring_i0[nk], ring_o0[nk], ring_o0[k]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        if axis == 'X':
            orient = Matrix.Rotation(pi * 0.5, 4, 'Y')
        elif axis == 'Y':
            orient = Matrix.Rotation(-pi * 0.5, 4, 'X')
        else:
            orient = Matrix.Identity(4)
        self._add_bm(bm, mat, bevel=0.0, xform=Matrix.Translation((cx, cy, cz)) @ orient)

    def poly_extrude(self, pts_xz, y0, y1, mat, bevel=0.14):
        bm = bmesh.new()
        v0 = [bm.verts.new((x, y0, z)) for x, z in pts_xz]
        v1 = [bm.verts.new((x, y1, z)) for x, z in pts_xz]
        bm.faces.new(v0)
        bm.faces.new(list(reversed(v1)))
        n = len(pts_xz)
        for k in range(n):
            nk = (k + 1) % n
            bm.faces.new((v0[nk], v0[k], v1[k], v1[nk]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        self._add_bm(bm, mat, bevel=bevel, segs=1)

    def rod_between(self, p0, p1, radius, mat=BA, segs=12):
        a = Vector(p0)
        b = Vector(p1)
        d = b - a
        ln = d.length
        if ln < 0.05:
            return
        mid = (a + b) * 0.5
        q = Vector((0, 0, 1)).rotation_difference(d.normalized())
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segs, radius1=radius, radius2=radius, depth=ln)
        self._add_bm(bm, mat, bevel=0.0, xform=Matrix.Translation(mid) @ q.to_matrix().to_4x4())

    def helix(self, x0, x1, cy, cz, coil_r, wire_r, turns, mat=IO, steps=44, segs=8):
        """Swept helical electromagnetic accelerator coil / conduit."""
        pts = []
        for i in range(steps + 1):
            t = i / steps
            ang = tau * turns * t
            pts.append(Vector((x0 + (x1 - x0) * t, cy + coil_r * cos(ang), cz + coil_r * sin(ang))))
        bm = bmesh.new()
        rings = []
        for i, p in enumerate(pts):
            tan = (pts[min(i + 1, steps)] - pts[max(i - 1, 0)]).normalized()
            ref = Vector((0, 0, 1)) if abs(tan.z) < 0.9 else Vector((0, 1, 0))
            u = tan.cross(ref).normalized()
            v = tan.cross(u).normalized()
            ring = [bm.verts.new(p + (u * cos(tau * k / segs) + v * sin(tau * k / segs)) * wire_r) for k in range(segs)]
            rings.append(ring)
        for i in range(steps):
            for k in range(segs):
                nk = (k + 1) % segs
                bm.faces.new((rings[i][k], rings[i][nk], rings[i + 1][nk], rings[i + 1][k]))
        bm.faces.new(list(reversed(rings[0])))
        bm.faces.new(rings[-1])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        self._add_bm(bm, mat, bevel=0.0)

    def sawblade(self, cx, cy, cz, radius, thick, teeth=16, mat=BA):
        bm = bmesh.new()
        pts = []
        for k in range(teeth):
            a0 = tau * k / teeth
            a1 = tau * (k + 0.42) / teeth
            a2 = tau * (k + 0.72) / teeth
            pts.append((cos(a0) * radius * 0.80, sin(a0) * radius * 0.80))
            pts.append((cos(a1) * radius, sin(a1) * radius))
            pts.append((cos(a2) * radius * 0.82, sin(a2) * radius * 0.82))
        v0 = [bm.verts.new((cx + px, cy + py, cz - thick * 0.5)) for px, py in pts]
        v1 = [bm.verts.new((cx + px, cy + py, cz + thick * 0.5)) for px, py in pts]
        bm.faces.new(list(reversed(v0)))
        bm.faces.new(v1)
        n = len(pts)
        for k in range(n):
            nk = (k + 1) % n
            bm.faces.new((v0[k], v0[nk], v1[nk], v1[k]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        self._add_bm(bm, mat, bevel=0.0)

    # ---- Reusable Tactical Components ----
    def grip(self, cx=0.0, top_z=-4.2, bot_z=-13.8, w=3.0, mat=RG, guard_mat=PL):
        """Ergonomic swept pistol grip seated strictly inside SK_Glove_R clearance."""
        self.poly_extrude([
            (cx - 1.9, top_z), (cx + 1.8, top_z),
            (cx + 0.4, top_z - 3.6), (cx + 0.1, bot_z + 0.8),
            (cx - 1.3, bot_z), (cx - 3.8, bot_z + 0.5),
            (cx - 3.2, top_z - 4.5), (cx - 2.3, top_z - 1.6)
        ], -w * 0.46, w * 0.46, mat, bevel=0.30)
        # Subtle finger groove ribs along front strap
        for k in range(3):
            t = 0.28 + k * 0.20
            self.box(cx + 0.7 - t * 1.4, 0, top_z + (bot_z - top_z) * t, 0.55, w * 0.84, 0.65, BS, bevel=0.08, ry=-0.18)
        # Sleek open trigger guard + curved brass trigger blade
        self.box(cx + 3.6, 0, top_z - 3.3, 4.9, 0.92, 0.44, guard_mat, bevel=0.08)
        self.box(cx + 5.8, 0, top_z - 1.65, 0.52, 0.92, 3.5, guard_mat, bevel=0.08, ry=0.14)
        self.box(cx + 2.8, 0, top_z - 1.45, 0.36, 0.36, 2.0, BC, bevel=0.05, ry=0.38)
        # Contoured alloy magazine baseplate / pommel
        self.box(cx - 1.8, 0, bot_z - 0.18, 3.5, w * 0.96, 0.55, BA, bevel=0.10)

    def stock(self, x_back=-13.0, z_mid=-2.4, mat=PL, pad_mat=RG, skeletal=False):
        if skeletal:
            for dz in (1.4, -2.0):
                self.box(x_back * 0.55, 0, z_mid + dz, abs(x_back) - 2.0, 1.75, 1.15, BA, bevel=0.14)
            self.box(x_back + 0.8, 0, z_mid - 0.6, 1.6, 3.2, 6.8, pad_mat, bevel=0.24)
        else:
            self.poly_extrude([
                (-2.5, z_mid + 2.6), (x_back + 1.0, z_mid + 2.1),
                (x_back, z_mid - 4.4), (x_back + 2.8, z_mid - 4.4),
                (-3.0, z_mid - 1.5)
            ], -1.85, 1.85, mat, bevel=0.22)
            self.box(x_back + 0.5, 0, z_mid - 1.1, 1.2, 3.9, 6.8, pad_mat, bevel=0.22)

    def rail(self, x0, x1, z_top, width=2.2, mat=BA):
        self.box((x0 + x1) * 0.5, 0, z_top + 0.28, x1 - x0, width, 0.52, mat, bevel=0.07)
        n = max(3, int((x1 - x0) / 1.45))
        step = (x1 - x0) / n
        for k in range(n):
            self.box(x0 + (k + 0.5) * step, 0, z_top + 0.58, step * 0.54, width * 1.04, 0.30, BS, bevel=0.04)

    def scope(self, cx, cz, length=20.0, r=2.0, body_mat=BS):
        # Twin rings + main tube + flared ocular/objective bells + tinted lenses
        self.pair_box(cx - length * 0.22, 0.0, cz - r * 0.95, 1.5, 2.5, 2.0, BA, bevel=0.10)
        self.pair_box(cx + length * 0.22, 0.0, cz - r * 0.95, 1.5, 2.5, 2.0, BA, bevel=0.10)
        self.cyl(cx, 0, cz, length * 0.62, r * 0.72, r * 0.72, body_mat, segs=18)
        self.cyl(cx - length * 0.36, 0, cz, length * 0.24, r * 0.92, r * 0.74, PL, segs=18)
        self.cyl(cx + length * 0.36, 0, cz, length * 0.28, r * 0.76, r * 1.08, body_mat, segs=20)
        self.cyl(cx - length * 0.46, 0, cz, 0.45, r * 0.76, r * 0.76, OG, segs=18)
        self.cyl(cx + length * 0.48, 0, cz, 0.45, r * 0.94, r * 0.94, OG, segs=18)
        # Elevation / windage brass turrets
        self.cyl(cx, 0, cz + r * 0.95, 1.0, 0.65, 0.62, BC, segs=12, axis='Z')
        self.cyl(cx, r * 0.95, cz, 1.0, 0.62, 0.62, BC, segs=12, axis='Y')

    def rivets(self, xs, y_off, z, r=0.26, mat=BC):
        for x in xs:
            for s in (-1.0, 1.0):
                self.cyl(x, s * y_off, z, 0.38, r, r * 0.85, mat, segs=8, axis='Y', bevel=0.02)

    def hazard_band(self, cx, cz, width, height, depth, stripes=4):
        step = width / stripes
        for k in range(stripes):
            self.box(cx - width * 0.5 + (k + 0.5) * step, 0, cz, step * 0.96, depth, height,
                     HY if k % 2 == 0 else PL, bevel=0.04)

    def cooling_rings(self, x0, x1, count, cy, cz, r_outer, r_gap=0.0, mat=BA):
        for k in range(count):
            t = k / max(1, count - 1)
            self.cyl(x0 + (x1 - x0) * t, cy, cz, 0.72, r_outer, r_outer, mat, segs=18, bevel=0.05)


# ---------------------------------------------------------------------------
# 25 Original Multi-Material PBR Weapon Designs
# (Aligned to ModArena's manifest bounds_cm and Muzzle() coordinates!)
# ---------------------------------------------------------------------------

def build_prism(b):
    """Q3A-inspired Railgun (SM_Prism): sculpted chamfered teal-olive chassis, twin split
    accelerator rails, glowing helical cyan core, seated optic & capacitor tank."""
    b.grip(0.0, -4.4, -14.8, 3.0, RG, PL)
    b.stock(-12.6, -2.5, BS, RG, skeletal=True)
    # Sculpted chamfered main receiver profile (no flat box look!)
    b.poly_extrude([
        (-6.2, -4.6), (-4.0, 2.2), (14.5, 2.8), (17.2, 1.1),
        (17.2, -5.6), (14.0, -6.4), (-5.0, -6.0)
    ], -2.8, 2.8, HO, bevel=0.34)
    b.box(4.5, 0, -5.7, 17.5, 4.8, 2.0, PL, bevel=0.22)
    b.box(5.0, 0, 2.2, 18.0, 4.4, 2.0, BS, bevel=0.22)
    # Exposed glowing plasma capacitor cell seated snugly into top armor cradle
    b.cyl(5.8, 0, 3.1, 10.6, 1.82, 1.82, IO, segs=18)
    b.pair_box(5.8, 2.05, 3.1, 8.8, 0.34, 1.9, OG, bevel=0.05)
    b.cyl(0.2, 0, 3.1, 1.35, 2.22, 2.22, BC, segs=16)
    b.cyl(11.4, 0, 3.1, 1.35, 2.22, 2.22, BC, segs=16)
    # Angled side cooling louver vents + signal stripe plates + bolts
    for k in range(5):
        b.pair_box(0.5 + k * 2.1, 2.95, -1.6, 0.90, 0.32, 3.2, BS, bevel=0.05, ry=-0.18)
    b.pair_box(11.2, 2.92, -2.2, 6.0, 0.28, 1.5, SG, bevel=0.05)
    b.rivets([-3.0, 1.5, 9.0, 14.5], 2.88, -4.4, 0.26, BC)
    # Heavy bolted collar joining receiver to accelerator rails
    b.box(17.5, 0, -2.42, 3.4, 6.0, 6.8, BS, bevel=0.22)
    b.box(18.2, 0, -2.42, 1.6, 6.4, 7.2, BA, bevel=0.14)
    # Twin external copper conduits connecting capacitor to accelerator rails
    for s in (-1.0, 1.0):
        b.rod_between((10.5, s * 2.95, -4.8), (22.0, s * 2.6, -3.6), 0.50, BC, 10)
        b.rod_between((1.5, s * 2.75, -4.8), (10.5, s * 2.95, -4.8), 0.50, PL, 10)
    # Split twin magnetic accelerator rails (upper + lower) framing open glowing plasma core
    b.box(38.5, 0, -0.35, 44.5, 3.7, 1.65, BS, bevel=0.18)
    b.box(38.5, 0, -4.45, 43.5, 3.7, 1.65, BS, bevel=0.18)
    b.box(36.0, 0, 0.72, 36.0, 2.2, 0.80, BA, bevel=0.10)
    b.box(36.0, 0, -5.50, 34.0, 2.2, 0.80, BA, bevel=0.10)
    # Open central helical plasma rail core + glowing inner rod
    b.cyl(38.5, 0, -2.42, 44.5, 0.58, 0.58, IO, segs=12)
    b.helix(18.5, 57.5, 0, -2.42, 1.44, 0.22, 9, mat=IO, steps=72, segs=8)
    # Precision copper & alloy stator clamps along the accelerator spine
    for x in (21.5, 28.5, 35.5, 42.5, 49.5, 56.5):
        b.pair_box(x, 2.02, -2.42, 1.40, 0.72, 5.5, BA if x in (28.5, 42.5) else BC, bevel=0.08)
    # Forward machined muzzle shroud + deep hollow bore at (62.35, 0, -2.42)
    b.tube_hollow(60.2, 0, -2.42, 4.4, 2.25, 1.18, BS, segs=20)
    b.cyl(58.3, 0, -2.42, 1.3, 2.62, 2.62, BA, segs=20)
    b.cyl(61.9, 0, -2.42, 0.65, 1.65, 1.95, BC, segs=20)
    # Properly SEATED top rail & compact open holographic sight directly on receiver collar
    b.rail(12.2, 26.8, 0.96, 2.0, BA)
    b.box(19.5, 0, 2.55, 6.2, 2.8, 2.4, BS, bevel=0.16)
    b.box(19.5, 0, 1.35, 4.8, 2.4, 0.9, BA, bevel=0.08)
    b.cyl(22.7, 0, 2.55, 0.4, 0.95, 0.95, OG, segs=14)
    b.cyl(16.3, 0, 2.55, 0.4, 0.95, 0.95, OG, segs=14)


def build_lance(b):
    """Instagib Railgun (SM_Lance): razor-sleek cobalt/titanium hyper-accelerator with exposed twin rails."""
    b.grip(0.0, -4.4, -15.2, 3.0, RG, PL)
    b.stock(-13.2, -1.6, BA, RG, skeletal=True)
    b.box(4.5, 0, -1.3, 23.0, 4.8, 6.4, BS, bevel=0.26, segs=2)
    b.pair_box(5.0, 2.55, -1.3, 18.0, 0.48, 2.6, BA, bevel=0.08)
    b.pair_box(6.0, 2.75, -1.3, 12.0, 0.25, 0.95, SG, bevel=0.04)
    # Twin side-mounted long capacitor cylinders
    for s in (-1.0, 1.0):
        b.cyl(8.0, s * 3.1, -1.5, 15.0, 1.05, 1.05, BA, segs=14)
        b.cyl(8.0, s * 3.1, -1.5, 10.0, 1.15, 1.15, IO, segs=14)
        b.cyl(1.0, s * 3.1, -1.5, 1.2, 1.32, 1.32, BC, segs=14)
        b.cyl(15.0, s * 3.1, -1.5, 1.2, 1.32, 1.32, BC, segs=14)
    # Ultra-long split left/right twin electromagnetic lance rails
    for s in (-1.0, 1.0):
        b.box(40.0, s * 1.9, -1.31, 49.0, 1.25, 3.1, BA, bevel=0.14)
        b.box(38.0, s * 2.45, -1.31, 42.0, 0.48, 1.1, SG, bevel=0.06)
    b.cyl(39.0, 0, -1.31, 50.0, 0.56, 0.56, IO, segs=14)
    for x in (20.0, 28.0, 36.0, 44.0, 52.0, 60.0):
        b.box(x, 0, 0.55, 1.4, 4.9, 0.75, BS, bevel=0.08)
        b.box(x, 0, -3.15, 1.4, 4.9, 0.75, BS, bevel=0.08)
    b.tube_hollow(63.2, 0, -1.31, 3.8, 1.85, 0.95, BS, segs=16)
    b.rail(-2.0, 20.0, 1.9, 2.0, BA)
    b.scope(6.5, 4.8, 16.0, 1.65, BS)


def build_bloom(b):
    """UT99-inspired Flak Cannon (SM_Bloom): massive brutalist industrial yellow/gunmetal twin-jaw loader,
    open glowing molten shrapnel chamber, chunky hydraulic pistons, deeply bored mortar muzzle, bolted carry bridge."""
    b.grip(0.0, -4.0, -11.4, 3.3, RG, PL)
    b.stock(-12.2, -1.6, HO, RG, skeletal=False)
    # Sculpted chamfered industrial yellow breech body
    b.poly_extrude([
        (-5.2, -3.8), (-3.8, 3.6), (14.5, 4.0), (16.2, 2.2),
        (16.2, -4.8), (-4.0, -4.8)
    ], -5.9, 5.9, HY, bevel=0.38)
    b.box(5.5, 0, -4.8, 20.5, 10.6, 2.4, BS, bevel=0.22)
    b.box(4.2, 0, 4.3, 16.5, 9.6, 1.8, HO, bevel=0.24)
    b.hazard_band(11.6, -0.2, 7.4, 7.4, 12.25, stripes=5)
    # Glowing molten shrapnel chamber visible between the twin steel jaws
    b.cyl(21.5, 0, 0.05, 8.8, 3.8, 3.8, IO, segs=18)
    b.cooling_rings(17.8, 25.2, 3, 0, 0.05, 4.45, mat=BC)
    # Wide twin hydraulic side pistons driving the cannon jaws
    for s in (-1.0, 1.0):
        b.cyl(10.5, s * 6.5, -2.6, 18.0, 1.25, 1.25, BA, segs=14)
        b.cyl(23.5, s * 6.5, -2.6, 11.0, 0.74, 0.74, BC, segs=12)
        b.box(29.5, s * 6.3, -2.6, 3.2, 2.5, 2.9, BS, bevel=0.14)
        b.box(24.0, s * 5.3, 0.2, 19.5, 1.9, 5.4, BS, bevel=0.24)
        b.box(34.5, s * 4.8, 0.2, 10.0, 2.2, 4.6, HY, bevel=0.20)
        # Solid structural side struts bolting the top carry bridge DOWN into the steel jaws!
        b.box(17.0, s * 4.6, 3.4, 2.4, 1.4, 4.0, BS, bevel=0.10, ry=-0.16)
        b.box(27.5, s * 4.6, 3.4, 2.4, 1.4, 4.0, BS, bevel=0.10, ry=0.16)
    # Bolted top industrial bridge & twin glowing pressure bars
    b.box(22.2, 0, 5.1, 14.5, 8.8, 1.45, BS, bevel=0.18)
    b.pair_box(22.2, 2.1, 5.95, 9.2, 0.92, 0.75, IO, bevel=0.06)
    b.pair_box(5.0, 6.08, 1.8, 11.5, 0.36, 1.6, SG, bevel=0.05)
    b.rivets([0.5, 5.5, 11.5, 19.5, 27.5], 6.08, 2.8, 0.32, BC)
    # Massive DEEP hollow flared industrial flak mortar bore at (43.0, 0, 0.07)
    b.tube_hollow(37.5, 0, 0.07, 11.0, 5.25, 3.45, BS, segs=22)
    b.tube_hollow(42.2, 0, 0.07, 2.2, 5.65, 3.55, BC, segs=22)
    b.cyl(33.2, 0, 0.07, 1.8, 5.75, 5.55, BA, segs=22)
    b.cyl(32.0, 0, 0.07, 0.9, 3.4, 3.4, PL, segs=18)  # dark recessed inner breech backing
    # Chunky upper/lower recoil jaws framing the bore
    b.box(35.8, 0, 5.25, 10.6, 6.6, 1.65, HO, bevel=0.20)
    b.box(35.5, 0, -4.95, 11.8, 7.0, 1.65, BS, bevel=0.20)


def build_wisp(b):
    """UT99 Eightball Rocket Launcher (SM_Wisp): iconic 6-barrel revolving steel cluster + orange hazard collar."""
    b.grip(0.0, -4.2, -12.4, 3.4, RG, PL)
    b.stock(-12.2, -1.6, PL, RG)
    b.box(4.5, 0, -0.5, 22.0, 11.0, 8.8, HO, bevel=0.34, segs=2)
    b.box(6.0, 0, 5.2, 16.0, 7.6, 3.0, BS, bevel=0.22)
    b.hazard_band(15.0, -0.5, 4.5, 8.2, 12.2, stripes=4)
    # 6 revolving rocket barrels seated solidly into brass rear collar
    b.cyl(17.8, 0, -0.59, 4.4, 6.45, 6.45, BS, segs=24)
    b.cyl(19.6, 0, -0.59, 1.6, 6.65, 6.65, BC, segs=24)
    for k in range(6):
        a = tau * k / 6.0
        ry, rz = cos(a) * 4.2, sin(a) * 4.2 - 0.59
        b.tube_hollow(30.0, ry, rz, 22.0, 1.92, 1.22, BS, segs=14)
        b.cyl(21.2, ry, rz, 1.4, 2.08, 2.08, BC, segs=14)
        b.cyl(39.8, ry, rz, 1.3, 2.05, 2.05, HY if k % 2 == 0 else BA, segs=14)
    b.cyl(28.5, 0, -0.59, 19.0, 2.4, 2.4, BA, segs=16)
    b.cyl(39.2, 0, -0.59, 2.4, 6.6, 6.6, BS, segs=24)
    b.box(29.0, 0, -6.2, 16.0, 7.8, 1.8, PL, bevel=0.18)
    # Side rocket ammo-feed hopper + glowing status strip
    b.pair_box(7.0, 6.3, -1.2, 11.0, 2.2, 6.4, BS, bevel=0.18)
    b.pair_box(7.0, 7.5, -1.2, 6.8, 0.35, 1.4, IO, bevel=0.06)
    b.pair_box(4.0, 5.6, 2.2, 9.0, 0.42, 1.5, SG, bevel=0.05)


def build_nexus(b):
    """UT99 Shock Rifle (SM_Nexus): sleek angular industrial chassis with exposed glowing violet core chamber."""
    b.grip(0.0, -4.4, -12.6, 3.1, RG, PL)
    b.stock(-12.8, -1.0, PL, RG)
    b.box(6.0, 0, -0.4, 26.0, 5.8, 6.8, HO, bevel=0.28, segs=2)
    b.box(4.0, 0, 3.6, 14.0, 4.6, 2.0, BS, bevel=0.16)
    # Glowing Shock Core chamber framed by brass/alloy cage
    b.cyl(22.0, 0, -0.24, 14.0, 2.6, 2.6, IO, segs=18)
    b.pair_box(22.0, 2.8, -0.24, 13.0, 0.75, 1.1, BA, bevel=0.08)
    b.box(22.0, 0, 2.55, 15.0, 3.6, 1.25, BS, bevel=0.12)
    b.box(22.0, 0, -3.05, 15.0, 3.6, 1.25, BS, bevel=0.12)
    b.cooling_rings(16.5, 27.5, 4, 0, -0.24, 3.25, mat=BC)
    # Long tapered harmonic projector barrel
    b.tube_hollow(40.0, 0, -0.24, 21.0, 2.15, 1.12, BS, segs=18)
    b.box(38.0, 0, 1.8, 17.0, 2.4, 1.1, BA, bevel=0.10)
    b.box(45.5, 0, -0.24, 8.5, 4.4, 2.2, SG, bevel=0.14)
    b.cyl(49.2, 0, -0.24, 2.2, 2.45, 2.75, BA, segs=18)
    b.rail(-2.0, 18.0, 4.5, 2.0, BA)
    b.cyl(10.0, 0, 6.2, 4.6, 1.25, 1.25, OG, segs=14)


def build_vault(b):
    """UT99 GES Bio-Rifle (SM_Vault): green hazard sludge drum, translucent glass vat, brass pipes, stubby nozzle."""
    b.grip(0.0, -4.4, -11.5, 3.2, RG, PL)
    b.stock(-12.5, -1.8, HO, RG)
    b.box(6.0, 0, -1.4, 22.0, 7.6, 7.6, OD, bevel=0.32, segs=2)
    b.hazard_band(15.5, -1.4, 4.4, 7.0, 8.2, stripes=4)
    # Translucent toxic green bio-sludge vat on top-side
    b.cyl(9.5, 0, 3.1, 14.5, 3.2, 3.2, IO, segs=18)
    b.pair_box(9.5, 3.4, 3.1, 12.0, 0.55, 2.6, OG, bevel=0.06)
    b.cyl(2.0, 0, 3.1, 1.8, 3.55, 3.55, BS, segs=18)
    b.cyl(17.0, 0, 3.1, 1.8, 3.55, 3.55, BS, segs=18)
    # Side twin cylindrical canister pods + copper pressure hoses
    for s in (-1.0, 1.0):
        b.cyl(13.0, s * 4.8, -1.8, 12.0, 1.85, 1.85, HY if s > 0 else HO, segs=14)
        b.cyl(13.0, s * 4.8, -1.8, 5.2, 1.98, 1.98, IO, segs=14)
        b.rod_between((6.0, s * 4.8, 2.2), (18.0, s * 4.8, -1.4), 0.48, BC, 10)
    # Heavy short ribbed projector barrel + glowing bio muzzle
    b.box(27.0, 0, -1.62, 18.0, 5.8, 5.4, BS, bevel=0.22)
    b.cooling_rings(21.0, 34.0, 5, 0, -1.62, 3.35, mat=BA)
    b.tube_hollow(37.5, 0, -1.62, 6.0, 3.05, 1.95, BS, segs=18)
    b.cyl(39.6, 0, -1.62, 1.4, 2.35, 2.35, IO, segs=16)
    b.pair_box(5.5, 3.95, -1.4, 11.0, 0.32, 1.6, SG, bevel=0.05)


def build_loop(b):
    """UT99 Ripper (SM_Loop): brutal steel sawblade launcher with exposed spinning titanium blade in open front yoke."""
    b.grip(0.0, -4.4, -11.4, 3.2, RG, PL)
    b.stock(-12.6, -1.2, BS, RG)
    b.box(5.0, 0, -0.4, 22.0, 7.6, 7.2, HO, bevel=0.28, segs=2)
    b.box(3.5, 0, 4.1, 14.0, 5.4, 2.1, BS, bevel=0.16)
    # Drum hopper feeding blades
    b.cyl(14.5, 0, -3.5, 7.5, 4.8, 4.8, PL, segs=18, axis='Z')
    b.cyl(14.5, 0, -3.5, 3.2, 5.1, 5.1, BC, segs=18, axis='Z')
    # Exposed spinning titanium sawblade jutting horizontally through the front yoke!
    b.sawblade(31.5, 0, -0.28, 6.9, 0.72, teeth=18, mat=BA)
    b.cyl(31.5, 0, -0.28, 1.6, 2.1, 2.1, BC, segs=14, axis='Z')
    b.pair_box(27.0, 5.6, -0.28, 22.0, 1.85, 3.4, BS, bevel=0.18)
    b.pair_box(33.0, 6.5, -0.28, 12.0, 0.65, 1.2, HY, bevel=0.06)
    b.box(25.0, 0, 2.5, 20.0, 6.2, 1.5, BA, bevel=0.14)
    b.box(25.0, 0, -2.9, 20.0, 6.2, 1.5, BS, bevel=0.14)
    b.pair_box(41.5, 3.4, -0.28, 6.0, 1.4, 2.8, SG, bevel=0.10)
    b.cyl(43.2, 0, -0.28, 2.2, 1.2, 1.2, IO, segs=12)


def build_chorus(b):
    """UT99 Pulse Gun (SM_Chorus): high-tech emerald plasma rifle with cooling fins & forward emitter prongs."""
    b.grip(0.0, -4.4, -12.8, 3.1, RG, PL)
    b.stock(-12.5, -1.8, OD, RG)
    b.box(6.0, 0, -1.8, 23.0, 6.8, 7.6, OD, bevel=0.28, segs=2)
    b.box(10.0, 0, -6.2, 10.0, 4.6, 4.0, PL, bevel=0.18)
    # Glowing emerald plasma cell + protective brass ribs
    b.cyl(18.0, 0, -2.22, 12.0, 2.45, 2.45, IO, segs=18)
    b.cooling_rings(13.0, 23.0, 5, 0, -2.22, 3.05, mat=BA)
    # Ribbed heavy cowling + side stabilizer pods
    b.pair_box(16.0, 4.1, -2.22, 16.0, 1.6, 3.8, BS, bevel=0.14)
    b.pair_box(27.0, 3.2, -2.22, 16.0, 1.5, 3.0, SG, bevel=0.14)
    # Three-prong forward plasma emitter crown
    for k in range(3):
        a = tau * k / 3.0 + pi * 0.5
        b.box(39.0, cos(a) * 2.1, sin(a) * 2.1 - 2.22, 14.5, 0.95, 1.25, BA, bevel=0.08)
    b.tube_hollow(38.0, 0, -2.22, 17.0, 1.65, 0.95, BS, segs=16)
    b.box(4.0, 0, 3.8, 17.0, 3.4, 1.6, BS, bevel=0.14)
    b.cyl(12.5, 0, 3.8, 2.0, 1.1, 1.1, OG, segs=12)


def build_needle(b):
    """UT99 Sniper Rifle (SM_Needle): long heavy bull-barrel marksman rifle with ventilated shroud, bipod & scope."""
    b.grip(0.0, -4.4, -12.0, 3.0, RG, PL)
    b.stock(-12.6, -2.0, WD, RG)
    b.box(5.0, 0, -1.2, 22.0, 4.6, 5.8, BS, bevel=0.22, segs=2)
    b.box(16.0, 0, -5.8, 5.2, 3.1, 5.2, PL, bevel=0.14, ry=-0.12)
    # Ventilated brushed-steel barrel shroud + long free-float bull barrel
    b.box(26.0, 0, -1.02, 24.0, 4.8, 4.4, BA, bevel=0.20)
    for k in range(7):
        b.pair_box(16.5 + k * 3.1, 2.48, -1.02, 1.4, 0.35, 1.9, PL, bevel=0.04)
    b.tube_hollow(49.5, 0, -1.02, 26.0, 1.42, 0.72, BS, segs=18)
    b.cyl(60.5, 0, -1.02, 4.0, 1.92, 1.75, BS, segs=16)
    # Folded bipod legs underneath shroud
    for s in (-1.0, 1.0):
        b.cyl(35.0, s * 2.1, -3.7, 13.0, 0.55, 0.45, PL, segs=10)
    # High-magnification sniper scope + laser sight tube
    b.rail(-2.0, 22.0, 1.75, 2.1, BA)
    b.scope(8.0, 5.1, 24.0, 2.15, BS)
    b.cyl(26.0, 2.8, -0.3, 6.0, 0.55, 0.55, SG, segs=10)
    b.cyl(29.1, 2.8, -0.3, 0.4, 0.32, 0.32, IO, segs=8)


def build_duet(b):
    """UT99 Enforcer (SM_Duet): heavy chunky dual-tone tactical semi-auto sidearm with under-barrel light."""
    b.grip(0.0, -4.0, -17.2, 3.3, RG, PL)
    b.box(7.5, 0, 1.3, 30.0, 4.8, 5.1, BS, bevel=0.22, segs=2)
    b.box(7.0, 0, -2.0, 25.0, 4.1, 2.9, PL, bevel=0.16)
    b.pair_box(9.5, 2.45, 1.5, 16.5, 0.38, 1.4, BA, bevel=0.06)
    for k in range(6):
        b.pair_box(-2.5 + k * 1.1, 2.48, 1.5, 0.52, 0.28, 2.6, PL, bevel=0.04)
    b.tube_hollow(23.0, 0, 1.61, 4.2, 1.30, 0.72, BA, segs=16)
    # Under-barrel laser/light module
    b.box(15.5, 0, -4.1, 11.5, 3.2, 2.5, OD, bevel=0.14)
    b.cyl(21.4, 0, -4.1, 0.6, 0.90, 0.90, IO, segs=12)
    b.box(-4.2, 0, 4.4, 2.4, 2.9, 1.6, BA, bevel=0.08)
    b.box(19.8, 0, 4.4, 1.5, 0.88, 1.6, IO, bevel=0.06)
    b.box(1.5, 0, -11.5, 5.4, 3.0, 1.3, BA, bevel=0.10)
    b.pair_box(14.5, 2.48, 1.5, 4.6, 0.24, 0.80, SG, bevel=0.04)


def build_crown(b):
    """UT99 Redeemer (SM_Crown): massive shoulder-mounted tactical nuclear warhead launcher with exposed glowing core."""
    b.grip(0.0, -4.4, -13.2, 3.5, RG, PL)
    b.stock(-12.2, -1.0, BS, RG)
    b.box(10.0, 0, 0.0, 32.0, 10.6, 10.4, BS, bevel=0.38, segs=2)
    b.hazard_band(20.0, 0.0, 7.2, 10.8, 11.2, stripes=5)
    b.box(9.0, 0, 7.2, 22.0, 7.2, 3.2, HY, bevel=0.24)
    # Huge open nuclear warhead cage cradling glowing cyan-white core warhead
    b.cyl(35.0, 0, 0.16, 18.0, 4.6, 2.8, IO, segs=20)
    b.cyl(44.5, 0, 0.16, 6.2, 2.85, 0.95, BA, segs=18)
    for k in range(4):
        a = tau * k / 4.0 + pi * 0.25
        b.box(34.0, cos(a) * 5.0, sin(a) * 5.0 + 0.16, 18.0, 1.35, 1.35, BA, bevel=0.10)
    b.cyl(26.0, 0, 0.16, 3.0, 5.8, 5.8, BC, segs=20)
    b.tube_hollow(45.5, 0, 0.16, 4.8, 3.2, 1.6, BS, segs=18)
    # Top telemetry scope & radiator fins
    b.scope(8.0, 9.6, 16.0, 1.75, OG)
    b.pair_box(2.0, 5.6, -2.0, 14.0, 0.85, 5.4, SG, bevel=0.10)


def build_vortex(b):
    """Q3A-inspired Rocket Launcher (SM_Vortex): aggressive industrial red-crimson rear cowl,
    thick matte charcoal barrel shroud, recessed wide bore, zero ugly floating pink gauge!"""
    b.grip(0.0, -4.2, -13.6, 3.3, RG, PL)
    b.stock(-11.4, -0.5, SG, RG)
    # Bold crimson-red industrial rear breech (directly inspired by Q3A concept sheet!)
    b.box(3.5, 0, 0.2, 20.0, 10.6, 9.8, SG, bevel=0.35, segs=2)
    b.box(2.5, 0, -5.6, 14.0, 8.6, 4.8, SG, bevel=0.26)
    b.pair_box(2.5, 4.4, -5.6, 8.8, 0.45, 2.2, BA, bevel=0.06)
    # Chunky matte gunmetal/slate outer launch shroud with rib vents
    b.box(25.5, 0, -0.81, 31.0, 12.6, 11.4, BS, bevel=0.40, segs=2)
    for k in range(5):
        b.pair_box(15.0 + k * 4.8, 6.55, -0.81, 2.6, 0.65, 8.2, PL if k % 2 else BA, bevel=0.08)
    b.box(25.5, 0, 5.8, 22.0, 7.6, 2.2, HO, bevel=0.18)
    # Wide chamfered launch muzzle & recessed glowing chamber
    b.tube_hollow(37.5, 0, -0.81, 8.5, 4.8, 3.05, BA, segs=20)
    b.cyl(34.5, 0, -0.81, 3.0, 2.95, 2.95, IO, segs=18)
    b.hazard_band(35.0, -5.6, 8.0, 1.8, 12.8, stripes=4)
    # Side hydraulic lock rods
    for s in (-1.0, 1.0):
        b.rod_between((10.0, s * 6.8, -3.6), (34.0, s * 6.8, -3.6), 0.72, BC, 12)
        b.rivets([0.0, 7.0, 13.0, 32.0], 6.42, 3.6, 0.30, BC)


def build_tide(b):
    """Q3A-inspired Double-Barrel Shotgun (SM_Tide): dark walnut grip, wide side-by-side steel barrels,
    ventilated crimson heat shroud, aggressive heavy pump fore-end."""
    b.grip(0.0, -3.8, -9.8, 3.2, WD, PL)
    b.stock(-13.2, -1.2, WD, RG)
    b.box(5.0, 0, 1.2, 20.0, 5.6, 5.6, BS, bevel=0.26, segs=2)
    b.pair_box(5.0, 2.95, 1.2, 12.0, 0.35, 2.0, BA, bevel=0.06)
    # Twin side-by-side wide 10-gauge shotgun barrels at Y=+/-2.26
    for s in (-1.0, 1.0):
        b.tube_hollow(31.5, s * 1.48, 1.92, 33.0, 1.42, 0.92, BS, segs=18)
        b.cyl(46.2, s * 1.48, 1.92, 3.4, 1.56, 1.56, BA, segs=18)
    b.box(29.0, 0, -1.3, 18.0, 5.4, 3.4, SG, bevel=0.24)
    for k in range(6):
        b.box(22.0 + k * 2.7, 0, -2.95, 1.5, 5.6, 0.65, RG, bevel=0.05)
    b.box(28.0, 0, 3.65, 26.0, 3.2, 0.85, BA, bevel=0.08)
    b.cyl(46.5, 0, 4.1, 0.85, 0.42, 0.42, IO, segs=10)
    b.rivets([1.0, 8.0, 14.0], 2.92, 0.0, 0.25, BC)


def build_comet(b):
    """Q3A-inspired Grenade Launcher (SM_Comet): compact stubby drum-fed industrial launcher with amber warning stripes."""
    b.grip(0.0, -4.2, -12.6, 3.3, RG, PL)
    b.stock(-12.6, -1.2, PL, RG, skeletal=True)
    b.box(6.0, 0, -0.8, 22.0, 8.6, 8.0, BS, bevel=0.30, segs=2)
    b.hazard_band(15.5, 2.2, 7.0, 2.6, 9.2, stripes=4)
    # Chunky 6-chamber revolving grenade cylinder
    b.cyl(16.0, 0, -3.6, 11.5, 4.9, 4.9, SG, segs=18, axis='X')
    for k in range(6):
        a = tau * k / 6.0
        b.cyl(16.0, cos(a) * 3.3, sin(a) * 3.3 - 3.6, 11.9, 1.15, 1.15, BC, segs=10)
    # Short wide flared grenade tube
    b.tube_hollow(34.0, 0, -1.61, 19.0, 4.15, 2.85, BS, segs=20)
    b.cooling_rings(27.0, 40.0, 4, 0, -1.61, 4.55, mat=BA)
    b.box(24.0, 0, 4.1, 16.0, 4.2, 1.8, HO, bevel=0.14)
    b.cyl(30.0, 0, 5.8, 2.8, 0.85, 0.85, IO, segs=12)


def build_arc(b):
    """Q3A-inspired Lightning Gun (SM_Arc): chunky industrial frame, glowing twin plasma tank, brass arcs & nozzle."""
    b.grip(0.0, -4.4, -12.8, 3.2, RG, PL)
    b.stock(-12.6, -1.4, HO, RG)
    b.box(8.0, 0, -1.0, 26.0, 9.4, 8.2, HO, bevel=0.32, segs=2)
    # Large translucent glowing cyan tesla cell tank on top-rear
    b.cyl(8.5, 0, 4.2, 14.0, 3.1, 3.1, IO, segs=18)
    b.pair_box(8.5, 3.3, 4.2, 11.5, 0.45, 2.8, OG, bevel=0.06)
    b.cooling_rings(2.5, 14.5, 4, 0, 4.2, 3.55, mat=BC)
    # Heavy side arc capacitor pods + copper conduit tubes
    for s in (-1.0, 1.0):
        b.box(22.0, s * 5.8, -1.41, 18.0, 3.2, 5.6, BS, bevel=0.22)
        b.rod_between((12.0, s * 6.0, -3.5), (36.0, s * 5.2, -2.0), 0.65, BC, 10)
        b.box(39.0, s * 3.8, -1.41, 22.0, 1.6, 2.6, BA, bevel=0.12)
    b.cyl(39.0, 0, -1.41, 28.0, 1.15, 1.15, IO, segs=14)
    b.helix(28.0, 50.0, 0, -1.41, 2.15, 0.25, 6, mat=IO, steps=48, segs=8)
    b.tube_hollow(52.0, 0, -1.41, 5.0, 2.9, 1.75, BS, segs=18)
    b.pair_box(8.0, 4.85, -1.0, 14.0, 0.36, 1.6, SG, bevel=0.05)


def build_eclipse(b):
    """Q3A-inspired Plasma Gun (SM_Eclipse): olive/slate industrial housing with glowing cyan drum & ribs."""
    b.grip(0.0, -4.4, -12.6, 3.2, RG, PL)
    b.stock(-12.2, -1.6, BS, RG, skeletal=True)
    b.box(9.0, 0, -0.4, 28.0, 11.2, 8.6, HO, bevel=0.34, segs=2)
    b.box(9.0, 0, 5.2, 18.0, 8.4, 2.8, BS, bevel=0.20)
    # Huge side glowing plasma cylinder pods
    for s in (-1.0, 1.0):
        b.cyl(16.0, s * 6.5, -0.14, 18.0, 2.8, 2.8, IO, segs=18)
        b.cooling_rings(9.0, 23.0, 4, s * 6.5, -0.14, 3.25, mat=BS)
        b.box(29.0, s * 5.0, -0.14, 16.0, 2.6, 5.2, SG, bevel=0.18)
    b.tube_hollow(38.0, 0, -0.14, 16.0, 3.45, 2.15, BS, segs=20)
    b.cyl(44.2, 0, -0.14, 3.0, 3.85, 3.65, BA, segs=20)
    b.hazard_band(20.0, -5.2, 10.0, 1.8, 12.2, stripes=5)


def build_nova(b):
    """Q3A-inspired BFG 10K (SM_Nova): colossal heavy industrial cannon with giant glowing cyan cooling core."""
    b.grip(0.0, -4.4, -14.2, 3.4, RG, PL)
    b.stock(-12.6, -1.2, BS, RG)
    b.box(10.0, 0, -0.2, 32.0, 13.8, 11.2, BS, bevel=0.40, segs=2)
    b.pair_box(12.0, 7.2, -0.2, 24.0, 1.2, 7.2, HO, bevel=0.20)
    # Iconic giant glowing cyan core tank recessed into top & sides
    b.cyl(18.0, 0, 5.4, 20.0, 4.2, 4.2, IO, segs=20)
    b.cooling_rings(10.0, 26.0, 5, 0, 5.4, 4.85, mat=BA)
    b.box(36.0, 0, -1.04, 26.0, 10.4, 8.8, HO, bevel=0.34, segs=2)
    b.tube_hollow(50.5, 0, -1.04, 12.0, 4.6, 2.85, BS, segs=20)
    b.cyl(47.0, 0, -1.04, 3.0, 5.15, 5.15, BC, segs=20)
    for s in (-1.0, 1.0):
        b.rod_between((14.0, s * 7.6, -3.5), (44.0, s * 5.8, -2.5), 0.92, BC, 12)
        b.box(22.0, s * 7.6, 2.8, 10.0, 1.1, 2.4, IO, bevel=0.08)
    b.pair_box(36.0, 5.35, -1.04, 14.0, 0.42, 2.1, SG, bevel=0.06)


def build_pulse(b):
    """Q3A-inspired Machinegun (SM_Pulse): tan/olive angled receiver, long matte fluted barrel, front iron post."""
    b.grip(0.0, -4.4, -15.6, 3.1, RG, PL)
    b.stock(-14.2, -1.8, PL, RG)
    b.box(7.0, 0, -1.6, 24.0, 5.0, 6.6, HO, bevel=0.26, segs=2)
    b.box(16.0, 0, -8.5, 5.6, 3.3, 8.0, PL, bevel=0.16, ry=-0.16)
    b.pair_box(6.0, 2.65, -1.6, 15.0, 0.35, 2.2, SG, bevel=0.06)
    # Long heavy fluted barrel shroud + muzzle brake
    b.box(28.0, 0, -1.86, 22.0, 4.8, 4.8, BS, bevel=0.20)
    for k in range(6):
        b.pair_box(20.0 + k * 3.1, 2.48, -1.86, 1.4, 0.35, 2.2, BA, bevel=0.04)
    b.tube_hollow(43.5, 0, -1.86, 10.5, 1.85, 0.98, BS, segs=18)
    b.cyl(47.8, 0, -1.86, 2.4, 2.15, 2.15, BA, segs=16)
    b.rail(-1.0, 18.0, 1.85, 2.1, BA)
    b.box(44.0, 0, 1.0, 1.4, 1.8, 3.4, BS, bevel=0.08)
    b.cyl(44.0, 0, 2.6, 0.8, 0.38, 0.38, IO, segs=8)


def build_flux(b):
    """Q3A-inspired Gauntlet (SM_Flux): heavy armored wrist-mounted rotary electric saw-claw."""
    b.grip(0.0, -4.2, -11.4, 3.3, RG, PL)
    b.box(4.0, 0, -2.5, 22.0, 8.4, 7.6, BS, bevel=0.30, segs=2)
    b.pair_box(5.0, 4.4, -2.5, 14.0, 0.65, 3.8, SG, bevel=0.10)
    # Exposed spinning electric sawblade disc mounted vertically at front!
    b.sawblade(21.5, 0, -3.84, 6.4, 1.05, teeth=16, mat=BA)
    b.cyl(21.5, 0, -3.84, 2.4, 2.2, 2.2, IO, segs=16, axis='Y')
    b.pair_box(16.0, 2.8, -3.84, 18.0, 1.2, 2.8, BC, bevel=0.10)
    b.box(10.0, 0, 2.4, 14.0, 5.2, 2.2, HO, bevel=0.16)
    b.cyl(10.0, 0, 3.8, 10.0, 0.95, 0.95, IO, segs=12)


# ---- Squad Fortress (TFC / Q3F) 6 Classic Multi-Material Weapons ----

def build_swift(b):
    """TFC/Q3F Scout Nailgun (SM_Swift): compact perforated steel twin-barrel nailgun with yellow ammo canister."""
    b.grip(0.0, -4.2, -11.2, 3.0, RG, PL)
    b.stock(-11.2, -0.2, PL, RG, skeletal=True)
    b.box(7.0, 0, 0.8, 22.0, 4.6, 5.8, BS, bevel=0.24, segs=2)
    # Side-mounted yellow industrial nail drum
    b.cyl(14.5, 3.1, 0.8, 4.6, 3.4, 3.4, HY, segs=16, axis='Y')
    b.cyl(14.5, 5.4, 0.8, 0.8, 1.8, 1.8, BC, segs=12, axis='Y')
    # Perforated shroud framing twin horizontal nail barrels
    b.box(27.0, 0, 0.87, 22.0, 4.4, 4.4, HO, bevel=0.18)
    for k in range(5):
        b.pair_box(18.5 + k * 3.6, 2.3, 0.87, 1.8, 0.35, 1.8, PL, bevel=0.04)
    for s in (-1.0, 1.0):
        b.tube_hollow(40.5, s * 1.15, 0.87, 9.0, 0.95, 0.55, BA, segs=14)
    b.rail(0.0, 18.0, 3.9, 1.9, BA)
    b.cyl(16.0, 0, 5.2, 3.0, 0.9, 0.9, IO, segs=10)
    b.pair_box(5.5, 2.42, 0.8, 10.5, 0.28, 1.4, SG, bevel=0.04)


def build_bastion(b):
    """TFC/Q3F Demoman Grenade/Pipebomb Launcher (SM_Bastion): iconic orange-steel 6-chamber revolving drum launcher."""
    b.grip(0.0, -4.2, -12.8, 3.3, RG, PL)
    b.stock(-12.2, -1.0, WD, RG)
    b.box(6.0, 0, -0.4, 24.0, 6.2, 7.6, BS, bevel=0.26, segs=2)
    # Large iconic 6-round revolving cylinder drum
    b.cyl(16.5, 0, -2.5, 12.0, 4.8, 4.8, SG, segs=18)
    for k in range(6):
        a = tau * k / 6.0
        b.cyl(16.5, cos(a) * 3.2, sin(a) * 3.2 - 2.5, 12.4, 1.05, 1.05, BC, segs=10)
    b.tube_hollow(38.0, 0, -0.38, 36.0, 3.15, 2.15, BS, segs=20)
    b.cooling_rings(24.0, 52.0, 6, 0, -0.38, 3.55, mat=BA)
    b.box(10.0, 0, 5.0, 14.0, 3.8, 2.0, HY, bevel=0.14)
    b.cyl(55.5, 0, -0.38, 2.0, 3.45, 3.45, BC, segs=18)
    b.cyl(14.0, 0, 6.4, 2.2, 0.65, 0.65, IO, segs=10)


def build_mender(b):
    """TFC/Q3F Medic Super-Nailgun (SM_Mender): crimson-white med-tech frame, glowing green vial & twin barrels."""
    b.grip(0.0, -4.2, -11.0, 3.1, RG, PL)
    b.stock(-12.0, -0.2, PL, RG)
    b.box(6.0, 0, 0.9, 23.0, 4.6, 5.8, SG, bevel=0.24, segs=2)
    # Iconic glowing green medical fluid tank on top
    b.cyl(12.0, 0, 4.8, 13.0, 1.85, 1.85, IO, segs=16)
    b.cyl(5.5, 0, 4.8, 1.4, 2.2, 2.2, BA, segs=16)
    b.cyl(18.5, 0, 4.8, 1.4, 2.2, 2.2, BA, segs=16)
    b.pair_box(12.0, 2.05, 4.8, 9.5, 0.25, 1.5, OG, bevel=0.04)
    # Forward twin heavy ribbed barrels
    b.box(26.0, 0, 1.15, 22.0, 4.5, 4.5, BA, bevel=0.18)
    for s in (-1.0, 1.0):
        b.tube_hollow(39.0, s * 1.15, 1.15, 8.0, 1.1, 0.62, BS, segs=14)
    b.box(16.0, 0, -5.8, 5.4, 3.2, 6.8, PL, bevel=0.14, ry=-0.12)


def build_anchor(b):
    """TFC/Q3F Soldier RPG Rocket Launcher (SM_Anchor): classic olive-drab tube launcher with flared blast cone & sight."""
    b.grip(0.0, -4.4, -11.2, 3.3, RG, PL)
    b.stock(-12.2, 0.14, OD, RG)
    # Classic full-length olive drab military steel launch tube
    b.tube_hollow(16.5, 0, 0.14, 58.0, 4.6, 3.15, OD, segs=22)
    b.cooling_rings(-10.0, 42.0, 6, 0, 0.14, 5.05, mat=BS)
    b.cyl(-11.5, 0, 0.14, 3.4, 5.6, 4.7, BS, segs=22)  # rear exhaust bell
    b.cyl(44.2, 0, 0.14, 2.8, 4.85, 5.35, BC, segs=22)  # flared front collar
    b.hazard_band(34.0, 0.14, 6.2, 3.2, 10.6, stripes=4)
    # Side optic rangefinder pod
    b.box(12.0, -5.2, 1.4, 14.0, 2.2, 3.6, BS, bevel=0.14)
    b.cyl(19.2, -5.2, 1.4, 0.5, 1.2, 1.2, OG, segs=14)
    b.cyl(12.0, -5.2, 3.5, 1.2, 0.65, 0.65, IO, segs=10)
    b.pair_box(6.0, 4.85, 0.14, 12.0, 0.38, 1.5, SG, bevel=0.05)


def build_kite(b):
    """TFC/Q3F Sniper Rifle (SM_Kite): sleek bolt-action long rifle with hardwood stock, heavy scope & bipod."""
    b.grip(0.0, -4.2, -13.5, 3.0, WD, PL)
    b.stock(-10.8, -1.8, WD, RG)
    b.box(4.0, 0, 2.5, 20.0, 4.6, 5.4, BS, bevel=0.22, segs=2)
    b.box(15.0, 0, -4.2, 5.0, 2.8, 6.4, PL, bevel=0.12)
    b.tube_hollow(24.0, 0, 3.76, 22.0, 1.65, 0.85, BS, segs=18)
    b.box(16.0, 0, 1.6, 16.0, 4.4, 3.2, WD, bevel=0.18)
    b.cyl(33.5, 0, 3.76, 3.2, 2.15, 2.05, BA, segs=16)
    b.rail(-3.0, 16.0, 5.4, 2.0, BA)
    b.scope(6.5, 9.2, 20.0, 2.25, BS)
    b.cyl(6.5, 0, 9.2, 0.55, 1.72, 1.72, IO, segs=14)
    # Folded bipod legs
    for s in (-1.0, 1.0):
        b.cyl(21.0, s * 2.2, -0.5, 10.0, 0.48, 0.42, BS, segs=10)
    b.pair_box(4.0, 2.42, 2.5, 9.5, 0.26, 1.1, SG, bevel=0.04)


def build_weaver(b):
    """TFC/Q3F Engineer Railgun/Wrench-Carbine (SM_Weaver): industrial brass-and-steel rotary arc emitter."""
    b.grip(0.0, -4.2, -10.0, 3.1, RG, PL)
    b.stock(-12.2, -0.6, HO, RG)
    b.box(6.0, 0, -0.5, 22.0, 5.0, 6.4, BS, bevel=0.24, segs=2)
    b.pair_box(6.0, 2.65, -0.5, 13.0, 0.42, 2.4, HY, bevel=0.06)
    b.cyl(18.0, 0, -0.59, 12.0, 2.25, 2.25, IO, segs=16)
    b.cooling_rings(13.0, 23.0, 4, 0, -0.59, 2.85, mat=BC)
    b.tube_hollow(33.0, 0, -0.59, 18.0, 1.85, 0.98, BA, segs=16)
    b.box(30.0, 0, 2.4, 14.0, 2.6, 1.4, SG, bevel=0.10)
    b.cyl(41.0, 0, -0.59, 2.0, 2.15, 2.15, BS, segs=16)
    b.rail(0.0, 15.0, 3.0, 1.9, BA)


# ---------------------------------------------------------------------------
# Weapon Spec Table (Exact 25 weapons matching ModArena Armory + Manifest)
# ---------------------------------------------------------------------------
SPECS = [
    # RAIL-1 (2)
    ('Prism',   build_prism,   (0.18, 0.48, 0.44), (0.08, 0.92, 1.00), (62.35, 0.0, -2.42)),
    ('Lance',   build_lance,   (0.14, 0.28, 0.68), (0.35, 0.62, 1.00), (65.12, 0.0, -1.31)),
    # FORGE-2: Squad Fortress / TFC / Q3F (6)
    ('Swift',   build_swift,   (0.22, 0.42, 0.30), (0.16, 0.95, 0.58), (45.00, 0.0, 0.87)),
    ('Bastion', build_bastion, (0.76, 0.36, 0.10), (1.00, 0.56, 0.12), (56.50, 0.0, -0.38)),
    ('Mender',  build_mender,  (0.72, 0.14, 0.12), (0.16, 1.00, 0.44), (43.00, 0.0, 1.15)),
    ('Anchor',  build_anchor,  (0.56, 0.30, 0.12), (1.00, 0.48, 0.10), (45.50, 0.0, 0.14)),
    ('Kite',    build_kite,    (0.24, 0.34, 0.42), (0.24, 0.82, 1.00), (35.00, 0.0, 3.76)),
    ('Weaver',  build_weaver,  (0.58, 0.34, 0.12), (0.22, 0.85, 1.00), (42.00, 0.0, -0.59)),
    # FORGE-3: Base Arena / Q3A (8)
    ('Vortex',  build_vortex,  (0.66, 0.15, 0.12), (1.00, 0.42, 0.10), (41.76, 0.0, -0.81)),
    ('Tide',    build_tide,    (0.56, 0.16, 0.12), (1.00, 0.52, 0.14), (48.00, 0.0, 1.92)),
    ('Comet',   build_comet,   (0.24, 0.42, 0.22), (1.00, 0.68, 0.12), (43.50, 0.0, -1.61)),
    ('Arc',     build_arc,     (0.22, 0.36, 0.48), (0.24, 0.88, 1.00), (54.50, 0.0, -1.41)),
    ('Eclipse', build_eclipse, (0.28, 0.26, 0.52), (0.22, 0.82, 1.00), (46.00, 0.0, -0.14)),
    ('Nova',    build_nova,    (0.18, 0.36, 0.44), (0.12, 0.86, 1.00), (56.50, 0.0, -1.04)),
    ('Flux',    build_flux,    (0.58, 0.16, 0.12), (0.20, 0.90, 1.00), (28.00, 0.0, -3.84)),
    ('Pulse',   build_pulse,   (0.46, 0.38, 0.22), (1.00, 0.72, 0.20), (48.81, 0.0, -1.86)),
    # FORGE-4: Unreal Shooter / UT99 (9)
    ('Bloom',   build_bloom,   (0.84, 0.56, 0.06), (1.00, 0.44, 0.06), (43.00, 0.0, 0.07)),
    ('Wisp',    build_wisp,    (0.32, 0.36, 0.28), (1.00, 0.50, 0.12), (41.00, 0.0, -0.59)),
    ('Nexus',   build_nexus,   (0.30, 0.22, 0.58), (0.64, 0.26, 1.00), (50.50, 0.0, -0.24)),
    ('Vault',   build_vault,   (0.24, 0.48, 0.20), (0.22, 1.00, 0.26), (40.50, 0.0, -1.62)),
    ('Loop',    build_loop,    (0.48, 0.28, 0.14), (1.00, 0.44, 0.10), (44.50, 0.0, -0.28)),
    ('Chorus',  build_chorus,  (0.18, 0.52, 0.24), (0.18, 1.00, 0.44), (46.50, 0.0, -2.22)),
    ('Needle',  build_needle,  (0.22, 0.26, 0.30), (1.00, 0.22, 0.12), (62.50, 0.0, -1.02)),
    ('Duet',    build_duet,    (0.28, 0.32, 0.38), (1.00, 0.68, 0.18), (23.50, 0.0, 1.61)),
    ('Crown',   build_crown,   (0.76, 0.48, 0.08), (0.22, 0.92, 1.00), (48.00, 0.0, 0.16)),
]


def make_materials(signal_rgb, ion_rgb):
    mats = []
    for name in MAT_NAMES:
        rgb, metal, rough, glow, coat = BASE_MATS[name]
        if name == 'Signal':
            rgb = signal_rgb
        elif name == 'Ion':
            rgb = ion_rgb
        mat = bpy.data.materials.new(name)
        mat.use_nodes = True
        mat.diffuse_color = (*rgb, 1.0)
        bsdf = next(n for n in mat.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
        bsdf.inputs['Base Color'].default_value = (*rgb, 1.0)
        bsdf.inputs['Metallic'].default_value = metal
        bsdf.inputs['Roughness'].default_value = rough
        if 'Coat Weight' in bsdf.inputs:
            bsdf.inputs['Coat Weight'].default_value = coat
        if glow > 0.0:
            bsdf.inputs['Emission Color'].default_value = (*rgb, 1.0)
            bsdf.inputs['Emission Strength'].default_value = glow
        mats.append(mat)
    return mats


def build_object(name, fn, signal_rgb, ion_rgb, muzzle):
    b = Builder()
    fn(b)
    mesh = bpy.data.meshes.new('SM_' + name)
    mesh.from_pydata(b.verts, [], b.faces)
    mesh.validate(clean_customdata=False)
    mesh.update()
    for mat in make_materials(signal_rgb, ion_rgb):
        mesh.materials.append(mat)
    uvs = mesh.uv_layers.new(name='UV0')
    for poly, mi in zip(mesh.polygons, b.mats):
        poly.material_index = mi
        poly.use_smooth = (mi in (IO, OG, BC))
        ax = max(range(3), key=lambda k: abs(poly.normal[k]))
        for li in poly.loop_indices:
            co = mesh.vertices[mesh.loops[li].vertex_index].co
            uvs.data[li].uv = (co[1 if ax == 0 else 0] / 55.0, co[1 if ax == 2 else 2] / 55.0)
    obj = bpy.data.objects.new('SM_' + name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    return obj, len(b.faces), len(b.verts)


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = 0.01
    bpy.context.preferences.filepaths.save_version = 0
    return scene


def export_weapons(out_dir):
    manifest = {}
    for name, fn, sig_rgb, ion_rgb, muzzle in SPECS:
        reset_scene()
        obj, tris, verts = build_object(name, fn, sig_rgb, ion_rgb, muzzle)
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        bpy.context.view_layer.update()
        fbx_path = out_dir / f'SM_{name}.fbx'
        bpy.ops.export_scene.fbx(
            filepath=str(fbx_path), use_selection=True, apply_unit_scale=True,
            mesh_smooth_type='FACE', axis_forward='-Y', axis_up='Z',
            add_leaf_bones=False, bake_anim=False
        )
        # Compute bounds in cm
        xs = [v.co.x for v in obj.data.vertices]
        ys = [v.co.y for v in obj.data.vertices]
        zs = [v.co.z for v in obj.data.vertices]
        used_slots = sorted({obj.data.materials[p.material_index].name for p in obj.data.polygons})
        assert 'Ion' in used_slots and 'Signal' in used_slots, f'{name} missing Ion/Signal: {used_slots}'
        digest = hashlib.sha256(fbx_path.read_bytes()).hexdigest()
        manifest[name] = {
            'name': f'SM_{name}',
            'fbx': str(fbx_path),
            'triangles': tris,
            'vertices': verts,
            'materials': used_slots,
            'signal_rgb': list(sig_rgb),
            'ion_rgb': list(ion_rgb),
            'muzzle_cm': list(muzzle),
            'bounds_cm': [[round(min(xs), 2), round(max(xs), 2)],
                          [round(min(ys), 2), round(max(ys), 2)],
                          [round(min(zs), 2), round(max(zs), 2)]],
            'size_cm': [round(max(xs) - min(xs), 2),
                        round(max(ys) - min(ys), 2),
                        round(max(zs) - min(zs), 2)],
            'sha256': digest,
        }
        say(f'FORGE_PBR {name:10s} tris={tris:6d} slots={len(used_slots):2d} size={manifest[name]["size_cm"]}')
    (out_dir / 'manifest.json').write_text(json.dumps(manifest, indent=2))
    return manifest


def setup_studio(scene, res_x, res_y, ortho_scale=None, cam_loc=(60, -85, 34), target=(22, 0, -2)):
    for eng in ('BLENDER_EEVEE_NEXT', 'BLENDER_EEVEE', 'CYCLES'):
        try:
            scene.render.engine = eng
            break
        except Exception:
            pass
    scene.render.resolution_x = res_x
    scene.render.resolution_y = res_y
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = 'PNG'
    if hasattr(scene.eevee, 'taa_render_samples'):
        scene.eevee.taa_render_samples = 16
    scene.view_settings.view_transform = 'AgX' if 'AgX' in ('AgX',) else 'Filmic'
    try:
        scene.view_settings.look = 'AgX - Medium High Contrast'
    except Exception:
        pass
    world = bpy.data.worlds.new('Studio')
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get('Background')
    if bg:
        bg.inputs['Color'].default_value = (0.045, 0.055, 0.072, 1.0)
        bg.inputs['Strength'].default_value = 0.75

    def add_area(name, loc, energy, size, color, look_at):
        ld = bpy.data.lights.new(name, type='AREA')
        ld.energy = energy
        ld.size = size
        ld.color = color
        lo = bpy.data.objects.new(name, ld)
        lo.location = loc
        direction = Vector(look_at) - Vector(loc)
        lo.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()
        scene.collection.objects.link(lo)

    add_area('Key', (cam_loc[0] + 30, cam_loc[1] - 25, cam_loc[2] + 65), 140000, 90, (1.0, 0.96, 0.90), target)
    add_area('Fill', (cam_loc[0] - 80, cam_loc[1] - 40, cam_loc[2] + 20), 65000, 120, (0.76, 0.88, 1.0), target)
    add_area('Rim', (target[0] - 10, target[1] + 90, target[2] + 55), 110000, 80, (0.65, 0.86, 1.0), target)

    cd = bpy.data.cameras.new('Cam')
    if ortho_scale:
        cd.type = 'ORTHO'
        cd.ortho_scale = ortho_scale
    else:
        cd.lens = 50.0
    cam = bpy.data.objects.new('Cam', cd)
    cam.location = cam_loc
    cam.rotation_euler = (Vector(target) - Vector(cam_loc)).to_track_quat('-Z', 'Y').to_euler()
    scene.collection.objects.link(cam)
    scene.camera = cam


def render_hero(out_dir, filename, names, offsets, cam_loc, target):
    scene = reset_scene()
    by_name = {s[0]: s for s in SPECS}
    for n, off in zip(names, offsets):
        _, fn, sig, ion, muz = by_name[n]
        obj, _, _ = build_object(n, fn, sig, ion, muz)
        obj.location = off
    setup_studio(scene, 1280, 720, cam_loc=cam_loc, target=target)
    scene.render.filepath = str(out_dir / filename)
    bpy.ops.render.render(write_still=True)
    say(f'RENDERED {out_dir / filename}')


def render_sheet(out_dir, filename, names, cols, rows):
    scene = reset_scene()
    by_name = {s[0]: s for s in SPECS}
    cell_x, cell_z = 92.0, 44.0
    for idx, n in enumerate(names):
        r = idx // cols
        c = idx % cols
        _, fn, sig, ion, muz = by_name[n]
        obj, _, _ = build_object(n, fn, sig, ion, muz)
        cx = (c - (cols - 1) * 0.5) * cell_x - 20.0
        cz = ((rows - 1) * 0.5 - r) * cell_z
        obj.location = (cx, 0.0, cz)
        obj.rotation_euler = (radians(4), radians(-6), radians(16))
    w = cols * cell_x + 28.0
    h = rows * cell_z + 20.0
    ortho = max(w, h * (16.0 / 9.0))
    setup_studio(scene, 1600, 900, ortho_scale=ortho, cam_loc=(25, -240, 26), target=(2, 0, 0))
    scene.render.filepath = str(out_dir / filename)
    bpy.ops.render.render(write_still=True)
    say(f'RENDERED {out_dir / filename}')


LOG_FILE = None

def say(msg):
    line = str(msg)
    print(line, flush=True)
    if LOG_FILE is not None:
        with open(LOG_FILE, 'a', encoding='utf-8') as f:
            f.write(line + '\n')


def main():
    global LOG_FILE
    args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    out_dir = Path(args[0]) if args else Path(r'C:\MA-Work\ArmoryPBR')
    skip_renders = len(args) > 1 and args[1] == 'skip_renders'
    out_dir.mkdir(parents=True, exist_ok=True)
    LOG_FILE = out_dir / 'ForgePBR.log'
    LOG_FILE.write_text('', encoding='utf-8')
    say(f'FORGE_PBR_START out={out_dir} blender={bpy.app.version_string}')
    export_weapons(out_dir)
    if not skip_renders:
        render_hero(out_dir, 'Hero_Railgun.png',
                    ['Prism', 'Lance'], [(0, 0, 12), (0, 12, -15)],
                    cam_loc=(74, -124, 22), target=(26, 2, -2))
        render_hero(out_dir, 'Hero_FlakCannon.png',
                    ['Bloom'], [(0, 0, 0)],
                    cam_loc=(62, -82, 24), target=(18, 0, -1))
        render_sheet(out_dir, 'Sheet_Rail_Q3A.png',
                     ['Prism', 'Lance', 'Vortex', 'Tide', 'Comet', 'Arc', 'Eclipse', 'Nova', 'Flux', 'Pulse'], 2, 5)
        render_sheet(out_dir, 'Sheet_TFC_Q3F.png',
                     ['Swift', 'Bastion', 'Mender', 'Anchor', 'Kite', 'Weaver'], 2, 3)
        render_sheet(out_dir, 'Sheet_UT99.png',
                     ['Bloom', 'Wisp', 'Nexus', 'Vault', 'Loop', 'Chorus', 'Needle', 'Duet', 'Crown'], 3, 3)
    say('FORGE_PBR_READY')


if __name__ == '__main__':
    try:
        main()
    except Exception:
        say(traceback.format_exc())
        sys.exit(1)
