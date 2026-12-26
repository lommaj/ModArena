"""Wave-3 PBR architectural pass for LongestYard (Q3DM17 — The Longest Yard).

Coordinates are Unreal centimetres before Scenes.py mirrors Y.
All walkable tops sit flush within ±0.5 cm of MapLongestYard.cpp collision.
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
    poly = h.poly

    # -------------------------------------------------------------------------
    # Material registration (all allowed M_SC_* / MI_SC_* slots only)
    # -------------------------------------------------------------------------
    def mat(name, rgb, metal=0.12, rough=0.52, emit=0.0):
        if name not in bpy.data.materials:
            h.color(name, rgb, metal, rough, emit)
        elif name not in ctx.palette:
            ctx.palette[name] = [*rgb, metal, rough, emit]

    # Map-independent 2K textured PBR (M_SC_*)
    mat('Keel', (0.286, 0.351, 0.425), 0.57, 0.36)
    mat('Rainstone', (0.37, 0.409, 0.445), 0.09, 0.55)
    mat('Ceramica', (0.78, 0.761, 0.70), 0.26, 0.36)
    mat('Regolith', (0.61, 0.52, 0.42), 0.0, 0.73)

    # Finish PBR (MI_SC_*)
    mat('Basalt', (0.047, 0.06, 0.089), 0.54, 0.38)
    mat('Titanium', (0.26, 0.324, 0.40), 0.66, 0.32)
    mat('Brass', (0.68, 0.325, 0.094), 0.69, 0.34)
    mat('Stone', (0.32, 0.27, 0.223), 0.06, 0.80)
    mat('Slate', (0.075, 0.154, 0.18), 0.14, 0.61)
    mat('Oxide', (0.36, 0.096, 0.045), 0.26, 0.49)
    mat('Vermilion', (0.58, 0.061, 0.026), 0.33, 0.38)
    mat('AmberPaint', (0.92, 0.40, 0.038), 0.24, 0.38)
    mat('Olive', (0.19, 0.24, 0.086), 0.045, 0.77)
    mat('Jade', (0.015, 0.90, 0.65), 0.10, 0.20, 2.5)
    mat('Halo', (1.0, 0.87, 0.60), 0.04, 0.29, 4.0)
    mat('Sunset', (1.0, 0.385, 0.075), 0.04, 0.29, 3.0)
    mat('Signal', (0.055, 0.83, 1.0), 0.04, 0.29, 5.0)
    mat('Ice', (0.43, 0.80, 1.0), 0.04, 0.29, 3.0)

    # -------------------------------------------------------------------------
    # Local geometry helpers (exact Unreal coordinates, zero quaternion drift)
    # -------------------------------------------------------------------------
    def slab_z(cx, cy, z_top, sx, sy, thick, m):
        box((cx, cy, z_top - thick * 0.5), (sx, sy, thick), m)

    def tilted_box_x(cx, cy, cz, sx, sy, sz, pitch_deg, m):
        """Tilt local +X axis upward by pitch_deg around +Y (right-handed -pitch)."""
        rad = -radians(pitch_deg)
        box((cx, cy, cz), (sx, sy, sz), m, q=Q((0.0, 1.0, 0.0), rad))

    def tilted_box_y(cx, cy, cz, sx, sy, sz, roll_deg, m):
        """Tilt local +Y axis upward by roll_deg around +X."""
        rad = radians(roll_deg)
        box((cx, cy, cz), (sx, sy, sz), m, q=Q((1.0, 0.0, 0.0), rad))

    def oct_prism(cx, cy, z0, z1, rx, ry, m, n=8, rot=pi / 8.0):
        bot = [(cx + rx * cos(rot + tau * i / n), cy + ry * sin(rot + tau * i / n), z0) for i in range(n)]
        top = [(cx + rx * cos(rot + tau * i / n), cy + ry * sin(rot + tau * i / n), z1) for i in range(n)]
        prism(bot, top, m)

    def deck(cx, cy, z_top, sx, sy, accent='Brass', keel_pod=True, tile_target=320.0):
        """Brushed Keel + Titanium paneled deck flush at z_top with Basalt girder belly."""
        thick = 36.0
        border = 22.0
        # Core Titanium perimeter slab (recessed 0.5 cm inside inner tiled bay)
        slab_z(cx, cy, z_top - 0.1, sx, sy, thick - 0.1, 'Titanium')

        # Paneled Keel deck plates flush at z_top (gap 3 cm exposes subtle Basalt-dark groove)
        inner_x = sx - border * 2.0
        inner_y = sy - border * 2.0
        nx = max(1, round(inner_x / tile_target))
        ny = max(1, round(inner_y / tile_target))
        gx = 4.0
        gy = 4.0
        tw = (inner_x - gx * (nx - 1)) / nx
        td = (inner_y - gy * (ny - 1)) / ny
        for ix in range(nx):
            px = cx - inner_x * 0.5 + tw * 0.5 + ix * (tw + gx)
            for iy in range(ny):
                py = cy - inner_y * 0.5 + td * 0.5 + iy * (td + gy)
                # Alternate subtle Keel panel lengths visually without checkerboard contrast
                slab_z(px, py, z_top, tw, td, 3.0, 'Keel')

        # Dark recessed Basalt girder under-frame
        slab_z(cx, cy, z_top - thick, sx - 34.0, sy - 34.0, 28.0, 'Basalt')
        # Structural perimeter fascia flange & corner bumper blocks
        for side in (-1.0, 1.0):
            # East / West fascia
            box((cx + side * (sx * 0.5 + 5.0), cy, z_top - 10.0), (10.0, sy + 14.0, 20.0), 'Basalt')
            box((cx + side * (sx * 0.5 + 11.5), cy, z_top - 4.0), (3.5, sy - 8.0, 5.5), accent)
            box((cx + side * (sx * 0.5 + 7.5), cy, z_top - 22.0), (5.0, sy - 24.0, 6.0), 'Titanium')
            # North / South fascia
            box((cx, cy + side * (sy * 0.5 + 5.0), z_top - 10.0), (sx + 14.0, 10.0, 20.0), 'Basalt')
            box((cx, cy + side * (sy * 0.5 + 11.5), z_top - 4.0), (sx - 8.0, 3.5, 5.5), accent)
            box((cx, cy + side * (sy * 0.5 + 7.5), z_top - 22.0), (sx - 24.0, 5.0, 6.0), 'Titanium')

        # Corner gusset brackets
        for ex in (-1.0, 1.0):
            for ey in (-1.0, 1.0):
                box((cx + ex * (sx * 0.5 + 2.0), cy + ey * (sy * 0.5 + 2.0), z_top - 10.0), (22.0, 22.0, 24.0), 'Titanium')

        # Cross structural belly ribs below the recessed frame
        n_ribs_x = max(2, int(round(sx / 340.0)))
        for i in range(n_ribs_x):
            rx = cx - sx * 0.42 + (sx * 0.84) * (i / max(1, n_ribs_x - 1))
            box((rx, cy, z_top - thick - 36.0), (18.0, sy - 76.0, 18.0), 'Basalt')
        n_ribs_y = max(2, int(round(sy / 380.0)))
        for i in range(n_ribs_y):
            ry = cy - sy * 0.42 + (sy * 0.84) * (i / max(1, n_ribs_y - 1))
            box((cx, ry, z_top - thick - 36.0), (sx - 76.0, 18.0, 18.0), 'Basalt')

        # Under-deck sculptural thruster / stabilizer pod
        if keel_pod:
            r = min(sx, sy) * 0.30
            zb = z_top - thick - 28.0
            tube((cx, cy, zb - 86.0), (cx, cy, zb), r * 0.58, 'Basalt', 16, r * 1.02)
            tube((cx, cy, zb - 104.0), (cx, cy, zb - 86.0), r * 0.42, 'Titanium', 16, r * 0.58)
            arc((cx, cy, zb - 68.0), r * 0.72, 16.0, 18.0, 'Brass', n=24)
            arc((cx, cy, zb - 106.0), r * 0.34, 10.0, 8.0, 'Ice', n=24)
            for k in range(4):
                a = k * pi * 0.5 + pi * 0.25
                beam((cx + cos(a) * r * 0.55, cy + sin(a) * r * 0.55, zb - 74.0),
                     (cx + cos(a) * min(sx, sy) * 0.46, cy + sin(a) * min(sx, sy) * 0.46, z_top - thick - 8.0),
                     16.0, 22.0, 'Titanium')

    def golden_teleporter(entry, exit_pos):
        ex, ey, ez = entry
        # Octagonal stepped pedestal collar (walkable low lip)
        oct_prism(ex, ey, ez, ez + 5.0, 96.0, 96.0, 'Basalt', 12, pi / 12.0)
        oct_prism(ex, ey, ez + 5.0, ez + 8.5, 80.0, 80.0, 'Brass', 12, pi / 12.0)
        oct_prism(ex, ey, ez + 8.5, ez + 10.2, 62.0, 62.0, 'Basalt', 12, pi / 12.0)
        arc((ex, ey, ez + 10.5), 54.0, 6.0, 2.2, 'Ice', n=32)

        # Twin sculpted smooth curved golden blade arches spanning ±Y around (ex, ey)
        segs = 18
        inner_profile = []
        for sy in (-1.0, 1.0):
            pts_in = []
            pts_out = []
            for k in range(segs + 1):
                t = k / segs
                yy = ey + sy * (88.0 - 68.0 * (t ** 1.55) + 10.0 * sin(t * pi))
                zz = ez + 6.0 + 250.0 * sin(t * pi * 0.52)
                w_blade = 30.0 + 18.0 * sin(t * pi)
                pts_in.append((yy - sy * w_blade * 0.35, zz))
                pts_out.append((yy + sy * w_blade * 0.65, zz))
            if sy < 0:
                inner_profile.append(pts_in)
            else:
                inner_profile.append(pts_in)
            for k in range(segs):
                y0i, z0i = pts_in[k]
                y1i, z1i = pts_in[k + 1]
                y0o, z0o = pts_out[k]
                y1o, z1o = pts_out[k + 1]
                # Slight overlap (0.6 cm Z/Y) prevents dark crack lines between blade segments
                prism(
                    [(ex - 21.0, y0i, z0i - 0.5), (ex - 21.0, y0o, z0o - 0.5),
                     (ex - 21.0, y1o, z1o + 0.5), (ex - 21.0, y1i, z1i + 0.5)],
                    [(ex + 21.0, y0i, z0i - 0.5), (ex + 21.0, y0o, z0o - 0.5),
                     (ex + 21.0, y1o, z1o + 0.5), (ex + 21.0, y1i, z1i + 0.5)],
                    'Brass',
                )
                # Dark Basalt armored spine rib running continuously along outside curve
                beam((ex, y0o + sy * 4.5, z0o), (ex, y1o + sy * 4.5, z1o), 28.0, 14.0, 'Basalt')
                # Thin sculpted Titanium spine inlay on alternate joints (flush, no stubby protruding tabs!)
                if k in (4, 8, 12):
                    ym = 0.5 * (y0o + y1o) + sy * 9.0
                    zm = 0.5 * (z0o + z1o)
                    beam((ex - 14.0, ym, zm), (ex + 14.0, ym, zm), 10.0, 10.0, 'Titanium')
                # Inner dark bezel lip framing the portal sheet cleanly (zero gap!)
                beam((ex, y0i - sy * 1.5, z0i), (ex, y1i - sy * 1.5, z1i), 18.0, 8.0, 'Basalt')
                beam((ex, y0i - sy * 4.0, z0i), (ex, y1i - sy * 4.0, z1i), 6.0, 4.0, 'Ice')

        # Sculpted dark Basalt + Brass crown keystone arch cap (replaces floating white cube!)
        box((ex, ey, ez + 258.0), (48.0, 62.0, 24.0), 'Basalt')
        box((ex, ey, ez + 271.0), (38.0, 46.0, 10.0), 'Brass')
        oct_prism(ex, ey, ez + 240.0, ez + 248.0, 14.0, 18.0, 'Basalt', 6, 0.0)
        oct_prism(ex, ey, ez + 236.0, ez + 242.0, 8.0, 10.0, 'Ice', 6, 0.0)

        # Single seamless arch-matched portal energy sheet (ZERO horizontal seams or bars!)
        left_in, right_in = inner_profile[0], inner_profile[1]
        n_p = len(left_in)
        poly_loop = []
        for k in range(n_p):
            yl, zl = left_in[k]
            if k == 0:
                zl = ez + 8.5
            elif k == n_p - 1:
                zl = ez + 248.0
            poly_loop.append((yl - 2.0, zl))
        for k in range(n_p - 1, -1, -1):
            yr, zr = right_in[k]
            if k == 0:
                zr = ez + 8.5
            elif k == n_p - 1:
                zr = ez + 248.0
            poly_loop.append((yr + 2.0, zr))
        prism(
            [(ex - 2.5, y, z) for y, z in poly_loop],
            [(ex + 2.5, y, z) for y, z in poly_loop],
            'Ice',
        )
        # Sculpted diagonal base buttresses grounding blades smoothly into collar
        for sy in (-1.0, 1.0):
            beam((ex, ey + sy * 92.0, ez + 8.0), (ex, ey + sy * 104.0, ez + 58.0), 26.0, 18.0, 'Basalt')
            beam((ex, ey + sy * 96.0, ez + 8.0), (ex, ey + sy * 106.0, ez + 54.0), 10.0, 6.0, 'Brass')

        # Exit receiver ring on high overhang deck
        rx, ry, rz = exit_pos
        oct_prism(rx, ry, rz, rz + 3.2, 82.0, 82.0, 'Basalt', 12, pi / 12.0)
        oct_prism(rx, ry, rz + 3.2, rz + 5.8, 66.0, 66.0, 'Brass', 12, pi / 12.0)
        oct_prism(rx, ry, rz + 5.8, rz + 6.8, 52.0, 52.0, 'Basalt', 12, pi / 12.0)
        arc((rx, ry, rz + 6.6), 46.0, 6.0, 1.6, 'Ice', n=32)

    def torch_pillar(bx, by, bz):
        """Carved diamond-top stone torch pillar flanking Railgun accelerator lip."""
        oct_prism(bx, by, bz, bz + 16.0, 28.0, 28.0, 'Basalt', 8, pi / 8.0)
        oct_prism(bx, by, bz + 16.0, bz + 106.0, 20.0, 20.0, 'Rainstone', 8, pi / 8.0)
        # Fluted vertical Brass corner strips
        for k in range(4):
            a = k * pi * 0.5 + pi * 0.25
            box((bx + cos(a) * 19.0, by + sin(a) * 19.0, bz + 62.0), (5.0, 5.0, 84.0), 'Brass')
        # Stepped flared brazier capital
        oct_prism(bx, by, bz + 106.0, bz + 118.0, 25.0, 25.0, 'Stone', 8, pi / 8.0)
        oct_prism(bx, by, bz + 118.0, bz + 128.0, 30.0, 30.0, 'Brass', 8, pi / 8.0)
        oct_prism(bx, by, bz + 128.0, bz + 134.0, 24.0, 24.0, 'Basalt', 8, pi / 8.0)
        # Sculpted hovering octahedron diamond beacon (AmberPaint + Halo core tips)
        cz = bz + 158.0
        r = 21.0
        hh = 28.0
        pts = [
            (bx + r, by, cz), (bx, by + r, cz), (bx - r, by, cz), (bx, by - r, cz),
            (bx, by, cz + hh), (bx, by, cz - hh),
        ]
        fs = [
            (0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4),
            (1, 0, 5), (2, 1, 5), (3, 2, 5), (0, 3, 5),
        ]
        poly(pts, fs, 'AmberPaint')
        # Tilted octagonal Brass retaining frame hugging the diamond crystal
        for k in range(4):
            a = k * pi * 0.5
            p_eq = (bx + cos(a) * (r + 4.0), by + sin(a) * (r + 4.0), cz)
            p_eq2 = (bx + cos(a + pi * 0.5) * (r + 4.0), by + sin(a + pi * 0.5) * (r + 4.0), cz)
            beam(p_eq, p_eq2, 3.2, 3.2, 'Brass')
            beam(p_eq, (bx, by, cz + hh + 3.0), 2.6, 2.6, 'Brass')
            beam(p_eq, (bx, by, cz - hh - 3.0), 2.6, 2.6, 'Brass')
        oct_prism(bx, by, cz - 1.5, cz + 1.5, r + 2.2, r + 2.2, 'Halo', 8, pi / 8.0)

    # -------------------------------------------------------------------------
    # 1. Lower Main Arena Deck (Z = 0, X: -680..680, Y: -1020..660)
    # -------------------------------------------------------------------------
    deck(0.0, -180.0, 0.0, 1360.0, 1680.0, accent='Brass', keel_pod=True, tile_target=330.0)
    # Subtle structural recessed inlay channels matching C++ seam lines (no checkerboard)
    for sx in (-1.0, 1.0):
        box((sx * 320.0, -180.0, 0.4), (10.0, 1600.0, 0.8), 'Basalt')
        box((sx * 520.0, -180.0, 0.4), (8.0, 1560.0, 0.8), 'Basalt')
    box((0.0, -180.0, 0.4), (1290.0, 12.0, 0.8), 'Basalt')

    # Central Beveled 3-Pad Trapezoidal Kiosk (0, -180, 0)
    kx, ky = 0.0, -180.0
    oct_prism(kx, ky, 0.0, 14.0, 142.0, 166.0, 'Basalt', 8, pi / 8.0)
    prism(
        [(kx - 118.0, ky - 138.0, 14.0), (kx + 118.0, ky - 138.0, 14.0),
         (kx + 118.0, ky + 138.0, 14.0), (kx - 118.0, ky + 138.0, 14.0)],
        [(kx - 78.0, ky - 92.0, 52.0), (kx + 78.0, ky - 92.0, 52.0),
         (kx + 78.0, ky + 92.0, 52.0), (kx - 78.0, ky + 92.0, 52.0)],
        'Titanium',
    )
    box((kx, ky, 55.0), (144.0, 174.0, 7.0), 'Brass')
    box((kx, ky, 59.5), (110.0, 138.0, 3.0), 'Basalt')
    arc((kx, ky, 61.5), 44.0, 7.0, 2.0, 'Halo', n=24)
    # 3 angled beveled golden launch-chevron bezels facing -X, +X, +Y
    for side in (-1.0, 1.0):
        tilted_box_x(kx + side * 102.0, ky, 33.0, 58.0, 124.0, 12.0, side * 36.0, 'Basalt')
        tilted_box_x(kx + side * 104.5, ky, 36.0, 44.0, 98.0, 6.0, side * 36.0, 'Brass')
        tilted_box_x(kx + side * 106.2, ky, 38.2, 24.0, 54.0, 3.0, side * 36.0, 'Sunset')
    tilted_box_y(kx, ky + 122.0, 33.0, 124.0, 58.0, 12.0, -36.0, 'Basalt')
    tilted_box_y(kx, ky + 124.5, 36.0, 98.0, 44.0, 6.0, -36.0, 'Brass')
    tilted_box_y(kx, ky + 126.2, 38.2, 54.0, 24.0, 3.0, -36.0, 'Sunset')

    # Ornate twin-bladed golden teleporter arch -> high overhang deck
    golden_teleporter((-460.0, 220.0, 0.0), (-220.0, -1380.0, 520.0))

    # Slanted golden Railgun accelerator lip facing +Y void gap (crisp AmberPaint, no peach-white glare!)
    tilted_box_y(0.0, 595.0, 18.0, 232.0, 142.0, 18.0, 22.0, 'Basalt')
    tilted_box_y(0.0, 597.0, 25.5, 206.0, 118.0, 6.0, 22.0, 'Brass')
    for off in (-36.0, 0.0, 36.0):
        tilted_box_y(0.0, 597.0 + off * 0.92, 28.0 + off * 0.37, 162.0, 18.0, 3.0, 22.0, 'Basalt')
        tilted_box_y(0.0, 597.0 + off * 0.92, 29.8 + off * 0.37, 146.0, 10.0, 2.2, 22.0, 'AmberPaint')
    torch_pillar(-240.0, 580.0, 0.0)
    torch_pillar(240.0, 580.0, 0.0)

    # Green slug ammo crates flanking accelerator approach
    for sx in (-1.0, 1.0):
        ax, ay = sx * 165.0, 430.0
        box((ax, ay, 18.0), (38.0, 38.0, 36.0), 'Basalt')
        box((ax, ay, 37.5), (34.0, 34.0, 3.0), 'Titanium')
        box((ax, ay, 18.0), (40.0, 22.0, 18.0), 'Olive')
        box((ax, ay, 18.0), (41.0, 12.0, 8.0), 'Jade')

    # -------------------------------------------------------------------------
    # 2. Suspended East Steel Catwalk & T-Spur (Z = 0)
    # -------------------------------------------------------------------------
    deck(960.0, -90.0, 0.0, 220.0, 1260.0, accent='Brass', keel_pod=False, tile_target=220.0)
    deck(765.0, -180.0, 0.0, 170.0, 220.0, accent='Brass', keel_pod=False, tile_target=170.0)
    # Longitudinal under-truss spine tying East catwalk together
    box((960.0, -90.0, -76.0), (26.0, 1220.0, 20.0), 'Basalt')
    for y_st in (-600.0, -300.0, 0.0, 300.0, 480.0):
        beam((895.0, y_st, -34.0), (960.0, y_st, -76.0), 14.0, 14.0, 'Titanium')
        beam((1025.0, y_st, -34.0), (960.0, y_st, -76.0), 14.0, 14.0, 'Titanium')
    # Shielded catwalk light-guard baffles (chamfered open steel cowls + recessed strip lights)
    for yp in (-440.0, 120.0):
        # Chamfered outer cowl spine
        box((1068.0, yp, 40.0), (14.0, 224.0, 76.0), 'Basalt')
        box((1060.0, yp, 82.0), (34.0, 228.0, 10.0), 'Titanium')
        box((1045.0, yp, 75.0), (10.0, 224.0, 12.0), 'Basalt')
        # End stanchions & mid louver frames
        for dy in (-104.0, -34.0, 34.0, 104.0):
            box((1058.0, yp + dy, 40.0), (16.0, 10.0, 78.0), 'Basalt')
        box((1060.0, yp, 48.0), (4.0, 194.0, 22.0), 'Ice')
        box((1054.0, yp, 22.0), (6.0, 206.0, 8.0), 'Brass')

    # -------------------------------------------------------------------------
    # 3. Upper Overhang Deck (Y=-1520, Z=520) + Curved Ribbed Concrete Canopy
    # -------------------------------------------------------------------------
    deck(0.0, -1520.0, 520.0, 980.0, 620.0, accent='Brass', keel_pod=True, tile_target=280.0)

    # Crimson-accented stone back wall (Y=-1830, thick 44, Z: 520..940)
    box((0.0, -1830.0, 730.0), (880.0, 44.0, 420.0), 'Rainstone')
    # Stepped plinth base & upper cornice
    box((0.0, -1820.0, 538.0), (900.0, 62.0, 36.0), 'Stone')
    box((0.0, -1822.0, 922.0), (908.0, 58.0, 32.0), 'Basalt')
    # Recessed crimson bays between 4 vertical stone buttresses (headers tucked cleanly under canopy!)
    for bx in (-380.0, -130.0, 130.0, 380.0):
        box((bx, -1800.0, 718.0), (54.0, 26.0, 344.0), 'Stone')
        box((bx, -1786.0, 718.0), (22.0, 12.0, 326.0), 'Keel')
        box((bx, -1798.0, 888.0), (58.0, 32.0, 20.0), 'Basalt')
    for rx_bay in (-255.0, 0.0, 255.0):
        box((rx_bay, -1806.0, 718.0), (174.0, 8.0, 286.0), 'Oxide')
        box((rx_bay, -1801.0, 718.0), (144.0, 4.0, 240.0), 'Vermilion')
        # Horizontal industrial louver bars & center rib relieving flat crimson bays
        for lz in (626.0, 672.0, 718.0, 764.0, 810.0):
            box((rx_bay, -1797.5, lz), (146.0, 6.0, 6.0), 'Basalt')
        box((rx_bay, -1797.5, 718.0), (10.0, 6.0, 244.0), 'Basalt')
        box((rx_bay, -1798.0, 582.0), (168.0, 10.0, 12.0), 'Brass')
        box((rx_bay, -1798.0, 854.0), (168.0, 10.0, 12.0), 'Brass')

    # Sweeping ribbed curved concrete canopy overhanging Y:-1840..-1430, Z=860..1080
    # Clears jump-pad landing zone Y=-1340 completely!
    nx_can = 16
    ny_can = 4
    y_back, y_front = -1845.0, -1425.0

    def canopy_pt(u, v, thickness=0.0):
        """u in [-1, 1] across X; v in [0, 1] from back wall to front lip."""
        xx = u * 492.0
        yy = y_back + v * (y_front - y_back) + (u * u) * 34.0 * v
        zz = 875.0 + v * 112.0 + (u * u) * 96.0 - 24.0 * (v * (1.0 - v))
        return (xx, yy, zz + thickness)

    for ix in range(nx_can):
        u0 = -1.0 + 2.0 * ix / nx_can
        u1 = -1.0 + 2.0 * (ix + 1) / nx_can
        for iy in range(ny_can):
            v0 = iy / ny_can
            v1 = (iy + 1) / ny_can
            bot = [canopy_pt(u0, v0, 0.0), canopy_pt(u1, v0, 0.0), canopy_pt(u1, v1, 0.0), canopy_pt(u0, v1, 0.0)]
            top = [canopy_pt(u0, v0, 28.0), canopy_pt(u1, v0, 28.0), canopy_pt(u1, v1, 28.0), canopy_pt(u0, v1, 28.0)]
            # Unified Ceramica soffit avoids alternating checkerboard facet contrast
            prism(bot, top, 'Ceramica')
        # Leading-edge dark aerodynamic fascia lip
        p0 = canopy_pt(u0, 1.0, 14.0)
        p1 = canopy_pt(u1, 1.0, 14.0)
        beam(p0, p1, 24.0, 44.0, 'Basalt')
        beam((p0[0], p0[1] + 10.0, p0[2] + 22.0), (p1[0], p1[1] + 10.0, p1[2] + 22.0), 10.0, 8.0, 'Brass')

    # 7 sweeping curved Keel frame ribs underneath canopy (cleanly seated flush against back cornice)
    for ir in range(-3, 4):
        uu = ir / 3.0
        for iy in range(ny_can):
            v0 = iy / ny_can
            v1 = (iy + 1) / ny_can
            a = canopy_pt(uu, v0, -14.0)
            b = canopy_pt(uu, v1, -14.0)
            beam(a, b, 22.0, 32.0, 'Keel')

    # 3 hooded angled spotlight fixtures mounted directly under ribs with flanges, yokes & lenses
    for xs in (-220.0, 0.0, 220.0):
        # Bolted ceiling flange seated flush into canopy soffit
        top_anchor = canopy_pt(xs / 492.0, 0.84, -2.0)
        box((xs, top_anchor[1], top_anchor[2] - 4.0), (38.0, 38.0, 10.0), 'Basalt')
        box((xs, top_anchor[1], top_anchor[2] - 10.0), (26.0, 26.0, 6.0), 'Titanium')
        # Gimbal yoke arms gripping the lamp barrel
        org = V((xs, top_anchor[1], top_anchor[2] - 34.0))
        tube((xs, top_anchor[1], top_anchor[2] - 10.0), (xs, top_anchor[1], org.z + 18.0), 7.0, 'Basalt', 12)
        for sx_y in (-1.0, 1.0):
            box((xs + sx_y * 24.0, org.y, org.z + 6.0), (6.0, 10.0, 26.0), 'Titanium')
        # Angled cylindrical hood aiming down toward armor pedestal (0, -1680, 540)
        tgt = V((xs * 0.45, -1680.0, 550.0))
        d = (tgt - org).normalized()
        tube(org - d * 14.0, org + d * 24.0, 22.0, 'Basalt', 16, 28.0)
        tube(org + d * 24.0, org + d * 28.0, 28.0, 'Titanium', 16, 30.0)
        tube(org + d * 14.0, org + d * 23.0, 21.0, 'Halo', 16, 21.0)

    # Armor pedestal centered beneath awning
    oct_prism(0.0, -1680.0, 520.0, 536.0, 62.0, 62.0, 'Basalt', 8, pi / 8.0)
    oct_prism(0.0, -1680.0, 536.0, 548.0, 50.0, 50.0, 'Titanium', 8, pi / 8.0)
    oct_prism(0.0, -1680.0, 548.0, 551.5, 44.0, 44.0, 'Brass', 8, pi / 8.0)
    arc((0.0, -1680.0, 552.0), 36.0, 5.0, 1.5, 'Halo', n=24)

    # -------------------------------------------------------------------------
    # 4. Void-Isolated Rear Railgun Island (Y=+1480, Z=240; 480 cm void gap!)
    # -------------------------------------------------------------------------
    deck(0.0, 1480.0, 240.0, 760.0, 680.0, accent='Ice', keel_pod=True, tile_target=260.0)
    # Sculpted rear crown rail (Y=1806, Z: 240..356)
    box((0.0, 1806.0, 250.0), (452.0, 34.0, 20.0), 'Basalt')
    for sx_post in (-210.0, -105.0, 0.0, 105.0, 210.0):
        box((sx_post, 1806.0, 300.0), (24.0, 28.0, 98.0), 'Titanium')
    box((0.0, 1806.0, 298.0), (416.0, 14.0, 62.0), 'Basalt')
    box((0.0, 1806.0, 351.0), (460.0, 30.0, 10.0), 'Titanium')
    box((0.0, 1806.0, 357.0), (430.0, 10.0, 4.0), 'Ice')

    # -------------------------------------------------------------------------
    # 5. Compact Floating Quad Damage Island (X=-1080, Y=-340, Z=260)
    # -------------------------------------------------------------------------
    deck(-1080.0, -340.0, 260.0, 420.0, 480.0, accent='Brass', keel_pod=True, tile_target=220.0)
    # Twin tilted side bounce fins (28 deg outward/upward — sculpted chevrons, no white blowout)
    for sx in (-1.0, 1.0):
        fx = -1080.0 + sx * 238.0
        tilted_box_x(fx, -340.0, 286.0, 94.0, 172.0, 16.0, sx * -28.0, 'Basalt')
        tilted_box_x(fx + sx * 2.0, -340.0, 296.0, 74.0, 146.0, 6.0, sx * -28.0, 'Brass')
        tilted_box_x(fx + sx * 3.0, -340.0, 300.0, 56.0, 122.0, 4.0, sx * -28.0, 'Basalt')
        for dy in (-36.0, 0.0, 36.0):
            tilted_box_x(fx + sx * 4.0, -340.0 + dy, 302.5, 40.0, 14.0, 3.0, sx * -28.0, 'AmberPaint')
        tilted_box_x(fx + sx * 4.5, -340.0, 303.5, 44.0, 6.0, 2.5, sx * -28.0, 'Sunset')
        # Heavy gusseted support brackets anchoring BOTH tilted fins cleanly underneath deck tray
        for dy in (-60.0, 60.0):
            beam((-1080.0 + sx * 204.0, -340.0 + dy, 228.0), (fx + sx * 16.0, -340.0 + dy, 272.0), 16.0, 16.0, 'Titanium')
            beam((-1080.0 + sx * 204.0, -340.0 + dy, 250.0), (fx - sx * 18.0, -340.0 + dy, 262.0), 12.0, 12.0, 'Basalt')
        # Close trim notch cleanly beneath each bounce fin
        box((-1080.0 + sx * 212.0, -340.0, 248.0), (14.0, 178.0, 24.0), 'Basalt')

    # -------------------------------------------------------------------------
    # 6. Distant Orbital Space-Frame Rings & Safe Background Asteroids
    # -------------------------------------------------------------------------
    for s in (-1.0, 1.0):
        cx = s * 4600.0
        arc((cx, 0.0, 120.0), 1080.0, 110.0, 96.0, 'Basalt', axis='X', n=72)
        arc((cx, 0.0, 120.0), 1004.0, 34.0, 72.0, 'Titanium', axis='X', n=72)
        arc((cx, 0.0, 120.0), 968.0, 18.0, 36.0, 'Sunset', axis='X', n=72)
        for i in range(12):
            a = tau * i / 12.0
            arc((cx, 0.0, 120.0), 1125.0, 88.0, 152.0, 'Titanium', a - 0.12, a + 0.12, 6, 'X')
            arc((cx, 0.0, 120.0), 1185.0, 26.0, 48.0, 'Ice', a - 0.04, a + 0.04, 4, 'X')

    # Safe background asteroids strictly outside playable bounds (pad=900) & camera corridors
    protected = h.row_bounds(ctx.rows, pad=900.0)
    if protected:
        protected.append((
            min(b[0] for b in protected) - 300.0, max(b[1] for b in protected) + 300.0,
            min(b[2] for b in protected) - 300.0, max(b[3] for b in protected) + 300.0,
            min(b[4] for b in protected) - 300.0, max(b[5] for b in protected) + 600.0,
        ))
    # Keep distant orbital rings clear
    for s in (-1.0, 1.0):
        protected.append((s * 4600.0 - 250.0, s * 4600.0 + 250.0, -1450.0, 1450.0, -1350.0, 1550.0))
    # Keep UE5 camera view frustum zones clear (Views[0], Views[1], and behind canopy wall!)
    protected.append((-450.0, 250.0, -1400.0, -600.0, -200.0, 500.0))
    protected.append((1050.0, 2200.0, -1800.0, -600.0, 400.0, 1400.0))
    protected.append((-1200.0, 1200.0, -3600.0, -1700.0, 200.0, 1400.0))

    rng = ctx.rng
    rock_mats = ('Stone', 'Slate', 'Regolith')

    def craggy_asteroid(cx, cy, cz, radius, m_rock):
        """Multi-faceted irregular closed asteroid boulder (no flat inverted cone tops)."""
        n_lon = 7
        rings_lat = (-0.52, -0.14, 0.24, 0.56)
        sx_r = rng.uniform(0.82, 1.32)
        sy_r = rng.uniform(0.78, 1.24)
        sz_r = rng.uniform(0.68, 1.12)
        p1 = rng.uniform(0.0, tau)
        p2 = rng.uniform(0.0, tau)
        verts_local = []
        # Bottom pole
        verts_local.append((cx + rng.uniform(-0.18, 0.18) * radius,
                            cy + rng.uniform(-0.18, 0.18) * radius,
                            cz - radius * sz_r * rng.uniform(0.86, 1.12)))
        for li, lat in enumerate(rings_lat):
            rl = cos(lat * pi * 0.5)
            zl = sin(lat * pi * 0.5) * sz_r
            for k in range(n_lon):
                ang = tau * k / n_lon + li * 0.28
                jit = 1.0 + 0.19 * sin(2.0 * ang + p1) + 0.14 * cos(3.0 * ang + p2 + li)
                verts_local.append((
                    cx + cos(ang) * radius * rl * sx_r * jit,
                    cy + sin(ang) * radius * rl * sy_r * jit,
                    cz + radius * zl * (1.0 + 0.10 * sin(ang + p1)),
                ))
        # Top pole
        verts_local.append((cx + rng.uniform(-0.18, 0.18) * radius,
                            cy + rng.uniform(-0.18, 0.18) * radius,
                            cz + radius * sz_r * rng.uniform(0.84, 1.10)))
        top_idx = len(verts_local) - 1
        fs = []
        # Bottom cap fan
        for k in range(n_lon):
            fs.append((0, 1 + (k + 1) % n_lon, 1 + k))
        # Quad/tri side bands
        for li in range(len(rings_lat) - 1):
            b0 = 1 + li * n_lon
            b1 = b0 + n_lon
            for k in range(n_lon):
                kn = (k + 1) % n_lon
                fs.append((b0 + k, b0 + kn, b1 + kn, b1 + k))
        # Top cap fan
        last = 1 + (len(rings_lat) - 1) * n_lon
        for k in range(n_lon):
            fs.append((top_idx, last + k, last + (k + 1) % n_lon))
        poly(verts_local, fs, m_rock)

    for i in range(44):
        r = rng.uniform(85.0, 390.0)
        for attempt in range(48):
            theta = i * 2.39996 + attempt * 0.618034
            rad = rng.uniform(5200.0 + attempt * 60.0, 14200.0 + attempt * 60.0)
            x = rad * cos(theta)
            y = rad * sin(theta)
            z = rng.uniform(-4400.0, 820.0)
            cand = h.asteroid_box(x, y, z, r * 1.25)
            if not any(h.box_overlaps(cand, b) for b in protected):
                craggy_asteroid(x, y, z, r, rock_mats[i % 3])
                break
