"""ModArena Wave-3 Skyline Pass: Nuke (de_nuke)

Authentic CS 1.6 industrial desert nuclear facility (R3 verified):
- Single sculpted central yellow domed nuclear reactor core (NO twin CS:GO silos!)
  with smooth continuous vertex-normal dome, diagonal chevron hazard band,
  routed coolant risers below roof collar, watertight circular roof cutout,
  and grounded brass/oxide pressure-relief apex valve.
- Clean grounded industrial concrete & brushed galvanized steel
  (Rainstone + Ceramica + Keel + Titanium) — zero dark brown streaks.
- Stacked Upper A / Lower B containment with Vent drop hatch, Heaven/Rafters steel trusses.
- Full wired skylight roof framing, seamless Lobby/Radio/Ramp/Squeaky/Yellow Hut.
- Authentic 40ft ISO Red & Blue shipping containers with fine ribs, corner castings,
  structured freight stencils & vertical locking rods.
- Open detailed Garage bay with roof trusses, solid ribbed roll-up shutter (zero light leaks),
  electrical cabinet, safety bollards & oil drums.
- Secret vestibule with symmetric hazard canopy stripes & safety handrails.
- True hyperbolic flared cooling towers (hollow_tube) with V-struts & Oxide/Bone aviation bands.
- Seamless continuous displaced desert sandstone canyon cliffs & high-res craggy mesas
  (zero vertical panel seams, zero box rim, zero mesa bleed into playable area).
"""

from math import cos, sin, pi, tau, sqrt, hypot, copysign


def _ensure_palette(h, palette):
    """Register every material slot used by SM_SC_Nuke without creating duplicate .001 mats."""
    specs = [
        # 2K textured PBR (M_SC_*)
        ('Keel',       (0.14, 0.16, 0.19), 0.78, 0.44, 0.0),
        ('Rainstone',  (0.45, 0.45, 0.43), 0.02, 0.86, 0.0),
        ('Ceramica',   (0.58, 0.57, 0.54), 0.02, 0.80, 0.0),
        ('Talus',      (0.47, 0.33, 0.23), 0.00, 0.95, 0.0),
        ('Sienna',     (0.51, 0.24, 0.15), 0.00, 0.94, 0.0),
        ('Crust',      (0.28, 0.18, 0.12), 0.00, 0.96, 0.0),
        ('Packing',    (0.54, 0.35, 0.18), 0.00, 0.82, 0.0),
        ('BluePine',   (0.21, 0.32, 0.43), 0.12, 0.64, 0.0),
        # Finish PBR (MI_SC_*)
        ('Basalt',     (0.08, 0.09, 0.11), 0.52, 0.48, 0.0),
        ('Bone',       (0.84, 0.82, 0.76), 0.04, 0.68, 0.0),
        ('Brass',      (0.72, 0.46, 0.16), 0.82, 0.32, 0.0),
        ('Glass',      (0.24, 0.38, 0.46), 0.18, 0.18, 0.14),
        ('Halo',       (1.00, 0.91, 0.72), 0.00, 0.25, 3.6),
        ('Ice',        (0.26, 0.68, 0.96), 0.04, 0.42, 0.45),
        ('Oxide',      (0.58, 0.14, 0.10), 0.22, 0.54, 0.0),
        ('Slate',      (0.22, 0.29, 0.35), 0.30, 0.56, 0.0),
        ('Stone',      (0.58, 0.56, 0.52), 0.03, 0.84, 0.0),
        ('Titanium',   (0.48, 0.51, 0.55), 0.38, 0.68, 0.0),
        ('AmberPaint', (0.86, 0.64, 0.09), 0.14, 0.46, 0.0),
        ('Cobalt',     (0.14, 0.32, 0.56), 0.22, 0.50, 0.0),
        ('Enamel',     (0.70, 0.71, 0.69), 0.05, 0.58, 0.0),
        ('Soot',       (0.06, 0.065, 0.075), 0.12, 0.66, 0.0),
        ('Sunset',     (0.92, 0.46, 0.10), 0.04, 0.56, 0.28),
    ]
    mats = h.bpy.data.materials
    for name, rgb, metal, rough, emit in specs:
        if name not in mats:
            h.color(name, rgb, metal, rough, emit)
        else:
            palette[name] = [*rgb, metal, rough, emit]
            mat = mats[name]
            mat.diffuse_color = (*rgb, 1.0)
            mat.use_nodes = True
            bsdf = mat.node_tree.nodes.get('Principled BSDF')
            if bsdf is not None:
                for k, v in (
                    ('Base Color', (*rgb, 1.0)),
                    ('Roughness', rough),
                    ('Metallic', metal),
                    ('Emission Color', (*rgb, 1.0)),
                    ('Emission Strength', emit),
                ):
                    if k in bsdf.inputs:
                        bsdf.inputs[k].default_value = v


def _box_mm(h, x0, y0, z0, x1, y1, z1, mat):
    """Axis-aligned solid box from world-cm min/max bounds."""
    if x1 <= x0 + 0.05 or y1 <= y0 + 0.05 or z1 <= z0 + 0.05:
        return
    h.box(
        ((x0 + x1) * 0.5, (y0 + y1) * 0.5, (z0 + z1) * 0.5),
        (x1 - x0, y1 - y0, z1 - z0),
        mat,
    )


def _corrugated_ribs_y(h, x_face, sign_x, y0, y1, z0, z1, mat, pitch=26.0, rib_w=6.0, depth=1.8):
    if y1 - y0 < pitch or z1 - z0 < 12.0:
        return
    cx = x_face + sign_x * (depth * 0.5 + 0.15)
    y = y0 + pitch * 0.5
    while y + rib_w * 0.5 < y1 - 8.0:
        h.box((cx, y, (z0 + z1) * 0.5), (depth, rib_w, z1 - z0 - 2.0), mat)
        y += pitch


def _corrugated_ribs_x(h, y_face, sign_y, x0, x1, z0, z1, mat, pitch=26.0, rib_w=6.0, depth=1.8):
    if x1 - x0 < pitch or z1 - z0 < 12.0:
        return
    cy = y_face + sign_y * (depth * 0.5 + 0.15)
    x = x0 + pitch * 0.5
    while x + rib_w * 0.5 < x1 - 8.0:
        h.box((x, cy, (z0 + z1) * 0.5), (rib_w, depth, z1 - z0 - 2.0), mat)
        x += pitch


def _roof_seams_y(h, x0, x1, y0, y1, z_top, mat, pitch=44.0, seam_w=4.5, seam_h=0.4):
    cx = (x0 + x1) * 0.5
    len_x = x1 - x0 - 16.0
    if len_x < 20.0:
        return
    y = y0 + pitch * 0.5
    while y + seam_w * 0.5 < y1 - 12.0:
        h.box((cx, y, z_top + seam_h * 0.5), (len_x, seam_w, seam_h), mat)
        y += pitch


def _steel_truss_x(h, x0, x1, y_c, z_bot, z_top, depth_y=12.0, chord_h=6.0, bays=6, mat='Keel'):
    if x1 - x0 < 40.0 or z_top - z_bot < 16.0:
        return
    _box_mm(h, x0, y_c - depth_y * 0.5, z_top - chord_h, x1, y_c + depth_y * 0.5, z_top, mat)
    _box_mm(h, x0, y_c - depth_y * 0.5, z_bot, x1, y_c + depth_y * 0.5, z_bot + chord_h, mat)
    span = x1 - x0
    step = span / max(1, bays)
    zt = z_top - chord_h * 0.5
    zb = z_bot + chord_h * 0.5
    for i in range(bays):
        xa = x0 + i * step
        xb = xa + step
        if i % 2 == 0:
            h.beam((xa, y_c, zb), (xb, y_c, zt), depth_y * 0.52, 4.8, mat)
        else:
            h.beam((xa, y_c, zt), (xb, y_c, zb), depth_y * 0.52, 4.8, mat)
        if i > 0:
            _box_mm(h, xa - 2.4, y_c - depth_y * 0.28, z_bot + chord_h + 0.2,
                    xa + 2.4, y_c + depth_y * 0.28, z_top - chord_h - 0.2, mat)


def _steel_truss_y(h, x_c, y0, y1, z_bot, z_top, depth_x=12.0, chord_h=6.0, bays=6, mat='Keel'):
    if y1 - y0 < 40.0 or z_top - z_bot < 16.0:
        return
    _box_mm(h, x_c - depth_x * 0.5, y0, z_top - chord_h, x_c + depth_x * 0.5, y1, z_top, mat)
    _box_mm(h, x_c - depth_x * 0.5, y0, z_bot, x_c + depth_x * 0.5, y1, z_bot + chord_h, mat)
    span = y1 - y0
    step = span / max(1, bays)
    zt = z_top - chord_h * 0.5
    zb = z_bot + chord_h * 0.5
    for i in range(bays):
        ya = y0 + i * step
        yb = ya + step
        if i % 2 == 0:
            h.beam((x_c, ya, zb), (x_c, yb, zt), depth_x * 0.52, 4.8, mat)
        else:
            h.beam((x_c, ya, zt), (x_c, yb, zb), depth_x * 0.52, 4.8, mat)
        if i > 0:
            _box_mm(h, x_c - depth_x * 0.28, ya - 2.4, z_bot + chord_h + 0.2,
                    x_c + depth_x * 0.28, ya + 2.4, z_top - chord_h - 0.2, mat)


def _wood_crate(h, x0, y0, z0, x1, y1, z1, mat_wood='Packing', mat_trim='Keel', batten='Crust'):
    """Detailed CS 1.6 wooden shipping crate with recessed panels, warm battens & X-brace."""
    w, d, ht = x1 - x0, y1 - y0, z1 - z0
    t_b = min(8.0, min(w, d, ht) * 0.08)
    inset = 2.4
    _box_mm(h, x0 + inset, y0 + inset, z0 + inset, x1 - inset, y1 - inset, z1 - inset, mat_wood)
    for sx in (0, 1):
        for sy in (0, 1):
            bx0 = x0 if sx == 0 else x1 - t_b
            bx1 = x0 + t_b if sx == 0 else x1
            by0 = y0 if sy == 0 else y1 - t_b
            by1 = y0 + t_b if sy == 0 else y1
            _box_mm(h, bx0, by0, z0 + 10.2, bx1, by1, z1 - 10.2, batten)
            _box_mm(h, bx0 - 0.9, by0 - 0.9, z0, bx1 + 0.9, by1 + 0.9, z0 + 10.0, mat_trim)
            _box_mm(h, bx0 - 0.9, by0 - 0.9, z1 - 10.0, bx1 + 0.9, by1 + 0.9, z1, mat_trim)
    for zb0, zb1 in ((z0, z0 + t_b), (z1 - t_b, z1)):
        _box_mm(h, x0 + t_b + 1.0, y0, zb0, x1 - t_b - 1.0, y0 + inset - 0.1, zb1, batten)
        _box_mm(h, x0 + t_b + 1.0, y1 - inset + 0.1, zb0, x1 - t_b - 1.0, y1, zb1, batten)
        _box_mm(h, x0, y0 + t_b + 1.0, zb0, x0 + inset - 0.1, y1 - t_b - 1.0, zb1, batten)
        _box_mm(h, x1 - inset + 0.1, y0 + t_b + 1.0, zb0, x1, y1 - t_b - 1.0, zb1, batten)
    if ht > 70.0:
        for y_f in (y0 + 1.1, y1 - 1.1):
            h.beam((x0 + t_b + 3.0, y_f, z0 + t_b + 3.0), (x1 - t_b - 3.0, y_f, z1 - t_b - 3.0), 2.1, 5.4, batten)
        for x_f in (x0 + 1.1, x1 - 1.1):
            h.beam((x_f, y0 + t_b + 3.0, z0 + t_b + 3.0), (x_f, y1 - t_b - 3.0, z1 - t_b - 3.0), 5.4, 2.1, batten)
    _box_mm(h, x0 + t_b + 0.5, y0 + t_b + 0.5, z1 - inset, x1 - t_b - 0.5, y1 - t_b - 0.5, z1, mat_wood)
    for k in (-1, 0, 1):
        py = (y0 + y1) * 0.5 + k * (d * 0.22)
        if y0 + t_b + 3.0 < py < y1 - t_b - 3.0:
            _box_mm(h, x0 + t_b + 1.0, py - 0.7, z1 + 0.05, x1 - t_b - 1.0, py + 0.7, z1 + 0.4, mat_trim)


def _shipping_container(h, x0, y0, x1, y1, z_bot, z_top, main_mat, inner_mat='BluePine'):
    """Authentic 40ft-style hollow ISO container matching exact SaltNuke.cpp wall thickness (10 cm)."""
    t = 10.0
    _box_mm(h, x0, y0, z_bot, x1, y0 + t, z_top - t, main_mat)
    _box_mm(h, x0, y1 - t, z_bot, x1, y1, z_top - t, main_mat)
    _box_mm(h, x0, y0 + t, z_bot, x0 + t, y1 - t, z_top - t, main_mat)
    _box_mm(h, x1 - t, y0 + t, z_bot, x1, y1 - t, z_top - t, main_mat)
    _box_mm(h, x0, y0, z_top - t, x1, y1, z_top, main_mat)
    _box_mm(h, x0 + t + 0.5, y0 + t + 0.5, z_bot + 0.2, x1 - t - 0.5, y1 - t - 0.5, z_bot + 2.0, inner_mat)

    # Fine subtle vertical panel corrugations (1.6 cm relief)
    _corrugated_ribs_x(h, y0, -1, x0 + 22.0, x1 - 22.0, z_bot + 14.0, z_top - 14.0, main_mat,
                       pitch=24.0, rib_w=6.5, depth=1.6)
    _corrugated_ribs_x(h, y1, +1, x0 + 22.0, x1 - 22.0, z_bot + 14.0, z_top - 14.0, main_mat,
                       pitch=24.0, rib_w=6.5, depth=1.6)
    # Flush roof ridges (<=0.42 cm so top stays within +/-0.5 cm of 192.0)
    rx = x0 + 26.0
    while rx < x1 - 26.0:
        _box_mm(h, rx - 3.2, y0 + 16.0, z_top, rx + 3.2, y1 - 16.0, z_top + 0.42, main_mat)
        rx += 28.0

    c_sz = 14.0
    rail_h = 10.0
    for sx in (0, 1):
        for sy in (0, 1):
            px0 = x0 - 2.8 if sx == 0 else x1 - c_sz + 2.8
            px1 = px0 + c_sz
            py0 = y0 - 2.8 if sy == 0 else y1 - c_sz + 2.8
            py1 = py0 + c_sz
            _box_mm(h, px0 + 0.6, py0 + 0.6, z_bot + 16.2, px1 - 0.6, py1 - 0.6, z_top - 16.2, 'Keel')
            _box_mm(h, px0, py0, z_bot, px1, py1, z_bot + 16.0, 'Basalt')
            _box_mm(h, px0, py0, z_top - 16.0, px1, py1, z_top, 'Basalt')

    for zr0, zr1 in ((z_bot, z_bot + rail_h), (z_top - rail_h, z_top)):
        _box_mm(h, x0 + c_sz - 2.6, y0 - 2.2, zr0, x1 - c_sz + 2.6, y0 - 0.2, zr1, 'Keel')
        _box_mm(h, x0 + c_sz - 2.6, y1 + 0.2, zr0, x1 - c_sz + 2.6, y1 + 2.2, zr1, 'Keel')
        _box_mm(h, x0 - 2.2, y0 + c_sz - 2.6, zr0, x0 - 0.2, y1 - c_sz + 2.6, zr1, 'Keel')
        _box_mm(h, x1 + 0.2, y0 + c_sz - 2.6, zr0, x1 + 2.2, y1 - c_sz + 2.6, zr1, 'Keel')

    # Painted flush ISO freight stencil marks & hazmat diamond (0.28 cm relief, NOT chunky floating tiles!)
    for y_f, sy in ((y0, -1), (y1, 1)):
        py0 = y_f - 2.02 if sy < 0 else y_f + 1.74
        py1 = y_f - 1.74 if sy < 0 else y_f + 2.02
        for bx, bw in ((x1 - 150.0, 20.0), (x1 - 124.0, 14.0), (x1 - 104.0, 24.0), (x1 - 74.0, 16.0)):
            _box_mm(h, bx, py0, z_top - 36.0, bx + bw, py1, z_top - 31.5, 'Bone')
        for bx, bw in ((x1 - 150.0, 32.0), (x1 - 110.0, 38.0), (x1 - 64.0, 18.0)):
            _box_mm(h, bx, py0, z_top - 47.0, bx + bw, py1, z_top - 43.0, 'Bone')
        hx = x0 + 96.0
        hz = z_top - 64.0
        hy_c = (py0 + py1) * 0.5
        h.box((hx, hy_c, hz), (18.0, 0.35, 18.0), 'AmberPaint', q=h.Q((0.9239, 0.0, 0.3827, 0.0)))
        h.box((hx, hy_c + sy * 0.20, hz), (9.5, 0.30, 9.5), 'Soot', q=h.Q((0.9239, 0.0, 0.3827, 0.0)))

    # Vertical cargo doors with rubber gaskets & 4 vertical steel locking rods on BOTH end walls
    ym = (y0 + y1) * 0.5
    for x_end, sx in ((x0, -1), (x1, 1)):
        gx0 = x_end - 2.6 if sx < 0 else x_end + 0.6
        gx1 = x_end - 0.6 if sx < 0 else x_end + 2.6
        _box_mm(h, gx0, ym - 2.4, z_bot + 12.0, gx1, ym + 2.4, z_top - 12.0, 'Soot')
        _box_mm(h, gx0, y0 + 14.0, z_bot + 12.0, gx1, y0 + 18.0, z_top - 12.0, 'Soot')
        _box_mm(h, gx0, y1 - 18.0, z_bot + 12.0, gx1, y1 - 14.0, z_top - 12.0, 'Soot')
        _corrugated_ribs_y(h, x_end, sx, y0 + 24.0, ym - 8.0, z_bot + 18.0, z_top - 18.0, main_mat,
                           pitch=20.0, rib_w=5.0, depth=1.3)
        _corrugated_ribs_y(h, x_end, sx, ym + 8.0, y1 - 24.0, z_bot + 18.0, z_top - 18.0, main_mat,
                           pitch=20.0, rib_w=5.0, depth=1.3)
        rod_x = x_end + sx * 4.4
        for ry in (y0 + 52.0, ym - 24.0, ym + 24.0, y1 - 52.0):
            h.tube((rod_x, ry, z_bot + 14.0), (rod_x, ry, z_top - 14.0), 1.9, 'Titanium', n=10)
            for zb in (z_bot + 30.0, (z_bot + z_top) * 0.5, z_top - 30.0):
                h.box((x_end + sx * 3.0, ry, zb), (4.6, 8.0, 5.0), 'Keel')
            h.box((rod_x + sx * 1.6, ry + (9.0 if ry < ym else -9.0), z_bot + 78.0), (2.2, 18.0, 3.6), 'Keel')


def _smooth_dome(h, cx, cy, z_base, r_eq, height, n_rad=48, n_lat=14, mat='AmberPaint', mat_cap='Brass'):
    """Single welded smooth-shaded ellipsoid dome cap (zero horizontal stepped ring bands!)."""
    pts = []
    for j in range(n_lat + 1):
        phi = (j / n_lat) * (pi * 0.46)  # stop slightly before pole so zero degenerate cap tris
        rc = r_eq * cos(phi)
        zc = z_base + height * sin(phi)
        for i in range(n_rad):
            a = tau * i / n_rad
            pts.append((cx + rc * cos(a), cy + rc * sin(a), zc))
    # Main dome quads
    fs_main = []
    fs_cap = []
    for j in range(n_lat):
        row_a = j * n_rad
        row_b = (j + 1) * n_rad
        target = fs_cap if j >= n_lat - 2 else fs_main
        for i in range(n_rad):
            ni = (i + 1) % n_rad
            target.append((row_a + i, row_a + ni, row_b + ni, row_b + i))
    h.poly(pts, fs_main, mat)
    h.poly(pts, fs_cap, mat_cap)


def _diagonal_hazard_band(h, cx, cy, z0, z1, r_band, n_stripes=24, mat_bg='Soot', mat_fg='AmberPaint'):
    """Flush-wrapped angled diagonal industrial hazard chevron band around the reactor cylinder."""
    h.tube((cx, cy, z0), (cx, cy, z1), r_band, mat_bg, n=48)
    r_out = r_band + 1.15
    d_ang = tau / n_stripes
    stripe_w = d_ang * 0.44
    slant = d_ang * 0.55
    for i in range(n_stripes):
        a0 = i * d_ang
        a1 = a0 + stripe_w
        b0 = a0 + slant
        b1 = a1 + slant
        pts = [
            (cx + r_out * cos(a0), cy + r_out * sin(a0), z0 + 2.0),
            (cx + r_out * cos(a1), cy + r_out * sin(a1), z0 + 2.0),
            (cx + r_out * cos(b1), cy + r_out * sin(b1), z1 - 2.0),
            (cx + r_out * cos(b0), cy + r_out * sin(b0), z1 - 2.0),
        ]
        # Build thin 1.0 cm shell quad extruded inward slightly so normal stays outward cleanly
        r_in = r_band - 0.1
        pts_in = [
            (cx + r_in * cos(a0), cy + r_in * sin(a0), z0 + 2.0),
            (cx + r_in * cos(a1), cy + r_in * sin(a1), z0 + 2.0),
            (cx + r_in * cos(b1), cy + r_in * sin(b1), z1 - 2.0),
            (cx + r_in * cos(b0), cy + r_in * sin(b0), z1 - 2.0),
        ]
        h.prism(pts_in, pts, mat_fg)


def _build_reactor(h, cx=1110.0, cy=-40.0):
    """Iconic SINGLE sculpted central yellow domed nuclear containment reactor (CS 1.6)."""
    r_core = 166.0
    n_seg = 48

    # Ground plinth collar in Lower B (Z=0..24) and Upper A floor ring (Z=260..278)
    h.tube((cx, cy, 0.0), (cx, cy, 24.0), r_core + 18.0, 'Basalt', n=n_seg)
    h.tube((cx, cy, 24.2), (cx, cy, 40.0), r_core + 10.0, 'Keel', n=n_seg)
    h.tube((cx, cy, 260.2), (cx, cy, 276.0), r_core + 20.0, 'Keel', n=n_seg)

    # Smooth cylindrical core (Z=40.2..680) — split cleanly around diagonal hazard band Z=522..562
    h.tube((cx, cy, 40.2), (cx, cy, 521.8), r_core, 'AmberPaint', n=n_seg)
    _diagonal_hazard_band(h, cx, cy, 522.0, 562.0, r_core + 1.8, n_stripes=24)
    h.tube((cx, cy, 562.2), (cx, cy, 679.8), r_core, 'AmberPaint', n=n_seg)

    # Watertight roof penetration flashing collar (Z=654..682) sealing EXACT circular roof cutout r=190
    h.hollow_tube((cx, cy, 654.0), (cx, cy, 682.0), r_core + 30.0, 'Keel', n=n_seg,
                  r2=r_core + 22.0, wall=28.0, cap_bottom=True, cap_top=True)

    # Single continuous smooth-shaded dome hemisphere (Z=680..790)
    _smooth_dome(h, cx, cy, 680.0, r_core, 110.0, n_rad=48, n_lat=14, mat='AmberPaint', mat_cap='Brass')

    # Solid connected pressure-relief apex valve finial (ZERO floating parts!)
    h.tube((cx, cy, 785.0), (cx, cy, 804.0), 34.0, 'Keel', n=24)
    h.tube((cx, cy, 804.2), (cx, cy, 824.0), 21.0, 'Brass', n=20, r2=15.0)
    h.tube((cx, cy, 824.2), (cx, cy, 836.0), 6.5, 'Brass', n=16)  # central valve stem
    h.tube((cx, cy, 834.0), (cx, cy, 840.0), 9.0, 'Keel', n=16)   # top hub nut
    # Spoked Oxide handwheel solidly joined to valve stem via 4 radial spokes!
    h.arc((cx, cy, 836.0), 20.0, 4.2, 4.2, 'Oxide', n=24)
    for k in range(4):
        a = k * (pi * 0.5)
        h.beam((cx + 6.0 * cos(a), cy + 6.0 * sin(a), 836.0),
               (cx + 19.0 * cos(a), cy + 19.0 * sin(a), 836.0), 3.0, 3.0, 'Oxide')

    # Dark Keel structural steel compression rings & bolt flanges
    for zr, rh, rw in (
        (140.0, 18.0, 11.0),
        (292.0, 20.0, 13.0),
        (456.0, 20.0, 13.0),
        (618.0, 22.0, 14.0),
    ):
        h.arc((cx, cy, zr), r_core + rw * 0.5 + 1.0, rw, rh, 'Keel', n=n_seg)
        for bi in range(16):
            ang = tau * bi / 16
            bx = cx + (r_core + rw + 2.0) * cos(ang)
            by = cy + (r_core + rw + 2.0) * sin(ang)
            h.box((bx, by, zr), (3.4, 5.2, 5.2), 'Brass', yaw=ang)

    # Vertical coolant pipe risers terminating cleanly BELOW roof flashing collar (Z=24..622, ZERO collar clip!)
    for ang_deg in (20, 62, 115, 245, 298, 340):
        ang = ang_deg * pi / 180.0
        pr = r_core + 21.0
        px, py = cx + pr * cos(ang), cy + pr * sin(ang)
        h.tube((px, py, 24.0), (px, py, 616.0), 8.5, 'Titanium', n=14)
        for zc in (140.0, 292.0, 456.0):
            h.tube((px, py, zc - 6.0), (px, py, zc + 6.0), 12.2, 'Keel', n=14)
            h.beam((cx + (r_core + 4.0) * cos(ang), cy + (r_core + 4.0) * sin(ang), zc),
                   (px, py, zc), 12.0, 10.0, 'Keel')
        # Upper manifold elbow diving cleanly into Z=618 compression flange (below Z=654 roof collar!)
        h.tube((px, py, 612.0), (px, py, 628.0), 11.5, 'Keel', n=14)
        h.beam((px, py, 620.0),
               (cx + (r_core - 2.0) * cos(ang), cy + (r_core - 2.0) * sin(ang), 620.0),
               13.0, 13.0, 'Titanium')
        if ang_deg in (62, 245, 340):
            vx, vy = cx + (pr + 12.0) * cos(ang), cy + (pr + 12.0) * sin(ang)
            h.beam((px, py, 378.0), (vx, vy, 378.0), 4.0, 4.0, 'Keel')
            h.arc((vx, vy, 378.0), 13.0, 3.4, 3.4, 'Brass', n=18,
                  axis='X' if abs(cos(ang)) > abs(sin(ang)) else 'Y')

    # Clean riveted inspection hatches & large pressure gauge dials facing BOTH A-site (212 deg) & East approach (292 deg)
    for h_deg in (212.0, 292.0):
        h_ang = h_deg * pi / 180.0
        hx, hy = cx + (r_core + 4.0) * cos(h_ang), cy + (r_core + 4.0) * sin(h_ang)
        h.box((hx, hy, 372.0), (8.0, 68.0, 92.0), 'Keel', yaw=h_ang)
        h.box((cx + (r_core + 7.2) * cos(h_ang), cy + (r_core + 7.2) * sin(h_ang), 372.0),
              (4.0, 54.0, 76.0), 'Titanium', yaw=h_ang)
        h.box((cx + (r_core + 9.4) * cos(h_ang), cy + (r_core + 9.4) * sin(h_ang), 392.0),
              (2.6, 32.0, 16.0), 'Oxide', yaw=h_ang)
        for dg in (-13.0, 13.0):
            tx, ty = -sin(h_ang) * dg, cos(h_ang) * dg
            gx = cx + (r_core + 10.6) * cos(h_ang) + tx
            gy = cy + (r_core + 10.6) * sin(h_ang) + ty
            h.tube((gx - cos(h_ang) * 1.5, gy - sin(h_ang) * 1.5, 358.0),
                   (gx + cos(h_ang) * 1.8, gy + sin(h_ang) * 1.8, 358.0), 8.2, 'Bone', n=16)
            h.tube((gx + cos(h_ang) * 0.4, gy + sin(h_ang) * 0.4, 358.0),
                   (gx + cos(h_ang) * 2.2, gy + sin(h_ang) * 2.2, 358.0), 5.8, 'Brass', n=14)
            h.box((gx + cos(h_ang) * 2.6, gy + sin(h_ang) * 2.6, 359.5), (1.0, 1.4, 5.2), 'Soot', yaw=h_ang)


def _east_roof_with_circular_cutout(h, cx=1110.0, cy=-40.0, r_hole=190.0):
    """Build East A-site roof (X[1080..1780], Y[-1060..460], Z[660..671.6]) with TRUE circular hole around reactor!"""
    z0, z1 = 660.0, 671.6
    y_lo, y_hi = cy - r_hole - 2.0, cy + r_hole + 2.0   # -232 .. 152
    x_hi = cx + r_hole + 2.0                            # 1302
    # Main North, South, and Far-East rectangular slabs
    _box_mm(h, 1080.0, -1060.0, z0, 1780.0, y_lo - 0.1, z1, 'Titanium')
    _box_mm(h, 1080.0, y_hi + 0.1, z0, 1780.0, 460.0, z1, 'Titanium')
    _box_mm(h, x_hi + 0.1, y_lo, z0, 1780.0, y_hi, z1, 'Titanium')
    # Build crisp curved spandrel deck filling ONLY the outside corners between X[1080..1302], Y[-232..152] and circle r_hole!
    n_arc = 12
    from math import acos
    d_ang = acos((1080.0 - cx) / r_hole) - pi * 0.5  # ~0.1586 rad past +/-90 deg to hit X=1080 cleanly
    # South-East spandrel (0 -> +pi/2) + South-West tiny lip (+pi/2 -> +pi/2 + d_ang)
    # North-East spandrel (-pi/2 -> 0) + North-West tiny lip (-pi/2 - d_ang -> -pi/2)
    quads = [
        (0.0, pi * 0.5 + d_ang, (x_hi, y_hi), (1080.0, y_hi)),
        (-pi * 0.5 - d_ang, 0.0, (1080.0, y_lo), (x_hi, y_lo)),
    ]
    for a0, a1, corner_a, corner_b in quads:
        pts_bot, pts_top = [], []
        for i in range(n_arc + 1):
            a = a0 + (a1 - a0) * (i / n_arc)
            pts_bot.append((cx + r_hole * cos(a), cy + r_hole * sin(a), z0))
            pts_top.append((cx + r_hole * cos(a), cy + r_hole * sin(a), z1))
        pts_bot.extend([(corner_b[0], corner_b[1], z0), (corner_a[0], corner_a[1], z0)])
        pts_top.extend([(corner_b[0], corner_b[1], z1), (corner_a[0], corner_a[1], z1)])
        h.prism(pts_bot, pts_top, 'Titanium')
    # Clean standing roof seams stopping outside the cutout rectangle
    _roof_seams_y(h, 1088.0, 1772.0, -1050.0, y_lo - 8.0, z1, 'Titanium', pitch=44.0, seam_w=5.0, seam_h=0.4)
    _roof_seams_y(h, 1088.0, 1772.0, y_hi + 8.0, 450.0, z1, 'Titanium', pitch=44.0, seam_w=5.0, seam_h=0.4)
    _roof_seams_y(h, x_hi + 10.0, 1772.0, y_lo + 12.0, y_hi - 12.0, z1, 'Titanium', pitch=44.0, seam_w=5.0, seam_h=0.4)


def _hyperbolic_cooling_tower(h, cx, cy, height, z_throat, r_throat, b_scale, wall_t=48.0, n_rad=48, n_z=18):
    """True hyperbolic flared cooling tower with formwork lift lines, V-struts & Oxide/Bone aviation bands."""
    def rad_at(z):
        return r_throat * sqrt(1.0 + ((z - z_throat) / b_scale) ** 2)

    z_skirt = 210.0
    r_base = rad_at(z_skirt)

    h.hollow_tube((cx, cy, -10.0), (cx, cy, 34.0), r_base + 78.0, 'Stone', n=n_rad,
                  r2=r_base + 52.0, wall=130.0, cap_bottom=True, cap_top=True)
    h.tube((cx, cy, 0.0), (cx, cy, 24.0), r_base - 40.0, 'Basalt', n=n_rad)

    n_struts = 20
    for i in range(n_struts):
        a0 = tau * i / n_struts
        a1 = tau * (i + 0.5) / n_struts
        a2 = tau * (i + 1.0) / n_struts
        p_bot = (cx + (r_base + 22.0) * cos(a1), cy + (r_base + 22.0) * sin(a1), 24.0)
        p_top0 = (cx + (r_base - 6.0) * cos(a0), cy + (r_base - 6.0) * sin(a0), z_skirt + 24.0)
        p_top2 = (cx + (r_base - 6.0) * cos(a2), cy + (r_base - 6.0) * sin(a2), z_skirt + 24.0)
        h.beam(p_bot, p_top0, 26.0, 28.0, 'Keel')
        h.beam(p_bot, p_top2, 26.0, 28.0, 'Keel')

    h.hollow_tube((cx, cy, z_skirt - 18.0), (cx, cy, z_skirt + 28.0), r_base + 22.0, 'Bone', n=n_rad,
                  r2=r_base + 14.0, wall=wall_t + 26.0, cap_bottom=True, cap_top=True)

    for k in range(n_z):
        za = z_skirt + (height - z_skirt) * (k / n_z)
        zb = z_skirt + (height - z_skirt) * ((k + 1) / n_z)
        frac = (k + 0.5) / n_z
        if frac > 0.88:
            mat = 'Oxide'
        elif frac > 0.79:
            mat = 'Bone'
        elif frac > 0.70:
            mat = 'Oxide'
        elif frac > 0.63:
            mat = 'Bone'
        else:
            # Subtle concrete formwork band rhythm on lower tower shell
            mat = 'Ceramica' if (k % 3 == 1 and frac > 0.25) else 'Stone'
        h.hollow_tube((cx, cy, za), (cx, cy, zb), rad_at(za), mat, n=n_rad,
                      r2=rad_at(zb), wall=wall_t, cap_bottom=False, cap_top=(k == n_z - 1))

    r_top = rad_at(height)
    h.hollow_tube((cx, cy, height - 10.0), (cx, cy, height + 36.0), r_top + 18.0, 'Bone', n=n_rad,
                  r2=r_top + 22.0, wall=wall_t + 22.0, cap_bottom=True, cap_top=True)


def _exhaust_stack(h, cx, cy, height, r_bot, r_top):
    h.tube((cx, cy, -10.0), (cx, cy, 120.0), r_bot + 26.0, 'Basalt', n=20, r2=r_bot + 16.0)
    tiers = 12
    for i in range(tiers):
        za = 120.0 + (height - 120.0) * (i / tiers)
        zb = 120.0 + (height - 120.0) * ((i + 1) / tiers)
        ra = r_bot + (r_top - r_bot) * (i / tiers)
        rb = r_bot + (r_top - r_bot) * ((i + 1) / tiers)
        if i in (8, 10):
            mat = 'Oxide'
        elif i in (9, 11):
            mat = 'Bone'
        else:
            mat = 'Titanium'
        h.tube((cx, cy, za), (cx, cy, zb), ra, mat, n=24, r2=rb)
    h.hollow_tube((cx, cy, height), (cx, cy, height + 40.0), r_top + 12.0, 'Keel', n=24,
                  r2=r_top + 12.0, wall=18.0, cap_bottom=True, cap_top=True)


def _crag_noise(u, v, seed):
    """Multi-octave harmonic sandstone ridge & vertical erosion noise (deterministic)."""
    return (
        0.50 * sin(u * 0.0019 + seed * 1.3 + 0.4 * sin(v * 0.0042))
        + 0.28 * cos(u * 0.0043 - seed * 2.1 + 0.7 * sin(u * 0.0011))
        + 0.14 * sin(u * 0.0091 + v * 0.0029 + seed * 0.7)
        + 0.08 * cos(u * 0.0170 - v * 0.0053 + seed * 3.1)
    )


def _seamless_cliff_wall(h, p_start, p_end, normal_in, seed, n_u=44, n_v=9, z_base=115.0, z_rim_base=840.0):
    """Continuous seamless displaced desert sandstone cliff wall — ZERO vertical panel gaps!"""
    ax, ay = p_start
    bx, by = p_end
    nx, ny = normal_in
    dx, dy = bx - ax, by - ay
    span = hypot(dx, dy)
    tx, ty = dx / span, dy / span

    # Grid of vertices curving from concrete plinth up past Z=740 to dissolve the box perimeter
    grid = []
    # Build seamless watertight grid with gentle flowing strata & corner taper to zero bleed
    for iv in range(n_v + 1):
        fv = iv / n_v
        row = []
        for iu in range(n_u + 1):
            fu = iu / n_u
            u = fu * span
            corner_fade = min(1.0, min(fu, 1.0 - fu) * 6.5)
            ridge = 115.0 * _crag_noise(u, 0.0, seed) + 75.0 * sin(fu * pi * 3.0 + seed)
            z_top = z_rim_base + corner_fade * ridge
            strata_wave = (36.0 * sin(u * 0.0014 + seed * 0.9) + 16.0 * cos(u * 0.0031 - seed * 1.4)) * sin(fv * pi)
            z = z_base + (z_top - z_base) * fv + strata_wave
            if iv == 0:
                relief = 6.0 * corner_fade
            else:
                lean_back = max(0.0, (z - 700.0) * 0.42)
                flute = 18.0 * _crag_noise(u * 1.1, z * 0.45, seed + 4.2) * corner_fade
                bulge = (1.0 - fv * 0.72) * 10.0 * corner_fade
                relief = max(-lean_back - 120.0, min(22.0, bulge + flute - lean_back))
            px = ax + tx * u + nx * relief
            py = ay + ty * u + ny * relief
            row.append((px, py, z))
        grid.append(row)

    # Back-side apron vertices closing cliff top organically onto outer rock skirt
    back_row = []
    for iu in range(n_u + 1):
        px, py, pz = grid[-1][iu]
        back_row.append((px - nx * 280.0, py - ny * 280.0, pz - 45.0))

    # Emit continuous faces grouped by wavy strata materials (Talus / Sienna / Crust)
    pts = []
    idx_map = {}
    for iv in range(n_v + 1):
        for iu in range(n_u + 1):
            idx_map[(iv, iu)] = len(pts)
            pts.append(grid[iv][iu])
    back_idx = []
    for iu in range(n_u + 1):
        back_idx.append(len(pts))
        pts.append(back_row[iu])

    mat_faces = {'Talus': [], 'Sienna': [], 'Crust': []}
    for iv in range(n_v):
        # Assign material purely by row index so flowing wavy grid edges form silky continuous strata ribbons!
        if iv >= n_v - 2:
            mat = 'Crust'
        elif iv in (3, 4):
            mat = 'Sienna'
        else:
            mat = 'Talus'
        for iu in range(n_u):
            v00 = idx_map[(iv, iu)]
            v10 = idx_map[(iv, iu + 1)]
            v11 = idx_map[(iv + 1, iu + 1)]
            v01 = idx_map[(iv + 1, iu)]
            mat_faces[mat].append((v00, v10, v11, v01))
    # Cap top ridge seamlessly sloping down behind wall
    for iu in range(n_u):
        v0 = idx_map[(n_v, iu)]
        v1 = idx_map[(n_v, iu + 1)]
        b1 = back_idx[iu + 1]
        b0 = back_idx[iu]
        mat_faces['Crust'].append((v0, v1, b1, b0))

    for mat, flist in mat_faces.items():
        if flist:
            h.poly(pts, flist, mat)


def _layered_canyon_ridge(h, rng):
    """High-res sculpted desert sandstone canyon mesas with vertical erosion fluting & ridge noise."""
    def sculpted_mesa(cx, cy, peak_z, rad, seed, n_ang=32, n_h=8):
        # Strictly enforce zero skirt bleed inside playable perimeter +/-3240 x +/-2540!
        max_skirt = rad * 1.32
        if abs(cx) < 3240.0 + max_skirt and abs(cy) < 2540.0 + max_skirt:
            if abs(cx) / 3240.0 >= abs(cy) / 2540.0:
                cx = copysign(3240.0 + max_skirt + 60.0, cx if cx != 0 else 1.0)
            else:
                cy = copysign(2540.0 + max_skirt + 60.0, cy if cy != 0 else 1.0)

        # Continuous lofted craggy rock mass (no flat pancake steps!)
        pts = []
        base_r = []
        for k in range(n_ang):
            a = tau * k / n_ang
            flute = (
                1.0
                + 0.16 * sin(2 * a + seed * 1.1)
                + 0.11 * cos(3 * a - seed * 0.7)
                + 0.08 * sin(5 * a + seed * 2.3)
                + 0.05 * cos(8 * a - seed * 1.6)
                + 0.03 * sin(13 * a + seed * 0.5)
            )
            base_r.append(flute)

        for j in range(n_h + 1):
            fj = j / n_h
            # Steep terraced desert cliff profile (concave talus apron -> vertical cliff -> ragged caprock)
            taper = 1.28 - 0.30 * (fj ** 0.72) - 0.14 * (fj ** 2.6)
            for k in range(n_ang):
                a = tau * k / n_ang
                # Non-uniform vertical ledge displacement
                ledge = 0.06 * sin(fj * pi * 3.0 + a * 2.0 + seed) + 0.035 * cos(fj * pi * 5.0 - a * 3.0)
                rk = rad * base_r[k] * (taper + ledge)
                # Asymmetric jagged crest relief (NO dead-flat horizontal pancake!)
                crest = (1.0 if j == n_h else fj ** 1.6) * (
                    165.0 * sin(2 * a + seed * 1.7)
                    + 95.0 * cos(4 * a - seed * 0.9)
                    + 42.0 * sin(7 * a + seed * 2.1)
                )
                zk = -40.0 + (peak_z + 40.0) * fj + crest
                pts.append((cx + rk * cos(a), cy + rk * sin(a), zk))

        # Top cap center vertex pulled up gently to avoid flat mesa table
        top_ctr = len(pts)
        pts.append((cx + 0.06 * rad * cos(seed), cy + 0.06 * rad * sin(seed), peak_z + 35.0))

        mat_faces = {'Talus': [], 'Sienna': [], 'Crust': []}
        for j in range(n_h):
            # Continuous row-band strata (flowing naturally via lofted crest/ledge wave, zero stair-steps!)
            if j >= n_h - 2:
                mat = 'Crust'
            elif j in (2, 3):
                mat = 'Sienna'
            else:
                mat = 'Talus'
            for k in range(n_ang):
                nk = (k + 1) % n_ang
                a00 = j * n_ang + k
                a10 = j * n_ang + nk
                a11 = (j + 1) * n_ang + nk
                a01 = (j + 1) * n_ang + k
                mat_faces[mat].append((a00, a10, a11, a01))
        for k in range(n_ang):
            nk = (k + 1) % n_ang
            mat_faces['Crust'].append((n_h * n_ang + k, n_h * n_ang + nk, top_ctr))

        for mat, flist in mat_faces.items():
            if flist:
                h.poly(pts, flist, mat)

    def superellipse_pt(ang, rx, ry, exp_p=0.40):
        ca, sa = cos(ang), sin(ang)
        return (copysign(abs(ca) ** exp_p, ca) * rx, copysign(abs(sa) ** exp_p, sa) * ry)

    # Ring 1: Tight overlapping sculpted desert canyon cliff rim (pulled cleanly outside SE overview corner)
    inner_count = 36
    for i in range(inner_count):
        ang = tau * i / inner_count
        bx, by = superellipse_pt(ang, 4950.0, 4220.0, 0.36)
        is_east_tower_zone = (bx > 3000.0 and abs(by) < 2500.0)
        if is_east_tower_zone:
            peak_z = rng.uniform(860.0, 1180.0)
            bx += 1250.0
            rad = rng.uniform(760.0, 980.0)
        else:
            peak_z = 1280.0 + 340.0 * sin(3.0 * ang + 0.5) + 210.0 * cos(5.0 * ang - 0.8)
            rad = rng.uniform(900.0, 1180.0)
        sculpted_mesa(bx, by, peak_z, rad, seed=i * 1.7 + 0.3, n_ang=24, n_h=7)

    # Ring 2: Tall distant desert horizon canyon range
    outer_count = 26
    for i in range(outer_count):
        ang = tau * (i + 0.5) / outer_count
        bx, by = superellipse_pt(ang, 6900.0, 5950.0, 0.44)
        peak_z = 1920.0 + 540.0 * sin(2.0 * ang + 1.1) + 310.0 * cos(4.0 * ang - 0.4)
        if bx > 3500.0 and abs(by) < 2600.0:
            peak_z = min(peak_z, 1650.0)
            bx += 900.0
        sculpted_mesa(bx, by, peak_z, rng.uniform(1400.0, 1820.0), seed=i * 2.3 + 5.1, n_ang=32, n_h=8)


def _perimeter_canyon_wall(h):
    """Authentic CS 1.6 perimeter canyon rock retaining wall flush to +/-3080, +/-2380."""
    # Structural collision-aligned outer containment box behind seamless cliff mesh
    _box_mm(h, -3200.0, -2500.0, 0.0, -3080.0, 2500.0, 740.0, 'Talus')
    _box_mm(h,  3080.0, -2500.0, 0.0,  3200.0, 2500.0, 740.0, 'Talus')
    _box_mm(h, -3080.0, -2500.0, 0.0,  3080.0, -2380.0, 740.0, 'Talus')
    _box_mm(h, -3080.0,  2380.0, 0.0,  3080.0,  2500.0, 740.0, 'Talus')

    # Industrial poured concrete lower retaining plinth + coping rail (clean transition into cliffs)
    _box_mm(h, -3080.0, -2380.0, 0.0, -3072.0, 2380.0, 128.0, 'Rainstone')
    _box_mm(h,  3072.0, -2380.0, 0.0,  3080.0, 2380.0, 128.0, 'Rainstone')
    _box_mm(h, -3072.0, -2380.0, 0.0,  3072.0, -2372.0, 128.0, 'Rainstone')
    _box_mm(h, -3072.0,  2372.0, 0.0,  3072.0,  2380.0, 128.0, 'Rainstone')

    _box_mm(h, -3080.0, -2380.0, 128.2, -3068.0, 2380.0, 140.0, 'Keel')
    _box_mm(h,  3068.0, -2380.0, 128.2,  3080.0, 2380.0, 140.0, 'Keel')
    _box_mm(h, -3068.0, -2380.0, 128.2,  3068.0, -2368.0, 140.0, 'Keel')
    _box_mm(h, -3068.0,  2368.0, 128.2,  3068.0,  2380.0, 140.0, 'Keel')

    # Seamless continuous displaced canyon cliffs (NO vertical panel gaps, gentle organic rim!)
    _seamless_cliff_wall(h, (-3078.0,  2372.0), ( 3078.0,  2372.0), ( 0.0, -1.0), seed=1.1, n_u=60, n_v=9)
    _seamless_cliff_wall(h, ( 3078.0, -2372.0), (-3078.0, -2372.0), ( 0.0,  1.0), seed=2.7, n_u=60, n_v=9)
    _seamless_cliff_wall(h, (-3072.0, -2378.0), (-3072.0,  2378.0), ( 1.0,  0.0), seed=4.3, n_u=48, n_v=9)
    _seamless_cliff_wall(h, ( 3072.0,  2378.0), ( 3072.0, -2378.0), (-1.0,  0.0), seed=6.9, n_u=48, n_v=9)


def _concrete_wall(h, x0, y0, z0, x1, y1, z1, mat_main='Rainstone', base_h=24.0, cap_h=10.0, dado=False, inset_ends=True):
    """Clean industrial concrete wall with Stone plinth, optional Enamel dado & Keel coping."""
    _box_mm(h, x0, y0, z0, x1, y1, z1, mat_main)
    dx, dy = x1 - x0, y1 - y0
    pad = 3.0 if inset_ends else 0.0
    if dx >= dy:
        if dx <= pad * 2.5:
            return
        _box_mm(h, x0 + pad, y0 - 1.6, z0, x1 - pad, y1 + 1.6, min(z1, z0 + base_h), 'Stone')
        _box_mm(h, x0 + pad, y0 - 2.0, max(z0, z1 - cap_h), x1 - pad, y1 + 2.0, z1 + 0.8, 'Keel')
        if dado and z1 - z0 > 180.0:
            _box_mm(h, x0 + pad, y0 - 1.3, z0 + 115.0, x1 - pad, y1 + 1.3, z0 + 129.0, 'Slate')
            _box_mm(h, x0 + pad, y0 - 0.8, z0 + 129.2, x1 - pad, y1 + 0.8, z0 + 185.0, 'Enamel')
    else:
        if dy <= pad * 2.5:
            return
        _box_mm(h, x0 - 1.6, y0 + pad, z0, x1 + 1.6, y1 - pad, min(z1, z0 + base_h), 'Stone')
        _box_mm(h, x0 - 2.0, y0 + pad, max(z0, z1 - cap_h), x1 + 2.0, y1 - pad, z1 + 0.8, 'Keel')
        if dado and z1 - z0 > 180.0:
            _box_mm(h, x0 - 1.3, y0 + pad, z0 + 115.0, x1 + 1.3, y1 - pad, z0 + 129.0, 'Slate')
            _box_mm(h, x0 - 0.8, y0 + pad, z0 + 129.2, x1 + 0.8, y1 - pad, z0 + 185.0, 'Enamel')


def _doorway_lintel(h, x0, y0, x1, y1, z_bot, z_top, mat='Keel'):
    _box_mm(h, x0, y0, z_bot, x1, y1, z_top, mat)


def _site_stencil_A(h, cx=620.0, cy=-300.0, z_floor=260.0):
    """Flush matte painted industrial bombsite A decal — cleanly clipped clear of Default wood crates!"""
    # Note Default crates occupy X[420..680], Y[-560..-420]. Shift painted box cleanly south of Y=-418!
    x0, x1 = cx - 200.0, cx + 220.0  # 420 .. 840
    y0, y1 = -414.0, -76.0           # clears Y=-420 crate edge cleanly!
    bw = 16.0
    z0, z1 = z_floor + 0.08, z_floor + 0.36
    _box_mm(h, x0, y0, z0, x1, y0 + bw, z1, 'Sunset')
    _box_mm(h, x0, y1 - bw, z0, x1, y1, z1, 'Sunset')
    _box_mm(h, x0, y0 + bw + 0.2, z0, x0 + bw, y1 - bw - 0.2, z1, 'Sunset')
    _box_mm(h, x1 - bw, y0 + bw + 0.2, z0, x1, y1 - bw - 0.2, z1, 'Sunset')
    acx, acy = (x0 + x1) * 0.5, (y0 + y1) * 0.5
    zm = (z0 + z1) * 0.5
    h.beam((acx - 78.0, acy - 84.0, zm), (acx, acy + 88.0, zm), 24.0, 0.30, 'AmberPaint')
    h.beam((acx + 78.0, acy - 84.0, zm), (acx, acy + 88.0, zm), 24.0, 0.30, 'AmberPaint')
    _box_mm(h, acx - 46.0, acy - 22.0, z0 + 0.04, acx + 46.0, acy + 4.0, z1 + 0.06, 'AmberPaint')


def _site_stencil_B(h, cx=620.0, cy=120.0, z_floor=0.0):
    """Flush matte painted industrial bombsite B decal (<=0.38 cm, subtle glow)."""
    half = 210.0
    bw = 16.0
    z0, z1 = z_floor + 0.08, z_floor + 0.36
    _box_mm(h, cx - half, cy - half, z0, cx + half, cy - half + bw, z1, 'Ice')
    _box_mm(h, cx - half, cy + half - bw, z0, cx + half, cy + half, z1, 'Ice')
    _box_mm(h, cx - half, cy - half + bw + 0.2, z0, cx - half + bw, cy + half - bw - 0.2, z1, 'Ice')
    _box_mm(h, cx + half - bw, cy - half + bw + 0.2, z0, cx + half, cy + half - bw - 0.2, z1, 'Ice')
    _box_mm(h, cx - 68.0, cy - 96.0, z0 + 0.04, cx - 40.0, cy + 96.0, z1 + 0.06, 'Ice')
    _box_mm(h, cx - 39.8, cy + 68.0, z0 + 0.04, cx + 50.0, cy + 96.0, z1 + 0.06, 'Ice')
    _box_mm(h, cx - 39.8, cy - 14.0, z0 + 0.04, cx + 54.0, cy + 14.0, z1 + 0.06, 'Ice')
    _box_mm(h, cx - 39.8, cy - 96.0, z0 + 0.04, cx + 54.0, cy - 68.0, z1 + 0.06, 'Ice')
    _box_mm(h, cx + 34.0, cy + 14.2, z0 + 0.04, cx + 62.0, cy + 82.0, z1 + 0.06, 'Ice')
    _box_mm(h, cx + 38.0, cy - 82.0, z0 + 0.04, cx + 66.0, cy - 14.2, z1 + 0.06, 'Ice')


def _strip_lamp(h, cx, cy, z_top, length_x=130.0, length_y=18.0, mat_glow='Halo'):
    _box_mm(h, cx - length_x * 0.5 - 4.0, cy - length_y * 0.5 - 4.0, z_top - 10.0,
            cx + length_x * 0.5 + 4.0, cy + length_y * 0.5 + 4.0, z_top, 'Keel')
    _box_mm(h, cx - length_x * 0.5, cy - length_y * 0.5, z_top - 12.6,
            cx + length_x * 0.5, cy + length_y * 0.5, z_top - 9.8, mat_glow)


def _railing_x(h, x0, x1, y_c, z_floor, height=56.0, mat='Keel'):
    if x1 - x0 < 30.0:
        return
    h.tube((x0, y_c, z_floor + height), (x1, y_c, z_floor + height), 2.6, mat, n=8)
    h.tube((x0, y_c, z_floor + height * 0.52), (x1, y_c, z_floor + height * 0.52), 1.9, mat, n=8)
    n_posts = max(2, int((x1 - x0) / 190.0) + 1)
    for i in range(n_posts):
        px = x0 + (x1 - x0) * (i / (n_posts - 1))
        h.tube((px, y_c, z_floor), (px, y_c, z_floor + height + 1.0), 2.4, mat, n=8)


def _railing_y(h, x_c, y0, y1, z_floor, height=56.0, mat='Keel'):
    if y1 - y0 < 30.0:
        return
    h.tube((x_c, y0, z_floor + height), (x_c, y1, z_floor + height), 2.6, mat, n=8)
    h.tube((x_c, y0, z_floor + height * 0.52), (x_c, y1, z_floor + height * 0.52), 1.9, mat, n=8)
    n_posts = max(2, int((y1 - y0) / 190.0) + 1)
    for i in range(n_posts):
        py = y0 + (y1 - y0) * (i / (n_posts - 1))
        h.tube((x_c, py, z_floor), (x_c, py, z_floor + height + 1.0), 2.4, mat, n=8)


def _ramp_x_exact(h, x_start, x_end, y_c, width, z_start, z_end, mat_top, mat_side='Stone', steps=10):
    dx = x_end - x_start
    dz = z_end - z_start
    length = hypot(dx, dz)
    half_t = 20.0
    v = h.V((dx, 0.0, dz))
    q = v.to_track_quat('X', 'Z')
    n_up = q @ h.V((0.0, 0.0, 1.0))
    mid = h.V(((x_start + x_end) * 0.5, y_c, (z_start + z_end) * 0.5)) - n_up * half_t
    h.box(mid, (length, width, 40.0), mat_top, q=q)

    lo_x, hi_x = min(x_start, x_end), max(x_start, x_end)
    step_w = (hi_x - lo_x) / steps
    for i in range(steps):
        sx0 = lo_x + i * step_w + 0.5
        sx1 = lo_x + (i + 1) * step_w - 0.5
        xm = (sx0 + sx1) * 0.5
        t = (xm - x_start) / dx
        top_z = z_start + dz * t - 4.5
        if top_z > 2.0:
            _box_mm(h, sx0, y_c - width * 0.48, 0.2, sx1, y_c + width * 0.48, top_z, mat_side)

    for sy in (-1, 1):
        yc_edge = y_c + sy * (width * 0.5 + 3.4)
        h.beam((x_start, yc_edge, z_start + 8.0), (x_end, yc_edge, z_end + 8.0), 6.0, 16.0, 'Keel')
        h.tube((x_start, yc_edge, z_start + 54.0), (x_end, yc_edge, z_end + 54.0), 2.4, 'Keel', n=8)
        for f in (0.04, 0.35, 0.65, 0.96):
            px = x_start + dx * f
            pz = z_start + dz * f
            h.tube((px, yc_edge, pz + 8.0), (px, yc_edge, pz + 54.0), 2.1, 'Keel', n=8)


def _ramp_y_exact(h, x_c, y_start, y_end, width, z_start, z_end, mat_top='Titanium', mat_side='Keel'):
    dy = y_end - y_start
    dz = z_end - z_start
    length = hypot(dy, dz)
    half_t = 20.0
    v = h.V((0.0, dy, dz))
    q = v.to_track_quat('X', 'Z')
    n_up = q @ h.V((0.0, 0.0, 1.0))
    mid = h.V((x_c, (y_start + y_end) * 0.5, (z_start + z_end) * 0.5)) - n_up * half_t
    h.box(mid, (length, width, 40.0), mat_top, q=q)

    for f in (0.28, 0.55, 0.82, 0.98):
        py = y_start + dy * f
        pz = z_start + dz * f - 18.0
        if pz > 20.0:
            for sx in (-1, 1):
                px = x_c + sx * (width * 0.45)
                _box_mm(h, px - 6.0, py - 6.0, 0.2, px + 6.0, py + 6.0, pz, mat_side)
            _box_mm(h, x_c - width * 0.48, py - 5.0, pz - 12.0, x_c + width * 0.48, py + 5.0, pz, mat_side)

    for sx in (-1, 1):
        xc_edge = x_c + sx * (width * 0.5 + 3.4)
        h.beam((xc_edge, y_start, z_start + 8.0), (xc_edge, y_end, z_end + 8.0), 6.0, 16.0, 'Keel')
        h.tube((xc_edge, y_start, z_start + 54.0), (xc_edge, y_end, z_end + 54.0), 2.4, 'Keel', n=8)
        for f in (0.04, 0.35, 0.65, 0.96):
            py = y_start + dy * f
            pz = z_start + dz * f
            h.tube((xc_edge, py, pz + 8.0), (xc_edge, py, pz + 54.0), 2.1, 'Keel', n=8)


def _build_ground_and_zones(h):
    _box_mm(h, -170.0, -1050.0, -80.0, 1770.0, 450.0, 0.0, 'Ceramica')
    _box_mm(h, -1480.0, -2380.0, -80.0, -170.0, 220.0, 0.0, 'Ceramica')
    _box_mm(h, -170.0, -2380.0, -80.0, 560.0, -1050.0, 0.0, 'Ceramica')
    _box_mm(h, -3200.0, -2500.0, -80.0, -1480.0, 2500.0, 0.0, 'Rainstone')
    _box_mm(h, -1480.0, -2500.0, -80.0, 560.0, -2380.0, 0.0, 'Rainstone')
    _box_mm(h, 560.0, -2500.0, -80.0, 3200.0, -1050.0, 0.0, 'Rainstone')
    _box_mm(h, 1770.0, -1050.0, -80.0, 3200.0, 2500.0, 0.0, 'Rainstone')
    _box_mm(h, -1480.0, 220.0, -80.0, -170.0, 2500.0, 0.0, 'Rainstone')
    _box_mm(h, -170.0, 450.0, -80.0, 1770.0, 2500.0, 0.0, 'Rainstone')

    # Painted Yard safety lines (T-terminated cleanly before Garage threshold line!)
    _box_mm(h, -1480.0, 740.0, 0.12, 1140.0, 760.0, 0.42, 'Bone')
    _box_mm(h, -1480.0, 1780.0, 0.12, 1476.0, 1800.0, 0.42, 'Bone')
    _box_mm(h, 1480.0, 1140.0, 0.12, 1500.0, 1960.0, 0.42, 'AmberPaint')
    _box_mm(h, 1550.0, 1140.0, 0.12, 2150.0, 1960.0, 0.36, 'Ceramica')
    _box_mm(h, 1580.0, 1280.0, 0.38, 2120.0, 1298.0, 0.48, 'AmberPaint')
    _box_mm(h, 1580.0, 1802.0, 0.38, 2120.0, 1820.0, 0.48, 'AmberPaint')

    # Distant desert sandstone basin apron outside arena perimeter
    _box_mm(h, -9600.0, -8600.0, -80.0, -3200.0, 8600.0, -6.0, 'Talus')
    _box_mm(h,  3200.0, -8600.0, -80.0,  9600.0, 8600.0, -6.0, 'Talus')
    _box_mm(h, -3200.0, -8600.0, -80.0,  3200.0, -2500.0, -6.0, 'Talus')
    _box_mm(h, -3200.0,  2500.0, -80.0,  3200.0,  8600.0, -6.0, 'Talus')


def _build_upper_a_and_lower_b(h):
    panels = [
        (-180.0, -1060.0, 320.0, 460.0),
        (520.0, -1060.0, 1780.0, 460.0),
        (320.0, -1060.0, 520.0, 80.0),
        (320.0, 280.0, 520.0, 460.0),
    ]
    for x0, y0, x1, y1 in panels:
        _box_mm(h, x0, y0, 248.0, x1, y1, 260.0, 'Titanium')

    for yj in (-920.0, -640.0, -360.0, -80.0, 200.0, 400.0):
        _box_mm(h, -168.0, yj - 6.0, 234.0, 310.0, yj + 6.0, 247.8, 'Keel')
        _box_mm(h, 530.0, yj - 6.0, 234.0, 1768.0, yj + 6.0, 247.8, 'Keel')
    for xg in (0.0, 200.0, 680.0, 920.0, 1340.0, 1560.0):
        _box_mm(h, xg - 2.0, -1040.0, 260.06, xg + 2.0, 440.0, 260.34, 'Keel')

    # Vent drop chute collar (X[312..528], Y[72..288], Z[110..260]) + engineered exterior stiffeners & hazard band
    _box_mm(h, 312.0, 80.0, 110.0, 320.0, 280.0, 260.0, 'Titanium')
    _box_mm(h, 520.0, 80.0, 110.0, 528.0, 280.0, 260.0, 'Titanium')
    _box_mm(h, 312.0, 72.0, 110.0, 528.0, 80.0, 260.0, 'Titanium')
    _box_mm(h, 312.0, 280.0, 110.0, 528.0, 288.0, 260.0, 'Titanium')
    # Exterior riveted stiffener frame & yellow hazard band visible from Lower B
    _box_mm(h, 309.5, 69.5, 110.0, 530.5, 71.9, 126.0, 'AmberPaint')
    _box_mm(h, 309.5, 288.1, 110.0, 530.5, 290.5, 126.0, 'AmberPaint')
    _box_mm(h, 309.5, 72.0, 110.0, 311.9, 288.0, 126.0, 'AmberPaint')
    _box_mm(h, 528.1, 72.0, 110.0, 530.5, 288.0, 126.0, 'AmberPaint')
    for rx in (368.0, 420.0, 472.0):
        _box_mm(h, rx - 3.0, 69.8, 126.2, rx + 3.0, 71.9, 247.5, 'Keel')
        _box_mm(h, rx - 3.0, 288.1, 126.2, rx + 3.0, 290.2, 247.5, 'Keel')
    for ry in (128.0, 180.0, 232.0):
        _box_mm(h, 309.8, ry - 3.0, 126.2, 311.9, ry + 3.0, 247.5, 'Keel')
        _box_mm(h, 528.1, ry - 3.0, 126.2, 530.2, ry + 3.0, 247.5, 'Keel')
    _box_mm(h, 306.0, 66.0, 260.2, 534.0, 80.0, 264.8, 'AmberPaint')
    _box_mm(h, 306.0, 280.0, 260.2, 534.0, 294.0, 264.8, 'AmberPaint')
    _box_mm(h, 306.0, 80.2, 260.2, 320.0, 279.8, 264.8, 'AmberPaint')
    _box_mm(h, 520.0, 80.2, 260.2, 534.0, 279.8, 264.8, 'AmberPaint')
    for vx in (310.0, 524.0):
        for vy in (70.0, 284.0):
            _box_mm(h, vx, vy, 108.0, vx + 6.0, vy + 6.0, 265.2, 'Keel')
    h.tube((324.0, 150.0, 6.0), (324.0, 150.0, 258.0), 2.4, 'AmberPaint', n=8)
    h.tube((324.0, 210.0, 6.0), (324.0, 210.0, 258.0), 2.4, 'AmberPaint', n=8)
    for zr in range(24, 254, 28):
        h.tube((324.0, 150.0, zr), (324.0, 210.0, zr), 1.8, 'AmberPaint', n=8)

    _site_stencil_A(h, 620.0, -300.0, 260.0)
    _site_stencil_B(h, 620.0, 120.0, 0.0)

    _concrete_wall(h, -190.0, -1060.0, 0.0, -170.0, 460.0, 248.0, dado=True)
    _concrete_wall(h, -170.0, -1070.0, 0.0, -60.0, -1050.0, 248.0, dado=True)
    _concrete_wall(h, 240.0, -1070.0, 0.0, 1780.0, -1050.0, 248.0, dado=True)
    _doorway_lintel(h, -60.0, -1072.0, 240.0, -1048.0, 226.0, 248.0, 'Keel')
    _concrete_wall(h, -170.0, 450.0, 0.0, 1200.0, 470.0, 248.0, dado=True)
    _concrete_wall(h, 1460.0, 450.0, 0.0, 1780.0, 470.0, 248.0, dado=True)
    _doorway_lintel(h, 1200.0, 448.0, 1460.0, 472.0, 224.0, 248.0, 'AmberPaint')
    _concrete_wall(h, 1770.0, -1050.0, 0.0, 1790.0, -260.0, 248.0, dado=True)
    _concrete_wall(h, 1770.0, 60.0, 0.0, 1790.0, 450.0, 248.0, dado=True)
    _doorway_lintel(h, 1768.0, -260.0, 1792.0, 60.0, 224.0, 248.0, 'Keel')

    for px in (240.0, 740.0, 1220.0):
        _box_mm(h, px - 14.0, -1048.0, 0.2, px + 14.0, -1034.0, 246.0, 'Stone')
    for px in (180.0, 680.0, 1180.0):
        _box_mm(h, px - 14.0, 434.0, 0.2, px + 14.0, 448.0, 246.0, 'Stone')

    for y0, y1 in ((-480.0, -40.0), (140.0, 440.0)):
        _box_mm(h, 360.0, y0, 0.0, 370.0, y1, 247.6, 'Titanium')
        _box_mm(h, 358.0, y0, 0.0, 372.0, y1, 14.0, 'Keel')
        _box_mm(h, 358.0, y0, 232.0, 372.0, y1, 247.6, 'Keel')
        _box_mm(h, 358.0, y0, 14.2, 372.0, y0 + 10.0, 231.8, 'Keel')
        _box_mm(h, 358.0, y1 - 10.0, 14.2, 372.0, y1, 231.8, 'Keel')
        _corrugated_ribs_y(h, 360.0, -1, y0 + 16.0, y1 - 16.0, 18.0, 228.0, 'Titanium', pitch=28.0, rib_w=5.0, depth=1.2)
        _corrugated_ribs_y(h, 370.0, +1, y0 + 16.0, y1 - 16.0, 18.0, 228.0, 'Titanium', pitch=28.0, rib_w=5.0, depth=1.2)

    _box_mm(h, 1340.0, -1040.0, 0.0, 1350.0, -560.0, 240.0, 'Titanium')
    _box_mm(h, 1350.2, -570.0, 0.0, 1760.0, -560.0, 240.0, 'Titanium')
    _box_mm(h, 1338.0, -1040.0, 96.0, 1352.0, -560.0, 114.0, 'AmberPaint')
    _box_mm(h, 1352.2, -572.0, 96.0, 1760.0, -558.0, 114.0, 'AmberPaint')
    _box_mm(h, 1338.0, -880.0, 140.0, 1352.0, -700.0, 194.0, 'Glass')
    _box_mm(h, 1460.0, -572.0, 140.0, 1660.0, -558.0, 194.0, 'Glass')

    _wood_crate(h, 680.0, -680.0, 0.0, 820.0, -540.0, 124.0)

    _strip_lamp(h, 620.0, 120.0, 233.8, 160.0, 22.0, 'Ice')
    _strip_lamp(h, 140.0, -340.0, 233.8, 140.0, 20.0, 'Halo')
    _strip_lamp(h, 1540.0, -820.0, 233.8, 130.0, 20.0, 'Halo')
    _strip_lamp(h, 880.0, -240.0, 233.8, 140.0, 20.0, 'Ice')


def _build_lobby_radio_ramp_hut(h):
    # Seamless continuous West Lobby-to-Radio concrete wall (NO Z=360 notch or broken dado at Y=-1400..-1380!)
    _concrete_wall(h, -1520.0, -2380.0, 0.0, -1480.0, -560.0, 380.0, dado=True, inset_ends=False)
    _concrete_wall(h, -1520.0, 40.0, 0.0, -1480.0, 260.0, 380.0, dado=True, inset_ends=False)
    # Framed steel Lobby entrance portal over T-Spawn doorway Y[-560..40]
    _doorway_lintel(h, -1524.0, -560.0, -1476.0, 40.0, 290.0, 380.0, 'Slate')
    _box_mm(h, -1526.0, -562.0, 286.0, -1474.0, 42.0, 296.0, 'Keel')
    _box_mm(h, -1526.0, -562.0, 372.0, -1474.0, 42.0, 382.0, 'Keel')
    _box_mm(h, -1525.0, -562.0, 0.2, -1475.0, -552.0, 286.0, 'Keel')
    _box_mm(h, -1525.0, 32.0, 0.2, -1475.0, 42.0, 286.0, 'Keel')

    _concrete_wall(h, -1479.8, 220.0, 0.0, -580.0, 260.0, 380.0, dado=True)
    # Interior Lobby/Radio divider cleanly starts INSIDE West wall X=-1479.8
    _concrete_wall(h, -1479.8, -1400.0, 0.0, -1120.0, -1360.0, 360.0, dado=True)
    _concrete_wall(h, -840.0, -1400.0, 0.0, -580.0, -1360.0, 360.0, dado=True)
    _doorway_lintel(h, -1120.0, -1402.0, -840.0, -1358.0, 270.0, 360.0, 'Keel')

    _concrete_wall(h, -600.0, -2380.0, 0.0, -560.0, -1820.0, 360.0, dado=True)
    _wood_crate(h, -1180.0, -2140.0, 0.0, -960.0, -1980.0, 108.0, 'Packing', 'Keel', 'Slate')
    _box_mm(h, -1174.0, -2134.0, 108.2, -966.0, -1986.0, 118.0, 'Keel')
    _box_mm(h, -1140.0, -2110.0, 118.2, -1085.0, -2060.0, 121.0, 'Ice')
    _box_mm(h, -1060.0, -2110.0, 118.2, -1010.0, -2060.0, 121.0, 'Sunset')

    _concrete_wall(h, -560.0, -1160.0, 0.0, -200.0, -1120.0, 380.0, dado=True)
    _concrete_wall(h, 240.0, -1160.0, 0.0, 560.0, -1120.0, 380.0, dado=True)
    _wood_crate(h, -120.0, -1680.0, 0.0, 20.0, -1520.0, 126.0)
    _box_mm(h, 360.0, -1560.0, 0.0, 372.0, -1160.0, 250.0, 'Titanium')
    _box_mm(h, 358.0, -1560.0, 0.0, 374.0, -1160.0, 16.0, 'Keel')
    _box_mm(h, 358.0, -1560.0, 234.0, 374.0, -1160.0, 250.0, 'Keel')
    _corrugated_ribs_y(h, 360.0, -1, -1546.0, -1174.0, 18.0, 232.0, 'Titanium', pitch=28.0, rib_w=5.0, depth=1.3)
    _corrugated_ribs_y(h, 372.0, +1, -1546.0, -1174.0, 18.0, 232.0, 'Titanium', pitch=28.0, rib_w=5.0, depth=1.3)

    _strip_lamp(h, -1040.0, -580.0, 459.8, 160.0, 22.0, 'Halo')
    _strip_lamp(h, -1040.0, -1880.0, 360.0, 150.0, 22.0, 'Ice')
    _strip_lamp(h, -140.0, -1720.0, 360.0, 150.0, 22.0, 'Halo')

    _ramp_x_exact(h, -720.0, -180.0, -230.0, 320.0, 0.0, 260.0, 'Rainstone', 'Stone', steps=10)
    _ramp_x_exact(h, -720.0, -180.0, -760.0, 200.0, 0.0, 260.0, 'Titanium', 'Keel', steps=10)
    _ramp_x_exact(h, 2280.0, 1780.0, -260.0, 320.0, 0.0, 260.0, 'Rainstone', 'Stone', steps=10)

    # Squeaky Barred Metal Door
    _box_mm(h, -180.0, -1050.0, 260.0, -170.0, -860.0, 460.0, 'Cobalt')
    _box_mm(h, -182.0, -1050.0, 260.2, -168.0, -860.0, 276.0, 'Keel')
    _box_mm(h, -182.0, -1050.0, 444.0, -168.0, -860.0, 460.0, 'Keel')
    _box_mm(h, -182.0, -1005.0, 360.0, -168.0, -905.0, 422.0, 'Glass')
    for by in (-990.0, -970.0, -950.0, -930.0, -918.0):
        _box_mm(h, -183.6, by - 1.6, 360.2, -166.4, by + 1.6, 421.8, 'Keel')
    _box_mm(h, -180.0, -680.0, 260.0, -170.0, -420.0, 460.0, 'Titanium')
    _corrugated_ribs_y(h, -170.0, +1, -670.0, -430.0, 270.0, 450.0, 'Titanium', pitch=24.0, rib_w=5.0, depth=1.3)
    _corrugated_ribs_y(h, -180.0, -1, -670.0, -430.0, 270.0, 450.0, 'Titanium', pitch=24.0, rib_w=5.0, depth=1.3)
    _doorway_lintel(h, -182.0, -860.0, -168.0, -680.0, 442.0, 460.0, 'Keel')

    # Iconic Yellow Corrugated Hut ("Cab", flush walkable roof Z=466.0!)
    _box_mm(h, -180.0, -420.0, 260.0, 260.0, -408.0, 456.0, 'AmberPaint')
    _box_mm(h, -180.0, -52.0, 260.0, 260.0, -40.0, 456.0, 'AmberPaint')
    _box_mm(h, 248.0, -408.0, 260.0, 260.0, -300.0, 456.0, 'AmberPaint')
    _box_mm(h, 248.0, -120.0, 260.0, 260.0, -52.0, 456.0, 'AmberPaint')
    _box_mm(h, -180.0, -420.0, 456.0, 260.0, -40.0, 465.6, 'AmberPaint')
    _corrugated_ribs_x(h, -420.0, -1, -168.0, 248.0, 274.0, 444.0, 'AmberPaint', pitch=24.0, rib_w=5.5, depth=1.4)
    _corrugated_ribs_x(h, -40.0, +1, -168.0, 248.0, 274.0, 444.0, 'AmberPaint', pitch=24.0, rib_w=5.5, depth=1.4)
    _corrugated_ribs_y(h, 260.0, +1, -404.0, -308.0, 274.0, 444.0, 'AmberPaint', pitch=22.0, rib_w=5.0, depth=1.4)
    _corrugated_ribs_y(h, 260.0, +1, -114.0, -56.0, 274.0, 444.0, 'AmberPaint', pitch=22.0, rib_w=5.0, depth=1.4)
    for hx in (-180.0, 250.0):
        for hy in (-420.0, -50.0):
            _box_mm(h, hx - 2.2, hy - 2.2, 260.2, hx + 12.2, hy + 12.2, 466.0, 'Keel')
    _box_mm(h, -167.0, -422.0, 260.2, 247.0, -406.0, 272.0, 'Keel')
    _box_mm(h, -167.0, -54.0, 260.2, 247.0, -38.0, 272.0, 'Keel')
    _box_mm(h, -167.0, -422.0, 452.0, 247.0, -406.0, 466.0, 'Keel')
    _box_mm(h, -167.0, -54.0, 452.0, 247.0, -38.0, 466.0, 'Keel')
    _box_mm(h, 246.0, -407.0, 452.0, 262.0, -53.0, 466.0, 'Keel')
    _doorway_lintel(h, 246.0, -300.0, 262.0, -120.0, 436.0, 456.0, 'Keel')
    _roof_seams_y(h, -164.0, 244.0, -404.0, -56.0, 465.6, 'AmberPaint', pitch=40.0, seam_w=4.0, seam_h=0.4)

    _wood_crate(h, 420.0, -560.0, 260.0, 560.0, -420.0, 386.0)
    _wood_crate(h, 560.2, -560.0, 260.0, 680.0, -440.0, 340.0)
    _wood_crate(h, 40.0, 20.0, 260.0, 180.0, 160.0, 384.0)


def _build_heaven_and_roof(h):
    _box_mm(h, 1600.0, -1060.0, 428.0, 1780.0, 460.0, 440.0, 'Titanium')
    _box_mm(h, -180.0, -1060.0, 428.0, 1599.6, -880.0, 440.0, 'Titanium')
    _box_mm(h, -180.0, 280.0, 428.0, 1599.6, 460.0, 440.0, 'Titanium')
    _box_mm(h, 1780.4, -40.0, 428.0, 2090.0, 200.0, 440.0, 'Titanium')

    _steel_truss_x(h, -160.0, 1598.0, -886.0, 398.0, 427.8, depth_y=10.0, chord_h=5.0, bays=12)
    _steel_truss_x(h, -160.0, 1598.0, 286.0, 398.0, 427.8, depth_y=10.0, chord_h=5.0, bays=12)
    _steel_truss_y(h, 1606.0, -878.0, 278.0, 398.0, 427.8, depth_x=10.0, chord_h=5.0, bays=8)

    _railing_x(h, -160.0, 1594.0, -884.0, 440.0, 52.0)
    _railing_x(h, -160.0, 1594.0, 284.0, 440.0, 52.0)
    _railing_y(h, 1604.0, -876.0, 276.0, 440.0, 52.0)
    _railing_x(h, 1790.0, 2086.0, -34.0, 440.0, 52.0)
    _railing_y(h, 2084.0, -34.0, 194.0, 440.0, 52.0)

    _ramp_y_exact(h, 1980.0, 820.0, 200.0, 220.0, 0.0, 440.0, 'Titanium', 'Keel')

    for y_s, sy_out in ((450.0, +1), (-1070.0, -1)):
        _box_mm(h, -180.0, y_s, 440.0, 1780.0, y_s + 10.0, 660.0, 'Titanium')
        y_ext = y_s + 10.0 if sy_out > 0 else y_s
        y_int = y_s if sy_out > 0 else y_s + 10.0
        _corrugated_ribs_x(h, y_ext, sy_out, -160.0, 1760.0, 470.0, 546.0, 'Titanium', pitch=28.0, rib_w=6.0, depth=1.6)
        _corrugated_ribs_x(h, y_int, -sy_out, -160.0, 1760.0, 470.0, 644.0, 'Titanium', pitch=34.0, rib_w=5.5, depth=1.3)
        _box_mm(h, -182.0, y_s - 2.2, 436.0, 1782.0, y_s + 12.2, 468.0, 'Slate')
        _box_mm(h, -182.0, y_s - 2.6, 548.0, 1782.0, y_s + 12.6, 558.0, 'Keel')
        _box_mm(h, -182.0, y_s - 2.6, 646.0, 1782.0, y_s + 12.6, 660.0, 'BluePine')
        for mx in range(-180, 1781, 326):
            _box_mm(h, mx - 8.0, y_s - 3.0, 468.2, mx + 8.0, y_s + 13.0, 547.8, 'Keel')
            _box_mm(h, mx - 8.0, y_s - 3.0, 558.2, mx + 8.0, y_s + 13.0, 645.8, 'Keel')
        for wx in range(-120, 1520, 326):
            _box_mm(h, wx, y_ext + sy_out * 2.1, 578.0, wx + 220.0, y_ext + sy_out * 4.2, 628.0, 'Glass')
            _box_mm(h, wx - 4.0, y_ext + sy_out * 2.0, 573.8, wx + 224.0, y_ext + sy_out * 5.0, 577.8, 'Keel')
            _box_mm(h, wx - 4.0, y_ext + sy_out * 2.0, 628.2, wx + 224.0, y_ext + sy_out * 5.0, 632.2, 'Keel')
            for div in (wx + 72.0, wx + 148.0):
                _box_mm(h, div - 2.0, y_ext + sy_out * 4.3, 578.2, div + 2.0, y_ext + sy_out * 5.6, 627.8, 'Keel')

    for cx in (-180.0, 470.0, 1130.0, 1780.0):
        _box_mm(h, cx - 14.0, 442.0, 0.2, cx + 14.0, 472.0, 435.8, 'Keel')
        _box_mm(h, cx - 14.0, -1082.0, 0.2, cx + 14.0, -1052.0, 435.8, 'Keel')

    # Walkable Lobby roof (Z=460..472, flush top 472.0) + structural corner columns supporting overhang
    _box_mm(h, -1520.0, -1060.0, 460.0, -180.0, 260.0, 471.6, 'Titanium')
    _roof_seams_y(h, -1512.0, -188.0, -1050.0, 250.0, 471.6, 'Titanium', pitch=44.0, seam_w=5.0, seam_h=0.4)
    _box_mm(h, -1528.0, 260.2, 452.0, -172.0, 272.0, 474.0, 'BluePine')
    _box_mm(h, -1528.0, -1072.0, 452.0, -172.0, -1060.2, 474.0, 'BluePine')
    _box_mm(h, -1532.0, -1060.0, 452.0, -1520.2, 260.0, 474.0, 'BluePine')
    # Structural columns & eaves beam tying ALL cantilevered Lobby roof corners cleanly to walls!
    for lx, ly, lz0 in (
        (-1518.0, -1058.0, 380.2),
        (-1518.0, -562.0,  380.2),
        (-1518.0,   42.0,  380.2),
        (-1518.0,  222.0,  380.2),
        (-1050.0,  222.0,  380.2),
        ( -582.0,  222.0,  380.2),
        ( -582.0, -1058.0,   0.2),
        ( -198.0, -1058.0, 380.2),
    ):
        _box_mm(h, lx, ly, lz0, lx + 34.0, ly + 34.0, 459.8, 'Keel')
    _box_mm(h, -1520.0, -1058.0, 444.0, -1484.0, 258.0, 459.8, 'Keel')
    _box_mm(h, -1484.0,   222.0, 444.0,  -182.0, 258.0, 459.8, 'Keel')
    for ty in (-820.0, -520.0, -220.0, 80.0):
        _steel_truss_x(h, -1480.0, -196.0, ty, 424.0, 459.8, depth_y=12.0, chord_h=5.5, bays=10)
    # Detailed HVAC rooftop unit with exhaust fan shroud, blades, intake louvers & duct elbow
    _box_mm(h, -1430.0, -980.0, 472.0, -1240.0, -830.0, 526.0, 'Slate')
    _box_mm(h, -1434.0, -984.0, 526.2, -1236.0, -826.0, 534.0, 'Keel')
    h.hollow_tube((-1365.0, -905.0, 534.2), (-1365.0, -905.0, 554.0), 44.0, 'Keel', n=24,
                  r2=42.0, wall=8.0, cap_bottom=True, cap_top=True)
    h.tube((-1365.0, -905.0, 536.0), (-1365.0, -905.0, 542.0), 35.0, 'Soot', n=18)
    for fa in (0.0, pi * 0.25, pi * 0.5, pi * 0.75):
        h.beam((-1365.0 - 30.0 * cos(fa), -905.0 - 30.0 * sin(fa), 544.5),
               (-1365.0 + 30.0 * cos(fa), -905.0 + 30.0 * sin(fa), 544.5), 6.0, 2.2, 'Titanium')
    h.tube((-1365.0, -905.0, 542.0), (-1365.0, -905.0, 549.0), 8.5, 'Keel', n=12)
    _box_mm(h, -1240.0, -935.0, 488.0, -1185.0, -875.0, 518.0, 'Titanium')
    _box_mm(h, -1205.0, -935.0, 472.0, -1185.0, -875.0, 488.0, 'Titanium')
    for lz in (482.0, 494.0, 506.0, 518.0):
        _box_mm(h, -1432.5, -960.0, lz, -1430.2, -850.0, lz + 4.0, 'Keel')
        _box_mm(h, -1239.8, -968.0, lz, -1237.5, -942.0, lz + 4.0, 'Soot')
        _box_mm(h, -1239.8, -868.0, lz, -1237.5, -842.0, lz + 4.0, 'Soot')

    # Walkable roof over Upper A West (Z=660..672) & East with TRUE circular Reactor cutout!
    _box_mm(h, -180.0, -1060.0, 660.0, 440.0, 460.0, 671.6, 'Titanium')
    _roof_seams_y(h, -172.0, 432.0, -1050.0, 450.0, 671.6, 'Titanium', pitch=44.0, seam_w=5.0, seam_h=0.4)
    _east_roof_with_circular_cutout(h, cx=1110.0, cy=-40.0, r_hole=190.0)

    for rx0, rx1 in ((-180.0, 440.0), (1080.0, 1780.0)):
        _box_mm(h, rx0, 460.2, 650.0, rx1, 474.0, 676.0, 'BluePine')
        _box_mm(h, rx0, -1074.0, 650.0, rx1, -1060.2, 676.0, 'BluePine')
    _box_mm(h, -194.0, -1074.0, 650.0, -180.2, 474.0, 676.0, 'Slate')
    _box_mm(h, 1780.2, -1074.0, 650.0, 1794.0, 474.0, 676.0, 'Slate')
    _steel_truss_y(h, -186.0, -1056.0, 456.0, 624.0, 659.8, depth_x=10.0, chord_h=5.5, bays=10)

    # WATERTIGHT Skylight opening steel curb flush around ALL 4 sides (zero open perimeter gaps!)
    _box_mm(h, 440.2, -1060.0, 654.0, 456.0, 460.0, 675.0, 'Keel')         # West curb
    _box_mm(h, 1064.0, -1060.0, 654.0, 1079.8, -230.0, 675.0, 'Keel')      # East curb (North of dome)
    _box_mm(h, 1064.0, 150.0, 654.0, 1079.8, 460.0, 675.0, 'Keel')         # East curb (South of dome)
    _box_mm(h, 456.2, -1060.0, 654.0, 1063.8, -1042.0, 675.0, 'Keel')      # North curb
    _box_mm(h, 456.2, 442.0, 654.0, 1063.8, 460.0, 675.0, 'Keel')          # South curb

    # Continuous steel skylight trusses + longitudinal purlin rail tying ALL trusses together
    for ty in (-900.0, -640.0, -380.0, -120.0, 140.0, 340.0):
        x_end = 918.0 if (-240.0 < ty < 160.0) else 1063.8
        _steel_truss_x(h, 456.2, x_end, ty, 636.0, 671.8, depth_y=12.0, chord_h=6.0, bays=6)
    _box_mm(h, 754.0, -1042.0, 661.0, 766.0, 442.0, 673.0, 'Keel')         # Central longitudinal spine mullion
    _box_mm(h, 908.0, -230.0, 658.0, 920.0, 150.0, 673.0, 'Keel')          # West reactor collar framing rail

    # WATERTIGHT continuous wired Glass skylight sealing ENTIRE opening flush to Reactor collar r=190!
    _box_mm(h, 456.2, -1041.8, 666.0, 1063.8, -230.2, 671.0, 'Glass')      # Full North skylight glass
    _box_mm(h, 456.2, 150.2, 666.0, 1063.8, 441.8, 671.0, 'Glass')         # Full South skylight glass
    _box_mm(h, 456.2, -230.0, 666.0, 919.8, 150.0, 671.0, 'Glass')         # Full West-of-Reactor glass
    # Curved glass spandrel plates sealing the West side of the circular reactor cutout r=190 cleanly into X=920, Y[-230..150]!
    from math import acos as _acos
    _d_ang = _acos((1080.0 - 1110.0) / 190.0) - pi * 0.5
    for a0, a1, ca, cb in (
        (pi * 0.5 + _d_ang, pi, (1080.0, 150.0), (920.0, 150.0)),
        (pi, 1.5 * pi - _d_ang, (920.0, -230.0), (1080.0, -230.0)),
    ):
        pb, pt = [], []
        for i in range(13):
            a = a0 + (a1 - a0) * (i / 12.0)
            pb.append((1110.0 + 190.0 * cos(a), -40.0 + 190.0 * sin(a), 666.0))
            pt.append((1110.0 + 190.0 * cos(a), -40.0 + 190.0 * sin(a), 671.0))
        pb.extend([(cb[0], cb[1], 666.0), (ca[0], ca[1], 666.0)])
        pt.extend([(cb[0], cb[1], 671.0), (ca[0], ca[1], 671.0)])
        h.prism(pb, pt, 'Glass')

    for ty in (-760.0, -280.0, 200.0):
        _steel_truss_x(h, -172.0, 436.0, ty, 626.0, 659.8, depth_y=12.0, chord_h=5.5, bays=6)
        _steel_truss_x(h, 1308.0 if ty == -280.0 else 1084.0, 1772.0, ty, 626.0, 659.8, depth_y=12.0, chord_h=5.5, bays=6)

    for dx in (-140.0, 810.0, 1740.0):
        h.tube((dx, 470.0, 0.2), (dx, 470.0, 649.8), 6.0, 'Slate', n=10)
        for zb in (160.0, 340.0, 500.0):
            _box_mm(h, dx - 9.0, 462.0, zb - 4.0, dx + 9.0, 477.0, zb + 4.0, 'Keel')


def _build_yard_and_garage(h):
    _shipping_container(h, -980.0, 1140.0, -220.0, 1420.0, 0.0, 192.0, 'Oxide', 'Packing')
    _shipping_container(h, 540.0, 1380.0, 1300.0, 1660.0, 0.0, 192.0, 'Cobalt', 'BluePine')
    _wood_crate(h, -1480.0, 980.0, 0.0, -1220.0, 1220.0, 180.0, 'Packing', 'Keel', 'Crust')

    # Open Detailed Garage Bay (X[1540..2180], Y[1120..1980], Z[0..262])
    for y_s, sy_out in ((1120.0, -1), (1970.0, +1)):
        _box_mm(h, 1540.0, y_s, 0.0, 2180.0, y_s + 10.0, 250.0, 'Titanium')
        y_ext = y_s if sy_out < 0 else y_s + 10.0
        _corrugated_ribs_x(h, y_ext, sy_out, 1560.0, 2150.0, 16.0, 240.0, 'Titanium', pitch=26.0, rib_w=5.5, depth=1.6)
        _box_mm(h, 1554.2, y_s - 2.0, 0.2, 2168.0, y_s + 12.0, 14.0, 'Keel')

    _concrete_wall(h, 2160.0, 1120.0, 0.0, 2180.0, 1980.0, 250.0, 'Rainstone', dado=True)
    # Detailed interior electrical cabinet (recessed door seam, dial, handle & warning stripe)
    _box_mm(h, 2144.0, 1460.0, 74.0, 2159.8, 1580.0, 198.0, 'Keel')
    _box_mm(h, 2141.6, 1472.0, 86.0, 2143.8, 1518.0, 186.0, 'Slate')
    _box_mm(h, 2141.6, 1522.0, 86.0, 2143.8, 1568.0, 186.0, 'Slate')
    _box_mm(h, 2140.0, 1508.0, 128.0, 2141.4, 1514.0, 146.0, 'Keel')  # door handle L
    _box_mm(h, 2140.0, 1526.0, 128.0, 2141.4, 1532.0, 146.0, 'Keel')  # door handle R
    _box_mm(h, 2140.2, 1484.0, 154.0, 2141.4, 1504.0, 170.0, 'AmberPaint')
    _box_mm(h, 2140.2, 1536.0, 154.0, 2141.4, 1554.0, 170.0, 'Bone')
    for dy, dmat in ((1190.0, 'Oxide'), (1248.0, 'Cobalt')):
        h.tube((2116.0, dy, 0.4), (2116.0, dy, 88.0), 22.0, dmat, n=20)
        for zr in (22.0, 46.0, 70.0):
            h.arc((2116.0, dy, zr), 22.6, 2.2, 3.2, 'Keel', n=20)

    _box_mm(h, 1540.0, 1120.0, 250.0, 2180.0, 1980.0, 261.6, 'Titanium')
    _roof_seams_y(h, 1554.0, 2166.0, 1134.0, 1966.0, 261.6, 'Titanium', pitch=44.0, seam_w=4.5, seam_h=0.4)
    _box_mm(h, 1534.0, 1110.0, 242.0, 2186.0, 1119.8, 262.0, 'Slate')
    _box_mm(h, 1534.0, 1980.2, 242.0, 2186.0, 1990.0, 262.0, 'Slate')
    _box_mm(h, 1528.0, 1120.0, 242.0, 1539.8, 1980.0, 262.0, 'Keel')
    _box_mm(h, 2180.2, 1120.0, 242.0, 2192.0, 1980.0, 262.0, 'Slate')

    for tx in (1660.0, 1820.0, 1980.0, 2110.0):
        _steel_truss_y(h, tx, 1132.0, 1968.0, 224.0, 249.8, depth_x=10.0, chord_h=5.0, bays=6)
    _strip_lamp(h, 1820.0, 1380.0, 223.8, 18.0, 180.0, 'Halo')
    _strip_lamp(h, 1820.0, 1720.0, 223.8, 18.0, 180.0, 'Halo')

    # Solid ribbed steel roll-up shutter (ZERO light-bleeding gaps!)
    _box_mm(h, 1534.0, 1120.0, 0.2, 1554.0, 1146.0, 241.8, 'Keel')
    _box_mm(h, 1534.0, 1954.0, 0.2, 1554.0, 1980.0, 241.8, 'Keel')
    _box_mm(h, 1536.0, 1146.2, 224.0, 1554.0, 1953.8, 249.8, 'Slate')
    for by in (1108.0, 1992.0):
        h.tube((1524.0, by, 0.2), (1524.0, by, 68.0), 7.5, 'AmberPaint', n=14)
        h.tube((1524.0, by, 54.0), (1524.0, by, 64.0), 8.1, 'Soot', n=14)
    _box_mm(h, 1543.0, 1146.4, 185.8, 1551.0, 1953.6, 223.8, 'Titanium')
    for z_rib in (194.0, 204.0, 214.0):
        _box_mm(h, 1541.8, 1146.8, z_rib - 1.2, 1542.9, 1953.2, z_rib + 1.2, 'Slate')
    _box_mm(h, 1540.0, 1146.4, 180.0, 1552.0, 1953.6, 185.7, 'AmberPaint')
    _box_mm(h, 1538.0, 1146.4, 178.0, 1554.0, 1953.6, 179.9, 'Soot')
    h.tube((1568.0, 1150.0, 232.0), (1568.0, 1950.0, 232.0), 14.0, 'Keel', n=14)

    # Secret Stairs Vestibule with SYMMETRIC hazard stripes across X[1156..1504]
    _concrete_wall(h, 1160.0, 470.0, 0.0, 1200.0, 980.0, 245.8, 'Rainstone', dado=True)
    _concrete_wall(h, 1460.0, 470.0, 0.0, 1500.0, 980.0, 245.8, 'Rainstone', dado=True)
    _box_mm(h, 1160.0, 470.0, 246.0, 1500.0, 980.0, 258.0, 'AmberPaint')
    _box_mm(h, 1156.0, 980.2, 224.0, 1504.0, 988.0, 258.0, 'Soot')
    # 7 centered yellow stripes spanning cleanly across 348 cm width
    for i in range(7):
        sx0 = 1170.0 + i * 48.0
        _box_mm(h, sx0, 988.2, 227.0, sx0 + 24.0, 991.8, 255.0, 'AmberPaint')
    _railing_y(h, 1208.0, 490.0, 940.0, 0.0, 76.0, 'AmberPaint')
    _railing_y(h, 1452.0, 490.0, 940.0, 0.0, 76.0, 'AmberPaint')
    _strip_lamp(h, 1330.0, 740.0, 245.8, 120.0, 20.0, 'Halo')
    _box_mm(h, 1202.0, 956.0, 0.14, 1458.0, 974.0, 0.44, 'AmberPaint')


def _setup_preview_camera(ctx):
    h = ctx.helpers
    s = ctx.scene
    h.camera(s, (-1480.0, 2180.0, 760.0), (680.0, -120.0, 260.0))
    s.camera.data.lens = 17.5
    s.world.use_nodes = True
    nt = s.world.node_tree
    bg = nt.nodes.get('Background')
    if bg:
        bg.inputs['Color'].default_value = (0.56, 0.68, 0.84, 1.0)
        bg.inputs['Strength'].default_value = 0.85
    ctx.handled_camera = True


def build(ctx):
    h = ctx.helpers
    rng = ctx.rng
    _ensure_palette(h, ctx.palette)

    _build_ground_and_zones(h)
    _perimeter_canyon_wall(h)
    _build_upper_a_and_lower_b(h)
    _build_lobby_radio_ramp_hut(h)
    _build_heaven_and_roof(h)
    _build_yard_and_garage(h)
    _build_reactor(h, 1110.0, -40.0)

    _hyperbolic_cooling_tower(h, 4350.0, -1450.0, height=2950.0, z_throat=2050.0, r_throat=490.0, b_scale=1450.0)
    _hyperbolic_cooling_tower(h, 4350.0,  1350.0, height=2680.0, z_throat=1860.0, r_throat=450.0, b_scale=1320.0)
    _exhaust_stack(h, 3950.0, -250.0, height=2250.0, r_bot=102.0, r_top=58.0)
    _exhaust_stack(h, 4190.0,  -30.0, height=1920.0, r_bot=84.0, r_top=48.0)

    _layered_canyon_ridge(h, rng)

    h.mesh('SM_SC_Nuke', bev=0)
    ctx.handled_export = True
    _setup_preview_camera(ctx)
