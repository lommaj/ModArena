"""Wave-3 PBR architectural pass for Deck16 (UT99 DM-Deck16][ — Acid-Vat Hangar).

Coordinates are Unreal centimetres before Scenes.py mirrors Y.
Symmetric 45° vaulted steel hangar, heavy H-beam + knee-brace supports grounding
EVERY gantry/catwalk/ramp (incl. upper-left 2nd-tier gantry X=-1320, Z=520),
deep multi-layer toxic acid vat (NO neon mint blowout!), Packing cover crates,
and tucked ribbed escape teleporter booths.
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
    # Material registration (all allowed M_SC_* / MI_SC_* slots only)
    # -------------------------------------------------------------------------
    def mat(name, rgb, metal=0.12, rough=0.52, emit=0.0):
        if name not in bpy.data.materials:
            h.color(name, rgb, metal, rough, emit)
        elif name not in ctx.palette:
            ctx.palette[name] = [*rgb, metal, rough, emit]

    mat('Keel', (0.286, 0.351, 0.425), 0.57, 0.36)
    mat('Rainstone', (0.37, 0.409, 0.445), 0.09, 0.55)
    mat('Ceramica', (0.78, 0.761, 0.70), 0.26, 0.36)
    mat('Packing', (0.48, 0.38, 0.26), 0.02, 0.82)

    mat('Basalt', (0.047, 0.06, 0.089), 0.54, 0.38)
    mat('Titanium', (0.26, 0.324, 0.40), 0.66, 0.32)
    mat('Brass', (0.68, 0.325, 0.094), 0.69, 0.34)
    mat('Slate', (0.075, 0.154, 0.18), 0.14, 0.61)
    mat('Oxide', (0.36, 0.096, 0.045), 0.26, 0.49)
    mat('Vermilion', (0.58, 0.061, 0.026), 0.33, 0.38)
    mat('Rose', (1.0, 0.073, 0.036), 0.04, 0.29, 3.0)
    mat('AmberPaint', (0.92, 0.40, 0.038), 0.24, 0.38)
    mat('Ivory', (0.92, 0.86, 0.74), 0.04, 0.35, 0.0)
    mat('Halo', (1.0, 0.87, 0.60), 0.04, 0.29, 4.0)
    mat('Sunset', (1.0, 0.385, 0.075), 0.04, 0.29, 3.0)
    mat('Olive', (0.19, 0.24, 0.086), 0.045, 0.77)
    mat('Leaf', (0.14, 0.27, 0.059), 0.045, 0.77)
    mat('Verdigris', (0.034, 0.196, 0.18), 0.045, 0.77)
    mat('Lagoon', (0.026, 0.235, 0.21), 0.29, 0.28)
    mat('Jade', (0.015, 0.90, 0.65), 0.10, 0.20, 2.5)
    mat('Signal', (0.055, 0.83, 1.0), 0.04, 0.29, 5.0)

    # -------------------------------------------------------------------------
    # Local geometry helpers
    # -------------------------------------------------------------------------
    def slab_z(cx, cy, z_top, sx, sy, thick, m):
        box((cx, cy, z_top - thick * 0.5), (sx, sy, thick), m)

    def h_column(x, y, z0, z1, size=36.0, m='Basalt', plate_m='Titanium', brace_dirs=()):
        """Structural steel H-beam column with bolted base/cap plates and knee braces."""
        hh = z1 - z0
        zc = (z0 + z1) * 0.5
        flange = max(8.0, size * 0.24)
        web = max(6.0, size * 0.22)
        # H-beam cross section
        box((x, y, zc), (web, size - flange * 2.0, hh), m)
        for s in (-1.0, 1.0):
            box((x, y + s * (size - flange) * 0.5, zc), (size, flange, hh), m)
        # Baseplate & cap plate
        box((x, y, z0 + 5.0), (size + 22.0, size + 22.0, 10.0), plate_m)
        box((x, y, z1 - 5.0), (size + 18.0, size + 18.0, 10.0), plate_m)
        # Optional diagonal knee-brace trusses into underside girders
        for dx, dy in brace_dirs:
            brace_len = 86.0
            brace_drop = 86.0
            p0 = (x + dx * (size * 0.45), y + dy * (size * 0.45), z1 - brace_drop)
            p1 = (x + dx * brace_len, y + dy * brace_len, z1 - 8.0)
            beam(p0, p1, 16.0, 18.0, m)

    def steel_deck(cx, cy, z_top, sx, sy, deck_mat='Keel', accent='Brass'):
        thick = 34.0
        slab_z(cx, cy, z_top, sx, sy, thick, deck_mat)
        # Deep recessed girder belly
        slab_z(cx, cy, z_top - thick, max(40.0, sx - 44.0), max(40.0, sy - 44.0), 28.0, 'Basalt')
        for s in (-1.0, 1.0):
            box((cx + s * (sx * 0.5 + 5.0), cy, z_top - 15.0), (10.0, sy + 14.0, 30.0), 'Basalt')
            box((cx + s * (sx * 0.5 + 11.0), cy, z_top - 3.5), (3.5, sy - 6.0, 4.5), accent)
            box((cx, cy + s * (sy * 0.5 + 5.0), z_top - 15.0), (sx + 14.0, 10.0, 30.0), 'Basalt')
            box((cx, cy + s * (sy * 0.5 + 11.0), z_top - 3.5), (sx - 6.0, 3.5, 4.5), accent)

    def ramp_solid(p0, p1, width, thick=24.0, deck_mat='Keel', side_mat='Basalt', trim_mat='Brass'):
        a = V(p0)
        b = V(p1)
        d = b - a
        horiz = V((d.x, d.y, 0.0))
        lh = horiz.length
        if lh < 1e-4:
            return
        side = V((-horiz.y / lh, horiz.x / lh, 0.0))
        hw = width * 0.5
        dn = V((0.0, 0.0, -thick))
        bot = [a - side * hw + dn, b - side * hw + dn, b + side * hw + dn, a + side * hw + dn]
        top = [a - side * hw, b - side * hw, b + side * hw, a + side * hw]
        prism(bot, top, deck_mat)
        # Heavy box-girder side stringers + subtle non-blown-out trim strip
        for s in (-1.0, 1.0):
            off = side * (s * (hw + 7.0))
            beam(a + off + V((0, 0, -thick * 0.65)), b + off + V((0, 0, -thick * 0.65)), 14.0, thick + 14.0, side_mat)
            beam(a + side * (s * (hw + 14.5)) + V((0, 0, -4.0)), b + side * (s * (hw + 14.5)) + V((0, 0, -4.0)), 3.0, 5.0, trim_mat)
        # Perforated grating cross-ribs (clean industrial texture rhythm)
        n_ribs = max(4, int(round(d.length / 72.0)))
        for k in range(1, n_ribs):
            mid = a.lerp(b, k / n_ribs) + V((0, 0, 0.6))
            beam(mid - side * (hw - 6.0), mid + side * (hw - 6.0), 8.0, 1.2, 'Titanium')

    def packing_crate(cx, cy, z0, sx, sy, sz):
        """Industrial Packing crate with steel angle-iron corner frames & X-bracing."""
        zc = z0 + sz * 0.5
        box((cx, cy, zc), (sx - 8.0, sy - 8.0, sz - 6.0), 'Packing')
        # Top & bottom steel frame collars
        box((cx, cy, z0 + 4.0), (sx + 4.0, sy + 4.0, 8.0), 'Basalt')
        box((cx, cy, z0 + sz - 4.0), (sx + 4.0, sy + 4.0, 8.0), 'Basalt')
        # 4 corner steel angle posts
        for ex in (-1.0, 1.0):
            for ey in (-1.0, 1.0):
                box((cx + ex * (sx * 0.5 - 2.0), cy + ey * (sy * 0.5 - 2.0), zc), (10.0, 10.0, sz), 'Basalt')
        # Diagonal recessed bracing ribs on all 4 vertical faces
        for side in (-1.0, 1.0):
            beam((cx - sx * 0.42, cy + side * (sy * 0.5 - 1.5), z0 + 12.0),
                 (cx + sx * 0.42, cy + side * (sy * 0.5 - 1.5), z0 + sz - 12.0), 6.0, 7.0, 'Titanium')
            beam((cx + side * (sx * 0.5 - 1.5), cy - sy * 0.42, z0 + 12.0),
                 (cx + side * (sx * 0.5 - 1.5), cy + sy * 0.42, z0 + sz - 12.0), 6.0, 7.0, 'Titanium')

    def lift_column(bx, by, z0, height, accent='AmberPaint'):
        top_h = height - 4.0  # Keep upper guide header cleanly below Z_catwalk so zero coplanar patch
        for sx in (-1.0, 1.0):
            box((bx + sx * 74.0, by, z0 + top_h * 0.5), (16.0, 18.0, top_h), 'Basalt')
            box((bx + sx * 65.0, by, z0 + top_h * 0.5), (4.0, 8.0, top_h - 16.0), 'Titanium')
        box((bx, by, z0 + 10.0), (144.0, 144.0, 20.0), 'Basalt')
        box((bx, by, z0 + 21.5), (118.0, 118.0, 3.5), accent)
        box((bx, by, z0 + top_h - 8.0), (160.0, 160.0, 14.0), 'Basalt')
        box((bx, by - 68.0, z0 + top_h * 0.5), (8.0, 8.0, top_h - 24.0), accent)

    def ribbed_teleporter(entry, accent_slit='Verdigris', core_glow='Jade', back_y_dir=-1.0):
        """Compact ribbed cylindrical escape booth tucked cleanly against its wall."""
        ex, ey, ez = entry
        booth_r = 96.0
        booth_h = 228.0
        # 7 vertical ribs tucked tightly along the back semicircle (-Y when back_y_dir=-1)
        for i in range(7):
            deg = (i - 3) * 26.0 + (-90.0 if back_y_dir < 0 else 90.0)
            rad = radians(deg)
            rx = ex + cos(rad) * booth_r
            ry = ey + sin(rad) * booth_r
            box((rx, ry, ez + booth_h * 0.5), (22.0, 18.0, booth_h), 'Keel', yaw=rad)
            # Subtle inner recessed slit (NOT poking bright cyan into the acid vat!)
            sx_r = ex + cos(rad) * (booth_r - 12.0)
            sy_r = ey + sin(rad) * (booth_r - 12.0)
            box((sx_r, sy_r, ez + booth_h * 0.5), (5.0, 8.0, booth_h - 34.0), accent_slit, yaw=rad)
            if i in (2, 3, 4):
                box((sx_r - cos(rad) * 2.5, sy_r - sin(rad) * 2.5, ez + booth_h * 0.5),
                    (2.5, 4.0, booth_h - 56.0), core_glow, yaw=rad)
        # Canopy hood cap tucked flush behind wall line
        box((ex, ey + back_y_dir * 46.0, ez + booth_h + 6.0), (192.0, 112.0, 16.0), 'Basalt')
        box((ex, ey + back_y_dir * 4.0, ez + booth_h + 15.0), (180.0, 16.0, 6.0), 'Titanium')
        # Carved circular floor pad
        tube((ex, ey, ez), (ex, ey, ez + 4.0), 82.0, 'Basalt', 20, 80.0)
        arc((ex, ey, ez + 4.8), 64.0, 8.0, 1.8, core_glow, n=24)
        # Subtle recessed energy core sheet framed by dark containment bars
        box((ex, ey + back_y_dir * 52.0, ez + 106.0), (108.0, 6.0, 188.0), accent_slit)
        for dx_bar in (-30.0, 0.0, 30.0):
            box((ex + dx_bar, ey + back_y_dir * 48.0, ez + 106.0), (4.0, 4.0, 178.0), core_glow)
        for dz_bar in (56.0, 106.0, 156.0):
            box((ex, ey + back_y_dir * 46.0, ez + dz_bar), (114.0, 8.0, 5.0), 'Basalt')

    # -------------------------------------------------------------------------
    # 1. Symmetric 45° Vaulted Industrial Steel Hangar (3800 x 3400 x 1500 cm)
    # -------------------------------------------------------------------------
    # Flat crown ceiling slab (X: -1280..1280, Z: 1500..1548)
    box((0.0, 0.0, 1524.0), (2580.0, 3448.0, 48.0), 'Basalt')
    # Subtle recessed Keel ceiling infill panels between transverse ribs
    for yb in (-1470.0, -930.0, -310.0, 310.0, 930.0, 1470.0):
        box((0.0, yb, 1497.0), (2480.0, 520.0, 6.0), 'Slate')

    # Vertical side walls + North/South end walls + EXACT 45° upper haunches
    for s in (-1.0, 1.0):
        # Side vertical walls (X = ±1900, Z: -240..860)
        box((s * 1900.0, 0.0, 310.0), (48.0, 3448.0, 1100.0), 'Rainstone')
        box((s * 1872.0, 0.0, -140.0), (12.0, 3400.0, 200.0), 'Basalt')
        box((s * 1872.0, 0.0, 680.0), (14.0, 3400.0, 320.0), 'Keel')
        # North & South end walls (Y = ±1700, Z: -240..1500)
        box((0.0, s * 1700.0, 630.0), (3848.0, 48.0, 1740.0), 'Rainstone')
        # Horizontal industrial end-wall stringcourses & overhead pipe runs WITH elbows & wall returns!
        for zp in (960.0, 1140.0):
            tube((-1680.0, s * 1648.0, zp), (1680.0, s * 1648.0, zp), 20.0, 'Titanium', 12)
            for xp in (-1660.0, -1240.0, -620.0, 0.0, 620.0, 1240.0, 1660.0):
                tube((xp - 14.0, s * 1648.0, zp), (xp + 14.0, s * 1648.0, zp), 29.0, 'Basalt', 12)
            # Bolted elbow returns grounding BOTH pipe ends cleanly into the end walls!
            for sx_e in (-1.0, 1.0):
                xe = sx_e * 1680.0
                tube((xe, s * 1648.0, zp), (xe, s * 1690.0, zp), 24.0, 'Basalt', 12)
                box((xe, s * 1676.0, zp), (68.0, 14.0, 68.0), 'Basalt')
                if zp < 1000.0:
                    # Continuous vertical feed riser descending into bolted floor manifold plinth (Z=0!)
                    tube((xe, s * 1648.0, zp), (xe, s * 1648.0, 28.0), 17.0, 'Titanium', 10)
                    for z_cl in (740.0, 500.0, 260.0):
                        box((xe, s * 1662.0, z_cl), (48.0, 38.0, 20.0), 'Basalt')
                    box((xe, s * 1656.0, 24.0), (68.0, 64.0, 48.0), 'Basalt')
        for xp in (-1240.0, -620.0, 0.0, 620.0, 1240.0):
            box((xp, s * 1666.0, 630.0), (52.0, 36.0, 1720.0), 'Basalt')

        # Symmetric 45° upper haunch slopes (X=±1900, Z=860 -> X=±1260, Z=1500)
        # Constructed with exact Unreal endpoints -> guaranteed 100% symmetric!
        p_outer_b = (s * 1900.0, -1724.0, 860.0)
        p_inner_b = (s * 1260.0, -1724.0, 1500.0)
        p_inner_t = (s * 1260.0 + s * 36.0, -1724.0, 1536.0)
        p_outer_t = (s * 1900.0 + s * 36.0, -1724.0, 896.0)
        prism(
            [p_outer_b, p_inner_b, p_inner_t, p_outer_t],
            [(p[0], 1724.0, p[2]) for p in (p_outer_b, p_inner_b, p_inner_t, p_outer_t)],
            'Keel',
        )

    # Continuous chamfered steel vault ribs wrapping walls, BOTH 45° slopes & crown
    for y_rib in (-1240.0, -620.0, 0.0, 620.0, 1240.0):
        # Crown horizontal rib
        box((0.0, y_rib, 1480.0), (2540.0, 66.0, 40.0), 'Basalt')
        box((0.0, y_rib, 1458.0), (2510.0, 26.0, 8.0), 'Titanium')
        # Recessed crown industrial light trough
        box((0.0, y_rib, 1453.0), (440.0, 48.0, 10.0), 'Basalt')
        box((0.0, y_rib, 1448.0), (400.0, 32.0, 5.0), 'Halo')
        for s in (-1.0, 1.0):
            # Vertical side wall rib
            box((s * 1858.0, y_rib, 310.0), (58.0, 68.0, 1100.0), 'Basalt')
            # Diagonal 45° slope rib (flush along inner face of haunch)
            beam((s * 1872.0, y_rib, 860.0), (s * 1248.0, y_rib, 1484.0), 68.0, 48.0, 'Basalt')
            beam((s * 1848.0, y_rib, 856.0), (s * 1244.0, y_rib, 1460.0), 28.0, 10.0, 'Titanium')

    # Recessed industrial light troughs & longitudinal purlins on BOTH West and East 45° slopes!
    for s in (-1.0, 1.0):
        # Continuous longitudinal steel purlin rails binding the 45° haunch ribs together
        for frac in (0.28, 0.72):
            px = s * (1872.0 + (1248.0 - 1872.0) * frac)
            pz = 860.0 + (1484.0 - 860.0) * frac
            box((px, 0.0, pz), (22.0, 3400.0, 22.0), 'Basalt')
    for y_bay in (-1240.0, -620.0, 0.0, 620.0, 1240.0):
        for s in (-1.0, 1.0):
            # Centered on the 45° slope midpoint (X=±1560, Z=1180)
            p0 = (s * 1720.0, y_bay + 92.0, 1020.0)
            p1 = (s * 1400.0, y_bay + 92.0, 1340.0)
            beam(p0, p1, 44.0, 18.0, 'Basalt')
            p0l = (s * 1702.0, y_bay + 92.0, 1020.0 - 10.0)
            p1l = (s * 1418.0, y_bay + 92.0, 1340.0 - 10.0)
            beam(p0l, p1l, 28.0, 8.0, 'Halo')

    # -------------------------------------------------------------------------
    # 2. Deep Multi-Layer Toxic Acid Vat (X: -660..660, Y: -560..560, Z=-240)
    # -------------------------------------------------------------------------
    slab_z(0.0, 0.0, -240.0, 1380.0, 1180.0, 48.0, 'Basalt')
    for s in (-1.0, 1.0):
        box((s * 684.0, 0.0, -120.0), (48.0, 1160.0, 240.0), 'Rainstone')
        box((0.0, s * 584.0, -120.0), (1368.0, 48.0, 240.0), 'Rainstone')
        # Wet dark stain band along lower basin wall
        box((s * 658.0, 0.0, -206.0), (6.0, 1120.0, 68.0), 'Basalt')
        box((0.0, s * 558.0, -206.0), (1320.0, 6.0, 68.0), 'Basalt')
        # Acid lip concrete hazard curb + restrained green edge strip (Leaf, NOT tan Lime!)
        box((s * 666.0, 0.0, 5.0), (18.0, 1140.0, 10.0), 'Basalt')
        box((0.0, s * 566.0, 5.0), (1340.0, 18.0, 10.0), 'Basalt')
        box((s * 666.0, 0.0, 11.2), (8.0, 1126.0, 2.6), 'Leaf')
        box((0.0, s * 566.0, 11.2), (1326.0, 8.0, 2.6), 'Leaf')

    # Submerged Basalt steel drain ribs crossing vat floor for rich visible depth
    for xg in (-440.0, -220.0, 0.0, 220.0, 440.0):
        box((xg, 0.0, -220.0), (22.0, 1100.0, 24.0), 'Basalt')
    for yg in (-360.0, -180.0, 0.0, 180.0, 360.0):
        box((0.0, yg, -220.0), (1300.0, 22.0, 24.0), 'Basalt')

    # Multi-layer deep toxic vat surface (unified luminous dark Leaf/Olive pool + recessed meniscus strips)
    slab_z(0.0, 0.0, -208.0, 1316.0, 1116.0, 10.0, 'Basalt')
    # Continuous rich dark emerald/olive liquid vat (no black grid bars or bright flat cyan border)
    slab_z(0.0, 0.0, -196.0, 1310.0, 1110.0, 8.0, 'Olive')
    for s in (-1.0, 1.0):
        box((s * 646.0, 0.0, -191.2), (10.0, 1090.0, 2.2), 'Basalt')
        box((0.0, s * 546.0, -191.2), (1290.0, 10.0, 2.2), 'Basalt')

    # Central narrow T-beam + square concrete pier over acid vat
    box((0.0, 0.0, -134.0), (132.0, 132.0, 212.0), 'Rainstone')
    box((0.0, 0.0, -196.0), (156.0, 156.0, 68.0), 'Basalt')
    box((0.0, 0.0, -42.0), (164.0, 164.0, 28.0), 'Basalt')
    # Top T-beam walkable deck flush at Z = 0.0
    slab_z(0.0, 0.0, 0.0, 1320.0, 82.0, 28.0, 'Keel')
    slab_z(0.0, -110.0, 0.0, 82.0, 220.0, 28.0, 'Keel')
    slab_z(0.0, 110.0, 0.0, 82.0, 220.0, 28.0, 'Keel')
    # Under-beam steel Warren truss web
    box((0.0, 0.0, -64.0), (1300.0, 26.0, 16.0), 'Basalt')
    for x_tr in range(-600, 600, 150):
        beam((x_tr, 0.0, -28.0), (x_tr + 75.0, 0.0, -64.0), 14.0, 14.0, 'Basalt')
        beam((x_tr + 75.0, 0.0, -64.0), (x_tr + 150.0, 0.0, -28.0), 14.0, 14.0, 'Basalt')
    # Restrained Brass/Amber edge strips on T-beam
    for sy in (-1.0, 1.0):
        box((0.0, sy * 43.0, -2.5), (1320.0, 4.0, 4.5), 'Brass')

    # -------------------------------------------------------------------------
    # 3. Main Perimeter Walkways (Z_top = 0.0)
    # -------------------------------------------------------------------------
    slab_z(-1280.0, 0.0, 0.0, 1240.0, 3400.0, 48.0, 'Rainstone')  # West
    slab_z(1280.0, 0.0, 0.0, 1240.0, 3400.0, 48.0, 'Rainstone')   # East
    slab_z(0.0, -1130.0, 0.0, 1320.0, 1140.0, 48.0, 'Rainstone')  # South
    slab_z(0.0, 1130.0, 0.0, 1320.0, 1140.0, 48.0, 'Rainstone')   # North

    # -------------------------------------------------------------------------
    # 4. Mid-Tier Catwalks, North Sniper Balcony & Upper Gantry (R3-08 FIXED!)
    # -------------------------------------------------------------------------
    steel_deck(-1240.0, 0.0, 260.0, 840.0, 2760.0, 'Keel', accent='Brass')
    steel_deck(1240.0, 0.0, 260.0, 840.0, 2760.0, 'Keel', accent='Lagoon')
    steel_deck(0.0, 1280.0, 260.0, 1680.0, 600.0, 'Rainstone', accent='Brass')
    steel_deck(740.0, -1120.0, 260.0, 180.0, 200.0, 'Keel', accent='Lagoon')

    # Heavy H-beam steel columns + knee braces grounding West & East catwalks
    for sx in (-1.0, 1.0):
        for yc in (-900.0, 0.0, 900.0):
            h_column(sx * 850.0, yc, 0.0, 226.0, 38.0, 'Basalt', 'Titanium', brace_dirs=[(sx, 0.0), (0.0, 1.0 if yc <= 0 else -1.0)])
            h_column(sx * 1600.0, yc, 0.0, 226.0, 38.0, 'Basalt', 'Titanium', brace_dirs=[(-sx, 0.0)])
        h_column(sx * 640.0, 1000.0, 0.0, 226.0, 40.0, 'Basalt', 'Titanium', brace_dirs=[(0.0, 1.0), (-sx, 0.0)])
        # South Redeemer balcony tall anchor columns
        h_column(sx * 380.0, -1140.0, 0.0, 446.0, 42.0, 'Basalt', 'Titanium', brace_dirs=[(0.0, -1.0), (-sx, 0.0)])

    # Upper-left 2nd-tier gantry (X=-1320, Y=-80, Z=520) — industrial Keel steel deck, FULL H-beam grounding!
    steel_deck(-1320.0, -80.0, 520.0, 540.0, 1780.0, 'Keel', accent='Brass')
    # Longitudinal under-deck steel tie girders on Z=260 -> Z=520 frame
    for gx in (-1070.0, -1566.0):
        box((gx, -80.0, 468.0), (26.0, 1740.0, 26.0), 'Basalt')
    for gy in (-860.0, -340.0, 180.0, 700.0):
        # Inner edge column (visible prominently in Views[4]!)
        h_column(-1070.0, gy, 260.0, 486.0, 38.0, 'Basalt', 'Titanium',
                 brace_dirs=[(-1.0, 0.0), (0.0, 1.0 if gy < 0 else -1.0)])
        # Outer edge column
        h_column(-1566.0, gy, 260.0, 486.0, 38.0, 'Basalt', 'Titanium',
                 brace_dirs=[(1.0, 0.0)])
        # Transverse tie beam underneath gantry deck
        box((-1318.0, gy, 468.0), (496.0, 22.0, 24.0), 'Basalt')
    # Subtle horizontal overhead structural rail between column tops (keeps mid-tier walkway 100% open!)
    box((-1070.0, -80.0, 438.0), (20.0, 1580.0, 16.0), 'Titanium')
    # Gantry descending ramp (-1240, 1260, 260) -> (-1240, 810, 520) + mid-span pier
    ramp_solid((-1240.0, 1260.0, 260.0), (-1240.0, 810.0, 520.0), 200.0, 24.0, 'Keel', 'Basalt', 'Brass')
    h_column(-1240.0, 1020.0, 260.0, 378.0, 36.0, 'Basalt', 'Titanium', brace_dirs=[(0.0, -1.0)])

    # North Sniper framed alcove + sculpted Liandri-style industrial chevron display + pilasters
    box((0.0, 1600.0, 560.0), (1080.0, 48.0, 600.0), 'Rainstone')
    for sx in (-1.0, 1.0):
        box((sx * 520.0, 1440.0, 460.0), (48.0, 300.0, 400.0), 'Rainstone')
        box((sx * 520.0, 1286.0, 460.0), (56.0, 18.0, 406.0), 'Basalt')
        box((sx * 520.0, 1440.0, 666.0), (56.0, 312.0, 18.0), 'Basalt')
        box((sx * 280.0, 1572.0, 560.0), (28.0, 18.0, 580.0), 'Basalt')
    # Recessed industrial monitor/emblem banner (no flat square target sticker!)
    box((0.0, 1568.0, 660.0), (240.0, 18.0, 164.0), 'Basalt')
    box((0.0, 1559.0, 660.0), (212.0, 8.0, 136.0), 'Slate')
    for sx_b in (-64.0, 0.0, 64.0):
        box((sx_b, 1553.0, 660.0), (18.0, 6.0, 96.0), 'Brass')
    box((0.0, 1551.0, 720.0), (200.0, 6.0, 10.0), 'AmberPaint')
    box((0.0, 1551.0, 600.0), (200.0, 6.0, 10.0), 'AmberPaint')

    # Side bulkheads: West Flak room & East red-lit Rocket corridor (full steel stiffeners & deep crimson!)
    box((-1660.0, -180.0, 460.0), (36.0, 480.0, 400.0), 'Rainstone')
    box((-1660.0, 520.0, 460.0), (36.0, 420.0, 400.0), 'Rainstone')
    for wy, wl in ((-180.0, 480.0), (520.0, 420.0)):
        box((-1660.0, wy, 664.0), (48.0, wl + 12.0, 14.0), 'Basalt')
        box((-1660.0, wy, 268.0), (46.0, wl + 8.0, 18.0), 'Basalt')
        for dy in (-wl * 0.45, 0.0, wl * 0.45):
            box((-1660.0, wy + dy, 460.0), (46.0, 22.0, 396.0), 'Basalt')
    box((-1660.0, 180.0, 646.0), (48.0, 268.0, 34.0), 'Basalt')  # doorway lintel

    box((1660.0, -700.0, 460.0), (36.0, 620.0, 400.0), 'Keel')
    box((1660.0, -1260.0, 460.0), (36.0, 360.0, 400.0), 'Keel')
    for wy, wl in ((-700.0, 620.0), (-1260.0, 360.0)):
        box((1660.0, wy, 664.0), (48.0, wl + 12.0, 14.0), 'Basalt')
        box((1660.0, wy, 268.0), (46.0, wl + 8.0, 18.0), 'Basalt')
        for dy in (-wl * 0.46, 0.0, wl * 0.46):
            box((1660.0, wy + dy, 460.0), (46.0, 22.0, 396.0), 'Basalt')
    box((1660.0, -1045.0, 646.0), (48.0, 96.0, 34.0), 'Basalt')
    # East rocket corridor crimson warning panel bank (deep Vermilion + Oxide — NO pink Rose hotspot!)
    box((1868.0, -700.0, 320.0), (18.0, 588.0, 268.0), 'Basalt')
    box((1858.0, -700.0, 320.0), (10.0, 550.0, 232.0), 'Oxide')
    box((1852.0, -700.0, 320.0), (4.0, 500.0, 64.0), 'Vermilion')
    for dz in (-72.0, 72.0):
        box((1852.0, -700.0, 320.0 + dz), (4.0, 500.0, 18.0), 'AmberPaint')
    # Doorway threshold strip & side trim marking rocket corridor entry cleanly
    box((1660.0, -1045.0, 262.0), (48.0, 92.0, 4.0), 'Oxide')
    box((1660.0, -1045.0, 460.0), (42.0, 88.0, 12.0), 'Basalt')

    # -------------------------------------------------------------------------
    # 5. Twin Parallel Diagonal Steel Ramps Spanning Above Acid Vat
    # -------------------------------------------------------------------------
    ramp_solid((-820.0, 380.0, 260.0), (660.0, 380.0, 0.0), 168.0, 24.0, 'Keel', 'Basalt', 'Brass')
    ramp_solid((820.0, -380.0, 260.0), (-660.0, -380.0, 0.0), 168.0, 24.0, 'Keel', 'Basalt', 'Brass')
    # Bolted steel transition aprons & full-width abutment skirts grounding ramp noses flush into vat lip!
    for sx, ry in ((1.0, 380.0), (-1.0, -380.0)):
        slab_z(sx * 672.0, ry, -0.3, 52.0, 192.0, 28.0, 'Basalt')
        box((sx * 654.0, ry, -120.0), (36.0, 192.0, 240.0), 'Basalt')
        box((sx * 636.0, ry, -12.0), (24.0, 188.0, 24.0), 'Titanium')
    # Grounded steel piers descending cleanly to acid vat floor (Z=-240)
    h_column(-80.0, 380.0, -240.0, 118.0, 44.0, 'Basalt', 'Titanium', brace_dirs=[(-1.0, 0.0), (1.0, 0.0)])
    h_column(80.0, -380.0, -240.0, 118.0, 44.0, 'Basalt', 'Titanium', brace_dirs=[(-1.0, 0.0), (1.0, 0.0)])
    h_column(-440.0, 380.0, -240.0, 178.0, 36.0, 'Basalt', 'Titanium')
    h_column(440.0, -380.0, -240.0, 178.0, 36.0, 'Basalt', 'Titanium')

    # North central wide stair-ramp (Z=260 -> Z=0)
    ramp_solid((0.0, 980.0, 260.0), (0.0, 590.0, 0.0), 320.0, 24.0, 'Rainstone', 'Basalt', 'Brass')
    # Inner-vat perimeter ground-to-mid ramps
    ramp_solid((-740.0, 560.0, 0.0), (-740.0, 1020.0, 260.0), 156.0, 24.0, 'Keel', 'Basalt', 'Brass')
    ramp_solid((740.0, -560.0, 0.0), (740.0, -1020.0, 260.0), 156.0, 24.0, 'Keel', 'Basalt', 'Lagoon')

    # Static vertical lift columns (zero bounce pads!)
    lift_column(-1560.0, 1040.0, 260.0, 260.0, 'AmberPaint')
    lift_column(1540.0, -860.0, 0.0, 260.0, 'Vermilion')

    # South Hidden Redeemer Alcove (Z=480) + framed doorway + fascia roof + console + ramp
    steel_deck(0.0, -1380.0, 480.0, 860.0, 520.0, 'Keel', accent='Leaf')
    for sx in (-1.0, 1.0):
        box((sx * 340.0, -1135.0, 610.0), (180.0, 36.0, 260.0), 'Rainstone')
        box((sx * 246.0, -1135.0, 610.0), (18.0, 46.0, 264.0), 'Basalt')
        box((sx * 432.0, -1135.0, 610.0), (22.0, 46.0, 268.0), 'Basalt')
        box((sx * 340.0, -1135.0, 488.0), (186.0, 46.0, 18.0), 'Basalt')
        # Side enclosure panels giving solid alcove depth
        box((sx * 422.0, -1400.0, 610.0), (24.0, 500.0, 260.0), 'Rainstone')
    box((0.0, -1135.0, 760.0), (880.0, 48.0, 60.0), 'Basalt')
    box((0.0, -1108.0, 760.0), (820.0, 6.0, 12.0), 'Brass')
    # Solid alcove roof canopy cap & rear industrial console block
    box((0.0, -1390.0, 756.0), (868.0, 520.0, 28.0), 'Basalt')
    box((0.0, -1580.0, 550.0), (280.0, 86.0, 140.0), 'Slate')
    box((0.0, -1536.0, 588.0), (240.0, 8.0, 44.0), 'AmberPaint')
    ramp_solid((820.0, -1380.0, 260.0), (430.0, -1380.0, 480.0), 180.0, 24.0, 'Keel', 'Basalt', 'Brass')
    h_column(620.0, -1380.0, 0.0, 355.0, 36.0, 'Basalt', 'Titanium')

    # -------------------------------------------------------------------------
    # 6. Stacked Industrial Packing Cover Crates (all 8 exact C++ positions)
    # -------------------------------------------------------------------------
    crates = [
        (-1440.0, -680.0, 260.0, 132.0, 132.0, 118.0),
        (-1460.0, -520.0, 260.0, 116.0, 116.0, 98.0),
        (1440.0, 680.0, 260.0, 132.0, 132.0, 118.0),
        (1460.0, 840.0, 260.0, 116.0, 116.0, 98.0),
        (-660.0, 1440.0, 260.0, 128.0, 128.0, 112.0),
        (660.0, 1440.0, 260.0, 128.0, 128.0, 112.0),
        (-1420.0, -1420.0, 0.0, 136.0, 136.0, 122.0),
        (-1250.0, -1460.0, 0.0, 112.0, 112.0, 96.0),
    ]
    for c in crates:
        packing_crate(*c)

    # -------------------------------------------------------------------------
    # 7. Tucked Ribbed Escape Teleporter Booths (clean, restrained!)
    # -------------------------------------------------------------------------
    # Acid-pit escape portal tucked cleanly against South pit wall (Y=-560)
    ribbed_teleporter((0.0, -455.0, -240.0), accent_slit='Verdigris', core_glow='Jade', back_y_dir=-1.0)
    # Upper exit receiver pad on East catwalk
    tube((1240.0, 260.0, 260.0), (1240.0, 260.0, 263.8), 76.0, 'Basalt', 20, 74.0)
    arc((1240.0, 260.0, 264.6), 60.0, 8.0, 1.8, 'Jade', n=24)

    # Flank portal on South-East walkway
    ribbed_teleporter((1420.0, -1500.0, 0.0), accent_slit='Oxide', core_glow='Sunset', back_y_dir=-1.0)
    tube((-1320.0, -480.0, 520.0), (-1320.0, -480.0, 523.8), 76.0, 'Basalt', 20, 74.0)
    arc((-1320.0, -480.0, 524.6), 60.0, 8.0, 1.8, 'Sunset', n=24)
