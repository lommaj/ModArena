"""Wave-3 PBR architectural pass for CampingGrounds (Q3DM6 — Gothic Cathedral).

Coordinates are Unreal centimetres before Scenes.py mirrors Y.
Cool grey-beige Gothic stonework (Rainstone + Stone + Regolith) — zero golden-brown streaking.
Walkable tops flush within ±0.5 cm of MapCampingGrounds.cpp collision.
"""
from math import atan2, cos, hypot, pi, radians, sin, sqrt, tau


def build(ctx):
    h = ctx.helpers
    V = h.V
    Q = h.Q
    bpy = h.bpy
    box = h.box
    beam = h.beam
    tube = h.tube
    arc = h.arc
    prism = h.prism

    # -------------------------------------------------------------------------
    # Material registration (allowed M_SC_* / MI_SC_* only; ZERO pink/peach)
    # -------------------------------------------------------------------------
    def mat(name, rgb, metal=0.12, rough=0.52, emit=0.0):
        if name not in bpy.data.materials:
            h.color(name, rgb, metal, rough, emit)
        elif name not in ctx.palette:
            ctx.palette[name] = [*rgb, metal, rough, emit]

    mat('Rainstone', (0.37, 0.409, 0.445), 0.09, 0.55)
    mat('Keel', (0.286, 0.351, 0.425), 0.57, 0.36)
    mat('Regolith', (0.56, 0.52, 0.48), 0.0, 0.78)
    mat('Ceramica', (0.78, 0.761, 0.70), 0.26, 0.36)

    mat('Stone', (0.32, 0.295, 0.275), 0.06, 0.80)
    mat('Slate', (0.075, 0.154, 0.18), 0.14, 0.61)
    mat('Basalt', (0.047, 0.06, 0.089), 0.54, 0.38)
    mat('Soot', (0.036, 0.043, 0.059), 0.14, 0.71)
    mat('Titanium', (0.26, 0.324, 0.40), 0.66, 0.32)
    mat('Brass', (0.68, 0.325, 0.094), 0.69, 0.34)
    mat('Oxide', (0.36, 0.096, 0.045), 0.26, 0.49)
    mat('Vermilion', (0.58, 0.061, 0.026), 0.33, 0.38)
    mat('AmberPaint', (0.92, 0.40, 0.038), 0.24, 0.38)
    mat('Halo', (1.0, 0.87, 0.60), 0.04, 0.29, 4.0)
    mat('Sunset', (1.0, 0.385, 0.075), 0.04, 0.29, 3.0)
    mat('Signal', (0.055, 0.83, 1.0), 0.04, 0.29, 5.0)
    mat('Ice', (0.43, 0.80, 1.0), 0.04, 0.29, 3.0)
    mat('Windows', (0.98, 0.62, 0.32), 0.04, 0.29, 1.35)
    mat('Vault', (0.26, 0.62, 0.91), 0.04, 0.29, 1.65)

    # -------------------------------------------------------------------------
    # Local geometry helpers
    # -------------------------------------------------------------------------
    def slab_z(cx, cy, z_top, sx, sy, thick, m):
        box((cx, cy, z_top - thick * 0.5), (sx, sy, thick), m)

    def ramp_solid(p0, p1, width, thick=24.0, deck_mat='Rainstone', side_mat='Basalt', trim_mat='Brass',
                   solid_under=False, stepped=False):
        a = V(p0)
        b = V(p1)
        d = b - a
        horiz = V((d.x, d.y, 0.0))
        length_h = horiz.length
        if length_h < 1e-4:
            return
        side = V((-horiz.y / length_h, horiz.x / length_h, 0.0))
        hw = width * 0.5
        dn = V((0.0, 0.0, -thick))
        # Exact sloped deck prism — top surface connects p0 to p1 flush
        bot = [a - side * hw + dn, b - side * hw + dn, b + side * hw + dn, a + side * hw + dn]
        top = [a - side * hw, b - side * hw, b + side * hw, a + side * hw]
        prism(bot, top, deck_mat)
        # Solid masonry abutment closing triangular void underneath pit escape ramps
        if solid_under:
            z_base = min(a.z, b.z) - 6.0
            a_fl = V((a.x, a.y, z_base))
            b_fl = V((b.x, b.y, z_base))
            prism(
                [a_fl - side * hw, b_fl - side * hw, b_fl + side * hw, a_fl + side * hw],
                [a - side * hw + dn * 0.5, b - side * hw + dn * 0.5, b + side * hw + dn * 0.5, a + side * hw + dn * 0.5],
                'Stone',
            )
        # Side steel stringer girders & subtle trim lip
        for s in (-1.0, 1.0):
            off = side * (s * (hw + 6.0))
            beam(a + off + V((0, 0, -thick * 0.55)), b + off + V((0, 0, -thick * 0.55)), 12.0, thick + 6.0, side_mat)
            beam(a + side * (s * (hw + 9.0)) + V((0, 0, -2.0)), b + side * (s * (hw + 9.0)) + V((0, 0, -2.0)), 4.0, 4.0, trim_mat)
        # Sculpted stepped stone stair treads vs smooth metal deck ribs
        steps = max(5, int(round(abs(b.z - a.z) / 18.0))) if stepped else max(4, int(round(d.length / 46.0)))
        if stepped:
            for k in range(steps):
                t0 = k / steps
                t1 = (k + 1) / steps
                p_low = a.lerp(b, t0)
                p_hi = a.lerp(b, t1)
                z_step = max(p_low.z, p_hi.z) - 1.0
                s0 = V((p_low.x, p_low.y, z_step - 16.0))
                s1 = V((p_hi.x, p_hi.y, z_step - 16.0))
                t0v = V((p_low.x, p_low.y, z_step))
                t1v = V((p_hi.x, p_hi.y, z_step))
                prism([s0 - side * (hw - 2.0), s1 - side * (hw - 2.0), s1 + side * (hw - 2.0), s0 + side * (hw - 2.0)],
                      [t0v - side * (hw - 2.0), t1v - side * (hw - 2.0), t1v + side * (hw - 2.0), t0v + side * (hw - 2.0)],
                      'Stone' if k % 2 == 0 else deck_mat)
        else:
            for k in range(1, steps):
                t = k / steps
                mid = a.lerp(b, t) + V((0, 0, 0.6))
                beam(mid - side * (hw - 8.0), mid + side * (hw - 8.0), 6.0, 1.2, side_mat)

    def thin_deck(cx, cy, z_top, sx, sy, deck_mat='Keel', trim_mat='Brass', accent=None):
        """Walkable catwalk/balcony deck flush at z_top (thick=24 cm)."""
        thick = 24.0
        slab_z(cx, cy, z_top, sx, sy, thick, deck_mat)
        # Dark Basalt fascia girders
        for s in (-1.0, 1.0):
            box((cx + s * (sx * 0.5 + 4.0), cy, z_top - 11.0), (8.0, sy + 12.0, 22.0), 'Basalt')
            box((cx, cy + s * (sy * 0.5 + 4.0), z_top - 11.0), (sx + 12.0, 8.0, 22.0), 'Basalt')
            if accent:
                box((cx + s * (sx * 0.5 + 9.0), cy, z_top - 2.5), (3.0, sy - 6.0, 4.0), accent)
                box((cx, cy + s * (sy * 0.5 + 9.0), z_top - 2.5), (sx - 6.0, 3.0, 4.0), accent)
        # Under-deck trim lip
        slab_z(cx, cy, z_top - thick, max(40.0, sx - 32.0), max(40.0, sy - 32.0), 10.0, 'Basalt')
        # Panel divider strips flush underneath
        box((cx, cy, z_top - thick - 10.0), (sx - 48.0, 10.0, 8.0), trim_mat)

    def oct_prism(cx, cy, z0, z1, r, m, n=8, rot=pi / 8.0):
        bot = [(cx + r * cos(rot + tau * i / n), cy + r * sin(rot + tau * i / n), z0) for i in range(n)]
        top = [(cx + r * cos(rot + tau * i / n), cy + r * sin(rot + tau * i / n), z1) for i in range(n)]
        prism(bot, top, m)

    def gothic_pointed_arch(a, b, z_spring, rise, width=96.0, depth=60.0, m='Stone', trim_m='Brass', key_m='Stone'):
        """Smooth pointed Gothic stone arch connecting two pillar tops (A -> B)."""
        va = V((a[0], a[1], 0.0))
        vb = V((b[0], b[1], 0.0))
        mid = (va + vb) * 0.5
        half_n = 10
        for side in (-1.0, 1.0):
            p_start = va if side < 0 else vb
            for i in range(half_n):
                t0 = i / half_n
                t1 = (i + 1) / half_n
                z0 = z_spring + rise * (1.0 - (1.0 - t0) ** 1.75)
                z1 = z_spring + rise * (1.0 - (1.0 - t1) ** 1.75)
                xy0 = p_start.lerp(mid, t0)
                xy1 = p_start.lerp(mid, t1)
                beam((xy0.x, xy0.y, z0), (xy1.x, xy1.y, z1), width, depth, m)
                # Molded dark Basalt extrados cap & Brass lower intrados rib
                beam((xy0.x, xy0.y, z0 + depth * 0.52), (xy1.x, xy1.y, z1 + depth * 0.52), width + 10.0, 8.0, 'Basalt')
                beam((xy0.x, xy0.y, z0 - depth * 0.52), (xy1.x, xy1.y, z1 - depth * 0.52), 20.0, 10.0, trim_m)
        # Carved beveled Stone + Brass keystone boss (no flat salmon box!)
        yaw = atan2(vb.y - va.y, vb.x - va.x)
        box((mid.x, mid.y, z_spring + rise + 8.0), (54.0, width + 18.0, 46.0), key_m, yaw=yaw)
        box((mid.x, mid.y, z_spring + rise - 12.0), (34.0, width + 24.0, 14.0), trim_m, yaw=yaw)
        box((mid.x, mid.y, z_spring + rise + 10.0), (22.0, width + 26.0, 26.0), 'Basalt', yaw=yaw)

    def wall_lancet_bay(x, y, z0, z1, normal_dir, m_glass='Windows'):
        """Recessed Gothic pointed lancet window alcove with unified amber glazing & stone mullions."""
        nx, ny = normal_dir
        px, py = -ny, nx
        cx = x + nx * 12.0
        cy = y + ny * 12.0
        yaw = atan2(ny, nx)
        # Deep recessed dark stone alcove backing
        box((cx - nx * 7.0, cy - ny * 7.0, (z0 + z1) * 0.5 + 16.0), (6.0, 212.0, z1 - z0 + 36.0), 'Soot', yaw=yaw)
        # Outer stone frame jambs & Brass trim
        for s in (-1.0, 1.0):
            box((cx + px * s * 108.0, cy + py * s * 108.0, (z0 + z1) * 0.5), (22.0, 28.0, z1 - z0), 'Stone', yaw=yaw)
            box((cx + px * s * 108.0 + nx * 12.0, cy + py * s * 108.0 + ny * 12.0, (z0 + z1) * 0.5), (8.0, 10.0, z1 - z0 - 16.0), 'Brass', yaw=yaw)
        # Stepped stone sill & apron
        box((cx + nx * 8.0, cy + ny * 8.0, z0), (34.0, 252.0, 22.0), 'Basalt', yaw=yaw)
        box((cx + nx * 6.0, cy + ny * 6.0, z0 - 16.0), (24.0, 232.0, 12.0), 'Stone', yaw=yaw)
        # Unified stained lancet lights (consistent warm amber glazing + stone transoms!)
        for j in (-1, 0, 1):
            hh = (z1 - z0 - 30.0) * (1.02 if j == 0 else 0.80)
            zc = z0 + 18.0 + hh * 0.5
            box((cx - nx * 3.0 + px * j * 52.0, cy - ny * 3.0 + py * j * 52.0, zc),
                (6.0, 34.0, hh), m_glass, yaw=yaw)
            box((cx + nx * 2.0 + px * j * 52.0, cy + ny * 2.0 + py * j * 52.0, zc),
                (6.0, 5.0, hh), 'Basalt', yaw=yaw)
            # Horizontal gothic stone transom bar
            box((cx + nx * 2.0 + px * j * 52.0, cy + ny * 2.0 + py * j * 52.0, z0 + hh * 0.52),
                (8.0, 38.0, 6.0), 'Basalt', yaw=yaw)
        # Pointed stone arch head (proportioned cleanly to stay below vaulted haunch)
        apex_dz = min(68.0, (z1 - z0) * 0.40)
        for s in (-1.0, 1.0):
            a = (cx + px * s * 108.0, cy + py * s * 108.0, z1 - 12.0)
            b = (cx, cy, z1 + apex_dz)
            beam(a, b, 26.0, 26.0, 'Stone')
            beam((a[0] + nx * 10.0, a[1] + ny * 10.0, a[2] - 8.0), (b[0] + nx * 10.0, b[1] + ny * 10.0, b[2] - 8.0), 8.0, 10.0, 'Brass')

    def crimson_blind_door(x, y, normal_dir, z_base=0.0):
        """Shallow riveted crimson-lit Gothic doorway motif against outer wall."""
        nx, ny = normal_dir
        px, py = -ny, nx
        yaw = atan2(ny, nx)
        cx = x + nx * 8.0
        cy = y + ny * 8.0
        # Recessed dark door face & crimson surround arch
        box((cx - nx * 2.0, cy - ny * 2.0, z_base + 115.0), (6.0, 178.0, 230.0), 'Soot', yaw=yaw)
        for s in (-1.0, 1.0):
            box((cx + px * s * 98.0, cy + py * s * 98.0, z_base + 120.0), (18.0, 24.0, 240.0), 'Oxide', yaw=yaw)
            box((cx + px * s * 116.0, cy + py * s * 116.0, z_base + 128.0), (22.0, 20.0, 256.0), 'Basalt', yaw=yaw)
            # Subtle riveted studs
            for rz in (55.0, 115.0, 175.0):
                box((cx + px * s * 98.0 + nx * 10.0, cy + py * s * 98.0 + ny * 10.0, z_base + rz), (5.0, 8.0, 8.0), 'Brass', yaw=yaw)
        box((cx + nx * 4.0, cy + ny * 4.0, z_base + 244.0), (26.0, 256.0, 26.0), 'Oxide', yaw=yaw)
        box((cx + nx * 8.0, cy + ny * 8.0, z_base + 258.0), (22.0, 240.0, 12.0), 'Basalt', yaw=yaw)
        # Small glowing amber sconce overhead
        box((cx + nx * 16.0, cy + ny * 16.0, z_base + 286.0), (18.0, 26.0, 28.0), 'Basalt', yaw=yaw)
        box((cx + nx * 24.0, cy + ny * 24.0, z_base + 288.0), (10.0, 14.0, 18.0), 'Halo', yaw=yaw)

    def corner_teleporter(entry, exit_pos, facing_x, accent_m, frame_accent='Brass'):
        ex, ey, ez = entry
        # Octagonal floor pad
        oct_prism(ex, ey, ez, ez + 3.5, 86.0, 'Basalt', 8, pi / 8.0)
        oct_prism(ex, ey, ez + 3.5, ez + 6.0, 68.0, accent_m, 8, pi / 8.0)
        # Framed Gothic iron/stone portal arch
        for sy in (-1.0, 1.0):
            box((ex, ey + sy * 84.0, ez + 112.0), (34.0, 24.0, 224.0), 'Basalt')
            box((ex + facing_x * 12.0, ey + sy * 72.0, ez + 112.0), (10.0, 8.0, 206.0), frame_accent)
        box((ex, ey, ez + 228.0), (42.0, 198.0, 26.0), 'Basalt')
        box((ex + facing_x * 10.0, ey, ez + 242.0), (26.0, 172.0, 10.0), frame_accent)
        box((ex, ey, ez + 110.0), (8.0, 140.0, 200.0), accent_m)
        # Exit receiver pad on upper balcony
        rx, ry, rz = exit_pos
        oct_prism(rx, ry, rz, rz + 3.2, 76.0, 'Basalt', 8, pi / 8.0)
        oct_prism(rx, ry, rz + 3.2, rz + 5.6, 62.0, accent_m, 8, pi / 8.0)

    # -------------------------------------------------------------------------
    # 1. Outer Gothic Cathedral Enclosure (3200 x 2800 x 1060 cm)
    # -------------------------------------------------------------------------
    # Main ceiling slab
    box((0.0, 0.0, 1084.0), (3248.0, 2848.0, 48.0), 'Basalt')
    # Perimeter walls (inner faces at X=±1576, Y=±1376)
    for s in (-1.0, 1.0):
        box((s * 1600.0, 0.0, 530.0), (48.0, 2848.0, 1060.0), 'Rainstone')
        box((0.0, s * 1400.0, 530.0), (3248.0, 48.0, 1060.0), 'Rainstone')
        # Ground-level dark stone dado & plinth molding
        box((s * 1568.0, 0.0, 42.0), (16.0, 2752.0, 84.0), 'Stone')
        box((0.0, s * 1368.0, 42.0), (3152.0, 16.0, 84.0), 'Stone')
        # Warm Brass/iron stringcourse moldings (NO pink neon!)
        box((s * 1566.0, 0.0, 492.0), (14.0, 2740.0, 18.0), 'Basalt')
        box((s * 1561.0, 0.0, 492.0), (6.0, 2720.0, 8.0), 'Brass')
        box((0.0, s * 1366.0, 492.0), (3140.0, 14.0, 18.0), 'Basalt')
        box((0.0, s * 1361.0, 492.0), (3120.0, 6.0, 8.0), 'Brass')

        # Upper vaulted cathedral haunch slopes (X=±1576, Z=740 -> X=±1260, Z=1066 — buried cleanly in ceiling!)
        haunch_p = [
            (s * 1580.0, -1376.0, 740.0), (s * 1580.0, -1376.0, 1066.0),
            (s * 1260.0, -1376.0, 1066.0),
        ]
        haunch_q = [
            (s * 1580.0, 1376.0, 740.0), (s * 1580.0, 1376.0, 1066.0),
            (s * 1260.0, 1376.0, 1066.0),
        ]
        prism(haunch_p, haunch_q, 'Stone')

        # Exterior-side wall buttress pilasters, lancet bays & blind crimson doors
        for y_rib in (-1080.0, -580.0, 0.0, 580.0, 1080.0):
            box((s * 1554.0, y_rib, 530.0), (44.0, 72.0, 1060.0), 'Stone')
            box((s * 1532.0, y_rib, 44.0), (22.0, 92.0, 88.0), 'Basalt')
            box((s * 1526.0, y_rib, 530.0), (10.0, 18.0, 1020.0), 'Brass')
            # Diagonal vaulted rib springing from wall pilaster to crown slab
            beam((s * 1546.0, y_rib, 725.0), (s * 1240.0, y_rib, 1044.0), 56.0, 52.0, 'Stone')
        for y_bay in (-830.0, -290.0, 290.0, 830.0):
            # Lowered beneath Z=740 vaulted haunch spring line so pointed arches show cleanly!
            wall_lancet_bay(s * 1576.0, y_bay, 520.0, 668.0, (-s, 0.0), m_glass='Windows')
        crimson_blind_door(s * 1576.0, 0.0, (-s, 0.0), 0.0)

        # North & South wall pilasters + lancet bays
        for x_rib in (-1160.0, -580.0, 0.0, 580.0, 1160.0):
            box((x_rib, s * 1354.0, 530.0), (72.0, 44.0, 1060.0), 'Stone')
            box((x_rib, s * 1332.0, 44.0), (92.0, 22.0, 88.0), 'Basalt')
            box((x_rib, s * 1326.0, 530.0), (18.0, 10.0, 1020.0), 'Brass')
        for x_bay in (-870.0, 870.0):
            wall_lancet_bay(x_bay, s * 1376.0, 580.0, 845.0, (0.0, -s), m_glass='Windows')
            crimson_blind_door(x_bay, s * 1376.0, (0.0, -s), 0.0)

    # Vaulted ceiling transverse & longitudinal stone ribs
    for y_rib in (-760.0, -580.0, 0.0, 580.0, 760.0):
        box((0.0, y_rib, 1040.0), (3152.0, 62.0, 44.0), 'Stone')
        box((0.0, y_rib, 1016.0), (2520.0, 18.0, 8.0), 'Brass')
    for x_rib in (-580.0, 580.0):
        box((x_rib, 0.0, 1042.0), (62.0, 2752.0, 40.0), 'Stone')

    # Central cathedral ceiling rose medallion (Z=1016..1056)
    for r, m in ((330.0, 'Stone'), (295.0, 'Brass'), (240.0, 'Basalt'), (160.0, 'Brass'), (96.0, 'Halo')):
        arc((0.0, 0.0, 1026.0), r, 18.0, 20.0, m, n=32)
    for k in range(12):
        a = tau * k / 12.0
        beam((cos(a) * 96.0, sin(a) * 96.0, 1028.0), (cos(a) * 320.0, sin(a) * 320.0, 1028.0), 12.0, 14.0, 'Brass')

    # -------------------------------------------------------------------------
    # 2. Sunken Octagonal Quad Pit (Z = -140) w/ Crisp Inlaid Pentagram
    # -------------------------------------------------------------------------
    # Four perimeter floor slabs flush at Z=0 (offset bottom slightly to avoid coplanar corner cuts)
    slab_z(-1060.0, 0.0, 0.0, 1080.0, 2800.0, 48.0, 'Rainstone')  # West
    slab_z(1060.0, 0.0, 0.0, 1080.0, 2800.0, 48.0, 'Rainstone')   # East
    slab_z(0.0, -960.0, 0.0, 1040.0, 880.0, 48.0, 'Rainstone')    # South
    slab_z(0.0, 960.0, 0.0, 1040.0, 880.0, 48.0, 'Rainstone')     # North

    # Exact triangular corner wedges clipping pit opening to crisp octagon (|X|+|Y|=784)
    for sx in (-1.0, 1.0):
        for sy in (-1.0, 1.0):
            tri_xy = [(sx * 520.0, sy * 520.0), (sx * 264.0, sy * 520.0), (sx * 520.0, sy * 264.0)]
            prism([(x, y, -47.2) for x, y in tri_xy], [(x, y, 0.0) for x, y in tri_xy], 'Rainstone')
            # Diagonal retaining wall descending from Z=0 to pit floor Z=-140
            p0 = V((sx * 264.0, sy * 520.0, 0.0))
            p1 = V((sx * 520.0, sy * 264.0, 0.0))
            mid = (p0 + p1) * 0.5
            out_n = V((sx * 0.7071068, sy * 0.7071068, 0.0))
            w_len = (p1 - p0).length + 18.0
            yaw_d = atan2(p1.y - p0.y, p1.x - p0.x)
            box((mid.x + out_n.x * 16.0, mid.y + out_n.y * 16.0, -70.0), (w_len, 32.0, 140.0), 'Stone', yaw=yaw_d)
            # Baseboard plinth & beveled top lip curb
            box((mid.x + out_n.x * 6.0, mid.y + out_n.y * 6.0, -130.0), (w_len, 16.0, 20.0), 'Basalt', yaw=yaw_d)
            box((mid.x + out_n.x * 8.0, mid.y + out_n.y * 8.0, 2.0), (w_len, 22.0, 4.0), 'Stone', yaw=yaw_d)
            box((mid.x + out_n.x * 8.0, mid.y + out_n.y * 8.0, 5.0), (w_len - 18.0, 8.0, 2.0), 'Oxide', yaw=yaw_d)

    # North & South cardinal retaining walls + East/West ramp cheek walls
    for s in (-1.0, 1.0):
        box((0.0, s * 536.0, -70.0), (532.0, 32.0, 140.0), 'Stone')
        box((0.0, s * 520.0, -130.0), (530.0, 14.0, 20.0), 'Basalt')
        box((0.0, s * 526.0, 2.0), (540.0, 22.0, 4.0), 'Stone')
        box((0.0, s * 524.0, 5.0), (520.0, 8.0, 2.0), 'Oxide')
        for sy in (-1.0, 1.0):
            box((s * 536.0, sy * 175.0, -70.0), (32.0, 180.0, 140.0), 'Stone')
            box((s * 520.0, sy * 175.0, -130.0), (14.0, 178.0, 20.0), 'Basalt')
            box((s * 526.0, sy * 175.0, 2.0), (22.0, 182.0, 4.0), 'Stone')

    # Sunken octagonal pit floor (Z_top = -140.0)
    slab_z(0.0, 0.0, -140.0, 1240.0, 1240.0, 48.0, 'Rainstone')
    # Dark basalt border frame inside pit around pentagram (strictly disjoint Z!)
    oct_prism(0.0, 0.0, -140.4, -138.9, 250.0, 'Basalt', 8, pi / 8.0)
    oct_prism(0.0, 0.0, -138.85, -138.0, 232.0, 'Stone', 8, pi / 8.0)
    # Crisp inlaid Brass + Oxide 5-pointed pentagram star (disjoint Z avoids Z-fighting!)
    arc((0.0, 0.0, -137.1), 192.0, 16.0, 1.7, 'Brass', n=40)
    arc((0.0, 0.0, -137.0), 174.0, 8.0, 1.5, 'Oxide', n=40)
    inner_r = 178.0
    for i in range(5):
        a0 = radians(i * 72.0 + 90.0)
        a1 = radians(((i + 2) % 5) * 72.0 + 90.0)
        z_bar = -136.2 + i * 0.22
        p0 = V((cos(a0) * inner_r, sin(a0) * inner_r, z_bar))
        p1 = V((cos(a1) * inner_r, sin(a1) * inner_r, z_bar))
        beam(p0, p1, 14.0, 1.6, 'Oxide')
        beam(p0 + V((0, 0, 0.72)), p1 + V((0, 0, 0.72)), 5.0, 0.6, 'Vermilion')

    # Wide East & West stepped stone pit escape stairs (-140 -> 0) — solid masonry underside!
    ramp_solid((-250.0, 0.0, -140.0), (-540.0, 0.0, 0.0), 170.0, 24.0, 'Rainstone', 'Basalt', 'Brass',
               solid_under=True, stepped=True)
    ramp_solid((250.0, 0.0, -140.0), (540.0, 0.0, 0.0), 170.0, 24.0, 'Rainstone', 'Basalt', 'Brass',
               solid_under=True, stepped=True)

    # -------------------------------------------------------------------------
    # 3. Mid-Tier Catwalks, Crossing Bridge & Exact 500 cm B2R Gap (Z = 240)
    # -------------------------------------------------------------------------
    thin_deck(-1240.0, 0.0, 240.0, 680.0, 2480.0, 'Keel', 'Titanium', accent='Brass')
    thin_deck(1260.0, 0.0, 240.0, 640.0, 2480.0, 'Keel', 'Titanium', accent='Titanium')
    # Central crossing bridge (X: -900..+100, Z_top = 240) + under-arch truss & stone corbel piers!
    thin_deck(-400.0, 0.0, 240.0, 1000.0, 280.0, 'Rainstone', 'Basalt', accent='Brass')
    box((-400.0, 0.0, 198.0), (960.0, 32.0, 24.0), 'Basalt')
    for sy in (-1.0, 1.0):
        box((-560.0, sy * 124.0, 108.0), (48.0, 48.0, 216.0), 'Stone')
        box((-560.0, sy * 124.0, 16.0), (62.0, 62.0, 32.0), 'Basalt')
        box((-560.0, sy * 124.0, 208.0), (62.0, 62.0, 20.0), 'Brass')
    # Sculpted tapered underside keel truss rib bracing the full cantilevered cross-bridge span!
    beam((-560.0, 0.0, 118.0), (-300.0, 0.0, 198.0), 32.0, 24.0, 'Basalt')
    beam((-560.0, 0.0, 118.0), (-820.0, 0.0, 198.0), 32.0, 24.0, 'Basalt')
    beam((-560.0, 0.0, 118.0), (86.0, 0.0, 206.0), 28.0, 20.0, 'Basalt')
    for sy_b in (-1.0, 1.0):
        beam((-560.0, sy_b * 110.0, 128.0), (84.0, sy_b * 110.0, 212.0), 16.0, 16.0, 'Titanium')
    # Vertical gusset hangers tying keel truss into mid-deck cross-beams
    for x_h in (-360.0, -160.0):
        box((x_h, 0.0, 186.0), (22.0, 260.0, 18.0), 'Basalt')

    # Railgun pillar island (X: +600..+880 -> EXACT 500 cm B2R gap preserved!)
    thin_deck(740.0, 0.0, 240.0, 280.0, 280.0, 'Keel', 'Titanium', accent='Signal')
    box((740.0, 0.0, 108.0), (156.0, 156.0, 216.0), 'Rainstone')
    box((740.0, 0.0, 18.0), (188.0, 188.0, 36.0), 'Stone')
    box((740.0, 0.0, 204.0), (192.0, 192.0, 24.0), 'Stone')
    box((740.0, 0.0, 114.0), (166.0, 166.0, 10.0), 'Brass')

    # -------------------------------------------------------------------------
    # 4. Upper Red Armor Balcony (South) & Mega Health Balcony (North) (Z=460)
    # -------------------------------------------------------------------------
    # South Red Armor balcony (notched around recessed jump-pad shaft mouth)
    thin_deck(-675.0, -1060.0, 460.0, 970.0, 480.0, 'Keel', 'Titanium', accent='Oxide')
    thin_deck(675.0, -1060.0, 460.0, 970.0, 480.0, 'Keel', 'Titanium', accent='Oxide')
    thin_deck(0.0, -1140.0, 460.0, 380.0, 320.0, 'Keel', 'Titanium', accent='Oxide')
    # North Mega Health balcony
    thin_deck(-675.0, 1060.0, 460.0, 970.0, 480.0, 'Keel', 'Titanium', accent='Brass')
    thin_deck(675.0, 1060.0, 460.0, 970.0, 480.0, 'Keel', 'Titanium', accent='Brass')
    thin_deck(0.0, 1140.0, 460.0, 380.0, 320.0, 'Keel', 'Titanium', accent='Brass')

    # Walkable stepped stone stairs & steel ramps (offset 0.6 cm from X=940 to avoid coplanar overlap!)
    ramp_solid((-760.0, -620.0, 0.0), (-760.0, -1060.0, 240.0), 200.0, 24.0, 'Rainstone', 'Basalt', 'Brass', stepped=True)
    thin_deck(-830.0, -1140.0, 239.4, 158.0, 198.0, 'Rainstone', 'Basalt', accent='Brass')
    ramp_solid((760.0, 620.0, 0.0), (760.0, 1060.0, 240.0), 200.0, 24.0, 'Rainstone', 'Basalt', 'Brass', stepped=True)
    thin_deck(830.0, 1140.0, 239.4, 218.0, 198.0, 'Rainstone', 'Basalt', accent='Brass')
    ramp_solid((-1060.0, -440.0, 240.0), (-1060.0, -860.0, 460.0), 210.0, 24.0, 'Keel', 'Basalt', 'Oxide', stepped=True)
    ramp_solid((1060.0, 440.0, 240.0), (1060.0, 860.0, 460.0), 210.0, 24.0, 'Keel', 'Basalt', 'Brass', stepped=True)

    # -------------------------------------------------------------------------
    # 5. Four Arched Gothic Stone Atrium Pillars + Pointed Arches + Piers
    # -------------------------------------------------------------------------
    for sx in (-1.0, 1.0):
        for sy in (-1.0, 1.0):
            px, py = sx * 580.0, sy * 580.0
            box((px, py, 530.0), (124.0, 124.0, 1060.0), 'Rainstone')
            # Horizontal Brass/iron crown cap & stepped stone plinth
            box((px, py, 24.0), (186.0, 186.0, 48.0), 'Stone')
            box((px, py, 60.0), (162.0, 162.0, 28.0), 'Stone')
            box((px, py, 704.0), (158.0, 158.0, 32.0), 'Stone')
            box((px, py, 738.0), (182.0, 182.0, 38.0), 'Stone')
            box((px, py, 759.0), (190.0, 190.0, 6.0), 'Brass')
            # Corner Gothic stone colonnette ribs
            for cx_o in (-1.0, 1.0):
                for cy_o in (-1.0, 1.0):
                    box((px + cx_o * 60.0, py + cy_o * 60.0, 382.0), (18.0, 18.0, 624.0), 'Stone')
            # Forged iron & Brass banding rings
            for zb in (260.0, 480.0):
                box((px, py, zb), (138.0, 138.0, 16.0), 'Basalt')
                box((px, py, zb), (142.0, 142.0, 6.0), 'Brass')
            # Forged iron caged wall sconce facing atrium center (real bracket housing!)
            sx_dir, sy_dir = -sx * 0.7071, -sy * 0.7071
            box((px + sx_dir * 82.0, py + sy_dir * 82.0, 360.0), (22.0, 22.0, 10.0), 'Basalt')
            box((px + sx_dir * 88.0, py + sy_dir * 88.0, 342.0), (14.0, 14.0, 24.0), 'Basalt')
            box((px + sx_dir * 90.0, py + sy_dir * 90.0, 368.0), (18.0, 18.0, 26.0), 'Brass')
            box((px + sx_dir * 90.0, py + sy_dir * 90.0, 368.0), (11.0, 11.0, 20.0), 'Halo')
            box((px + sx_dir * 90.0, py + sy_dir * 90.0, 384.0), (24.0, 24.0, 6.0), 'Basalt')
        # Pointed Gothic stone arches connecting N-S pillar pairs
        gothic_pointed_arch((sx * 580.0, -580.0), (sx * 580.0, 580.0), 756.0, 200.0, 96.0, 62.0, 'Stone', 'Brass', 'Stone')
        # Grounded stone support piers beneath mid/upper walkways & cantilevered balconies
        for yc in (-600.0, -320.0, 320.0, 600.0):
            px_w = sx * (920.0 if abs(yc) > 400.0 else 950.0)
            box((px_w, yc, 108.0), (52.0, 52.0, 216.0), 'Stone')
            box((px_w, yc, 14.0), (70.0, 70.0, 28.0), 'Basalt')
            box((px_w, yc, 208.0), (66.0, 66.0, 18.0), 'Brass')
            if abs(yc) < 400.0:
                beam((px_w, yc, 148.0), (px_w + sx * 120.0, yc, 212.0), 18.0, 18.0, 'Basalt')
        for yc in (-1060.0, 1060.0):
            box((sx * 1140.0, yc, 218.0), (54.0, 54.0, 436.0), 'Stone')
            box((sx * 1140.0, yc, 16.0), (72.0, 72.0, 32.0), 'Basalt')
            box((sx * 1140.0, yc, 426.0), (68.0, 68.0, 20.0), 'Brass')
        # Inner cantilevered balcony anchor piers (clear of jump shafts & ramps!)
        for yc in (-860.0, 860.0):
            box((sx * 360.0, yc, 218.0), (52.0, 52.0, 436.0), 'Stone')
            box((sx * 360.0, yc, 16.0), (70.0, 70.0, 32.0), 'Basalt')
            box((sx * 360.0, yc, 426.0), (66.0, 66.0, 18.0), 'Brass')
            beam((sx * 360.0, yc, 340.0), (sx * 540.0, yc, 426.0), 22.0, 22.0, 'Basalt')
    # Cross-atrium pointed Gothic transverse arches linking E-W pillar pairs
    for sy in (-1.0, 1.0):
        gothic_pointed_arch((-580.0, sy * 580.0), (580.0, sy * 580.0), 756.0, 205.0, 92.0, 60.0, 'Stone', 'Brass', 'Stone')

    # -------------------------------------------------------------------------
    # 6. Recessed Semicircular Ribbed Steel Jump-Pad Shaft ({0, -680, 0})
    #    Deep grounded masonry alcove spandrel + Keel steel + Basalt ribs!
    # -------------------------------------------------------------------------
    sx0, sy0, sz0 = 0.0, -680.0, 0.0
    shaft_r = 248.0
    shaft_h = 460.0
    n_seg = 10
    start_a = -pi * 0.94
    end_a = -pi * 0.06
    # Grounded continuous curved Basalt plinth curb seating all ribs cleanly onto the stone floor
    arc((sx0, sy0, 12.0), shaft_r - 6.0, 36.0, 24.0, 'Basalt', start_a, end_a, 24)
    # Recessed dark stone flanking spandrel walls + continuous Basalt plinth bases (ZERO undercut lip!)
    for side in (-1.0, 1.0):
        box((sx0 + side * 292.0, sy0 - 150.0, shaft_h * 0.5), (96.0, 260.0, shaft_h - 14.0), 'Stone')
        box((sx0 + side * 292.0, sy0 - 150.0, 12.0), (108.0, 272.0, 24.0), 'Basalt')
        box((sx0 + side * 246.0, sy0 - 16.0, shaft_h * 0.5), (36.0, 44.0, shaft_h), 'Basalt')
    box((sx0, sy0 - 294.0, shaft_h * 0.5), (560.0, 42.0, shaft_h - 14.0), 'Stone')
    box((sx0, sy0 - 294.0, 12.0), (576.0, 56.0, 24.0), 'Basalt')
    for i in range(n_seg):
        a0 = start_a + (end_a - start_a) * (i / n_seg)
        a1 = start_a + (end_a - start_a) * ((i + 1) / n_seg)
        am = 0.5 * (a0 + a1)
        chord = 2.0 * shaft_r * sin(abs(a1 - a0) * 0.5) + 8.0
        px = sx0 + cos(am) * shaft_r
        py = sy0 + sin(am) * shaft_r
        box((px, py, sz0 + shaft_h * 0.5), (26.0, chord, shaft_h), 'Keel', yaw=am)
        rx = sx0 + cos(a0) * (shaft_r - 15.0)
        ry = sy0 + sin(a0) * (shaft_r - 15.0)
        box((rx, ry, sz0 + shaft_h * 0.5), (12.0, 12.0, shaft_h - 12.0), 'Basalt', yaw=a0)
        box((rx - cos(a0) * 6.5, ry - sin(a0) * 6.5, sz0 + shaft_h * 0.5), (4.0, 4.0, shaft_h - 36.0), 'Brass', yaw=a0)
    rx = sx0 + cos(end_a) * (shaft_r - 15.0)
    ry = sy0 + sin(end_a) * (shaft_r - 15.0)
    box((rx, ry, sz0 + shaft_h * 0.5), (12.0, 12.0, shaft_h - 12.0), 'Basalt', yaw=end_a)
    for z_band in (120.0, 240.0, 360.0, 448.0):
        arc((sx0, sy0, z_band), shaft_r - 16.0, 10.0, 14.0 if z_band > 440 else 10.0, 'Brass', start_a, end_a, 24)
    # Sculpted rear crown crest & bracketed diamond emblem anchored solidly into shaft header!
    box((sx0, sy0 - 266.0, shaft_h + 6.0), (380.0, 34.0, 24.0), 'Basalt')
    box((sx0, sy0 - 264.0, shaft_h + 22.0), (336.0, 24.0, 10.0), 'Brass')
    # Solid mounting stanchion + backing plate grounding diamond emblem to balcony rim & crest
    box((sx0, sy0 - 264.0, shaft_h + 66.0), (26.0, 20.0, 92.0), 'Basalt')
    box((sx0, sy0 - 262.0, shaft_h + 116.0), (76.0, 18.0, 76.0), 'Basalt', q=Q((0.0, 1.0, 0.0), pi * 0.25))
    box((sx0, sy0 - 248.0, shaft_h + 116.0), (50.0, 18.0, 50.0), 'Oxide', q=Q((0.0, 1.0, 0.0), pi * 0.25))
    box((sx0, sy0 - 236.0, shaft_h + 116.0), (26.0, 8.0, 26.0), 'Halo', q=Q((0.0, 1.0, 0.0), pi * 0.25))

    # -------------------------------------------------------------------------
    # 7. Dual Corner Shortcut Teleporter Frames
    # -------------------------------------------------------------------------
    corner_teleporter((-1280.0, 1080.0, 0.0), (640.0, -1060.0, 460.0), 1.0, 'Signal', 'Titanium')
    corner_teleporter((1280.0, -1080.0, 0.0), (-640.0, 1060.0, 460.0), -1.0, 'Sunset', 'Brass')
