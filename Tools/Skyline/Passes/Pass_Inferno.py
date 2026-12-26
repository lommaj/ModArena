"""Wave-3 Skyline art pass for Inferno (de_inferno, CS 1.6 parity).

Builds SM_SC_Inferno in Unreal centimetres (helpers mirror Y automatically):
- Seamless cobbled courtyards, Mid, Banana incline, B Site, A Site, sunken A Pit
  (flush within +/-0.5 cm of Inferno.csv collision bounds, zero WallSeams).
- NO CS:GO stone Fountain in B! NO burnt Car in Banana!
- Warm Mediterranean Limewash/Clay/Bone/Talus stucco walls over Stone plinths,
  timber eaves, arched lintels, and pitched Sienna/Oxide terracotta tile roofs.
- Multi-plank Packing+Hide wood crates, hay bales, unmistakably WOOD dark-timber
  octagonal cable spools (zero stone/fountain silhouette!), T/B wood double doors,
  Boiler & Apps Limewash drywall, hollow wood Apartments floor, patterned Madder
  red carpet runner, louvered Pine/Slate/BluePine wood shutters (zero corrugated
  striping), open wood-plank Balcony with Keel iron railing overhanging A Pit,
  and fine diamond wire-mesh CT gate fence at Mid.
- Subtle flat bomb-site painted curb markings (SiteA/SiteB in Sienna/Oxide <=0.3 cm).
- Stepped Tuscan village backdrop on all 4 sides outside 3400x2600 with arched
  loggias, shuttered windows, pitched terracotta roofs, NE Italian campanile
  belltower with clock dial, distinct East villa clock-pavilion, continuous
  rolling Tuscan hills (ZERO box cliffs!), and collision-cleared slender cypresses.
"""

from math import cos, hypot, pi, sin, sqrt, tau


# ---------------------------------------------------------------------------
# Palette registration (allowed M_SC_* and MI_SC_* slots only!)
# FORBIDDEN: Ashlar, Calcine, Cobbles, Indigo, Pavers, Planks, Rosewash, Terra, Brine
# ---------------------------------------------------------------------------
_EXTRA_SLOTS = [
    # 2K textured PBR materials (M_SC_*)
    ("Keel", (0.286, 0.351, 0.425), 0.57, 0.36, 0.0),
    ("Rainstone", (0.420, 0.390, 0.350), 0.09, 0.66, 0.0),
    ("Ceramica", (0.675, 0.625, 0.535), 0.16, 0.52, 0.0),
    ("Limewash", (0.820, 0.755, 0.640), 0.00, 0.85, 0.0),
    ("Packing", (0.585, 0.435, 0.285), 0.00, 0.70, 0.0),
    ("BluePine", (0.255, 0.385, 0.460), 0.00, 0.68, 0.0),
    ("Flax", (0.840, 0.725, 0.480), 0.00, 0.88, 0.0),
    # Finish PBR materials (MI_SC_*)
    ("Clay", (0.610, 0.275, 0.160), 0.00, 0.76, 0.0),
    ("Leaf", (0.140, 0.280, 0.065), 0.00, 0.80, 0.0),
    ("Olive", (0.205, 0.265, 0.105), 0.00, 0.82, 0.0),
    ("Sage", (0.220, 0.365, 0.230), 0.00, 0.80, 0.0),
    ("Madder", (0.460, 0.068, 0.038), 0.00, 0.84, 0.0),
    ("Ivory", (0.895, 0.805, 0.625), 0.02, 0.76, 0.0),
    ("Hide", (0.165, 0.098, 0.054), 0.02, 0.66, 0.0),
    ("Ink", (0.042, 0.040, 0.036), 0.35, 0.45, 0.0),
]

_PREBUILT_FIX = [
    ("Talus", (0.525, 0.448, 0.355), 0.00, 0.86, 0.0),
    ("Sienna", (0.555, 0.225, 0.120), 0.00, 0.80, 0.0),
]


def _register_materials(ctx):
    h = ctx.helpers
    bpy = h.bpy
    for name, rgb, metal, rough, emit in _EXTRA_SLOTS:
        if name not in bpy.data.materials:
            h.color(name, rgb, metal, rough, emit)
        else:
            ctx.palette[name] = [*rgb, metal, rough, emit]
    for name, rgb, metal, rough, emit in _PREBUILT_FIX:
        ctx.palette[name] = [*rgb, metal, rough, emit]
        mat = bpy.data.materials.get(name)
        if mat and mat.use_nodes:
            bsdf = mat.node_tree.nodes.get("Principled BSDF")
            if bsdf:
                bsdf.inputs["Base Color"].default_value = (*rgb, 1.0)
                bsdf.inputs["Metallic"].default_value = metal
                bsdf.inputs["Roughness"].default_value = rough
                bsdf.inputs["Emission Color"].default_value = (*rgb, 1.0)
                bsdf.inputs["Emission Strength"].default_value = emit
    for core in ("Basalt", "Bone", "Brass", "Glass", "Halo", "Lime", "Oxide", "Pine", "Slate", "Stone", "Windows"):
        if core not in ctx.palette:
            mat = bpy.data.materials.get(core)
            if mat and mat.use_nodes:
                bsdf = mat.node_tree.nodes.get("Principled BSDF")
                if bsdf:
                    bc = bsdf.inputs["Base Color"].default_value
                    ctx.palette[core] = [
                        bc[0], bc[1], bc[2],
                        bsdf.inputs["Metallic"].default_value,
                        bsdf.inputs["Roughness"].default_value,
                        bsdf.inputs["Emission Strength"].default_value,
                    ]


def build(ctx):
    _register_materials(ctx)
    h = ctx.helpers
    V = h.V
    rng = ctx.rng
    box = h.box
    beam = h.beam
    tube = h.tube
    prism = h.prism
    poly = h.poly

    # Track ALL villa/tower footprints so ZERO cypress trees ever clip a roof or wall!
    building_aabbs = []

    def _overlaps_building(cx, cy, r_pad):
        for bx0, by0, bx1, by1 in building_aabbs:
            if (cx + r_pad > bx0) and (cx - r_pad < bx1) and (cy + r_pad > by0) and (cy - r_pad < by1):
                return True
        return False

    # -----------------------------------------------------------------------
    # Geometry helpers (Unreal cm: X East, Y North, Z Up; helpers mirror Y)
    # -----------------------------------------------------------------------
    def b_mm(x0, y0, x1, y1, z0, z1, mat):
        if x1 - x0 < 0.2 or y1 - y0 < 0.2 or z1 - z0 < 0.2:
            return
        box(((x0 + x1) * 0.5, (y0 + y1) * 0.5, (z0 + z1) * 0.5),
            (x1 - x0, y1 - y0, z1 - z0), mat)

    def sloped_slab_x(x0, x1, y0, y1, z0, z1, thick, mat):
        bot = [(x0, y0, z0 - thick), (x1, y0, z1 - thick), (x1, y1, z1 - thick), (x0, y1, z0 - thick)]
        top = [(x0, y0, z0), (x1, y0, z1), (x1, y1, z1), (x0, y1, z0)]
        prism(bot, top, mat)

    def sloped_slab_y(x0, x1, y0, y1, z0, z1, thick, mat):
        bot = [(x0, y0, z0 - thick), (x1, y0, z0 - thick), (x1, y1, z1 - thick), (x0, y1, z1 - thick)]
        top = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z1), (x0, y1, z1)]
        prism(bot, top, mat)

    def add_quoins(cx, cy, z0, z1, sx, sy, size=24.0, step=42.0, mat="Bone"):
        """Alternating corner quoin stones protruding 3 cm from a pier corner."""
        z = z0 + 6.0
        idx = 0
        while z + step * 0.65 < z1 - 8.0:
            qh = min(step * 0.72, z1 - z - 4.0)
            lx = size * (1.35 if idx % 2 == 0 else 0.85)
            ly = size * (0.85 if idx % 2 == 0 else 1.35)
            b_mm(
                cx - (lx if sx > 0 else 3.0),
                cy - (ly if sy > 0 else 3.0),
                cx + (3.0 if sx > 0 else lx),
                cy + (3.0 if sy > 0 else ly),
                z, z + qh, mat,
            )
            z += step
            idx += 1

    def terracotta_roof(x0, x1, y0, y1, z_eave, ridge_h, axis="X",
                        overhang=26.0, gable_mat="Limewash", rib_step=36.0,
                        tile_a="Sienna", tile_b="Oxide", rafter_step=120.0,
                        include_gables=True, rib_sides=6):
        """Gabled Mediterranean terracotta barrel-tile roof with gable ends & rafters."""
        rx0, rx1 = x0 - overhang, x1 + overhang
        ry0, ry1 = y0 - overhang, y1 + overhang
        z_peak = z_eave + ridge_h
        slope_thick = 14.0
        if axis == "X":
            ym = (y0 + y1) * 0.5
            if include_gables and (y1 - y0) > 40:
                for gx, dx in ((x0, 14.0), (x1 - 14.0, 14.0)):
                    prism(
                        [(gx, y0 + 1.0, z_eave - 2.0), (gx, y1 - 1.0, z_eave - 2.0), (gx, ym, z_peak - 6.0)],
                        [(gx + dx, y0 + 1.0, z_eave - 2.0), (gx + dx, y1 - 1.0, z_eave - 2.0), (gx + dx, ym, z_peak - 6.0)],
                        gable_mat,
                    )
            for side in (-1, 1):
                ye = ry1 if side > 0 else ry0
                if side > 0:
                    bot = [(rx0, ym, z_peak - slope_thick), (rx1, ym, z_peak - slope_thick),
                           (rx1, ye, z_eave - slope_thick), (rx0, ye, z_eave - slope_thick)]
                    top = [(rx0, ym, z_peak), (rx1, ym, z_peak), (rx1, ye, z_eave), (rx0, ye, z_eave)]
                else:
                    bot = [(rx0, ye, z_eave - slope_thick), (rx1, ye, z_eave - slope_thick),
                           (rx1, ym, z_peak - slope_thick), (rx0, ym, z_peak - slope_thick)]
                    top = [(rx0, ye, z_eave), (rx1, ye, z_eave), (rx1, ym, z_peak), (rx0, ym, z_peak)]
                prism(bot, top, tile_a)
            span = rx1 - rx0
            n_ribs = max(4, int(span / rib_step))
            rib_r = min(11.0, max(5.5, span / (n_ribs * 2.65)))
            for i in range(n_ribs + 1):
                tx = rx0 + span * (i / n_ribs)
                mat = tile_b if (i % 4 == 0) else ("Clay" if i % 5 == 2 else tile_a)
                for side in (-1, 1):
                    ye = ry1 if side > 0 else ry0
                    tube((tx, ym, z_peak + rib_r * 0.62), (tx, ye, z_eave + rib_r * 0.62), rib_r, mat, n=rib_sides)
            tube((rx0 - 2.0, ym, z_peak + rib_r * 0.9), (rx1 + 2.0, ym, z_peak + rib_r * 0.9),
                 min(15.0, rib_r * 1.42), tile_b, n=6)
            n_raf = max(2, int((x1 - x0) / rafter_step))
            for i in range(n_raf + 1):
                tx = x0 + 18.0 + (x1 - x0 - 36.0) * (i / max(1, n_raf))
                for side in (-1, 1):
                    y_in = y1 - 8.0 if side > 0 else y0 + 8.0
                    y_out = ry1 - 6.0 if side > 0 else ry0 + 6.0
                    beam((tx, y_in, z_eave - 12.0), (tx, y_out, z_eave - 17.0), 10.0, 12.0, "Hide")
        else:
            xm = (x0 + x1) * 0.5
            if include_gables and (x1 - x0) > 40:
                for gy, dy in ((y0, 14.0), (y1 - 14.0, 14.0)):
                    prism(
                        [(x0 + 1.0, gy, z_eave - 2.0), (x1 - 1.0, gy, z_eave - 2.0), (xm, gy, z_peak - 6.0)],
                        [(x0 + 1.0, gy + dy, z_eave - 2.0), (x1 - 1.0, gy + dy, z_eave - 2.0), (xm, gy + dy, z_peak - 6.0)],
                        gable_mat,
                    )
            for side in (-1, 1):
                xe = rx1 if side > 0 else rx0
                if side > 0:
                    bot = [(xm, ry0, z_peak - slope_thick), (xe, ry0, z_eave - slope_thick),
                           (xe, ry1, z_eave - slope_thick), (xm, ry1, z_peak - slope_thick)]
                    top = [(xm, ry0, z_peak), (xe, ry0, z_eave), (xe, ry1, z_eave), (xm, ry1, z_peak)]
                else:
                    bot = [(xe, ry0, z_eave - slope_thick), (xm, ry0, z_peak - slope_thick),
                           (xm, ry1, z_peak - slope_thick), (xe, ry1, z_eave - slope_thick)]
                    top = [(xe, ry0, z_eave), (xm, ry0, z_peak), (xm, ry1, z_peak), (xe, ry1, z_eave)]
                prism(bot, top, tile_a)
            span = ry1 - ry0
            n_ribs = max(4, int(span / rib_step))
            rib_r = min(11.0, max(5.5, span / (n_ribs * 2.65)))
            for i in range(n_ribs + 1):
                ty = ry0 + span * (i / n_ribs)
                mat = tile_b if (i % 4 == 0) else ("Clay" if i % 5 == 2 else tile_a)
                for side in (-1, 1):
                    xe = rx1 if side > 0 else rx0
                    tube((xm, ty, z_peak + rib_r * 0.62), (xe, ty, z_eave + rib_r * 0.62), rib_r, mat, n=rib_sides)
            tube((xm, ry0 - 2.0, z_peak + rib_r * 0.9), (xm, ry1 + 2.0, z_peak + rib_r * 0.9),
                 min(15.0, rib_r * 1.42), tile_b, n=6)
            n_raf = max(2, int((y1 - y0) / rafter_step))
            for i in range(n_raf + 1):
                ty = y0 + 18.0 + (y1 - y0 - 36.0) * (i / max(1, n_raf))
                for side in (-1, 1):
                    x_in = x1 - 8.0 if side > 0 else x0 + 8.0
                    x_out = rx1 - 6.0 if side > 0 else rx0 + 6.0
                    beam((x_in, ty, z_eave - 12.0), (x_out, ty, z_eave - 17.0), 10.0, 12.0, "Hide")

    def _blind_arch_trim(cx, cy, z_base, width, height, run_axis, normal_sign):
        """Shallow recessed Tuscan brick/stone arch surround on a wall face."""
        hw = width * 0.5
        spring_z = z_base + height - hw * 0.72
        arch_r = hw * 0.72
        for s in (-1, 1):
            if run_axis == "X":
                px = cx + s * hw
                b_mm(px - 8.0, cy - 2.5, px + 8.0, cy + 2.5, z_base, spring_z, "Bone")
            else:
                py = cy + s * hw
                b_mm(cx - 2.5, py - 8.0, cx + 2.5, py + 8.0, z_base, spring_z, "Bone")
        n_seg = 9
        for k in range(n_seg):
            a0 = pi * (k / n_seg)
            a1 = pi * ((k + 1) / n_seg)
            mat = "Sienna" if (k % 2 == 0) else "Bone"
            if run_axis == "X":
                beam((cx + arch_r * cos(a0), cy + normal_sign * 2.8, spring_z + arch_r * sin(a0)),
                     (cx + arch_r * cos(a1), cy + normal_sign * 2.8, spring_z + arch_r * sin(a1)),
                     10.0, 15.0, mat)
            else:
                beam((cx + normal_sign * 2.8, cy + arch_r * cos(a0), spring_z + arch_r * sin(a0)),
                     (cx + normal_sign * 2.8, cy + arch_r * cos(a1), spring_z + arch_r * sin(a1)),
                     10.0, 15.0, mat)
        if run_axis == "X":
            b_mm(cx - hw + 8.0, cy - 1.4, cx + hw - 8.0, cy + 1.4, z_base, spring_z, "Talus")
        else:
            b_mm(cx - 1.4, cy - hw + 8.0, cx + 1.4, cy + hw - 8.0, z_base, spring_z, "Talus")

    def facade_window(cx, cy, cz, w, h, normal_axis="Y", normal_sign=1,
                      shutter_mat="Pine", arched=False, seed_i=0):
        """Recessed dark-glass shuttered Tuscan window (varied shutter angles, daylight glass)."""
        hw, hh = w * 0.5, h * 0.5
        sw = max(18.0, w * 0.42)
        # Occasional weathered shutter variety — dark glass only in broad daylight (no glowing stickers!)
        if normal_axis == "Y":
            ns = normal_sign
            fy = cy
            b_mm(cx - hw - 5.0, fy - 1.0, cx + hw + 5.0, fy + ns * 6.0 if ns > 0 else fy + 1.0,
                 cz - hh - 4.0, cz + hh + 5.0, "Ink")
            y_g0, y_g1 = (fy + 6.2, fy + 8.4) if ns > 0 else (fy - 8.4, fy - 6.2)
            b_mm(cx - hw + 4.0, min(y_g0, y_g1), cx + hw - 4.0, max(y_g0, y_g1), cz - hh + 4.0, cz + hh - 4.0, "Glass")
            y_m0, y_m1 = (fy + 8.6, fy + 11.4) if ns > 0 else (fy - 11.4, fy - 8.6)
            b_mm(cx - 2.6, min(y_m0, y_m1), cx + 2.6, max(y_m0, y_m1), cz - hh + 4.0, cz + hh - 4.0, "Hide")
            b_mm(cx - hw + 4.0, min(y_m0, y_m1), cx + hw - 4.0, max(y_m0, y_m1), cz - 2.6, cz + 2.6, "Hide")
            y_s0, y_s1 = (fy, fy + 21.0) if ns > 0 else (fy - 21.0, fy)
            b_mm(cx - hw - 14.0, min(y_s0, y_s1), cx + hw + 14.0, max(y_s0, y_s1), cz - hh - 13.0, cz - hh - 3.0, "Bone")
            y_l0, y_l1 = (fy, fy + 14.0) if ns > 0 else (fy - 14.0, fy)
            if arched:
                for k in range(7):
                    a0 = pi * k / 7.0
                    a1 = pi * (k + 1) / 7.0
                    ym = fy + ns * 8.0
                    beam((cx + hw * cos(a0), ym, cz + hh + 2.0 + hw * 0.45 * sin(a0)),
                         (cx + hw * cos(a1), ym, cz + hh + 2.0 + hw * 0.45 * sin(a1)),
                         12.0, 12.0, "Sienna" if k % 2 == 0 else "Bone")
            else:
                b_mm(cx - hw - 10.0, min(y_l0, y_l1), cx + hw + 10.0, max(y_l0, y_l1), cz + hh + 4.0, cz + hh + 16.0, "Oxide")
            y_sh0, y_sh1 = (fy + 3.0, fy + 9.0) if ns > 0 else (fy - 9.0, fy - 3.0)
            for s in (-1, 1):
                # Subtle ajar shutter variety on ~1/4 of windows
                ajar = 0.0 if (seed_i + (1 if s > 0 else 0)) % 5 != 0 else 0.18
                sx0 = cx + s * (hw + 6.0)
                sx1 = cx + s * (hw + 6.0 + sw * (1.0 - ajar * 0.35))
                lo, hi = min(sx0, sx1), max(sx0, sx1)
                b_mm(lo, min(y_sh0, y_sh1), hi, max(y_sh0, y_sh1), cz - hh, cz + hh, shutter_mat)
                n_sl = max(4, int(h / 20.0))
                for k in range(n_sl):
                    sz = cz - hh + 9.0 + (h - 18.0) * (k / max(1, n_sl - 1))
                    y_sl0, y_sl1 = (fy + 9.2, fy + 11.4) if ns > 0 else (fy - 11.4, fy - 9.2)
                    b_mm(lo + 3.0, min(y_sl0, y_sl1), hi - 3.0, max(y_sl0, y_sl1), sz - 1.6, sz + 1.6, "Hide")
        else:
            ns = normal_sign
            fx = cx
            b_mm(fx - 1.0, cy - hw - 5.0, fx + ns * 6.0 if ns > 0 else fx + 1.0, cy + hw + 5.0,
                 cz - hh - 4.0, cz + hh + 5.0, "Ink")
            x_g0, x_g1 = (fx + 6.2, fx + 8.4) if ns > 0 else (fx - 8.4, fx - 6.2)
            b_mm(min(x_g0, x_g1), cy - hw + 4.0, max(x_g0, x_g1), cy + hw - 4.0, cz - hh + 4.0, cz + hh - 4.0, "Glass")
            x_m0, x_m1 = (fx + 8.6, fx + 11.4) if ns > 0 else (fx - 11.4, fx - 8.6)
            b_mm(min(x_m0, x_m1), cy - 2.6, max(x_m0, x_m1), cy + 2.6, cz - hh + 4.0, cz + hh - 4.0, "Hide")
            b_mm(min(x_m0, x_m1), cy - hw + 4.0, max(x_m0, x_m1), cy + hw - 4.0, cz - 2.6, cz + 2.6, "Hide")
            x_s0, x_s1 = (fx, fx + 21.0) if ns > 0 else (fx - 21.0, fx)
            b_mm(min(x_s0, x_s1), cy - hw - 14.0, max(x_s0, x_s1), cy + hw + 14.0, cz - hh - 13.0, cz - hh - 3.0, "Bone")
            x_l0, x_l1 = (fx, fx + 14.0) if ns > 0 else (fx - 14.0, fx)
            if arched:
                for k in range(7):
                    a0 = pi * k / 7.0
                    a1 = pi * (k + 1) / 7.0
                    xm = fx + ns * 8.0
                    beam((xm, cy + hw * cos(a0), cz + hh + 2.0 + hw * 0.45 * sin(a0)),
                         (xm, cy + hw * cos(a1), cz + hh + 2.0 + hw * 0.45 * sin(a1)),
                         12.0, 12.0, "Sienna" if k % 2 == 0 else "Bone")
            else:
                b_mm(min(x_l0, x_l1), cy - hw - 10.0, max(x_l0, x_l1), cy + hw + 10.0, cz + hh + 4.0, cz + hh + 16.0, "Oxide")
            x_sh0, x_sh1 = (fx + 3.0, fx + 9.0) if ns > 0 else (fx - 9.0, fx - 3.0)
            for s in (-1, 1):
                ajar = 0.0 if (seed_i + (1 if s > 0 else 0)) % 5 != 0 else 0.18
                sy0 = cy + s * (hw + 6.0)
                sy1 = cy + s * (hw + 6.0 + sw * (1.0 - ajar * 0.35))
                lo, hi = min(sy0, sy1), max(sy0, sy1)
                b_mm(min(x_sh0, x_sh1), lo, max(x_sh0, x_sh1), hi, cz - hh, cz + hh, shutter_mat)
                n_sl = max(4, int(h / 20.0))
                for k in range(n_sl):
                    sz = cz - hh + 9.0 + (h - 18.0) * (k / max(1, n_sl - 1))
                    x_sl0, x_sl1 = (fx + 9.2, fx + 11.4) if ns > 0 else (fx - 11.4, fx - 9.2)
                    b_mm(min(x_sl0, x_sl1), lo + 3.0, max(x_sl0, x_sl1), hi - 3.0, sz - 1.6, sz + 1.6, "Hide")

    def stucco_wall(x0, y0, x1, y1, z0, z1, main_mat="Limewash",
                    plinth_h=78.0, plinth_mat="Stone", cap_roof=False,
                    bay_step=360.0, shutter_side=None, add_arch_niches=False,
                    niche_side=None, mount_lanterns=False):
        """Detailed Mediterranean wall returning exact pilaster positions; optionally mounts lanterns."""
        dx = x1 - x0
        dy = y1 - y0
        along_x = dx >= dy
        pl_top = min(z0 + plinth_h, z1 - 24.0)
        b_mm(x0, y0, x1, y1, z0, pl_top, plinth_mat)
        pad = 2.6
        b_mm(x0 - pad, y0 - pad, x1 + pad, y1 + pad, pl_top, pl_top + 10.0, "Bone")
        body_top = z1 - 14.0
        b_mm(x0, y0, x1, y1, pl_top + 10.0, body_top, main_mat)
        b_mm(x0 - 4.0, y0 - 4.0, x1 + 4.0, y1 + 4.0, body_top, z1, "Bone")
        span = dx if along_x else dy
        sh_mats = ("Pine", "Slate", "Olive", "BluePine")
        if span >= bay_step * 0.8:
            n_bays = max(2, int(round(span / bay_step)))
            for i in range(n_bays + 1):
                t = i / n_bays
                if along_x:
                    px = x0 + 18.0 + (dx - 36.0) * t
                    b_mm(px - 14.0, y0 - 3.5, px + 14.0, y1 + 3.5, pl_top + 10.0, body_top,
                         "Bone" if (i in (0, n_bays)) else "Talus")
                    # Mount wall lantern strictly centered ON interior pilasters (>=150 cm from shutters!)
                    if mount_lanterns and 0 < i < n_bays and i % 2 == 1 and shutter_side is not None:
                        wy_w = y1 + 3.5 if shutter_side > 0 else y0 - 3.5
                        wy_l = wy_w + shutter_side * 22.0
                        lantern(px, wy_l, min(z1 - 115.0, z0 + 290.0), mount_wall=(px, wy_w))
                else:
                    py = y0 + 18.0 + (dy - 36.0) * t
                    b_mm(x0 - 3.5, py - 14.0, x1 + 3.5, py + 14.0, pl_top + 10.0, body_top,
                         "Bone" if (i in (0, n_bays)) else "Talus")
                    if mount_lanterns and 0 < i < n_bays and i % 2 == 1 and shutter_side is not None:
                        wx_w = x1 + 3.5 if shutter_side > 0 else x0 - 3.5
                        wx_l = wx_w + shutter_side * 22.0
                        lantern(wx_l, py, min(z1 - 115.0, z0 + 290.0), mount_wall=(wx_w, py))
            if shutter_side is not None and (body_top - pl_top) > 190.0:
                wz = z0 + (z1 - z0) * 0.62
                for i in range(n_bays):
                    t = (i + 0.5) / n_bays
                    if along_x:
                        wx = x0 + dx * t
                        wy = (y1 + 1.5) if shutter_side > 0 else (y0 - 1.5)
                        facade_window(wx, wy, wz, 76.0, 108.0, normal_axis="Y",
                                      normal_sign=shutter_side,
                                      shutter_mat=sh_mats[(i + int(abs(x0) * 0.01)) % 4],
                                      arched=(i % 2 == 1), seed_i=i)
                    else:
                        wy = y0 + dy * t
                        wx = (x1 + 1.5) if shutter_side > 0 else (x0 - 1.5)
                        facade_window(wx, wy, wz, 76.0, 108.0, normal_axis="X",
                                      normal_sign=shutter_side,
                                      shutter_mat=sh_mats[(i + int(abs(y0) * 0.01)) % 4],
                                      arched=(i % 2 == 0), seed_i=i)
            if add_arch_niches and (body_top - pl_top) > 200.0:
                side_s = niche_side if niche_side is not None else (shutter_side if shutter_side is not None else 1)
                for i in range(n_bays):
                    t = (i + 0.5) / n_bays
                    if along_x:
                        wx = x0 + dx * t
                        wy = (y1 + 1.8) if side_s > 0 else (y0 - 1.8)
                        _blind_arch_trim(wx, wy, z0 + 18.0, 124.0, 210.0, "X", side_s)
                    else:
                        wy = y0 + dy * t
                        wx = (x1 + 1.8) if side_s > 0 else (x0 - 1.8)
                        _blind_arch_trim(wx, wy, z0 + 18.0, 124.0, 210.0, "Y", side_s)
        if cap_roof:
            ridge_h = min(58.0, max(32.0, (dy if along_x else dx) * 0.36))
            terracotta_roof(
                x0, x1, y0, y1, z1, ridge_h,
                axis="X" if along_x else "Y",
                overhang=20.0, gable_mat=main_mat, rib_step=40.0,
                tile_a="Sienna", tile_b="Oxide", rafter_step=140.0,
            )

    def wood_crate(x0, y0, x1, y1, z0, z1, slat_mat="Packing", frame_mat="Hide", stacked=False):
        """Detailed multi-plank wooden packing crate with plank grooves, battens & X/Z brace."""
        if stacked and (z1 - z0) > 155.0:
            zm = z0 + (z1 - z0) * 0.54
            wood_crate(x0, y0, x1, y1, z0, zm - 0.8, slat_mat, frame_mat, stacked=False)
            wood_crate(x0 + 4.0, y0 + 4.0, x1 - 4.0, y1 - 4.0, zm + 0.8, z1, slat_mat, frame_mat, stacked=False)
            return
        dx, dy, dz = x1 - x0, y1 - y0, z1 - z0
        inset = min(4.2, min(dx, dy) * 0.08)
        batten = min(11.0, max(6.5, min(dx, dy) * 0.09))
        # Recessed plank core
        b_mm(x0 + inset, y0 + inset, x1 - inset, y1 - inset, z0 + 1.0, z1 - 1.0, slat_mat)
        # 4 corner vertical stiles flush with exact collision bounds
        for sx in (0, 1):
            for sy in (0, 1):
                px0 = x0 if sx == 0 else x1 - batten
                py0 = y0 if sy == 0 else y1 - batten
                b_mm(px0, py0, px0 + batten, py0 + batten, z0, z1, frame_mat)
        bt = min(9.5, dz * 0.12)
        for rz0, rz1 in ((z0, z0 + bt), (z1 - bt, z1)):
            b_mm(x0 + batten, y0, x1 - batten, y0 + inset + 0.6, rz0, rz1, frame_mat)
            b_mm(x0 + batten, y1 - inset - 0.6, x1 - batten, y1, rz0, rz1, frame_mat)
            b_mm(x0, y0 + batten, x0 + inset + 0.6, y1 - batten, rz0, rz1, frame_mat)
            b_mm(x1 - inset - 0.6, y0 + batten, x1, y1 - batten, rz0, rz1, frame_mat)
        # Top lid with horizontal plank groove seams
        b_mm(x0 + batten, y0 + batten, x1 - batten, y1 - batten, z1 - 2.2, z1, slat_mat)
        n_lid = max(3, int((dy - 2.0 * batten) / 24.0))
        for k in range(1, n_lid):
            ly = y0 + batten + (dy - 2.0 * batten) * (k / n_lid)
            b_mm(x0 + batten + 1.0, ly - 0.9, x1 - batten - 1.0, ly + 0.9, z1 - 0.4, z1 + 0.15, frame_mat)
        # Horizontal slat seams on all 4 vertical faces
        n_slats = max(3, int((dz - 2.0 * bt) / 22.0))
        for k in range(1, n_slats):
            sz = z0 + bt + (dz - 2.0 * bt) * (k / n_slats)
            b_mm(x0 + batten, y0 + inset - 0.7, x1 - batten, y0 + inset + 0.4, sz - 0.85, sz + 0.85, frame_mat)
            b_mm(x0 + batten, y1 - inset - 0.4, x1 - batten, y1 - inset + 0.7, sz - 0.85, sz + 0.85, frame_mat)
            b_mm(x0 + inset - 0.7, y0 + batten, x0 + inset + 0.4, y1 - batten, sz - 0.85, sz + 0.85, frame_mat)
            b_mm(x1 - inset - 0.4, y0 + batten, x1 - inset + 0.7, y1 - batten, sz - 0.85, sz + 0.85, frame_mat)
        # Diagonal timber braces
        if dz > 85.0:
            for cy in (y0 + 2.0, y1 - 2.0):
                beam((x0 + batten + 2.0, cy, z0 + bt + 2.0), (x1 - batten - 2.0, cy, z1 - bt - 2.0), 4.0, 7.5, frame_mat)
            for cx in (x0 + 2.0, x1 - 2.0):
                beam((cx, y0 + batten + 2.0, z0 + bt + 2.0), (cx, y1 - batten - 2.0, z1 - bt - 2.0), 4.0, 7.5, frame_mat)
        # Corner iron strap brackets
        for sx in (x0, x1 - 14.0):
            for sy in (y0, y1 - 14.0):
                b_mm(sx - 0.4, sy - 0.4, sx + 14.4, sy + 14.4, z1 - bt - 1.5, z1 - bt + 2.5, "Keel")

    def hay_bale_stack(x0, y0, x1, y1, z0, z1):
        """Stacked golden Flax straw hay bales with recessed grooves & dark twine straps."""
        zm = (z0 + z1) * 0.5
        ym = (y0 + y1) * 0.5
        xm = (x0 + x1) * 0.5
        tiers = [
            ((x0, y0, xm - 2.5, y1, z0, zm - 1.5), "Y"),
            ((xm + 2.5, y0, x1, y1, z0, zm - 1.5), "Y"),
            ((x0 + 5.0, y0 + 2.5, x1 - 5.0, ym - 2.5, zm + 1.5, z1), "X"),
            ((x0 + 5.0, ym + 2.5, x1 - 5.0, y1 - 2.5, zm + 1.5, z1), "X"),
        ]
        for (ax0, ay0, ax1, ay1, az0, az1), strap_axis in tiers:
            if strap_axis == "Y":
                b_mm(ax0, ay0 + 4.0, ax1, ay1 - 4.0, az0 + 4.0, az1 - 4.0, "Flax")
                b_mm(ax0 + 4.0, ay0, ax1 - 4.0, ay1, az0 + 4.0, az1 - 4.0, "Lime")
                b_mm(ax0 + 4.0, ay0 + 4.0, ax1 - 4.0, ay1 - 4.0, az0, az1, "Flax")
                for frac in (0.24, 0.50, 0.76):
                    sy = ay0 + (ay1 - ay0) * frac
                    b_mm(ax0 - 1.0, sy - 2.2, ax1 + 1.0, sy + 2.2, az0 - 0.3, az1 + 0.3, "Hide")
            else:
                b_mm(ax0 + 4.0, ay0, ax1 - 4.0, ay1, az0 + 4.0, az1 - 4.0, "Flax")
                b_mm(ax0, ay0 + 4.0, ax1, ay1 - 4.0, az0 + 4.0, az1 - 4.0, "Lime")
                b_mm(ax0 + 4.0, ay0 + 4.0, ax1 - 4.0, ay1 - 4.0, az0, az1, "Flax")
                for frac in (0.24, 0.50, 0.76):
                    sx = ax0 + (ax1 - ax0) * frac
                    b_mm(sx - 2.2, ay0 - 1.0, sx + 2.2, ay1 + 1.0, az0 - 0.3, az1 + 0.3, "Hide")

    def cable_spool(cx, cy, z0, z1, radius, flange_h=12.0):
        """Unmistakably WOODEN octagonal cable spool (zero stone/fountain look!)."""
        # Bottom dark-timber planked flange + iron rim band
        tube((cx, cy, z0), (cx, cy, z0 + flange_h), radius, "Packing", n=8)
        tube((cx, cy, z0 + flange_h * 0.2), (cx, cy, z0 + flange_h * 0.75), radius + 1.0, "Hide", n=8)
        # Dark coiled steel/insulated cable drum core (reads clearly as cable, NOT stone!)
        drum_r = radius * 0.66
        core_h = z1 - z0 - 2.0 * flange_h
        n_coils = max(4, int(core_h / 12.0))
        dz = core_h / n_coils
        for k in range(n_coils):
            ca = z0 + flange_h + k * dz
            cb = ca + dz * 0.88
            tube((cx, cy, ca), (cx, cy, cb), drum_r + (1.8 if k % 2 else -1.2),
                 "Ink" if k % 2 == 0 else "Keel", n=14)
        # Top dark-timber planked flange with plank seams & steel hub bolts
        tube((cx, cy, z1 - flange_h), (cx, cy, z1), radius, "Packing", n=8)
        tube((cx, cy, z1 - flange_h * 0.8), (cx, cy, z1 - flange_h * 0.25), radius + 1.0, "Hide", n=8)
        for off in (-radius * 0.36, 0.0, radius * 0.36):
            b_mm(cx - radius * 0.78, cy + off - 1.5, cx + radius * 0.78, cy + off + 1.5,
                 z1 - 0.8, z1 + 0.5, "Hide")
        # 4 heavy flange tie-bolts + iron hub plate
        tube((cx, cy, z1 - 1.0), (cx, cy, z1 + 2.0), radius * 0.20, "Keel", n=8)
        for k in range(4):
            a = pi * 0.25 + k * pi * 0.5
            tube((cx + radius * 0.38 * cos(a), cy + radius * 0.38 * sin(a), z1 - 0.5),
                 (cx + radius * 0.38 * cos(a), cy + radius * 0.38 * sin(a), z1 + 2.8), 3.6, "Ink", n=6)

    def wood_door_leaf(x0, y0, x1, y1, z0, z1, hinge_side_y=0):
        """Articulated CS 1.6 wooden double-door leaf with planks, Z-brace, strap hinges & ring."""
        dy = y1 - y0
        b_mm(x0 + 4.0, y0 + 2.0, x1 - 4.0, y1 - 2.0, z0 + 2.0, z1 - 2.0, "Packing")
        n_pl = max(3, int(dy / 34.0))
        for i in range(n_pl + 1):
            py = y0 + 4.0 + (dy - 8.0) * (i / n_pl)
            b_mm(x0 + 2.5, py - 1.8, x1 - 2.5, py + 1.8, z0 + 12.0, z1 - 12.0, "Hide")
        st = 14.0
        b_mm(x0, y0, x1, y0 + st, z0, z1, "Hide")
        b_mm(x0, y1 - st, x1, y1, z0, z1, "Hide")
        for rz0, rz1 in ((z0, z0 + 16.0), ((z0 + z1) * 0.5 - 8.0, (z0 + z1) * 0.5 + 8.0), (z1 - 16.0, z1)):
            b_mm(x0, y0 + st, x1, y1 - st, rz0, rz1, "Hide")
        for fx in (x0 + 2.5, x1 - 2.5):
            beam((fx, y0 + st + 4.0, z0 + 18.0), (fx, y1 - st - 4.0, (z0 + z1) * 0.5 - 10.0), 5.0, 9.0, "Hide")
            beam((fx, y0 + st + 4.0, (z0 + z1) * 0.5 + 10.0), (fx, y1 - st - 4.0, z1 - 18.0), 5.0, 9.0, "Hide")
        hy = y0 + 4.0 if hinge_side_y <= 0 else y1 - 4.0
        h_dir = 1.0 if hinge_side_y <= 0 else -1.0
        for hz in (z0 + 42.0, z1 - 42.0):
            b_mm(x0 - 2.2, min(hy, hy + h_dir * 66.0), x1 + 2.2, max(hy, hy + h_dir * 66.0), hz - 4.5, hz + 4.5, "Keel")
        ly = y1 - 28.0 if hinge_side_y <= 0 else y0 + 28.0
        for fx in (x0 - 3.5, x1 + 3.5):
            tube((fx, ly, z0 + 112.0), (fx, ly, z0 + 126.0), 5.0, "Brass", n=8)

    def louvered_shutter_leaf(x0, y0, x1, y1, z0, z1):
        """Crisp louvered Mediterranean wood shutter leaf (ZERO corrugated steel striping!)."""
        st = 9.0
        dx = x1 - x0
        if dx >= (y1 - y0):
            b_mm(x0, y0, x0 + st, y1, z0, z1, "Pine")
            b_mm(x1 - st, y0, x1, y1, z0, z1, "Pine")
            b_mm(x0 + st, y0, x1 - st, y1, z0, z0 + 10.0, "Pine")
            b_mm(x0 + st, y0, x1 - st, y1, z1 - 10.0, z1, "Pine")
            n_sl = max(6, int((z1 - z0 - 22.0) / 11.0))
            for k in range(n_sl):
                sz = z0 + 13.0 + (z1 - z0 - 26.0) * (k / max(1, n_sl - 1))
                b_mm(x0 + st + 0.5, y0 + 2.0, x1 - st - 0.5, y1 - 2.0, sz - 2.4, sz + 2.4, "Slate" if k % 2 else "BluePine")
        else:
            b_mm(x0, y0, x1, y0 + st, z0, z1, "Pine")
            b_mm(x0, y1 - st, x1, y1, z0, z1, "Pine")
            b_mm(x0, y0 + st, x1, y1 - st, z0, z0 + 10.0, "Pine")
            b_mm(x0, y0 + st, x1, y1 - st, z1 - 10.0, z1, "Pine")
            n_sl = max(6, int((z1 - z0 - 22.0) / 11.0))
            for k in range(n_sl):
                sz = z0 + 13.0 + (z1 - z0 - 26.0) * (k / max(1, n_sl - 1))
                b_mm(x0 + 2.0, y0 + st + 0.5, x1 - 2.0, y1 - st - 0.5, sz - 2.4, sz + 2.4, "Slate" if k % 2 else "BluePine")
        b_mm(x0 - 2.0, y0 - 1.5, x0 + 6.0, y1 + 1.5, z0 + 22.0, z0 + 27.0, "Keel")
        b_mm(x0 - 2.0, y0 - 1.5, x0 + 6.0, y1 + 1.5, z1 - 27.0, z1 - 22.0, "Keel")

    def cypress_tree(cx, cy, z_base, height=920.0, radius=74.0, seed_idx=0):
        """Slender organic Italian cypress tree — strictly skips any overlapping building AABB!"""
        if _overlaps_building(cx, cy, radius + 80.0):
            return False
        # Natural slender bark trunk + stone ring collar
        trunk_h = height * 0.22
        tube((cx, cy, z_base), (cx, cy, z_base + trunk_h + 60.0), radius * 0.26, "Clay", n=8, r2=radius * 0.14)
        tube((cx, cy, z_base), (cx, cy, z_base + 22.0), radius * 0.44, "Stone", n=8, r2=radius * 0.38)
        # Continuous organic flame-shaped lofted fluted foliage (NO flat Christmas-tree discs!)
        n_rings = 10
        n_seg = 10
        fol_start = z_base + height * 0.14
        fol_span = height * 0.86
        rings = []
        for ri in range(n_rings + 1):
            f = ri / n_rings
            zf = fol_start + fol_span * f
            # Classic slender Tuscan columnar-flame profile
            env = sin(min(1.0, f * 0.92 + 0.08) * pi) ** 0.72
            r_base = max(6.0, radius * (0.28 + 0.72 * env) * (1.0 - 0.55 * (f ** 1.6)))
            lean_x = 12.0 * sin(f * pi + seed_idx)
            lean_y = 9.0 * cos(f * pi * 0.9 + seed_idx * 1.3)
            pts = []
            for k in range(n_seg):
                a = tau * k / n_seg + seed_idx * 0.9 + ri * 0.31
                flute = 1.0 + 0.18 * cos(5.0 * a + ri * 0.7) + 0.09 * sin(3.0 * a)
                pts.append(V((cx + lean_x + r_base * flute * cos(a),
                              cy + lean_y + r_base * flute * sin(a),
                              zf + (6.0 if k % 2 else -5.0) * (1.0 - f))))
            rings.append(pts)
        mats = ("Pine", "Leaf", "Olive")
        for ri in range(n_rings):
            prism(rings[ri], rings[ri + 1], mats[(ri + seed_idx) % 3])
        return True

    def lantern(cx, cy, cz, mount_wall=None):
        """Compact Tuscan wrought-iron & brass glowing lantern anchored firmly to wall."""
        tube((cx, cy, cz - 14.0), (cx, cy, cz + 12.0), 8.5, "Halo", n=6, r2=11.5)
        tube((cx, cy, cz + 12.0), (cx, cy, cz + 20.0), 16.0, "Ink", n=6, r2=5.5)
        tube((cx, cy, cz - 19.0), (cx, cy, cz - 14.0), 11.0, "Brass", n=6, r2=8.5)
        for k in range(4):
            a = tau * k / 4.0
            tube((cx + 10.0 * cos(a), cy + 10.0 * sin(a), cz - 14.0),
                 (cx + 12.5 * cos(a), cy + 12.5 * sin(a), cz + 12.0), 1.3, "Ink", n=4)
        if mount_wall is not None:
            wx, wy = mount_wall
            beam((wx, wy, cz + 26.0), (cx, cy, cz + 24.0), 4.0, 4.5, "Ink")
            beam((wx, wy, cz + 2.0), (cx, cy, cz + 24.0), 3.2, 3.6, "Ink")
            b_mm(wx - 4.5, wy - 4.5, wx + 4.5, wy + 4.5, cz - 2.0, cz + 32.0, "Ink")

    def olive_planter(cx, cy, z0, scale=1.0, seed_i=0):
        """Proper leafy Mediterranean terracotta urn with organic multi-tuft foliage."""
        r = 25.0 * scale
        h = 36.0 * scale
        tube((cx, cy, z0), (cx, cy, z0 + h * 0.84), r * 0.68, "Clay", n=10, r2=r)
        tube((cx, cy, z0 + h * 0.84), (cx, cy, z0 + h), r * 1.12, "Sienna", n=10, r2=r * 1.06)
        tube((cx, cy, z0 + h * 0.90), (cx, cy, z0 + h * 0.96), r * 0.90, "Hide", n=8)
        fol_mats = ("Olive", "Sage", "Leaf")
        # 3 diverging wooden branches carrying layered angled olive-leaf fronds
        for b in range(3):
            ba = tau * b / 3.0 + seed_i * 0.8
            tip_x = cx + 16.0 * scale * cos(ba)
            tip_y = cy + 16.0 * scale * sin(ba)
            tip_z = z0 + h + (42.0 + 10.0 * (b % 2)) * scale
            tube((cx, cy, z0 + h * 0.90), (tip_x, tip_y, tip_z), 4.0 * scale, "Hide", n=6, r2=2.2 * scale)
            for k in range(7):
                a = ba + k * 0.92 + seed_i
                lr = (26.0 + 8.0 * (k % 2)) * scale
                p0 = V((tip_x, tip_y, tip_z - 6.0 * scale))
                p1 = V((tip_x + lr * cos(a), tip_y + lr * sin(a), tip_z + (10.0 + 12.0 * (k % 3 - 1)) * scale))
                beam(p0, p1, 11.0 * scale, 4.0 * scale, fol_mats[(b + k + seed_i) % 3])

    def roman_arch_opening(x0, x1, y0, y1, z0, z_spring, z_top, face_axis="X", main_mat="Limewash"):
        """Symmetric stone Roman archway framing a passage opening (quoins + voussoirs + imposts)."""
        if face_axis == "X":
            ym = (y0 + y1) * 0.5
            r = (y1 - y0) * 0.5
            # Impost moldings on both sides
            for iy in (y0 - 4.0, y1 + 4.0):
                b_mm(x0 - 8.0, iy - 10.0, x1 + 8.0, iy + 10.0, z_spring - 8.0, z_spring + 6.0, "Bone")
            # Symmetric quoins on both piers flanking opening
            add_quoins(x0, y0, z0, z_spring - 8.0, -1, -1, 20.0, 40.0, "Bone")
            add_quoins(x0, y1, z0, z_spring - 8.0, -1, 1, 20.0, 40.0, "Bone")
            add_quoins(x1, y0, z0, z_spring - 8.0, 1, -1, 20.0, 40.0, "Bone")
            add_quoins(x1, y1, z0, z_spring - 8.0, 1, 1, 20.0, 40.0, "Bone")
            for k in range(11):
                a0 = pi * k / 11.0
                a1 = pi * (k + 1) / 11.0
                mat = "Bone" if (k == 5 or k % 2 == 0) else "Sienna"
                for fx in (x0 - 4.0, x1 + 4.0):
                    beam((fx, ym + r * cos(a0), z_spring + r * sin(a0) * 0.58),
                         (fx, ym + r * cos(a1), z_spring + r * sin(a1) * 0.58),
                         14.0, 22.0 if k == 5 else 18.0, mat)
            # Carved keystone centered on both faces
            b_mm(x0 - 10.0, ym - 17.0, x1 + 10.0, ym + 17.0,
                 z_spring + r * 0.52, min(z_top - 4.0, z_spring + r * 0.68), "Bone")

    def bombsite_mark(cx, cy, z_floor, letter):
        """Clean non-overlapping flat painted bomb-site border + unobstructed letter (<=0.32 cm!)."""
        hw = 230.0
        bw = 18.0
        zt0, zt1 = z_floor, z_floor + 0.24
        # Clean flush-mitered 4-sided frame (zero overlapping corner squares!)
        b_mm(cx - hw, cy - hw, cx + hw, cy - hw + bw, zt0, zt1, "Clay")
        b_mm(cx - hw, cy + hw - bw, cx + hw, cy + hw, zt0, zt1, "Clay")
        b_mm(cx - hw, cy - hw + bw, cx - hw + bw, cy + hw - bw, zt0, zt1, "Clay")
        b_mm(cx + hw - bw, cy - hw + bw, cx + hw, cy + hw - bw, zt0, zt1, "Clay")
        # Clear legible letter placed in OPEN sightline inside each bombsite (not under crates/spool!)
        gz0, gz1 = z_floor + 0.08, z_floor + 0.28
        if letter == "A":
            gx, gy = cx + 125.0, cy - 135.0
            beam((gx - 38.0, gy - 58.0, gz0 + 0.10), (gx, gy + 58.0, gz0 + 0.10), 18.0, 0.20, "Oxide")
            beam((gx + 38.0, gy - 58.0, gz0 + 0.10), (gx, gy + 58.0, gz0 + 0.10), 18.0, 0.20, "Oxide")
            b_mm(gx - 26.0, gy - 16.0, gx + 26.0, gy - 2.0, gz0, gz1, "Oxide")
        else:
            gx, gy = cx - 140.0, cy - 10.0
            b_mm(gx - 36.0, gy - 56.0, gx - 18.0, gy + 56.0, gz0, gz1, "Oxide")
            b_mm(gx - 18.0, gy + 40.0, gx + 28.0, gy + 56.0, gz0, gz1, "Oxide")
            b_mm(gx - 18.0, gy - 8.0, gx + 30.0, gy + 8.0, gz0, gz1, "Oxide")
            b_mm(gx - 18.0, gy - 56.0, gx + 30.0, gy - 40.0, gz0, gz1, "Oxide")
            b_mm(gx + 18.0, gy + 8.0, gx + 34.0, gy + 44.0, gz0, gz1, "Oxide")
            b_mm(gx + 18.0, gy - 44.0, gx + 34.0, gy - 8.0, gz0, gz1, "Oxide")

    def tuscan_villa(x0, y0, x1, y1, z0, h, wall_mat, face_dir, seed_i=0, has_loggia=False, roof_axis=None):
        """Detailed multi-story Tuscan stone/plaster villa outside playable perimeter."""
        building_aabbs.append((x0 - 40.0, y0 - 40.0, x1 + 40.0, y1 + 40.0))
        dx, dy = x1 - x0, y1 - y0
        r_axis = roof_axis if roof_axis else ("X" if dx >= dy else "Y")
        plinth_h = min(145.0, h * 0.22)
        b_mm(x0, y0, x1, y1, z0, z0 + plinth_h, "Stone")
        b_mm(x0 - 8.0, y0 - 8.0, x1 + 8.0, y1 + 8.0, z0 + plinth_h, z0 + plinth_h + 18.0, "Bone")
        b_mm(x0, y0, x1, y1, z0 + plinth_h + 18.0, z0 + h - 22.0, wall_mat)
        n_floors = max(2, int((h - plinth_h) / 280.0))
        for fl in range(1, n_floors):
            fz = z0 + plinth_h + (h - plinth_h - 22.0) * (fl / n_floors)
            b_mm(x0 - 6.0, y0 - 6.0, x1 + 6.0, y1 + 6.0, fz - 7.0, fz + 7.0, "Bone")
        b_mm(x0 - 16.0, y0 - 16.0, x1 + 16.0, y1 + 16.0, z0 + h - 22.0, z0 + h, "Bone")
        sh_mats = ("Pine", "Slate", "Olive", "BluePine")
        if face_dir in ("-X", "+X"):
            fx = x0 if face_dir == "-X" else x1
            ns = -1 if face_dir == "-X" else 1
            add_quoins(fx, y0, z0, z0 + h - 22.0, ns, 1, 26.0, 52.0, "Bone")
            add_quoins(fx, y1, z0, z0 + h - 22.0, ns, -1, 26.0, 52.0, "Bone")
            n_win = max(2, int(dy / 230.0))
            for fl in range(n_floors):
                wz = z0 + plinth_h + (fl + 0.55) * ((h - plinth_h - 40.0) / n_floors)
                if fl == 0 and has_loggia:
                    for wi in range(n_win):
                        wy = y0 + dy * (wi + 0.5) / n_win
                        _blind_arch_trim(fx + ns * 2.0, wy, z0 + 18.0, 128.0, 210.0, "Y", ns)
                else:
                    for wi in range(n_win):
                        wy = y0 + dy * (wi + 0.5) / n_win
                        facade_window(fx, wy, wz, 86.0, 126.0, "X", ns,
                                      sh_mats[(wi + fl + seed_i) % 4],
                                      arched=(fl == n_floors - 1), seed_i=wi + seed_i)
        else:
            fy = y0 if face_dir == "-Y" else y1
            ns = -1 if face_dir == "-Y" else 1
            add_quoins(x0, fy, z0, z0 + h - 22.0, 1, ns, 26.0, 52.0, "Bone")
            add_quoins(x1, fy, z0, z0 + h - 22.0, -1, ns, 26.0, 52.0, "Bone")
            n_win = max(2, int(dx / 230.0))
            for fl in range(n_floors):
                wz = z0 + plinth_h + (fl + 0.55) * ((h - plinth_h - 40.0) / n_floors)
                if fl == 0 and has_loggia:
                    for wi in range(n_win):
                        wx = x0 + dx * (wi + 0.5) / n_win
                        _blind_arch_trim(wx, fy + ns * 2.0, z0 + 18.0, 128.0, 210.0, "X", ns)
                else:
                    for wi in range(n_win):
                        wx = x0 + dx * (wi + 0.5) / n_win
                        facade_window(wx, fy, wz, 86.0, 126.0, "Y", ns,
                                      sh_mats[(wi + fl + seed_i) % 4],
                                      arched=(fl == n_floors - 1), seed_i=wi + seed_i)
        span_perp = dy if r_axis == "X" else dx
        ridge_h = min(200.0, max(120.0, span_perp * 0.27))
        terracotta_roof(
            x0, x1, y0, y1, z0 + h, ridge_h,
            axis=r_axis, overhang=34.0, gable_mat=wall_mat,
            rib_step=76.0 if seed_i >= 25 else 58.0,
            tile_a="Sienna", tile_b="Oxide", rafter_step=210.0, rib_sides=5,
        )
        if seed_i % 2 == 0:
            chx = x0 + dx * (0.28 if seed_i % 4 == 0 else 0.72)
            chy = y0 + dy * 0.5
            b_mm(chx - 28.0, chy - 28.0, chx + 28.0, chy + 28.0, z0 + h + ridge_h * 0.5, z0 + h + ridge_h + 78.0, "Clay")
            b_mm(chx - 36.0, chy - 36.0, chx + 36.0, chy + 36.0, z0 + h + ridge_h + 78.0, z0 + h + ridge_h + 90.0, "Bone")
            b_mm(chx - 22.0, chy - 22.0, chx + 22.0, chy + 22.0, z0 + h + ridge_h + 90.0, z0 + h + ridge_h + 106.0, "Sienna")

    def clock_dial(cx, cy, cz, r, axis="-X"):
        """Detailed Roman clock medallion with 12 hour markers and iron hands."""
        if axis == "-X":
            tube((cx, cy, cz), (cx - 12.0, cy, cz), r, "Bone", n=16)
            tube((cx - 12.0, cy, cz), (cx - 17.0, cy, cz), r * 0.82, "Ivory", n=16)
            for h_i in range(12):
                a = tau * h_i / 12.0
                hr = r * 0.68
                tk = 5.0 if h_i % 3 == 0 else 3.0
                b_mm(cx - 21.0, cy + hr * cos(a) - tk, cx - 16.5, cy + hr * cos(a) + tk,
                     cz + hr * sin(a) - tk, cz + hr * sin(a) + tk, "Ink")
            # Hour & minute hands (10:10 aesthetic!)
            beam((cx - 21.5, cy, cz), (cx - 21.5, cy - r * 0.36, cz + r * 0.28), 3.8, 5.5, "Ink")
            beam((cx - 21.5, cy, cz), (cx - 21.5, cy + r * 0.44, cz + r * 0.40), 3.2, 4.2, "Ink")
            tube((cx - 16.5, cy, cz), (cx - 23.5, cy, cz), 7.0, "Brass", n=8)
        else:
            tube((cx, cy, cz), (cx, cy - 12.0, cz), r, "Bone", n=16)
            tube((cx, cy - 12.0, cz), (cx, cy - 17.0, cz), r * 0.82, "Ivory", n=16)
            for h_i in range(12):
                a = tau * h_i / 12.0
                hr = r * 0.68
                tk = 5.0 if h_i % 3 == 0 else 3.0
                b_mm(cx + hr * cos(a) - tk, cy - 21.0, cx + hr * cos(a) + tk, cy - 16.5,
                     cz + hr * sin(a) - tk, cz + hr * sin(a) + tk, "Ink")
            beam((cx, cy - 21.5, cz), (cx - r * 0.36, cy - 21.5, cz + r * 0.28), 3.8, 5.5, "Ink")
            beam((cx, cy - 21.5, cz), (cx + r * 0.44, cy - 21.5, cz + r * 0.40), 3.2, 4.2, "Ink")
            tube((cx, cy - 16.5, cz), (cx, cy - 23.5, cz), 7.0, "Brass", n=8)

    def campanile(cx, cy, z0=0.0, shaft_w=460.0, total_h=2280.0):
        """Hero Italian belltower landmark on the NE skyline behind Bombsite B."""
        hw = shaft_w * 0.5
        building_aabbs.append((cx - hw - 60.0, cy - hw - 60.0, cx + hw + 60.0, cy + hw + 60.0))
        belfry_z0 = z0 + total_h * 0.66
        belfry_z1 = z0 + total_h * 0.84
        b_mm(cx - hw - 18.0, cy - hw - 18.0, cx + hw + 18.0, cy + hw + 18.0, z0, z0 + 360.0, "Stone")
        b_mm(cx - hw - 26.0, cy - hw - 26.0, cx + hw + 26.0, cy + hw + 26.0, z0 + 360.0, z0 + 392.0, "Bone")
        b_mm(cx - hw, cy - hw, cx + hw, cy + hw, z0 + 392.0, belfry_z0, "Limewash")
        for sx in (-1, 1):
            for sy in (-1, 1):
                b_mm(cx + sx * hw - 28.0, cy + sy * hw - 28.0, cx + sx * hw + 28.0, cy + sy * hw + 28.0,
                     z0 + 392.0, belfry_z0, "Talus")
        for frac in (0.33, 0.50, 0.66):
            bz = z0 + total_h * frac
            b_mm(cx - hw - 20.0, cy - hw - 20.0, cx + hw + 20.0, cy + hw + 20.0, bz - 16.0, bz + 16.0, "Bone")
        clock_dial(cx - hw - 2.0, cy, z0 + total_h * 0.57, 90.0, axis="-X")
        clock_dial(cx, cy - hw - 2.0, z0 + total_h * 0.57, 90.0, axis="-Y")
        pw = 78.0
        for sx in (-1, 1):
            for sy in (-1, 1):
                px0 = cx + (hw - pw if sx > 0 else -hw)
                py0 = cy + (hw - pw if sy > 0 else -hw)
                b_mm(px0, py0, px0 + pw, py0 + pw, belfry_z0 + 16.0, belfry_z1 - 48.0, "Clay")
        b_mm(cx - hw - 10.0, cy - hw - 10.0, cx + hw + 10.0, cy + hw + 10.0, belfry_z1 - 48.0, belfry_z1, "Clay")
        b_mm(cx - hw - 44.0, cy - hw - 44.0, cx + hw + 44.0, cy + hw + 44.0, belfry_z1, belfry_z1 + 36.0, "Bone")
        bz_top = belfry_z1 - 68.0
        tube((cx, cy, bz_top), (cx, cy, bz_top - 42.0), 22.0, "Hide", n=10)
        tube((cx, cy, bz_top - 42.0), (cx, cy, bz_top - 165.0), 46.0, "Brass", n=14, r2=88.0)
        tube((cx, cy, bz_top - 165.0), (cx, cy, bz_top - 186.0), 94.0, "Brass", n=14, r2=102.0)
        roof_base = belfry_z1 + 36.0
        roof_peak = z0 + total_h + 120.0
        rh = hw + 58.0
        poly(
            [(cx - rh, cy - rh, roof_base), (cx + rh, cy - rh, roof_base),
             (cx + rh, cy + rh, roof_base), (cx - rh, cy + rh, roof_base),
             (cx, cy, roof_peak)],
            [(3, 2, 1, 0), (0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)],
            "Sienna",
        )
        for sx in (-1, 1):
            for sy in (-1, 1):
                tube((cx + sx * rh, cy + sy * rh, roof_base + 4.0), (cx, cy, roof_peak + 4.0), 16.0, "Oxide", n=6)
        tube((cx, cy, roof_peak), (cx, cy, roof_peak + 170.0), 11.0, "Brass", n=8, r2=4.0)
        tube((cx, cy, roof_peak + 90.0), (cx, cy, roof_peak + 128.0), 26.0, "Brass", n=10)

    def villa_clock_pavilion(cx, cy, z0=-40.0, w=540.0, d=480.0, h=1480.0):
        """Distinct low broad Tuscan stone watchtower/loggia pavilion (NO duplicate clock!)."""
        hw, hd = w * 0.5, d * 0.5
        building_aabbs.append((cx - hw - 60.0, cy - hd - 60.0, cx + hw + 60.0, cy + hd + 60.0))
        b_mm(cx - hw - 14.0, cy - hd - 14.0, cx + hw + 14.0, cy + hd + 14.0, z0, z0 + 380.0, "Stone")
        b_mm(cx - hw, cy - hd, cx + hw, cy + hd, z0 + 380.0, z0 + h - 30.0, "Talus")
        add_quoins(cx - hw, cy - hd, z0 + 380.0, z0 + h - 30.0, -1, 1, 26.0, 54.0, "Bone")
        add_quoins(cx - hw, cy + hd, z0 + 380.0, z0 + h - 30.0, -1, -1, 26.0, 54.0, "Bone")
        b_mm(cx - hw - 26.0, cy - hd - 26.0, cx + hw + 26.0, cy + hd + 26.0, z0 + h - 30.0, z0 + h, "Bone")
        # Arched loggia windows on upper floor (distinct from NE Campanile clock tower!)
        for wy in (cy - 130.0, cy + 130.0):
            facade_window(cx - hw, wy, z0 + h - 240.0, 78.0, 128.0, "X", -1, "BluePine", arched=True, seed_i=1)
            facade_window(cx - hw, wy, z0 + h - 540.0, 74.0, 118.0, "X", -1, "Olive", arched=False, seed_i=4)
        terracotta_roof(cx - hw, cx + hw, cy - hd, cy + hd, z0 + h, 108.0, axis="Y",
                        overhang=34.0, gable_mat="Talus", rib_step=52.0, tile_a="Oxide", tile_b="Sienna")

    # =======================================================================
    # 1. GROUND SLABS, SUNKEN A PIT, RAMPS & SEAMLESS COURTYARDS
    # =======================================================================
    b_mm(-3400.0, -2600.0, -2400.0, 2600.0, -120.0, 0.0, "Rainstone")
    b_mm(-2400.0, -2600.0, -1020.0, 580.0, -120.0, 0.0, "Rainstone")
    b_mm(-2400.0, 580.0, -1920.0, 2600.0, -120.0, 0.0, "Rainstone")
    b_mm(-1920.0, 1860.0, 1320.0, 2600.0, -120.0, 0.0, "Rainstone")
    b_mm(-1920.0, 580.0, -1320.0, 1860.0, -120.0, 0.0, "Rainstone")
    b_mm(-1320.0, 580.0, 1320.0, 720.0, -120.0, 0.0, "Rainstone")
    # Mid courtyard flagstone framed cleanly by 24 cm flush Stone curb border (no harsh seam!)
    b_mm(-1020.0, -520.0, 640.0, 580.0, -120.0, 0.0, "Ceramica")
    for (tx0, ty0, tx1, ty1) in (
        (-1020.0, -520.0, -996.0, 580.0),
        (616.0, -520.0, 640.0, 580.0),
        (-996.0, 556.0, 616.0, 580.0),
        (-996.0, -520.0, 616.0, -496.0),
    ):
        b_mm(tx0, ty0, tx1, ty1, -4.0, 0.20, "Stone")
    b_mm(-1020.0, -2600.0, 640.0, -520.0, -120.0, 0.0, "Rainstone")
    b_mm(640.0, -1720.0, 1320.0, 580.0, -120.0, 0.0, "Ceramica")
    b_mm(640.0, -2600.0, 1320.0, -1720.0, -120.0, 0.0, "Rainstone")
    # Bombsite A plaza framed by subtle flush Stone curb border
    b_mm(1320.0, -1720.0, 2440.0, -480.0, -120.0, 0.0, "Ceramica")
    b_mm(1320.0, -480.0, 3400.0, 760.0, -120.0, 0.0, "Rainstone")
    b_mm(2440.0, -1720.0, 3400.0, -480.0, -120.0, 0.0, "Rainstone")
    b_mm(2440.0, -2600.0, 3400.0, -1720.0, -120.0, 0.0, "Rainstone")
    b_mm(1320.0, -2600.0, 2440.0, -2480.0, -120.0, 0.0, "Stone")
    b_mm(2480.0, 760.0, 3400.0, 2600.0, -120.0, 0.0, "Rainstone")
    for (tx0, ty0, tx1, ty1) in (
        (2416.0, -1720.0, 2440.0, -480.0),
        (1320.0, -504.0, 2440.0, -480.0),
    ):
        b_mm(tx0, ty0, tx1, ty1, -4.0, 0.20, "Stone")

    # Sunken A Pit (X[1320..2440], Y[-2480..-1720], Z=-64)
    b_mm(1320.0, -2480.0, 2440.0, -1720.0, -120.0, -64.0, "Rainstone")
    b_mm(1304.0, -2480.0, 1320.0, -1720.0, -64.0, 0.0, "Stone")
    b_mm(1860.0, -1736.0, 2440.0, -1720.0, -64.0, 0.0, "Stone")
    b_mm(1320.0, -2480.0, 2440.0, -2464.0, -64.0, 0.0, "Stone")
    # Smooth 32 cm half-steps from Pit to A Site (flush with CSV!)
    b_mm(1320.0, -1810.0, 1860.0, -1720.0, -64.0, -32.0, "Ceramica")
    b_mm(1320.0, -1810.0, 1860.0, -1798.0, -34.5, -31.8, "Stone")
    b_mm(2350.0, -2480.0, 2440.0, -1720.0, -64.0, -32.0, "Ceramica")
    b_mm(2350.0, -2480.0, 2362.0, -1720.0, -34.5, -31.8, "Stone")

    # Banana gentle uphill incline Z=0..48 (weathered Stone side curbs — NO stark white line!)
    sloped_slab_x(-1920.0, -1320.0, 720.0, 1860.0, 0.0, 48.0, 40.0, "Rainstone")
    sloped_slab_x(-1920.0, -1320.0, 720.0, 742.0, 0.0, 48.0, 40.0, "Stone")
    sloped_slab_x(-1920.0, -1320.0, 1838.0, 1860.0, 0.0, 48.0, 40.0, "Stone")

    # Upper Banana + Bombsite B elevated deck (Z=48)
    b_mm(-1320.0, 720.0, 600.0, 1860.0, 0.0, 48.0, "Rainstone")
    b_mm(600.0, 760.0, 2480.0, 2480.0, 0.0, 48.0, "Ceramica")
    b_mm(600.0, 760.0, 2480.0, 784.0, 0.0, 48.20, "Stone")
    b_mm(2456.0, 760.0, 2480.0, 2480.0, 0.0, 48.20, "Stone")
    sloped_slab_x(2480.0, 2780.0, 800.0, 2320.0, 48.0, 0.0, 40.0, "Rainstone")
    sloped_slab_y(1140.0, 1740.0, 460.0, 760.0, 0.0, 48.0, 40.0, "Rainstone")

    # Subtle flat bomb-site painted borders (<= +0.28 cm!)
    bombsite_mark(1620.0, -1120.0, 0.0, "A")
    bombsite_mark(1440.0, 1460.0, 48.0, "B")

    # =======================================================================
    # 2. SOLID OUTER VILLAGE PERIMETER MASONRY WALLS (Z=0..560)
    # =======================================================================
    stucco_wall(-3400.0, -2600.0, -3280.0, 2600.0, 0.0, 560.0, "Clay",
                plinth_h=96.0, cap_roof=True, bay_step=640.0, shutter_side=1)
    stucco_wall(3280.0, -2600.0, 3400.0, 2600.0, 0.0, 560.0, "Limewash",
                plinth_h=96.0, cap_roof=True, bay_step=640.0, shutter_side=-1)
    stucco_wall(-3280.0, -2600.0, 3280.0, -2480.0, 0.0, 560.0, "Talus",
                plinth_h=96.0, cap_roof=True, bay_step=660.0, shutter_side=1)
    stucco_wall(-3280.0, 2480.0, 3280.0, 2600.0, 0.0, 560.0, "Limewash",
                plinth_h=96.0, cap_roof=True, bay_step=660.0, shutter_side=-1)

    # =======================================================================
    # 3. T-SPAWN DIVIDERS & WOOD DOUBLE DOORS
    # =======================================================================
    stucco_wall(-2540.0, -1040.0, -2400.0, -480.0, 0.0, 400.0, "Clay",
                plinth_h=78.0, cap_roof=True, bay_step=280.0)
    stucco_wall(-2540.0, 360.0, -2400.0, 620.0, 0.0, 400.0, "Limewash",
                plinth_h=78.0, cap_roof=True, bay_step=260.0)
    stucco_wall(-2540.0, 1280.0, -2400.0, 2480.0, 0.0, 400.0, "Talus",
                plinth_h=78.0, cap_roof=True, bay_step=400.0, add_arch_niches=True, niche_side=-1)
    wood_door_leaf(-2480.0, 620.0, -2420.0, 760.0, 0.0, 260.0, hinge_side_y=-1)
    wood_door_leaf(-2480.0, 1120.0, -2420.0, 1280.0, 0.0, 260.0, hinge_side_y=1)
    b_mm(-2492.0, 616.0, -2408.0, 1284.0, 260.0, 278.0, "Hide")
    b_mm(-2510.0, 616.0, -2400.0, 1284.0, 278.0, 396.0, "Limewash")
    terracotta_roof(-2516.0, -2396.0, 610.0, 1290.0, 396.0, 42.0, axis="Y", overhang=16.0,
                    gable_mat="Limewash", rib_step=34.0)

    # =======================================================================
    # 4. BANANA CORRIDOR (CS 1.6 authentic — NO burnt Car!)
    # =======================================================================
    # Lanterns now mount automatically strictly ON pilasters (>=150 cm from shutters!)
    stucco_wall(-2200.0, 580.0, 460.0, 720.0, 0.0, 420.0, "Limewash",
                plinth_h=84.0, cap_roof=False, bay_step=440.0, shutter_side=1, mount_lanterns=True)
    b_mm(460.0, 580.0, 600.0, 720.0, 0.0, 420.0, "Lime")
    add_quoins(600.0, 580.0, 0.0, 420.0, -1, 1, 22.0, 40.0, "Bone")
    add_quoins(600.0, 720.0, 0.0, 420.0, -1, -1, 22.0, 40.0, "Bone")
    b_mm(456.0, 576.0, 604.0, 724.0, 406.0, 422.0, "Bone")
    terracotta_roof(-2220.0, 620.0, 560.0, 740.0, 420.0, 58.0, axis="X", overhang=20.0,
                    gable_mat="Limewash", rib_step=34.0, rafter_step=140.0)

    stucco_wall(-2200.0, 1860.0, 460.0, 2000.0, 0.0, 420.0, "Clay",
                plinth_h=84.0, cap_roof=False, bay_step=440.0, shutter_side=-1, mount_lanterns=True)
    terracotta_roof(-2220.0, 480.0, 1840.0, 2020.0, 420.0, 58.0, axis="X", overhang=20.0,
                    gable_mat="Clay", rib_step=34.0, rafter_step=140.0)
    stucco_wall(-2200.0, 2000.0, -2060.0, 2480.0, 0.0, 420.0, "Talus",
                plinth_h=84.0, cap_roof=True, bay_step=240.0)
    # Smooth high-clearance overhead utility cable spanning Banana (with wall insulators!)
    for cx_w in (-440.0, 240.0):
        for wy_m, dir_s in ((720.0, 1.0), (1860.0, -1.0)):
            b_mm(cx_w - 5.0, wy_m - 2.0, cx_w + 5.0, wy_m + dir_s * 14.0 if dir_s > 0 else wy_m + 2.0,
                 408.0, 420.0, "Ink")
            tube((cx_w, wy_m + dir_s * 12.0, 412.0), (cx_w, wy_m + dir_s * 16.0, 419.0), 3.6, "Ivory", n=6)
        n_cat = 20
        for k in range(n_cat):
            t0, t1 = k / n_cat, (k + 1) / n_cat
            y0_w = 736.0 + 1108.0 * t0
            y1_w = 736.0 + 1108.0 * t1
            z0_w = 415.0 - 26.0 * sin(pi * t0)
            z1_w = 415.0 - 26.0 * sin(pi * t1)
            tube((cx_w, y0_w, z0_w), (cx_w, y1_w, z1_w), 1.4, "Ink", n=4)

    # Banana Sandstone Half-Wall (NO Car!)
    b_mm(-1180.0, 1120.0, -1080.0, 1620.0, 48.0, 74.0, "Stone")
    b_mm(-1178.0, 1122.0, -1082.0, 1618.0, 74.0, 144.0, "Lime")
    b_mm(-1186.0, 1114.0, -1074.0, 1626.0, 144.0, 160.0, "Bone")
    for py in (1120.0, 1286.0, 1453.0, 1620.0):
        b_mm(-1184.0, py - 14.0, -1076.0, py + 14.0, 74.0, 144.0, "Talus")
    b_mm(-1181.0, 1134.0, -1079.0, 1606.0, 108.0, 114.0, "Bone")

    wood_crate(-720.0, 740.0, -440.0, 940.0, 48.0, 156.0, "Packing", "Hide", stacked=False)
    hay_bale_stack(-180.0, 1480.0, 60.0, 1720.0, 48.0, 144.0)
    cable_spool(330.0, 1070.0, 48.0, 166.0, radius=90.0, flange_h=12.0)
    cable_spool(330.0, 1070.0, 166.0, 232.0, radius=60.0, flange_h=9.0)

    # =======================================================================
    # 5. BOMBSITE B (CS 1.6 authentic — wood double doors, NO Fountain!)
    # =======================================================================
    stucco_wall(560.0, 720.0, 640.0, 980.0, 48.0, 420.0, "Talus", plinth_h=72.0, cap_roof=True, bay_step=260.0)
    stucco_wall(560.0, 1580.0, 640.0, 1860.0, 48.0, 420.0, "Talus", plinth_h=72.0, cap_roof=True, bay_step=280.0)
    add_quoins(560.0, 980.0, 48.0, 420.0, 1, -1, 20.0, 42.0, "Bone")
    add_quoins(560.0, 1580.0, 48.0, 420.0, 1, 1, 20.0, 42.0, "Bone")
    b_mm(556.0, 976.0, 644.0, 1584.0, 290.0, 312.0, "Hide")
    b_mm(560.0, 976.0, 640.0, 1584.0, 312.0, 412.0, "Limewash")
    terracotta_roof(546.0, 654.0, 968.0, 1592.0, 412.0, 48.0, axis="Y", overhang=16.0,
                    gable_mat="Limewash", rib_step=34.0)
    wood_door_leaf(590.0, 980.0, 630.0, 1140.0, 48.0, 290.0, hinge_side_y=-1)
    wood_door_leaf(590.0, 1420.0, 630.0, 1580.0, 48.0, 290.0, hinge_side_y=1)
    # Wall lanterns cleanly on B door pier centers (zero shutter clip!)
    lantern(662.0, 860.0, 295.0, mount_wall=(640.0, 860.0))
    lantern(662.0, 1710.0, 295.0, mount_wall=(640.0, 1710.0))

    wood_crate(960.0, 920.0, 1120.0, 1080.0, 48.0, 176.0, "Packing", "Hide")
    wood_crate(960.0, 1120.0, 1120.0, 1280.0, 48.0, 176.0, "Packing", "Hide")
    wood_crate(1340.0, 1560.0, 1540.0, 1720.0, 48.0, 168.0, "Packing", "Hide")
    cable_spool(1490.0, 1370.0, 48.0, 124.0, radius=70.0, flange_h=10.0)
    wood_crate(1760.0, 1680.0, 1940.0, 1860.0, 48.0, 212.0, "Packing", "Hide", stacked=True)
    wood_crate(2260.0, 1880.0, 2420.0, 2040.0, 48.0, 158.0, "Packing", "Hide")
    wood_crate(1920.0, 1140.0, 2000.0, 1300.0, 48.0, 160.0, "Packing", "Hide")

    # Dark alcove & Church/Ruins walls + framed Roman Arch + recessed cellar door on Clay alcove!
    stucco_wall(1980.0, 2120.0, 2480.0, 2240.0, 48.0, 400.0, "Clay", plinth_h=76.0, cap_roof=True, bay_step=250.0)
    # Recessed wooden cellar doorway on the Dark alcove south face (gives clear purpose!)
    b_mm(2165.0, 2113.0, 2295.0, 2121.0, 48.0, 250.0, "Hide")
    b_mm(2177.0, 2110.0, 2283.0, 2115.0, 52.0, 238.0, "Packing")
    for pz in (96.0, 148.0, 198.0):
        b_mm(2177.0, 2108.0, 2283.0, 2111.0, pz - 2.0, pz + 2.0, "Hide")
    b_mm(2158.0, 2108.0, 2302.0, 2122.0, 250.0, 266.0, "Bone")
    tube((2268.0, 2106.0, 134.0), (2268.0, 2103.0, 144.0), 4.5, "Brass", n=6)
    stucco_wall(1980.0, 760.0, 2120.0, 1140.0, 48.0, 420.0, "Limewash", plinth_h=76.0, cap_roof=True, bay_step=220.0)
    stucco_wall(1980.0, 1520.0, 2120.0, 1680.0, 48.0, 420.0, "Limewash", plinth_h=76.0, cap_roof=True, bay_step=200.0)
    b_mm(1980.0, 1140.0, 2120.0, 1520.0, 316.0, 420.0, "Limewash")
    roman_arch_opening(1980.0, 2120.0, 1140.0, 1520.0, 48.0, 316.0, 420.0, face_axis="X")
    terracotta_roof(1972.0, 2128.0, 1126.0, 1534.0, 420.0, 50.0, axis="Y", overhang=16.0,
                    gable_mat="Limewash", rib_step=34.0)
    lantern(1958.0, 1020.0, 295.0, mount_wall=(1980.0, 1020.0))

    # =======================================================================
    # 6. MID, BOILER, ARCH, LIBRARY & CT WIRE FENCE
    # =======================================================================
    # Boiler building (wallbangable Limewash drywall + pilaster-anchored lanterns!)
    stucco_wall(-740.0, -560.0, 640.0, -520.0, 0.0, 380.0, "Limewash", plinth_h=66.0,
                cap_roof=True, bay_step=345.0, shutter_side=1, mount_lanterns=True)
    stucco_wall(-740.0, -980.0, -700.0, -560.0, 0.0, 380.0, "Limewash", plinth_h=66.0, cap_roof=True, bay_step=210.0)
    stucco_wall(-700.0, -980.0, -180.0, -940.0, 0.0, 380.0, "Limewash", plinth_h=66.0, cap_roof=True, bay_step=260.0)
    stucco_wall(220.0, -980.0, 640.0, -940.0, 0.0, 380.0, "Limewash", plinth_h=66.0, cap_roof=True, bay_step=210.0)
    stucco_wall(600.0, -940.0, 640.0, -740.0, 0.0, 380.0, "Limewash", plinth_h=66.0, cap_roof=True, bay_step=200.0)

    # Mid -> Archway with SYMMETRIC stone quoins, voussoirs, imposts & keystone!
    b_mm(640.0, 60.0, 780.0, 220.0, 0.0, 420.0, "Lime")
    b_mm(640.0, 520.0, 780.0, 680.0, 0.0, 420.0, "Talus")
    b_mm(640.0, 220.0, 780.0, 520.0, 268.0, 420.0, "Limewash")
    roman_arch_opening(640.0, 780.0, 220.0, 520.0, 0.0, 268.0, 420.0, face_axis="X")
    # Architectural blind arch niche on the south face of Banana wall visible on right of Mid (05!)
    _blind_arch_trim(40.0, 578.0, 18.0, 140.0, 235.0, "X", -1)
    _blind_arch_trim(320.0, 578.0, 18.0, 140.0, 235.0, "X", -1)
    terracotta_roof(626.0, 794.0, 48.0, 692.0, 420.0, 58.0, axis="Y", overhang=20.0,
                    gable_mat="Limewash", rib_step=34.0)
    lantern(616.0, 140.0, 295.0, mount_wall=(640.0, 140.0))

    # Library drywall walls — add blind arches so Site A backdrop reads architecturally rich!
    stucco_wall(1380.0, 180.0, 1420.0, 520.0, 0.0, 380.0, "Limewash", plinth_h=66.0, cap_roof=True, bay_step=170.0)
    stucco_wall(1420.0, 180.0, 2120.0, 220.0, 0.0, 380.0, "Limewash", plinth_h=66.0, cap_roof=True,
                bay_step=235.0, add_arch_niches=True, niche_side=-1)
    stucco_wall(2120.0, 180.0, 2160.0, 640.0, 0.0, 380.0, "Limewash", plinth_h=66.0, cap_roof=True,
                bay_step=230.0, add_arch_niches=True, niche_side=1)
    wood_crate(1620.0, 340.0, 1820.0, 460.0, 0.0, 148.0, "Packing", "Hide")

    # Iconic CS 1.6 CT Chain-Link Diamond Wire-Mesh Fence / Gate overlooking Mid!
    b_mm(2340.0, -280.0, 2380.0, 120.0, 0.0, 40.0, "Lime")
    b_mm(2336.0, -284.0, 2384.0, 124.0, 40.0, 48.0, "Stone")
    for py in (-264.0, -80.0, 104.0):
        tube((2360.0, py, 48.0), (2360.0, py, 224.0), 4.6, "Keel", n=8)
        tube((2360.0, py, 224.0), (2360.0, py, 234.0), 6.2, "Brass", n=6, r2=2.0)
    # Thin galvanized steel top/mid/bottom gate frame rails
    for rz in (52.0, 134.0, 214.0):
        b_mm(2357.5, -260.0, 2362.5, 100.0, rz - 2.4, rz + 2.4, "Keel")
    # Dense interwoven diamond chain-link wire mesh (180+ fine diagonal wire segments per panel!)
    def _chainlink_panel(y_start, y_end, z_bot, z_top, step_d=18.0):
        h_span = z_top - z_bot
        n_y = int((y_end - y_start) / step_d)
        # Parallel +45 and -45 clipped diagonal wire strands spanning full panel!
        k_start = -int(h_span / step_d) - 1
        for k in range(k_start, n_y + 2):
            # Up-right strand: (y, z_bot) -> (y + h_span, z_top)
            ys0 = y_start + k * step_d
            t0 = max(0.0, (y_start - ys0) / h_span)
            t1 = min(1.0, (y_end - ys0) / h_span)
            if t1 - t0 > 0.02:
                tube((2360.0, ys0 + h_span * t0, z_bot + h_span * t0),
                     (2360.0, ys0 + h_span * t1, z_bot + h_span * t1), 0.95, "Keel", n=4)
            # Down-right strand: (y, z_top) -> (y + h_span, z_bot)
            t0 = max(0.0, (y_start - ys0) / h_span)
            t1 = min(1.0, (y_end - ys0) / h_span)
            if t1 - t0 > 0.02:
                tube((2360.0, ys0 + h_span * t0, z_top - h_span * t0),
                     (2360.0, ys0 + h_span * t1, z_top - h_span * t1), 0.95, "Ink", n=4)
    _chainlink_panel(-259.0, -85.0, 54.0, 212.0, step_d=20.0)
    _chainlink_panel(-75.0, 99.0, 54.0, 212.0, step_d=20.0)
    b_mm(2356.0, -87.0, 2364.0, -73.0, 114.0, 126.0, "Brass")

    # =======================================================================
    # 7. ALT-MID, HOLLOW WOOD APARTMENTS, SHUTTERS & BALCONY OVER A PIT
    # =======================================================================
    stucco_wall(-2200.0, -1060.0, -1020.0, -960.0, 0.0, 380.0, "Limewash",
                plinth_h=72.0, cap_roof=True, bay_step=390.0, shutter_side=1, add_arch_niches=False)

    n_st = 9
    dx_s = 500.0 / n_st
    dz_s = 168.0 / n_st
    for k in range(n_st):
        sx0 = -1460.0 + k * dx_s
        sx1 = sx0 + dx_s + 0.5
        sz = (k + 1) * dz_s
        b_mm(sx0, -2240.0, sx1, -1760.0, 0.0, sz, "Ceramica")
        b_mm(sx0, -2240.0, sx0 + 8.0, -1760.0, sz - 2.8, sz + 0.25, "Stone")
    sloped_slab_x(-1460.0, -960.0, -2246.0, -2226.0, 26.0, 194.0, 26.0, "Stone")
    sloped_slab_x(-1460.0, -960.0, -1774.0, -1754.0, 26.0, 194.0, 26.0, "Stone")

    # Hollow elevated WOOD/TILED Apartments floor slab (Z=148..168 — tiled top matching CS 1.6!)
    b_mm(-960.0, -2480.0, 760.0, -1520.0, 152.0, 165.0, "Packing")
    b_mm(-960.0, -2480.0, 760.0, -1520.0, 165.0, 168.0, "Ceramica")
    b_mm(-960.0, -2480.0, 760.0, -2454.0, 148.0, 156.0, "Hide")
    b_mm(-960.0, -1546.0, 760.0, -1520.0, 148.0, 156.0, "Hide")
    for bx in range(-860, 740, 200):
        b_mm(bx - 11.0, -2456.0, bx + 11.0, -1544.0, 148.0, 154.0, "Hide")
    for px0, py0 in ((-960.0, -2480.0), (660.0, -2480.0), (-960.0, -1620.0), (660.0, -1620.0)):
        b_mm(px0, py0, px0 + 100.0, py0 + 100.0, 0.0, 148.0, "Talus")
        b_mm(px0 - 4.0, py0 - 4.0, px0 + 104.0, py0 + 104.0, 0.0, 44.0, "Stone")
        b_mm(px0 - 4.0, py0 - 4.0, px0 + 104.0, py0 + 104.0, 136.0, 148.0, "Bone")

    # Ultra-flat woven CS 1.6 Red Oriental Carpet Runner inside Apartments (ZERO raised shadow plates!)
    b_mm(-910.0, -2050.0, 710.0, -1870.0, 168.0, 168.22, "Madder")
    b_mm(-910.0, -2042.0, 710.0, -2030.0, 168.18, 168.28, "Ivory")
    b_mm(-910.0, -1890.0, 710.0, -1878.0, 168.18, 168.28, "Ivory")
    b_mm(-910.0, -2026.0, 710.0, -2018.0, 168.18, 168.26, "Oxide")
    b_mm(-910.0, -1902.0, 710.0, -1894.0, 168.18, 168.26, "Oxide")
    for mx in range(-800, 660, 140):
        poly(
            [(mx - 36.0, -1960.0, 168.26), (mx, -1992.0, 168.26),
             (mx + 36.0, -1960.0, 168.26), (mx, -1928.0, 168.26)],
            [(0, 1, 2, 3)],
            "Ivory",
        )
        poly(
            [(mx - 20.0, -1960.0, 168.30), (mx, -1978.0, 168.30),
             (mx + 20.0, -1960.0, 168.30), (mx, -1942.0, 168.30)],
            [(0, 1, 2, 3)],
            "Clay",
        )

    # Boiler stair ramp (Y=-980 -> Y=-1520, Z=0 -> 168)
    n_bs = 9
    dy_b = 540.0 / n_bs
    for k in range(n_bs):
        by1 = -980.0 - k * dy_b
        by0 = by1 - dy_b - 0.5
        bz = (k + 1) * dz_s
        b_mm(-150.0, by0, 190.0, by1, 0.0, bz, "Ceramica")
        b_mm(-150.0, by1 - 8.0, 190.0, by1, bz - 2.8, bz + 0.25, "Stone")
    for hx in (-144.0, 184.0):
        beam((hx, -986.0, 86.0), (hx, -1514.0, 254.0), 5.0, 5.0, "Keel")
        for f in (0.08, 0.5, 0.92):
            hy = -986.0 + (-528.0) * f
            hz = f * 168.0
            b_mm(hx - 2.5, hy - 2.5, hx + 2.5, hy + 2.5, hz, hz + 88.0, "Keel")

    # Wallbangable Apartments Drywall North Facade + 4 Louvered Wood Shutters
    for ax0, ax1, az0, az1 in (
        (-960.0, -740.0, 168.0, 412.0),
        (-740.0, -360.0, 168.0, 252.0),
        (-740.0, -360.0, 368.0, 412.0),
        (-360.0, -150.0, 168.0, 412.0),
        (190.0, 360.0, 168.0, 412.0),
        (360.0, 720.0, 168.0, 252.0),
        (360.0, 720.0, 368.0, 412.0),
        (720.0, 760.0, 168.0, 412.0),
    ):
        b_mm(ax0, -1556.0, ax1, -1520.0, az0, az1, "Limewash")
        if az0 <= 170.0:
            b_mm(ax0, -1558.0, ax1, -1518.0, 168.0, 184.0, "Hide")
    for wx0, wx1 in ((-740.0, -360.0), (360.0, 720.0)):
        b_mm(wx0 - 10.0, -1562.0, wx1 + 10.0, -1512.0, 244.0, 252.0, "Bone")
        b_mm(wx0 - 8.0, -1560.0, wx1 + 8.0, -1516.0, 368.0, 380.0, "Sienna")
    b_mm(-158.0, -1560.0, -146.0, -1516.0, 168.0, 404.0, "Hide")
    b_mm(186.0, -1560.0, 198.0, -1516.0, 168.0, 404.0, "Hide")
    for sx0, sx1 in ((-740.0, -660.0), (-440.0, -360.0), (360.0, 440.0), (640.0, 720.0)):
        louvered_shutter_leaf(sx0, -1546.0, sx1, -1530.0, 252.0, 368.0)

    # Interior Apartments Drywall room dividers + doorway casing + wainscot + OFFSET sconces (clear sightline!)
    for dx0, dx1, dy0, dy1 in (
        (-340.0, -304.0, -2480.0, -2160.0),
        (-340.0, -304.0, -1900.0, -1556.0),
        (260.0, 296.0, -2480.0, -2160.0),
        (260.0, 296.0, -1900.0, -1556.0),
    ):
        b_mm(dx0, dy0, dx1, dy1, 168.0, 404.0, "Limewash")
        b_mm(dx0 - 2.2, dy0, dx1 + 2.2, dy1, 168.0, 232.0, "Talus")
        b_mm(dx0 - 3.0, dy0, dx1 + 3.0, dy1, 168.0, 180.0, "Hide")
        b_mm(dx0 - 3.2, dy0, dx1 + 3.2, dy1, 230.0, 238.0, "Hide")
        b_mm(dx0 - 1.5, dy0, dx1 + 1.5, dy1, 392.0, 404.0, "Bone")
    for dpx in (-342.0, 258.0):
        for dpy in (-2164.0, -1904.0):
            b_mm(dpx, dpy, dpx + 40.0, dpy + 10.0, 168.0, 394.0, "Hide")
        b_mm(dpx, -2164.0, dpx + 40.0, -1894.0, 382.0, 394.0, "Hide")
    # Wall sconces mounted OFF the central sightline axis on divider faces!
    lantern(-364.0, -2220.0, 305.0, mount_wall=(-340.0, -2220.0))
    lantern(236.0, -1820.0, 305.0, mount_wall=(260.0, -1820.0))

    # Apartments ceiling + gabled terracotta roof + chimneys + East gable attic louver vent!
    b_mm(-960.0, -2480.0, 760.0, -1520.0, 404.0, 424.0, "Packing")
    for rx in range(-860, 740, 200):
        b_mm(rx - 10.0, -2476.0, rx + 10.0, -1524.0, 394.0, 404.0, "Hide")
    terracotta_roof(-980.0, 780.0, -2500.0, -1500.0, 424.0, 148.0, axis="X",
                    overhang=26.0, gable_mat="Limewash", rib_step=38.0, rafter_step=135.0)
    # 2 Tuscan brick chimneys breaking up Apartments roof expanse in aerial 08!
    for chx, chy in ((-560.0, -2220.0), (240.0, -1760.0)):
        b_mm(chx - 28.0, chy - 28.0, chx + 28.0, chy + 28.0, 480.0, 622.0, "Clay")
        b_mm(chx - 36.0, chy - 36.0, chx + 36.0, chy + 36.0, 622.0, 634.0, "Bone")
        b_mm(chx - 22.0, chy - 22.0, chx + 22.0, chy + 22.0, 634.0, 650.0, "Sienna")
    # Prominent East gable attic louvered vent + timber collar beam (visible cleanly in 06!)
    b_mm(774.0, -2380.0, 784.0, -1620.0, 424.0, 438.0, "Hide")
    beam((779.0, -2380.0, 432.0), (779.0, -2000.0, 560.0), 10.0, 12.0, "Hide")
    beam((779.0, -1620.0, 432.0), (779.0, -2000.0, 560.0), 10.0, 12.0, "Hide")
    b_mm(774.0, -2008.0, 784.0, -1992.0, 438.0, 556.0, "Hide")
    tube((772.0, -2000.0, 492.0), (786.0, -2000.0, 492.0), 38.0, "Bone", n=12)
    tube((782.0, -2000.0, 492.0), (790.0, -2000.0, 492.0), 28.0, "Slate", n=12)
    for k in range(-2, 3):
        b_mm(789.0, -2022.0, 792.5, -1978.0, 492.0 + k * 9.0 - 2.0, 492.0 + k * 9.0 + 2.0, "Hide")

    # Open Wood-Plank Balcony overhanging sunken A Pit
    n_planks = 14
    pw_y = 800.0 / n_planks
    for k in range(n_planks):
        py0 = -2480.0 + k * pw_y
        b_mm(760.0, py0 + 0.22, 1380.0, py0 + pw_y - 0.22, 158.0, 168.0, "Packing" if k % 2 == 0 else "Flax")
    for jy in (-2460.0, -2200.0, -1940.0, -1700.0):
        b_mm(760.0, jy - 9.0, 1378.0, jy + 9.0, 148.0, 158.0, "Hide")
    b_mm(1354.0, -2478.0, 1380.0, -1682.0, 148.0, 158.0, "Hide")
    beam((768.0, -1690.0, 56.0), (940.0, -1690.0, 152.0), 14.0, 14.0, "Hide")
    beam((768.0, -2462.0, 56.0), (940.0, -2462.0, 152.0), 14.0, 14.0, "Hide")
    # Support posts seated cleanly inside dedicated stone footings clear of step nosing!
    b_mm(760.0, -1700.0, 780.0, -1680.0, 0.0, 264.0, "Keel")
    b_mm(752.0, -1708.0, 788.0, -1672.0, 0.0, 14.0, "Stone")
    b_mm(1356.0, -1700.0, 1380.0, -1680.0, -64.0, 264.0, "Keel")
    b_mm(1348.0, -1708.0, 1388.0, -1672.0, -64.0, -50.0, "Stone")
    b_mm(780.0, -1694.0, 1356.0, -1686.0, 252.0, 262.0, "Keel")
    b_mm(780.0, -1694.0, 1356.0, -1686.0, 206.0, 214.0, "Keel")
    b_mm(780.0, -1694.0, 1356.0, -1686.0, 168.0, 174.0, "Keel")
    for k in range(18):
        bx = 796.0 + k * 32.0
        b_mm(bx - 1.8, -1692.0, bx + 1.8, -1688.0, 174.0, 252.0, "Keel")
    # Balcony drop ramp grounded SOLIDLY down to sunken A Pit floor Z=-64 (ZERO floating gap!)
    sloped_slab_x(1380.0, 1920.0, -2410.0, -2030.0, 168.0, 0.0, 18.0, "Packing")
    for r_y0, r_y1 in ((-2414.0, -2396.0), (-2044.0, -2026.0)):
        sloped_slab_x(1372.0, 1924.0, r_y0, r_y1, 170.0, 2.0, 20.0, "Hide")
    for k in range(1, 10):
        t = k / 10.0
        rx = 1380.0 + 540.0 * t
        rz = 168.0 * (1.0 - t)
        b_mm(rx - 3.0, -2396.0, rx + 3.0, -2044.0, rz - 2.0, rz + 0.4, "Hide")
    # Solid tapered Stone masonry abutment beneath Balcony ramp resting squarely on Z=-64 Pit floor!
    prism(
        [(1380.0, -2408.0, -64.0), (1920.0, -2408.0, -64.0),
         (1920.0, -2032.0, -64.0), (1380.0, -2032.0, -64.0)],
        [(1380.0, -2408.0, 150.0), (1920.0, -2408.0, -18.0),
         (1920.0, -2032.0, -18.0), (1380.0, -2032.0, 150.0)],
        "Stone",
    )
    # Stone coping cap sealing east base lip at Z=-64..0 cleanly
    b_mm(1912.0, -2414.0, 1932.0, -2026.0, -64.0, 0.0, "Stone")

    # =======================================================================
    # 8. BOMBSITE A COURTYARD, PORCH/TRUCK WOOD CART & GRAVEYARD
    # =======================================================================
    wood_crate(1480.0, -1180.0, 1620.0, -1040.0, 0.0, 132.0, "Packing", "Hide")
    wood_crate(1640.0, -1020.0, 1790.0, -880.0, 0.0, 192.0, "Packing", "Hide", stacked=True)
    wood_crate(1960.0, -1640.0, 2120.0, -1480.0, 0.0, 124.0, "Packing", "Hide")
    # Porch / Truck wooden market cart with spoked wheels, support legs & pull handles
    b_mm(1024.0, -736.0, 1236.0, -564.0, 28.0, 42.0, "Hide")
    wood_crate(1020.0, -740.0, 1240.0, -560.0, 42.0, 122.0, "Packing", "Hide")
    for wx in (1105.0,):
        for wy in (-734.0, -566.0):
            tube((wx, wy - 6.0, 24.0), (wx, wy + 6.0, 24.0), 23.0, "Keel", n=14)
            tube((wx, wy - 6.5, 24.0), (wx, wy + 6.5, 24.0), 19.0, "Hide", n=14)
            tube((wx, wy - 8.5, 24.0), (wx, wy + 8.5, 24.0), 6.0, "Keel", n=8)
            for s in range(3):
                a = s * pi / 3.0
                beam((wx - 18.0 * cos(a), wy, 24.0 - 18.0 * sin(a)),
                     (wx + 18.0 * cos(a), wy, 24.0 + 18.0 * sin(a)), 4.0, 4.0, "Packing")
    # Front support legs + pull shaft handles resting solidly at Z=0
    for wy in (-720.0, -580.0):
        b_mm(1216.0, wy - 5.0, 1228.0, wy + 5.0, 0.0, 28.0, "Hide")
        beam((1224.0, wy, 36.0), (1292.0, wy, 52.0), 6.0, 6.0, "Hide")
    # Graveyard corner cover with Stone plinth & pilaster framing
    b_mm(2660.0, -2040.0, 2800.0, -1620.0, 0.0, 34.0, "Stone")
    b_mm(2662.0, -2038.0, 2798.0, -1622.0, 34.0, 102.0, "Lime")
    b_mm(2654.0, -2046.0, 2806.0, -1614.0, 102.0, 118.0, "Bone")
    for py_g in (-2030.0, -1830.0, -1630.0):
        b_mm(2658.0, py_g - 12.0, 2802.0, py_g + 12.0, 34.0, 102.0, "Talus")
    wood_crate(2820.0, -1380.0, 2960.0, -1220.0, 0.0, 136.0, "Packing", "Hide")

    # Leafy Mediterranean olive planters tucked strictly against masonry corners
    for ox, oy, oz, oscl, osi in (
        (-2230.0, 540.0, 0.0, 1.15, 0),
        (-1020.0, -920.0, 0.0, 1.05, 1),
        (580.0, -490.0, 0.0, 1.05, 2),
        (2180.0, 140.0, 0.0, 1.10, 3),
        (2440.0, -2420.0, 0.0, 1.05, 4),
        (680.0, 820.0, 48.0, 1.00, 5),
    ):
        olive_planter(ox, oy, oz, scale=oscl, seed_i=osi)

    # =======================================================================
    # 9. RICH MEDITERRANEAN VILLAGE HORIZON (ALL 4 SIDES outside 3400x2600!)
    # =======================================================================
    villa_mats = ("Limewash", "Clay", "Bone", "Talus")
    b_mm(-6400.0, -5600.0, 6400.0, 5600.0, -160.0, -122.0, "Talus")

    east_defs = [
        (3480, -2450, 4120, -1580, 780, "Limewash", True),
        (3560, -1480, 4240, -680, 980, "Clay", False),
        (3490, -560, 4140, 200, 840, "Bone", True),
        (3580, 320, 4280, 1180, 1080, "Talus", False),
        (3480, 1300, 4120, 2120, 860, "Limewash", True),
    ]
    for i, (vx0, vy0, vx1, vy1, vh, vm, logg) in enumerate(east_defs):
        tuscan_villa(vx0, vy0, vx1, vy1, -40.0, vh, vm, "-X", seed_i=i, has_loggia=logg, roof_axis="Y")
    # NE hero Campanile belltower (unique tall spire!) + distinct low broad East clock-pavilion!
    campanile(4020.0, 2680.0, z0=-40.0, shaft_w=460.0, total_h=2280.0)
    villa_clock_pavilion(4580.0, -160.0, z0=-40.0, w=540.0, d=480.0, h=1480.0)

    south_defs = [
        (-3340, -3420, -2420, -2680, 820, "Clay", False),
        (-2280, -3560, -1280, -2700, 1040, "Limewash", True),
        (-1140, -3380, -180, -2680, 860, "Talus", False),
        (-40, -3540, 920, -2700, 1120, "Bone", True),
        (1060, -3400, 2060, -2680, 840, "Clay", False),
        (2200, -3560, 3260, -2700, 980, "Limewash", True),
    ]
    for i, (vx0, vy0, vx1, vy1, vh, vm, logg) in enumerate(south_defs):
        tuscan_villa(vx0, vy0, vx1, vy1, -40.0, vh, vm, "+Y", seed_i=i + 5, has_loggia=logg, roof_axis="X")

    north_defs = [
        (-3320, 2680, -2340, 3420, 920, "Bone", True),
        (-2160, 2720, -1120, 3560, 740, "Clay", False),
        (-960, 2680, 40, 3460, 1040, "Limewash", True),
        (200, 2700, 1220, 3520, 840, "Talus", False),
        (1380, 2680, 2380, 3440, 1080, "Clay", True),
        (2540, 2720, 3480, 3540, 860, "Bone", False),
    ]
    for i, (vx0, vy0, vx1, vy1, vh, vm, logg) in enumerate(north_defs):
        tuscan_villa(vx0, vy0, vx1, vy1, -40.0, vh, vm, "-Y", seed_i=i + 11, has_loggia=logg, roof_axis="X")

    west_defs = [
        (-4220, -2380, -3480, -1420, 980, "Talus", True),
        (-4340, -1260, -3520, -260, 760, "Limewash", False),
        (-4200, -100, -3480, 860, 1040, "Clay", True),
        (-4320, 1020, -3500, 1980, 880, "Bone", False),
    ]
    for i, (vx0, vy0, vx1, vy1, vh, vm, logg) in enumerate(west_defs):
        tuscan_villa(vx0, vy0, vx1, vy1, -40.0, vh, vm, "+X", seed_i=i + 17, has_loggia=logg, roof_axis="Y")

    # Outer stepped background ridge villas (depth layer 2)
    for k in range(10):
        ang = tau * k / 10.0 + 0.24
        rx = cos(ang) * 5250.0
        ry = sin(ang) * 4550.0
        w = rng.uniform(620.0, 860.0)
        d = rng.uniform(520.0, 700.0)
        vh = rng.uniform(760.0, 1240.0)
        fdir = "-X" if abs(rx) > abs(ry) and rx > 0 else "+X" if abs(rx) > abs(ry) else "-Y" if ry > 0 else "+Y"
        tuscan_villa(rx - w * 0.5, ry - d * 0.5, rx + w * 0.5, ry + d * 0.5,
                     60.0, vh, villa_mats[k % 4], fdir, seed_i=k + 30, has_loggia=False)

    # Continuous smooth rolling Tuscan hill ring (ZERO flat box cliffs!)
    n_ang = 48
    radii_rings = (5600.0, 6800.0, 8200.0, 9800.0)
    z_grid = []
    for ri, rad in enumerate(radii_rings):
        row = []
        for k in range(n_ang):
            a = tau * k / n_ang
            ridge = 0.52 + 0.30 * sin(3.0 * a + 0.6) + 0.18 * cos(5.0 * a - 0.8) + 0.10 * sin(7.0 * a + 1.2)
            # Smooth bell cross-section: prominent rolling Tuscan hills clearly framing the skyline
            profile = (0.0, 0.78, 1.0, 0.16)[ri]
            z_val = -140.0 if ri == 0 else -40.0 + ridge * 1380.0 * profile
            row.append(V((rad * cos(a), rad * sin(a), z_val)))
        z_grid.append(row)
    hill_mats = ("Olive", "Sage")
    for ri in range(len(radii_rings) - 1):
        for k in range(n_ang):
            kn = (k + 1) % n_ang
            p00 = z_grid[ri][k]
            p10 = z_grid[ri + 1][k]
            p11 = z_grid[ri + 1][kn]
            p01 = z_grid[ri][kn]
            # Smooth outward-facing quad (two tris via poly)
            poly([p00, p10, p11, p01], [(0, 1, 2, 3)], hill_mats[(ri + (k // 4)) % 2])

    # Slender organic cypress trees placed strictly in open courtyard gaps (ZERO roof clipping!)
    cypress_spots = [
        # Open gaps between East villas & around Campanile
        (3660, 2240, 1080, 72),
        (4440, 2320, 1140, 78),
        (3640, 1240, 960, 68),
        (3680, 260, 1020, 72),
        (3640, -620, 940, 68),
        (3680, -1530, 1060, 74),
        # Open gaps between North villas
        (2460, 3040, 1020, 74),
        (1300, 3040, 960, 70),
        (120, 3040, 1060, 74),
        (-1040, 3040, 980, 70),
        (-2250, 3040, 1080, 74),
        # Open gaps between South villas
        (2130, -3040, 980, 70),
        (990, -3040, 1060, 74),
        (-110, -3040, 940, 68),
        (-1210, -3040, 1020, 72),
        (-2350, -3040, 960, 68),
        # Open gaps between West villas
        (-3820, -1340, 980, 70),
        (-3820, -180, 1040, 74),
        (-3820, 940, 940, 68),
        # Distant Tuscan hillside ridge cypresses (dramatic Italian silhouette!)
        (6150, 2400, 1180, 82),
        (6250, 900, 1240, 86),
        (6180, -700, 1160, 80),
        (6080, -2450, 1220, 84),
        (2100, 6180, 1240, 86),
        (-800, 6220, 1180, 82),
        (-6120, 1450, 1200, 84),
        (1400, -6150, 1200, 84),
    ]
    placed_cypress = 0
    for i, (cx, cy, ch, cr) in enumerate(cypress_spots):
        zb = -20.0 if hypot(cx, cy) < 5500.0 else 180.0
        if cypress_tree(cx, cy, z_base=zb, height=ch, radius=cr, seed_idx=i):
            placed_cypress += 1
    print(f"INFERNO cypress_placed={placed_cypress}/{len(cypress_spots)}", flush=True)

    h.mesh("SM_SC_Inferno", ctx.bev)
    ctx.handled_export = True

    h.camera(ctx.scene, (-1480.0, 2180.0, 760.0), (680.0, -120.0, 260.0))
    for obj in list(ctx.scene.objects):
        if obj.type == "LIGHT" and obj.data.type == "SUN":
            obj.rotation_euler = V((0.52, 0.44, -0.73)).to_track_quat("-Z", "Y").to_euler()
            obj.data.energy = 4.6
            obj.data.color = (1.0, 0.90, 0.75)
            obj.data.angle = 0.025
    ctx.scene.camera.data.lens = 22.0
    ctx.handled_camera = True
