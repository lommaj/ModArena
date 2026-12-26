"""Wave-3 Skyline art pass for Office (cs_office) -> SM_SC_Office (Round 3 Polish).

Replaces raw C++ SM_Panel / W2Placeholder visuals while keeping walkable surfaces
flush within +-0.5 cm of SaltOffice.cpp collision bounds (preserving SaltBallistics).
Only uses map-independent 2K PBR (M_SC_*) and approved Finish PBR (MI_SC_*) slots.
"""
from math import cos, pi, sin, sqrt, tau


def _reg(ctx, name, rgb, metal=0.12, rough=0.52, emit=0.0):
    """Register or update a material slot without creating .001 duplicates."""
    bpy = ctx.helpers.bpy
    if name not in bpy.data.materials:
        ctx.helpers.color(name, rgb, metal, rough, emit)
        return
    ctx.palette[name] = [rgb[0], rgb[1], rgb[2], metal, rough, emit]
    mat = bpy.data.materials[name]
    mat.diffuse_color = (rgb[0], rgb[1], rgb[2], 1.0)
    if mat.node_tree:
        bsdf = mat.node_tree.nodes.get("Principled BSDF")
        if bsdf:
            bsdf.inputs["Base Color"].default_value = (rgb[0], rgb[1], rgb[2], 1.0)
            bsdf.inputs["Metallic"].default_value = metal
            bsdf.inputs["Roughness"].default_value = rough
            bsdf.inputs["Emission Color"].default_value = (rgb[0], rgb[1], rgb[2], 1.0)
            bsdf.inputs["Emission Strength"].default_value = emit


def _register_materials(ctx):
    # Map-independent 2K textured PBR slots (M_SC_*)
    _reg(ctx, "Keel", (0.18, 0.22, 0.27), 0.60, 0.40, 0.0)
    _reg(ctx, "Rainstone", (0.43, 0.46, 0.50), 0.06, 0.72, 0.0)
    _reg(ctx, "Ceramica", (0.80, 0.78, 0.74), 0.14, 0.34, 0.0)
    _reg(ctx, "Sienna", (0.41, 0.16, 0.10), 0.0, 0.88, 0.0)
    _reg(ctx, "Ivory", (0.88, 0.90, 0.95), 0.0, 0.86, 0.0)
    _reg(ctx, "Packing", (0.48, 0.31, 0.17), 0.0, 0.74, 0.0)
    _reg(ctx, "Flax", (0.76, 0.69, 0.56), 0.0, 0.82, 0.0)

    # Approved Finish PBR slots (MI_SC_*) — zero Riad, zero Brine, zero BlueArc
    _reg(ctx, "Basalt", (0.047, 0.060, 0.089), 0.54, 0.38, 0.0)
    _reg(ctx, "Bone", (0.74, 0.72, 0.62), 0.12, 0.50, 0.0)
    _reg(ctx, "Clay", (0.46, 0.14, 0.075), 0.0, 0.80, 0.0)
    _reg(ctx, "Oxide", (0.28, 0.075, 0.04), 0.12, 0.70, 0.0)
    _reg(ctx, "Stone", (0.41, 0.39, 0.37), 0.05, 0.82, 0.0)
    _reg(ctx, "Slate", (0.16, 0.21, 0.28), 0.06, 0.76, 0.0)
    _reg(ctx, "Titanium", (0.34, 0.40, 0.47), 0.68, 0.30, 0.0)
    _reg(ctx, "Soot", (0.034, 0.039, 0.048), 0.08, 0.80, 0.0)
    _reg(ctx, "Ink", (0.018, 0.022, 0.030), 0.22, 0.62, 0.0)
    _reg(ctx, "Glass", (0.07, 0.14, 0.21), 0.24, 0.10, 0.08)
    _reg(ctx, "Windows", (0.96, 0.72, 0.42), 0.04, 0.28, 1.15)
    _reg(ctx, "Halo", (1.0, 0.93, 0.76), 0.04, 0.24, 3.8)
    _reg(ctx, "Ice", (0.58, 0.78, 0.92), 0.06, 0.26, 0.65)
    _reg(ctx, "AmberPaint", (0.92, 0.48, 0.045), 0.18, 0.42, 0.0)
    _reg(ctx, "Tangerine", (0.95, 0.26, 0.035), 0.04, 0.56, 0.0)
    _reg(ctx, "Cobalt", (0.04, 0.14, 0.40), 0.04, 0.44, 0.0)
    _reg(ctx, "Vermilion", (0.64, 0.075, 0.035), 0.28, 0.34, 0.0)
    _reg(ctx, "Rose", (1.0, 0.12, 0.07), 0.04, 0.24, 2.8)
    _reg(ctx, "Jade", (0.14, 0.52, 0.38), 0.04, 0.62, 0.12)
    _reg(ctx, "Marigold", (0.92, 0.66, 0.12), 0.06, 0.48, 0.35)
    _reg(ctx, "Pine", (0.055, 0.145, 0.068), 0.0, 0.84, 0.0)
    _reg(ctx, "Leaf", (0.105, 0.245, 0.095), 0.0, 0.76, 0.0)


def _make_geom(h):
    V = h.V
    box = h.box
    prism = h.prism
    tube = h.tube
    beam = h.beam
    poly = h.poly

    def abox(x0, y0, z0, x1, y1, z1, m):
        if x1 - x0 <= 0.1 or y1 - y0 <= 0.1 or z1 - z0 <= 0.1:
            return
        box(((x0 + x1) * 0.5, (y0 + y1) * 0.5, (z0 + z1) * 0.5),
            (x1 - x0, y1 - y0, z1 - z0), m)

    def frame_rect_xy(x0, y0, x1, y1, z0, z1, border, m):
        abox(x0, y0, z0, x1, y0 + border, z1, m)
        abox(x0, y1 - border, z0, x1, y1, z1, m)
        abox(x0, y0 + border, z0, x0 + border, y1 - border, z1, m)
        abox(x1 - border, y0 + border, z0, x1, y1 - border, z1, m)

    def wheel_y(cx, cy, cz, r_outer, width, n=28, side_sign=1):
        """Detailed off-road cylindrical tire + recessed rim + hub + lug bolts aligned along Y."""
        r_side = r_outer - 2.6
        r_rim = r_outer * 0.56
        r_lip = r_rim + 2.0
        hw = width * 0.5
        y_in = cy - side_sign * hw
        y_out = cy + side_sign * hw
        y_tread_in = cy - side_sign * (hw - 3.4)
        y_tread_out = cy + side_sign * (hw - 3.4)

        tube((cx, y_in, cz), (cx, y_tread_in, cz), r_side, "Soot", n, r_outer)
        tube((cx, y_tread_in, cz), (cx, y_tread_out, cz), r_outer, "Soot", n, r_outer)
        tube((cx, y_tread_out, cz), (cx, y_out, cz), r_outer, "Soot", n, r_side)

        # Off-road tread lugs around circumference
        lug_n = 16
        for i in range(lug_n):
            a = tau * i / lug_n
            for s_off in (-1, 1):
                ang = a + (0.08 if s_off > 0 else 0.0)
                lx = cx + (r_outer - 0.6) * cos(ang)
                lz = cz + (r_outer - 0.6) * sin(ang)
                ly = cy + s_off * (hw * 0.42)
                q = h.Q((0, 1, 0), -ang)
                box((lx, ly, lz), (3.2, width * 0.34, 8.2), "Ink", q=q)

        # Recessed wheel dish & beadlock ring
        y_rim_back = y_out - side_sign * 5.2
        tube((cx, y_rim_back - side_sign * 1.2, cz), (cx, y_rim_back, cz), r_rim, "Ink", n)

        ring_in, ring_out = [], []
        for i in range(n):
            a = tau * i / n
            ring_in.append((cx + r_rim * cos(a), cz + r_rim * sin(a)))
            ring_out.append((cx + r_lip * cos(a), cz + r_lip * sin(a)))
        pts = (
            [V((ring_out[i][0], y_rim_back, ring_out[i][1])) for i in range(n)]
            + [V((ring_out[i][0], y_out + side_sign * 0.5, ring_out[i][1])) for i in range(n)]
            + [V((ring_in[i][0], y_out + side_sign * 0.5, ring_in[i][1])) for i in range(n)]
            + [V((ring_in[i][0], y_rim_back, ring_in[i][1])) for i in range(n)]
        )
        fs = []
        for i in range(n):
            j = (i + 1) % n
            if side_sign > 0:
                fs.extend([(i, j, n + j, n + i), (n + i, n + j, 2 * n + j, 2 * n + i), (2 * n + i, 2 * n + j, 3 * n + j, 3 * n + i)])
            else:
                fs.extend([(j, i, n + i, n + j), (n + j, n + i, 2 * n + i, 2 * n + j), (2 * n + j, 2 * n + i, 3 * n + i, 3 * n + j)])
        poly(pts, fs, "Titanium")

        # Recessed alloy face, 6 spokes, hub & 8 lug bolts
        y_face = y_rim_back + side_sign * 2.4
        tube((cx, y_rim_back, cz), (cx, y_face, cz), r_rim - 0.8, "Titanium", 20)
        for s in range(6):
            a = tau * s / 6
            px = cx + (r_rim * 0.52) * cos(a)
            pz = cz + (r_rim * 0.52) * sin(a)
            q = h.Q((0, 1, 0), -a)
            box((px, y_face + side_sign * 0.9, pz), (r_rim * 0.78, 2.4, 5.0), "Keel", q=q)
        tube((cx, y_face, cz), (cx, y_out + side_sign * 1.6, cz), 9.4, "Titanium", 16, 7.8)
        tube((cx, y_out + side_sign * 1.6, cz), (cx, y_out + side_sign * 3.0, cz), 5.2, "Titanium", 12)
        for b in range(8):
            a = tau * b / 8
            bx = cx + 12.6 * cos(a)
            bz = cz + 12.6 * sin(a)
            tube((bx, y_face, bz), (bx, y_face + side_sign * 2.8, bz), 1.5, "Titanium", 6)

    def drift_wedge(x0, y0, x1, y1, z_top, high_edge, m="Ivory"):
        """Softly pillowed snowdrift mound tapering smoothly to Z=0 in BOTH depth and length."""
        segs_u = 6
        segs_v = 6

        def h_at(u, v):
            t_depth = (1.0 - u) if high_edge in ("x0", "y0") else u
            t_end = sin(pi * v) ** 0.75
            return max(1.6, z_top * (t_depth ** 1.3) * t_end)

        if high_edge in ("x0", "x1"):
            dx = (x1 - x0) / segs_u
            dy = (y1 - y0) / segs_v
            for iu in range(segs_u):
                for iv in range(segs_v):
                    u0, u1 = iu / segs_u, (iu + 1) / segs_u
                    v0, v1 = iv / segs_v, (iv + 1) / segs_v
                    xa, xb = x0 + dx * iu, x0 + dx * (iu + 1)
                    ya, yb = y0 + dy * iv, y0 + dy * (iv + 1)
                    bot = [V((xa, ya, -2.0)), V((xb, ya, -2.0)), V((xb, yb, -2.0)), V((xa, yb, -2.0))]
                    top = [V((xa, ya, h_at(u0, v0))), V((xb, ya, h_at(u1, v0))),
                           V((xb, yb, h_at(u1, v1))), V((xa, yb, h_at(u0, v1)))]
                    prism(bot, top, m)
        else:
            dy = (y1 - y0) / segs_u
            dx = (x1 - x0) / segs_v
            for iu in range(segs_u):
                for iv in range(segs_v):
                    u0, u1 = iu / segs_u, (iu + 1) / segs_u
                    v0, v1 = iv / segs_v, (iv + 1) / segs_v
                    ya, yb = y0 + dy * iu, y0 + dy * (iu + 1)
                    xa, xb = x0 + dx * iv, x0 + dx * (iv + 1)
                    bot = [V((xa, ya, -2.0)), V((xb, ya, -2.0)), V((xb, yb, -2.0)), V((xa, yb, -2.0))]
                    top = [V((xa, ya, h_at(u0, v0))), V((xb, ya, h_at(u0, v1))),
                           V((xb, yb, h_at(u1, v1))), V((xa, yb, h_at(u1, v0)))]
                    prism(bot, top, m)

    def wall_sconce(wx, wy, wz, nx, ny):
        bx, by = wx + nx * 8.0, wy + ny * 8.0
        abox(wx - 7.0 if ny else min(wx, wx + nx * 5.0),
             wy - 7.0 if nx else min(wy, wy + ny * 5.0),
             wz - 11.0,
             wx + 7.0 if ny else max(wx, wx + nx * 5.0),
             wy + 7.0 if nx else max(wy, wy + ny * 5.0),
             wz + 11.0, "Keel")
        tube((wx, wy, wz + 6.0), (bx + nx * 10.0, by + ny * 10.0, wz + 12.0), 2.4, "Keel", 8)
        cx, cy = bx + nx * 12.0, by + ny * 12.0
        tube((cx, cy, wz + 12.0), (cx, cy, wz + 5.0), 5.0, "Keel", 10, 11.5)
        tube((cx, cy, wz + 5.0), (cx, cy, wz - 3.0), 7.8, "Halo", 10, 6.2)

    def handrail_slope(x0, x1, y_c, z0, z1, rail_h=88.0):
        tube((x0, y_c, z0 + rail_h), (x1, y_c, z1 + rail_h), 3.0, "Keel", 10)
        tube((x0, y_c, z0 + rail_h * 0.52), (x1, y_c, z1 + rail_h * 0.52), 2.0, "Keel", 8)
        for ex, ez in ((x0, z0), (x1, z1)):
            tube((ex, y_c, ez), (ex, y_c, ez + rail_h), 2.6, "Keel", 8)
            tube((ex, y_c, ez), (ex, y_c, ez + 4.0), 6.2, "Titanium", 8)
        for k in (1, 2, 3):
            u = k / 4.0
            px = x0 + (x1 - x0) * u
            pz = z0 + (z1 - z0) * u
            tube((px, y_c, pz), (px, y_c, pz + rail_h), 2.4, "Keel", 8)
            tube((px, y_c, pz), (px, y_c, pz + 3.5), 5.4, "Titanium", 8)

    def winter_shrub(cx, cy, z_base, height=120.0, radius=44.0):
        """Organic branching winter evergreen shrub with staggered bough clusters & light frost."""
        # Main woody trunk + 3 tilted secondary branches
        tube((cx, cy, z_base - 2.0), (cx + 2.0, cy - 1.5, z_base + height * 0.68), 5.2, "Packing", 7, 2.2)
        for bi in range(4):
            ba = bi * tau / 4.0 + 0.35
            b_len = radius * (0.62 if bi % 2 == 0 else 0.50)
            bz0 = z_base + height * (0.18 + bi * 0.11)
            tube((cx, cy, bz0), (cx + cos(ba) * b_len, cy + sin(ba) * b_len, bz0 + 18.0), 2.6, "Packing", 6, 1.2)
        # Staggered multi-direction organic foliage needle tufts (no sharp stacked cones!)
        tufts = [
            (0.0, 0.0, 0.30, 0.72, 0.34, "Pine"),
            (0.45, 0.18, 0.38, 0.56, 0.30, "Leaf"),
            (-0.42, 0.25, 0.42, 0.54, 0.28, "Pine"),
            (0.15, -0.45, 0.46, 0.56, 0.30, "Leaf"),
            (-0.34, -0.30, 0.52, 0.50, 0.28, "Pine"),
            (0.32, 0.26, 0.62, 0.44, 0.26, "Pine"),
            (-0.24, -0.18, 0.68, 0.42, 0.25, "Leaf"),
            (0.05, 0.12, 0.80, 0.34, 0.24, "Pine"),
        ]
        for ti, (ox, oy, fz, fr, fh, mat) in enumerate(tufts):
            tx = cx + ox * radius
            ty = cy + oy * radius
            tz = z_base + fz * height
            rr = fr * radius
            hh = fh * height
            # Build irregular 8-sided bough cushion with gently domed top
            n = 8
            bot, mid, top = [], [], []
            for k in range(n):
                a = tau * k / n + ti * 0.71
                jit = 1.0 + 0.22 * sin(k * 2.1 + ti)
                bot.append(V((tx + rr * jit * cos(a), ty + rr * jit * sin(a), tz - hh * 0.22)))
                mid.append(V((tx + rr * 0.86 * jit * cos(a), ty + rr * 0.86 * jit * sin(a), tz + hh * 0.34)))
                top.append(V((tx + rr * 0.28 * cos(a), ty + rr * 0.28 * sin(a), tz + hh * 0.68)))
            prism(bot, mid, mat)
            prism(mid, top, "Leaf" if mat == "Pine" else "Pine")
            # Sparse light snow dusting cushion tucked slightly off-center on top of upper boughs
            if ti in (1, 3, 5, 7):
                s_bot = [V((tx + rr * 0.48 * cos(tau * k / 6), ty + rr * 0.48 * sin(tau * k / 6), tz + hh * 0.48)) for k in range(6)]
                s_top = [V((tx + rr * 0.20 * cos(tau * k / 6), ty + rr * 0.20 * sin(tau * k / 6), tz + hh * 0.76)) for k in range(6)]
                prism(s_bot, s_top, "Ivory")

    def crate_detailed(x0, y0, z0, x1, y1, z1, snow_cap=True):
        """Wooden slatted cargo crate with deep proud framing battens, plank variation & rounded snow cap."""
        abox(x0, y0, z0, x1, y1, z1, "Packing")
        # Varied vertical/horizontal inner plank accents on faces for rich wood breakup
        dz = (z1 - z0 - 20.0) / 3.0
        for pi_idx in range(3):
            if pi_idx == 1:
                pz0 = z0 + 10.0 + pi_idx * dz
                abox(x0 - 0.8, y0 + 12.0, pz0, x1 + 0.8, y1 - 12.0, pz0 + dz - 3.0, "Flax")
        b = 11.0
        for sx in (x0 - 3.4, x1):
            xx0, xx1 = sx, sx + 3.4
            abox(xx0, y0, z0, xx1, y0 + b, z1, "Packing")
            abox(xx0, y1 - b, z0, xx1, y1, z1, "Packing")
            abox(xx0, y0 + b, z0, xx1, y1 - b, z0 + b, "Packing")
            abox(xx0, y0 + b, z1 - b, xx1, y1 - b, z1, "Packing")
            xm = (xx0 + xx1) * 0.5
            beam((xm, y0 + b + 2.0, z0 + b + 2.0), (xm, y1 - b - 2.0, z1 - b - 2.0), 3.2, 9.0, "Packing")
        for sy in (y0 - 3.4, y1):
            yy0, yy1 = sy, sy + 3.4
            abox(x0, yy0, z0, x0 + b, yy1, z1, "Packing")
            abox(x1 - b, yy0, z0, x1, yy1, z1, "Packing")
            abox(x0 + b, yy0, z0, x1 - b, yy1, z0 + b, "Packing")
            abox(x0 + b, yy0, z1 - b, x1 - b, yy1, z1, "Packing")
            ym = (yy0 + yy1) * 0.5
            beam((x0 + b + 2.0, ym, z0 + b + 2.0), (x1 - b - 2.0, ym, z1 - b - 2.0), 9.0, 3.2, "Packing")
        for cx in (x0 - 4.0, x1 + 0.6):
            for cy in (y0 - 4.0, y1 + 0.6):
                for cz in (z0 + 4.0, z1 - 14.0):
                    abox(cx, cy, cz, cx + 3.4, cy + 3.4, cz + 10.0, "Keel")
        if snow_cap:
            # Two-tier softly pillowed snow mound instead of flat plate
            cx_m, cy_m = (x0 + x1) * 0.5, (y0 + y1) * 0.5
            hw_m, hd_m = (x1 - x0) * 0.5, (y1 - y0) * 0.5
            prism(
                [V((x0 - 2.5, y0 - 2.5, z1 - 0.5)), V((x1 + 2.5, y0 - 2.5, z1 - 0.5)),
                 V((x1 + 2.5, y1 + 2.5, z1 - 0.5)), V((x0 - 2.5, y1 + 2.5, z1 - 0.5))],
                [V((cx_m - hw_m * 0.80, cy_m - hd_m * 0.80, z1 + 7.5)),
                 V((cx_m + hw_m * 0.80, cy_m - hd_m * 0.80, z1 + 9.0)),
                 V((cx_m + hw_m * 0.80, cy_m + hd_m * 0.80, z1 + 8.0)),
                 V((cx_m - hw_m * 0.80, cy_m + hd_m * 0.80, z1 + 6.5))],
                "Ivory",
            )
            prism(
                [V((cx_m - hw_m * 0.78, cy_m - hd_m * 0.78, z1 + 7.2)),
                 V((cx_m + hw_m * 0.78, cy_m - hd_m * 0.78, z1 + 8.7)),
                 V((cx_m + hw_m * 0.78, cy_m + hd_m * 0.78, z1 + 7.7)),
                 V((cx_m - hw_m * 0.78, cy_m + hd_m * 0.78, z1 + 6.2))],
                [V((cx_m - hw_m * 0.42, cy_m - hd_m * 0.42, z1 + 13.5)),
                 V((cx_m + hw_m * 0.42, cy_m - hd_m * 0.42, z1 + 14.5)),
                 V((cx_m + hw_m * 0.42, cy_m + hd_m * 0.42, z1 + 12.5)),
                 V((cx_m - hw_m * 0.42, cy_m + hd_m * 0.42, z1 + 11.5))],
                "Ivory",
            )

    def office_chair(cx, cy, z0, face_yaw=0.0):
        """Compact swivel ergonomic office chair (5-star base, stem, seat cushion, backrest)."""
        q = h.Q((0, 0, 1), face_yaw)
        # 5-star rolling base
        for i in range(5):
            a = face_yaw + tau * i / 5.0
            ex, ey = cx + cos(a) * 24.0, cy + sin(a) * 24.0
            tube((cx, cy, z0 + 6.0), (ex, ey, z0 + 3.5), 2.0, "Keel", 6)
            tube((ex, ey, z0), (ex, ey, z0 + 4.0), 2.8, "Ink", 6)
        tube((cx, cy, z0 + 6.0), (cx, cy, z0 + 44.0), 3.0, "Keel", 8)
        box((cx, cy, z0 + 47.0), (48.0, 46.0, 7.0), "Slate", q=q)
        back_off = q @ V((-21.0, 0.0, 0.0))
        box((cx + back_off.x, cy + back_off.y, z0 + 72.0), (7.0, 44.0, 44.0), "Slate", q=q)
        spine_off = q @ V((-25.0, 0.0, 0.0))
        beam((cx + back_off.x * 0.5, cy + back_off.y * 0.5, z0 + 46.0),
             (cx + spine_off.x, cy + spine_off.y, z0 + 70.0), 4.0, 4.0, "Keel")

    def office_desk(x0, y0, z0, x1, y1, z1, monitor_side=None, chair=True):
        """Detailed corporate desk with solid top, legs, pedestal drawers, keyboard, papers & chair."""
        top_z0 = z1 - 6.0
        abox(x0, y0, top_z0, x1, y1, z1, "Packing")
        abox(x0 - 1.0, y0 - 1.0, top_z0 + 1.0, x1 + 1.0, y1 + 1.0, z1 - 1.0, "Ceramica")
        dx, dy = x1 - x0, y1 - y0
        abox(x0 + 4.0, y0 + 4.0, z0, x0 + 10.0, y0 + 10.0, top_z0, "Keel")
        abox(x1 - 10.0, y0 + 4.0, z0, x1 - 4.0, y0 + 10.0, top_z0, "Keel")
        abox(x0 + 4.0, y1 - 10.0, z0, x0 + 10.0, y1 - 4.0, top_z0, "Keel")
        abox(x1 - 10.0, y1 - 10.0, z0, x1 - 4.0, y1 - 4.0, top_z0, "Keel")
        if dx >= dy:
            abox(x0 + 8.0, y0 + 10.0, z0 + 6.0, x0 + min(68.0, dx * 0.44), y1 - 10.0, top_z0 - 2.0, "Packing")
            for hz in (z0 + 28.0, z0 + 54.0, z0 + 78.0):
                if hz < top_z0 - 8.0:
                    abox(x0 + 18.0, y0 + 7.5, hz, x0 + min(52.0, dx * 0.34), y0 + 9.8, hz + 2.8, "Titanium")
            abox(x0 + 10.0, y1 - 16.0, z0 + 24.0, x1 - 10.0, y1 - 12.0, top_z0 - 1.0, "Keel")
        else:
            abox(x0 + 10.0, y0 + 8.0, z0 + 6.0, x1 - 10.0, y0 + min(68.0, dy * 0.44), top_z0 - 2.0, "Packing")
            abox(x1 - 16.0, y0 + 10.0, z0 + 24.0, x1 - 12.0, y1 - 10.0, top_z0 - 1.0, "Keel")
        cx, cy = (x0 + x1) * 0.5, (y0 + y1) * 0.5
        if monitor_side:
            abox(cx - 10.0, cy - 8.0, z1, cx + 10.0, cy + 8.0, z1 + 2.5, "Ink")
            abox(cx - 2.5, cy - 2.5, z1 + 2.5, cx + 2.5, cy + 2.5, z1 + 14.0, "Keel")
            if monitor_side in ("x+", "x-"):
                abox(cx - 2.5, cy - 22.0, z1 + 10.0, cx + 2.5, cy + 22.0, z1 + 36.0, "Titanium")
                sx = cx + (2.6 if monitor_side == "x+" else -3.6)
                abox(sx, cy - 19.0, z1 + 13.0, sx + 1.0, cy + 19.0, z1 + 33.0, "Ink")
                # Keyboard + paper stack beside monitor
                kbx = cx + (24.0 if monitor_side == "x+" else -24.0)
                abox(kbx - 7.0, cy - 18.0, z1, kbx + 7.0, cy + 18.0, z1 + 2.2, "Ink")
                abox(cx - 14.0, y1 - 36.0, z1, cx + 12.0, y1 - 16.0, z1 + 4.0, "Ivory")
                if chair:
                    office_chair(x1 + 34.0 if monitor_side == "x+" else x0 - 34.0, cy, z0,
                                 pi if monitor_side == "x+" else 0.0)
            else:
                abox(cx - 22.0, cy - 2.5, z1 + 10.0, cx + 22.0, cy + 2.5, z1 + 36.0, "Titanium")
                sy = cy + (2.6 if monitor_side == "y+" else -3.6)
                abox(cx - 19.0, sy, z1 + 13.0, cx + 19.0, sy + 1.0, z1 + 33.0, "Ink")
                kby = cy + (24.0 if monitor_side == "y+" else -24.0)
                abox(cx - 18.0, kby - 7.0, z1, cx + 18.0, kby + 7.0, z1 + 2.2, "Ink")
                abox(x1 - 38.0, cy - 12.0, z1, x1 - 16.0, cy + 10.0, z1 + 4.0, "Ivory")
                if chair:
                    office_chair(cx, y1 + 34.0 if monitor_side == "y+" else y0 - 34.0, z0,
                                 -pi * 0.5 if monitor_side == "y+" else pi * 0.5)

    return abox, frame_rect_xy, wheel_y, drift_wedge, wall_sconce, handrail_slope, winter_shrub, crate_detailed, office_desk, office_chair


def _build_ground_and_perimeter(g):
    abox, frame_rect_xy, _, drift_wedge, wall_sconce, _, _, _, _, _ = g

    # Courtyard snow ground slab (flush Z=0.0) & garage concrete floor (flush Z=0.0)
    abox(-3100.0, -2300.0, -80.0, -360.0, 2300.0, 0.0, "Ivory")
    abox(-360.0, -2300.0, -80.0, 3100.0, 2300.0, 0.0, "Rainstone")

    # Subtle continuous compacted APC tire tracks approaching from Rescue Zone
    for ty in (-560.0, -260.0):
        abox(-2260.0, ty - 15.0, 0.1, -1626.0, ty + 15.0, 0.45, "Rainstone")

    # Garage containment wall separating lower void from garage bay
    abox(-360.0, 1090.0, 0.0, 520.0, 1120.0, 172.0, "Rainstone")
    abox(-360.0, 1086.0, 0.0, 520.0, 1090.0, 24.0, "Stone")
    for px in (-180.0, 80.0, 340.0):
        abox(px - 10.0, 1084.0, 24.0, px + 10.0, 1090.0, 172.0, "Bone")

    # Garage interior fluorescent fixtures mounted FLUSH on the real Z=450.2 ceiling & containment wall (ZERO floating!)
    for gx, gy in ((-120.0, 1500.0), (240.0, 1920.0), (240.0, 1480.0)):
        abox(gx - 56.0, gy - 18.0, 446.8, gx + 56.0, gy + 18.0, 450.5, "Titanium")
        abox(gx - 50.0, gy - 13.0, 445.0, gx + 50.0, gy + 13.0, 447.0, "Halo")
    # Wall-mounted garage fluorescent strips along south containment wall (Y=1120)
    for gx in (-120.0, 260.0):
        abox(gx - 52.0, 1120.0, 136.0, gx + 52.0, 1126.0, 148.0, "Titanium")
        abox(gx - 46.0, 1125.5, 138.0, gx + 46.0, 1128.0, 146.0, "Halo")

    # Painted garage bay lines — center dashes stop cleanly 40 cm BEFORE ramp toe (X=0)!
    abox(-320.0, 1260.0, 0.2, -16.0, 1272.0, 1.4, "Ivory")
    abox(-320.0, 1748.0, 0.2, -16.0, 1760.0, 1.4, "Ivory")
    for gx in (-300.0, -198.0, -96.0):
        abox(gx, 1495.0, 0.2, gx + 56.0, 1507.0, 1.4, "AmberPaint")

    # Exterior perimeter walls: clean neutral Rainstone + Stone + Bone coping + Limewash snow cap
    def perim_wall_y(x0, x1, y0, y1):
        abox(x0, y0, 0.0, x1, y1, 128.0, "Rainstone")
        abox(x0, y0, 128.0, x1, y1, 526.0, "Stone")
        abox(x0 - 8.0, y0, 526.0, x1 + 8.0, y1, 550.0, "Bone")
        abox(x0 - 4.0, y0, 550.0, x1 + 4.0, y1, 562.0, "Ivory")
        face_x0 = x1 if x1 < 0 else x0 - 16.0
        face_x1 = x1 + 16.0 if x1 < 0 else x0
        for py in range(-1800, 1801, 600):
            abox(face_x0, py - 24.0, 0.0, face_x1, py + 24.0, 526.0, "Rainstone")
            abox(face_x0 - (4.0 if x1 > 0 else 0.0), py - 30.0, 514.0,
                 face_x1 + (4.0 if x1 < 0 else 0.0), py + 30.0, 530.0, "Bone")

    def perim_wall_x(x0, x1, y0, y1):
        abox(x0, y0, 0.0, x1, y1, 128.0, "Rainstone")
        abox(x0, y0, 128.0, x1, y1, 526.0, "Stone")
        abox(x0, y0 - 8.0, 526.0, x1, y1 + 8.0, 550.0, "Bone")
        abox(x0, y0 - 4.0, 550.0, x1, y1 + 4.0, 562.0, "Ivory")
        face_y0 = y1 if y1 < 0 else y0 - 16.0
        face_y1 = y1 + 16.0 if y1 < 0 else y0
        for px in range(-2600, 2601, 650):
            abox(px - 24.0, face_y0, 0.0, px + 24.0, face_y1, 526.0, "Rainstone")
            abox(px - 30.0, face_y0 - (4.0 if y1 > 0 else 0.0), 514.0,
                 px + 30.0, face_y1 + (4.0 if y1 < 0 else 0.0), 530.0, "Bone")

    perim_wall_y(-3100.0, -2980.0, -2300.0, 2300.0)
    perim_wall_y(2980.0, 3100.0, -2300.0, 2300.0)
    perim_wall_x(-2980.0, 2980.0, -2300.0, -2180.0)
    perim_wall_x(-2980.0, 2980.0, 2180.0, 2300.0)

    # Richer softly pillowed banked snowdrifts against perimeter walls, brick plinth, planter & crates
    drift_wedge(-2980.0, -2180.0, -2610.0, -1380.0, 74.0, "x0")
    drift_wedge(-2980.0, 480.0, -2640.0, 1520.0, 68.0, "x0")
    drift_wedge(-2980.0, 1480.0, -2580.0, 2180.0, 82.0, "x0")
    drift_wedge(-2980.0, -2180.0, -1580.0, -1860.0, 66.0, "y0")
    drift_wedge(-1620.0, -2180.0, -410.0, -1920.0, 56.0, "y0")
    drift_wedge(-2980.0, 1880.0, -1760.0, 2180.0, 72.0, "y1")
    drift_wedge(-1480.0, 1920.0, -410.0, 2180.0, 62.0, "y1")
    # Facade base drifts (strictly beside solid piers — clear of stairs & garage!)
    drift_wedge(-580.0, -2180.0, -400.0, -1800.0, 54.0, "x1")
    drift_wedge(-580.0, 180.0, -400.0, 1080.0, 48.0, "x1")
    drift_wedge(-580.0, 1810.0, -400.0, 2180.0, 56.0, "x1")

    # Subtle weathered painted Rescue Zone outline pad at (-2520, -80, 0) — muted Jade (NO neon!)
    rx0, rx1, ry0, ry1 = -2760.0, -2280.0, -320.0, 160.0
    abox(rx0, ry0, 0.2, rx1, ry1, 1.1, "Rainstone")
    frame_rect_xy(rx0 + 6.0, ry0 + 6.0, rx1 - 6.0, ry1 - 6.0, 0.6, 1.8, 14.0, "Jade")
    for sx, cx in ((1, rx0 + 38.0), (-1, rx1 - 38.0)):
        for sy, cy in ((1, ry0 + 38.0), (-1, ry1 - 38.0)):
            abox(min(cx, cx + sx * 38.0), cy - 3.5, 1.1, max(cx, cx + sx * 38.0), cy + 3.5, 2.0, "Ivory")
            abox(cx - 3.5, min(cy, cy + sy * 38.0), 1.1, cx + 3.5, max(cy, cy + sy * 38.0), 2.0, "Ivory")

    # Exterior wall sconces
    wall_sconce(-2980.0, -1200.0, 300.0, 1, 0)
    wall_sconce(-2980.0, 400.0, 300.0, 1, 0)
    wall_sconce(-400.0, -1320.0, 310.0, -1, 0)
    wall_sconce(-400.0, -440.0, 310.0, -1, 0)
    wall_sconce(-400.0, 160.0, 310.0, -1, 0)
    wall_sconce(-400.0, 1080.0, 310.0, -1, 0)


def _build_stairs_and_ramps(h, g):
    V = h.V
    prism = h.prism
    abox, _, _, _, _, handrail_slope, _, _, _, _ = g

    def build_stair_run(y0, y1, curb_y0, curb_y1):
        n_steps = 10
        dx = 520.0 / n_steps
        dz = 192.0 / n_steps
        for k in range(n_steps):
            x0 = -880.0 + k * dx
            x1 = x0 + dx
            zt = (k + 1) * dz
            abox(x0, y0, 0.0, x1, y1, zt - 2.0, "Rainstone")
            abox(x0, y0, zt - 2.0, x1, y1, zt, "Rainstone")
            abox(x0 - 1.5, y0 + 2.0, zt - 3.8, x0 + 9.0, y1 - 2.0, zt + 0.3, "Bone")
            if k < 8:
                abox(x0 + 10.0, y0 + 1.0, zt - 0.5, x1 - 1.0, y0 + 22.0, zt + 1.8, "Ivory")
                abox(x0 + 10.0, y1 - 22.0, zt - 0.5, x1 - 1.0, y1 - 1.0, zt + 1.8, "Ivory")

        for cy0, cy1 in (curb_y0, curb_y1):
            prism(
                [V((-880.0, cy0, 0.0)), V((-360.0, cy0, 0.0)),
                 V((-360.0, cy0, 224.0)), V((-880.0, cy0, 44.0))],
                [V((-880.0, cy1, 0.0)), V((-360.0, cy1, 0.0)),
                 V((-360.0, cy1, 224.0)), V((-880.0, cy1, 44.0))],
                "Rainstone",
            )
            prism(
                [V((-886.0, cy0 - 3.5, 44.0)), V((-356.0, cy0 - 3.5, 224.0)),
                 V((-356.0, cy0 - 3.5, 236.0)), V((-886.0, cy0 - 3.5, 56.0))],
                [V((-886.0, cy1 + 3.5, 44.0)), V((-356.0, cy1 + 3.5, 224.0)),
                 V((-356.0, cy1 + 3.5, 236.0)), V((-886.0, cy1 + 3.5, 56.0))],
                "Bone",
            )
            yc = (cy0 + cy1) * 0.5
            handrail_slope(-860.0, -380.0, yc, 62.0, 228.0, rail_h=82.0)

    build_stair_run(-300.0, 60.0, (-338.0, -314.0), (74.0, 98.0))
    build_stair_run(-1750.0, -1410.0, (-1788.0, -1764.0), (-1396.0, -1372.0))


def _build_garage_ramp(h, g):
    V = h.V
    prism = h.prism
    _, _, _, _, _, handrail_slope, _, _, _, _ = g
    ring_lo = [V((0.0, 1280.0, -2.0)), V((520.0, 1280.0, -2.0)),
               V((520.0, 1280.0, 192.0)), V((0.0, 1280.0, 0.5))]
    ring_hi = [V((0.0, 1680.0, -2.0)), V((520.0, 1680.0, -2.0)),
               V((520.0, 1680.0, 192.0)), V((0.0, 1680.0, 0.5))]
    prism(ring_lo, ring_hi, "Rainstone")

    for ry0, ry1 in ((1284.0, 1300.0), (1660.0, 1676.0)):
        r_lo = [V((4.0, ry0, 0.6)), V((518.0, ry0, 191.5)),
                V((518.0, ry0, 193.2)), V((4.0, ry0, 2.2))]
        r_hi = [V((4.0, ry1, 0.6)), V((518.0, ry1, 191.5)),
                V((518.0, ry1, 193.2)), V((4.0, ry1, 2.2))]
        prism(r_lo, r_hi, "AmberPaint")

    for cy0, cy1 in ((1260.0, 1278.0), (1682.0, 1700.0)):
        c_lo = [V((0.0, cy0, 0.0)), V((520.0, cy0, 0.0)),
                V((520.0, cy0, 208.0)), V((0.0, cy0, 20.0))]
        c_hi = [V((0.0, cy1, 0.0)), V((520.0, cy1, 0.0)),
                V((520.0, cy1, 208.0)), V((0.0, cy1, 20.0))]
        prism(c_lo, c_hi, "Stone")
    handrail_slope(18.0, 502.0, 1269.0, 24.0, 206.0, rail_h=86.0)
    handrail_slope(18.0, 502.0, 1691.0, 24.0, 206.0, rail_h=86.0)


def _build_brick_facade_and_roof(h, g):
    abox, _, _, _, _, _, _, _, _, _ = g
    tube = h.tube
    V = h.V
    prism = h.prism

    def brick_pier(y0, y1, z0=0.0, z1=472.0):
        abox(-400.0, y0, z0, -340.0, y1, z1, "Sienna")
        if z0 <= 1.0:
            abox(-406.0, y0, 0.0, -338.0, y1, 44.0, "Rainstone")
            abox(-410.0, y0, 44.0, -338.0, y1, 56.0, "Bone")
        if z1 >= 250.0 and z0 <= 120.0:
            abox(-402.8, y0 + 16.0, 72.0, -399.0, y1 - 16.0, 168.0, "Clay")
        if z1 >= 210.0 and z0 <= 170.0:
            abox(-403.5, y0, 174.0, -399.0, y1, 186.0, "Oxide")
        if z1 >= 210.0 and z0 <= 185.0:
            abox(-412.0, y0, 186.0, -338.0, y1, 204.0, "Bone")
        # Pilasters strictly on full-height ground-to-roof piers ONLY
        if z0 <= 1.0 and y1 - y0 >= 220.0 and z1 >= 440.0:
            for py in (y0 + 14.0, y1 - 46.0):
                abox(-408.0, py, 56.0, -399.0, py + 32.0, 464.0, "Clay")
        if z1 >= 460.0:
            abox(-410.0, y0, 448.0, -399.0, y1, 462.0, "Oxide")
            abox(-418.0, y0, 462.0, -336.0, y1, 484.0, "Bone")

    def framed_window(y0, y1, mullions):
        brick_pier(y0, y1, 0.0, 258.0)
        brick_pier(y0, y1, 396.0, 472.0)
        abox(-402.0, y0 + 28.0, 210.0, -399.0, y1 - 28.0, 240.0, "Clay")
        abox(-417.0, y0 - 6.0, 244.0, -332.0, y1 + 6.0, 260.0, "Bone")
        abox(-415.0, y0 - 4.0, 260.0, -399.0, y1 + 4.0, 264.5, "Ivory")
        abox(-415.0, y0 - 6.0, 394.0, -332.0, y1 + 6.0, 412.0, "Bone")
        abox(-404.0, y0 - 4.0, 412.0, -399.0, y1 + 4.0, 424.0, "Oxide")
        # Dark Keel perimeter frame + horizontal transom + mullions
        abox(-388.0, y0, 260.0, -352.0, y0 + 12.0, 394.0, "Keel")
        abox(-388.0, y1 - 12.0, 260.0, -352.0, y1, 394.0, "Keel")
        abox(-388.0, y0, 260.0, -352.0, y1, 270.0, "Keel")
        abox(-388.0, y0, 384.0, -352.0, y1, 394.0, "Keel")
        abox(-384.0, y0 + 12.0, 354.0, -356.0, y1 - 12.0, 362.0, "Keel")
        for my in mullions:
            abox(-386.0, my - 10.0, 260.0, -354.0, my + 10.0, 394.0, "Keel")
        # Clean thin recessed Glass panes (ZERO fake glowing Ice stripe!)
        edges = [y0 + 12.0] + mullions + [y1 - 12.0]
        for idx in range(len(edges) - 1):
            by0 = edges[idx] + (10.0 if idx > 0 else 0.0)
            by1 = edges[idx + 1] - (10.0 if idx < len(edges) - 2 else 0.0)
            if by1 - by0 > 20.0:
                abox(-372.0, by0, 270.0, -367.0, by1, 384.0, "Glass")

    def framed_doorway(y0, y1, awning=True):
        brick_pier(y0, y1, 420.0, 472.0)
        abox(-396.0, y0, 192.0, -344.0, y0 + 12.0, 420.0, "Keel")
        abox(-396.0, y1 - 12.0, 192.0, -344.0, y1, 420.0, "Keel")
        abox(-396.0, y0, 408.0, -344.0, y1, 420.0, "Keel")
        abox(-396.0, y0 + 12.0, 382.0, -344.0, y1 - 12.0, 392.0, "Keel")
        abox(-376.0, y0 + 12.0, 392.0, -364.0, y1 - 12.0, 408.0, "Glass")
        abox(-402.0, y0, 190.0, -340.0, y1, 192.8, "Bone")
        # Open commercial aluminum/glass double entry doors pinned back inside vestibule jambs
        for dy_side, y_leaf0, y_leaf1 in ((-1, y0 + 14.0, y0 + 22.0), (1, y1 - 22.0, y1 - 14.0)):
            # Vertical stiles + top/mid/bottom rails + push-bar
            abox(-344.0, y_leaf0, 193.0, -334.0, y_leaf1, 382.0, "Keel")
            abox(-258.0, y_leaf0, 193.0, -248.0, y_leaf1, 382.0, "Keel")
            abox(-334.0, y_leaf0, 193.0, -258.0, y_leaf1, 214.0, "Keel")
            abox(-334.0, y_leaf0, 290.0, -258.0, y_leaf1, 304.0, "Titanium")
            abox(-334.0, y_leaf0, 368.0, -258.0, y_leaf1, 382.0, "Keel")
            abox(-334.0, y_leaf0 + 2.0, 214.0, -258.0, y_leaf1 - 2.0, 368.0, "Glass")
        if awning:
            abox(-496.0, y0 - 18.0, 422.0, -398.0, y1 + 18.0, 436.0, "Keel")
            abox(-500.0, y0 - 20.0, 436.0, -398.0, y1 + 20.0, 442.0, "Titanium")
            abox(-492.0, y0 - 12.0, 442.0, -400.0, y1 + 12.0, 450.0, "Ivory")
            for ry in (y0 + 8.0, y1 - 8.0):
                tube((-480.0, ry, 438.0), (-400.0, ry, 468.0), 2.4, "Keel", 8)
                tube((-458.0, ry, 422.0), (-400.0, ry, 386.0), 2.2, "Keel", 8)

    brick_pier(-2180.0, -1750.0, 0.0, 472.0)
    framed_doorway(-1750.0, -1410.0, awning=True)
    brick_pier(-1410.0, -1220.0, 0.0, 472.0)
    framed_window(-1220.0, -560.0, [-890.0])
    brick_pier(-560.0, -300.0, 0.0, 472.0)
    framed_doorway(-300.0, 60.0, awning=True)
    brick_pier(60.0, 240.0, 0.0, 472.0)
    framed_window(240.0, 880.0, [450.0, 670.0])
    brick_pier(880.0, 1240.0, 0.0, 472.0)

    # Garage roll-up metal shutter (bottom flush at exact C++ collision Z=192.0)
    brick_pier(1240.0, 1760.0, 310.0, 472.0)
    brick_pier(1760.0, 2180.0, 0.0, 472.0)
    abox(-394.0, 1240.0, 0.0, -344.0, 1254.0, 314.0, "Keel")
    abox(-394.0, 1746.0, 0.0, -344.0, 1760.0, 314.0, "Keel")
    abox(-373.0, 1254.0, 194.0, -359.0, 1746.0, 310.0, "Titanium")
    for sz in range(202, 306, 12):
        abox(-378.0, 1254.0, sz, -372.5, 1746.0, sz + 5.5, "Keel")
    abox(-380.0, 1252.0, 192.0, -356.0, 1748.0, 200.0, "Keel")
    abox(-380.0, 1252.0, 189.0, -360.0, 1748.0, 192.5, "Soot")
    abox(-398.0, 1242.0, 304.0, -338.0, 1758.0, 324.0, "Keel")
    for by in (1222.0, 1778.0):
        tube((-432.0, by, 0.0), (-432.0, by, 92.0), 8.5, "AmberPaint", 14)
        tube((-432.0, by, 68.0), (-432.0, by, 78.0), 9.0, "Ink", 14)
        tube((-432.0, by, 92.0), (-432.0, by, 98.0), 8.2, "Keel", 14)

    # Roof slab (Z[452..472]) + bright Ivory acoustic drop ceiling + snow roof + HVAC/skylights
    abox(-360.0, -2180.0, 452.0, 2980.0, 2180.0, 472.0, "Rainstone")
    abox(-340.0, -2160.0, 450.2, 2960.0, 2160.0, 452.8, "Ivory")
    abox(-340.0, -2160.0, 472.0, 2960.0, 2160.0, 480.0, "Ivory")
    abox(-400.0, -2180.0, 484.0, -346.0, 2180.0, 508.0, "Sienna")
    abox(-410.0, -2188.0, 508.0, -336.0, 2188.0, 522.0, "Bone")
    abox(-404.0, -2182.0, 522.0, -342.0, 2182.0, 529.0, "Ivory")
    for hx, hy, hw, hd, hh in (
        (320.0, -480.0, 340.0, 240.0, 118.0),
        (1180.0, 880.0, 420.0, 280.0, 132.0),
        (1920.0, -1120.0, 320.0, 220.0, 106.0),
        (460.0, -1480.0, 280.0, 200.0, 96.0),
        (1420.0, 1680.0, 260.0, 190.0, 92.0),
    ):
        abox(hx - hw * 0.5, hy - hd * 0.5, 480.0, hx + hw * 0.5, hy + hd * 0.5, 480.0 + hh, "Titanium")
        abox(hx - hw * 0.5 - 6.0, hy - hd * 0.5 - 6.0, 480.0 + hh, hx + hw * 0.5 + 6.0, hy + hd * 0.5 + 6.0, 480.0 + hh + 10.0, "Keel")
        abox(hx - hw * 0.42, hy - hd * 0.42, 480.0 + hh + 10.0, hx + hw * 0.42, hy + hd * 0.42, 480.0 + hh + 18.0, "Ivory")
        for lv in range(-2, 3):
            abox(hx - hw * 0.5 - 3.0, hy + lv * 32.0 - 10.0, 502.0, hx - hw * 0.5, hy + lv * 32.0 + 10.0, 480.0 + hh - 20.0, "Ink")
    for vx, vy, vh in ((880.0, -1380.0, 86.0), (960.0, -1380.0, 68.0), (2060.0, 480.0, 94.0)):
        tube((vx, vy, 478.0), (vx, vy, 478.0 + vh), 18.0, "Titanium", 12)
        tube((vx, vy, 478.0 + vh), (vx, vy, 478.0 + vh + 12.0), 26.0, "Keel", 12, 16.0)
    abox(490.0, -520.0, 496.0, 960.0, -440.0, 540.0, "Titanium")
    abox(960.0, -520.0, 478.0, 1040.0, -440.0, 540.0, "Keel")
    abox(-338.0, -2140.0, 480.0, -270.0, 2140.0, 490.0, "Ivory")
    for sx, sy, sw, sd in ((340.0, 520.0, 280.0, 360.0), (1460.0, -20.0, 340.0, 300.0)):
        abox(sx - sw * 0.5, sy - sd * 0.5, 478.0, sx + sw * 0.5, sy + sd * 0.5, 514.0, "Bone")
        abox(sx - sw * 0.46, sy - sd * 0.46, 514.0, sx + sw * 0.46, sy + sd * 0.46, 522.0, "Keel")
        ridge_z = 556.0
        prism(
            [V((sx - sw * 0.44, sy - sd * 0.44, 522.0)), V((sx + sw * 0.44, sy - sd * 0.44, 522.0)),
             V((sx + sw * 0.44, sy + sd * 0.44, 522.0)), V((sx - sw * 0.44, sy + sd * 0.44, 522.0))],
            [V((sx - sw * 0.14, sy - sd * 0.14, ridge_z)), V((sx + sw * 0.14, sy - sd * 0.14, ridge_z)),
             V((sx + sw * 0.14, sy + sd * 0.14, ridge_z)), V((sx - sw * 0.14, sy + sd * 0.14, ridge_z))],
            "Glass",
        )
    abox(180.0, 1520.0, 478.0, 460.0, 1780.0, 610.0, "Rainstone")
    abox(172.0, 1512.0, 610.0, 468.0, 1788.0, 624.0, "Bone")
    abox(178.0, 1518.0, 624.0, 462.0, 1782.0, 632.0, "Ivory")
    abox(174.0, 1600.0, 480.0, 180.0, 1690.0, 594.0, "Keel")


def _build_swat_apc(h, g):
    """Muscular BearCat-proportioned SWAT APC in X[-1780..-1080], Y[-560..-260], Z[0..186]."""
    V = h.V
    prism = h.prism
    tube = h.tube
    beam = h.beam
    abox, _, wheel_y, _, _, _, _, _, _, _ = g

    cy = -410.0
    r_tire = 43.0        # Beefy 86 cm OD tires resting DEAD FLUSH at Z=0.0!
    ax_rear = -1626.0    # Muscular 386 cm wheelbase (4.49x tire diameter — authentic BearCat!)
    ax_front = -1240.0

    # ------------------------------------------------------------------
    # Solid heavy-duty undercarriage, belly armor, frame rails, axles, diffs & suspension
    # ------------------------------------------------------------------
    abox(-1730.0, cy - 86.0, 34.0, -1120.0, cy + 86.0, 54.0, "Ink")     # Solid armored belly pan
    for ry in (cy - 68.0, cy + 68.0):
        abox(-1748.0, ry - 11.0, 32.0, -1106.0, ry + 11.0, 56.0, "Keel")  # Heavy ladder rails
    # Transfer case housing + exhaust pipe visible from low side profile
    abox(-1490.0, cy - 42.0, 28.0, -1380.0, cy + 42.0, 42.0, "Keel")
    tube((-1410.0, cy - 58.0, 34.0), (-1756.0, cy - 58.0, 34.0), 4.2, "Titanium", 8)
    for ax in (ax_rear, ax_front):
        tube((ax, -552.0, r_tire), (ax, -268.0, r_tire), 10.5, "Ink", 14)       # Solid axle tube
        tube((ax - 15.0, cy, r_tire), (ax + 15.0, cy, r_tire), 18.0, "Keel", 14) # Differential pumpkin
        # Suspension coil struts connecting axle up into wheel arches
        for sy_s in (-1, 1):
            sy_pos = cy + sy_s * 106.0
            tube((ax, sy_pos, r_tire + 6.0), (ax, sy_pos - sy_s * 10.0, 88.0), 6.2, "Keel", 10)
    # Front armored skid plate angled smoothly from nose bumper to axle
    prism(
        [V((-1235.0, -496.0, 34.0)), V((-1094.0, -482.0, 52.0)),
         V((-1094.0, -338.0, 52.0)), V((-1235.0, -324.0, 34.0))],
        [V((-1235.0, -496.0, 44.0)), V((-1094.0, -482.0, 62.0)),
         V((-1094.0, -338.0, 62.0)), V((-1235.0, -324.0, 44.0))],
        "Keel",
    )

    # ------------------------------------------------------------------
    # Lower core body & side skirts neatly notched around R=43 wheel arches
    # ------------------------------------------------------------------
    abox(-1774.0, -504.0, 48.0, -1108.0, -316.0, 108.0, "Titanium")
    for sy_sign in (-1, 1):
        yo0 = -554.0 if sy_sign < 0 else -316.0
        yo1 = -504.0 if sy_sign < 0 else -266.0
        abox(-1776.0, yo0, 48.0, ax_rear - 54.0, yo1, 108.0, "Titanium")
        abox(ax_rear + 54.0, yo0, 48.0, ax_front - 54.0, yo1, 108.0, "Titanium")
        # Beveled front fender skirt sloping forward toward chamfered nose
        abox(ax_front + 54.0, yo0, 54.0, -1118.0, yo1, 108.0, "Titanium")

        for ax in (ax_rear, ax_front):
            # Dark wheel-well inner liner
            abox(ax - 52.0, -512.0 if sy_sign < 0 else -316.0, 58.0,
                 ax + 52.0, -502.0 if sy_sign < 0 else -306.0, 102.0, "Ink")
            y_in = -504.0 if sy_sign < 0 else -316.0
            y_out = -564.0 if sy_sign < 0 else -256.0
            # 3 strictly convex flare quads (zero bridged opening!)
            prism(
                [V((ax - 70.0, y_in, 50.0)), V((ax - 56.0, y_in, 50.0)),
                 V((ax - 46.0, y_in, 96.0)), V((ax - 54.0, y_in, 108.0))],
                [V((ax - 70.0, y_out, 52.0)), V((ax - 56.0, y_out, 52.0)),
                 V((ax - 46.0, y_out, 96.0)), V((ax - 54.0, y_out, 108.0))],
                "Titanium",
            )
            prism(
                [V((ax - 54.0, y_in, 96.0)), V((ax + 54.0, y_in, 96.0)),
                 V((ax + 54.0, y_in, 108.0)), V((ax - 54.0, y_in, 108.0))],
                [V((ax - 48.0, y_out, 96.0)), V((ax + 48.0, y_out, 96.0)),
                 V((ax + 54.0, y_out, 108.0)), V((ax - 54.0, y_out, 108.0))],
                "Titanium",
            )
            prism(
                [V((ax + 56.0, y_in, 50.0)), V((ax + 70.0, y_in, 50.0)),
                 V((ax + 54.0, y_in, 108.0)), V((ax + 46.0, y_in, 96.0))],
                [V((ax + 56.0, y_out, 52.0)), V((ax + 70.0, y_out, 52.0)),
                 V((ax + 54.0, y_out, 108.0)), V((ax + 46.0, y_out, 96.0))],
                "Titanium",
            )

    # ------------------------------------------------------------------
    # Taller muscular BearCat tumblehome cabin (Z[108..166])
    # ------------------------------------------------------------------
    cab_front_x = -1262.0
    cab_rear_x = -1776.0
    prism(
        [V((cab_rear_x, -554.0, 108.0)), V((cab_front_x + 22.0, -554.0, 108.0)),
         V((cab_front_x + 22.0, -266.0, 108.0)), V((cab_rear_x, -266.0, 108.0))],
        [V((cab_rear_x + 14.0, -526.0, 166.0)), V((cab_front_x - 16.0, -526.0, 166.0)),
         V((cab_front_x - 16.0, -294.0, 166.0)), V((cab_rear_x + 14.0, -294.0, 166.0))],
        "Titanium",
    )
    # Chamfered upper roof plate cap
    prism(
        [V((cab_rear_x + 16.0, -524.0, 166.0)), V((cab_front_x - 18.0, -524.0, 166.0)),
         V((cab_front_x - 18.0, -296.0, 166.0)), V((cab_rear_x + 16.0, -296.0, 166.0))],
        [V((cab_rear_x + 28.0, -512.0, 172.0)), V((cab_front_x - 30.0, -512.0, 172.0)),
         V((cab_front_x - 30.0, -308.0, 172.0)), V((cab_rear_x + 28.0, -308.0, 172.0))],
        "Keel",
    )

    # ------------------------------------------------------------------
    # Heavily beveled BearCat front glacis hood & chamfered fender cheeks
    # ------------------------------------------------------------------
    prism(
        [V((-1242.0, -554.0, 108.0)), V((-1118.0, -554.0, 106.0)),
         V((-1092.0, -522.0, 102.0)), V((-1092.0, -298.0, 102.0)),
         V((-1118.0, -266.0, 106.0)), V((-1242.0, -266.0, 108.0))],
        [V((-1246.0, -524.0, 124.0)), V((-1124.0, -514.0, 112.0)),
         V((-1102.0, -496.0, 108.0)), V((-1102.0, -324.0, 108.0)),
         V((-1124.0, -306.0, 112.0)), V((-1246.0, -296.0, 124.0))],
        "Titanium",
    )
    # Chamfered armored nose fascia
    prism(
        [V((-1186.0, -554.0, 54.0)), V((-1118.0, -554.0, 56.0)),
         V((-1088.0, -522.0, 58.0)), V((-1088.0, -298.0, 58.0)),
         V((-1118.0, -266.0, 56.0)), V((-1186.0, -266.0, 54.0))],
        [V((-1186.0, -554.0, 108.0)), V((-1118.0, -554.0, 106.0)),
         V((-1092.0, -522.0, 102.0)), V((-1092.0, -298.0, 102.0)),
         V((-1118.0, -266.0, 106.0)), V((-1186.0, -266.0, 108.0))],
        "Titanium",
    )
    # Recessed grille + Titanium louvers
    abox(-1090.0, -472.0, 68.0, -1084.0, -348.0, 98.0, "Ink")
    for gz in (71.0, 77.0, 83.0, 89.0, 94.0):
        abox(-1085.0, -466.0, gz, -1081.0, -354.0, gz + 2.4, "Titanium")
    # Heavy welded bullbar bumper + recessed D-ring tow shackles (NO stubby cylinders!)
    abox(-1098.0, -544.0, 50.0, -1072.0, -276.0, 66.0, "Keel")
    abox(-1074.0, -536.0, 52.0, -1066.0, -284.0, 64.0, "Titanium")
    for py in (-474.0, -346.0):
        abox(-1076.0, py - 5.5, 62.0, -1064.0, py + 5.5, 104.0, "Keel")
        abox(-1065.0, py - 4.5, 66.0, -1060.0, py + 4.5, 100.0, "Soot")
        # Proper welded shackle mounting bracket + U-loop D-ring
        sy_sh = py + (38.0 if py > cy else -38.0)
        abox(-1069.0, sy_sh - 7.0, 53.0, -1061.0, sy_sh + 7.0, 63.0, "Keel")
        abox(-1062.0, sy_sh - 5.5, 54.0, -1054.0, sy_sh - 2.5, 62.0, "Vermilion")
        abox(-1062.0, sy_sh + 2.5, 54.0, -1054.0, sy_sh + 5.5, 62.0, "Vermilion")
        abox(-1055.0, sy_sh - 5.5, 54.0, -1052.0, sy_sh + 5.5, 62.0, "Vermilion")
    tube((-1070.0, -478.0, 102.0), (-1070.0, -342.0, 102.0), 3.6, "Keel", 10)
    tube((-1070.0, -478.0, 82.0), (-1070.0, -342.0, 82.0), 3.0, "Titanium", 8)

    # Multi-bezel headlights (twin projector bowls inside dark bezel + flush amber turn strip)
    for hy in (-506.0, -314.0):
        abox(-1092.0, hy - 18.0, 72.0, -1085.0, hy + 18.0, 92.0, "Ink")
        for off_y in (-7.5, 7.5):
            tube((-1086.0, hy + off_y, 82.0), (-1083.0, hy + off_y, 82.0), 5.6, "Halo", 12)
        my_off = -20.5 if hy < cy else 20.5
        abox(-1090.0, hy + my_off - 3.0, 74.0, -1086.0, hy + my_off + 3.0, 90.0, "AmberPaint")

    # ------------------------------------------------------------------
    # Recessed split armored windshield + articulated wipers + clean outboard mirrors
    # ------------------------------------------------------------------
    def slope_panel_x(x_bot, x_top, z_bot, z_top, y0, y1, thick, m):
        dx = x_top - x_bot
        dz = z_top - z_bot
        ln = sqrt(dx * dx + dz * dz)
        nx, nz = dz / ln * thick, -dx / ln * thick
        prism(
            [V((x_bot, y0, z_bot)), V((x_bot + nx, y0, z_bot + nz)),
             V((x_top + nx, y0, z_top + nz)), V((x_top, y0, z_top))],
            [V((x_bot, y1, z_bot)), V((x_bot + nx, y1, z_bot + nz)),
             V((x_top + nx, y1, z_top + nz)), V((x_top, y1, z_top))],
            m,
        )

    slope_panel_x(-1246.0, -1278.0, 122.0, 160.0, -512.0, -418.0, 4.0, "Glass")
    slope_panel_x(-1246.0, -1278.0, 122.0, 160.0, -402.0, -308.0, 4.0, "Glass")
    slope_panel_x(-1242.0, -1280.0, 118.0, 166.0, -532.0, -512.0, 8.0, "Titanium")
    slope_panel_x(-1242.0, -1280.0, 118.0, 166.0, -308.0, -288.0, 8.0, "Titanium")
    slope_panel_x(-1242.0, -1280.0, 118.0, 166.0, -418.0, -402.0, 8.0, "Keel")
    abox(-1286.0, -526.0, 162.0, -1264.0, -294.0, 169.0, "Keel")
    # Articulated wipers (pivot hub + hinged arm + blade resting on glass)
    for wy in (-492.0, -384.0):
        tube((-1242.0, wy, 122.0), (-1238.0, wy, 122.0), 2.8, "Keel", 8)
        beam((-1241.0, wy, 123.0), (-1255.0, wy + 28.0, 136.0), 1.8, 1.8, "Keel")
        beam((-1251.0, wy + 18.0, 131.0), (-1262.0, wy + 52.0, 147.0), 2.0, 2.2, "Ink")

    # ------------------------------------------------------------------
    # Side armored doors, taller vision slits, recessed seams, step bars & outboard mirrors
    # ------------------------------------------------------------------
    for sy_sign in (-1, 1):
        def face_y(z):
            t = (z - 108.0) / (166.0 - 108.0)
            y_abs = 144.0 - t * 28.0
            return cy + sy_sign * y_abs

        z_s0, z_s1 = 111.0, 120.0
        y_s0, y_s1 = face_y(z_s0), face_y(z_s1)
        prism(
            [V((-1756.0, y_s0, z_s0)), V((-1270.0, y_s0, z_s0)),
             V((-1270.0, y_s0 + sy_sign * 1.4, z_s0)), V((-1756.0, y_s0 + sy_sign * 1.4, z_s0))],
            [V((-1756.0, y_s1, z_s1)), V((-1270.0, y_s1, z_s1)),
             V((-1270.0, y_s1 + sy_sign * 1.4, z_s1)), V((-1756.0, y_s1 + sy_sign * 1.4, z_s1))],
            "Bone",
        )
        # 3 taller armored vision slit windows per side
        for vx0, vx1 in ((-1692.0, -1610.0), (-1532.0, -1446.0), (-1394.0, -1308.0)):
            z0, z1 = 128.0, 150.0
            y0, y1 = face_y(z0), face_y(z1)
            prism(
                [V((vx0 - 5.0, y0 - sy_sign * 1.0, z0 - 4.0)), V((vx1 + 5.0, y0 - sy_sign * 1.0, z0 - 4.0)),
                 V((vx1 + 5.0, y0 + sy_sign * 3.0, z0 - 4.0)), V((vx0 - 5.0, y0 + sy_sign * 3.0, z0 - 4.0))],
                [V((vx0 - 5.0, y1 - sy_sign * 1.0, z1 + 4.0)), V((vx1 + 5.0, y1 - sy_sign * 1.0, z1 + 4.0)),
                 V((vx1 + 5.0, y1 + sy_sign * 3.0, z1 + 4.0)), V((vx0 - 5.0, y1 + sy_sign * 3.0, z1 + 4.0))],
                "Keel",
            )
            prism(
                [V((vx0, y0 + sy_sign * 1.8, z0)), V((vx1, y0 + sy_sign * 1.8, z0)),
                 V((vx1, y0 + sy_sign * 3.6, z0)), V((vx0, y0 + sy_sign * 3.6, z0))],
                [V((vx0, y1 + sy_sign * 1.8, z1)), V((vx1, y1 + sy_sign * 1.8, z1)),
                 V((vx1, y1 + sy_sign * 3.6, z1)), V((vx0, y1 + sy_sign * 3.6, z1))],
                "Glass",
            )
        y_rock = cy + sy_sign * 144.5
        abox(ax_rear + 54.0, min(y_rock, y_rock + sy_sign * 3.2), 48.0,
             ax_front - 54.0, max(y_rock, y_rock + sy_sign * 3.2), 57.0, "Keel")
        for dx_seam in (-1554.0, -1412.0, -1298.0):
            abox(dx_seam - 1.4, min(y_rock, y_rock + sy_sign * 2.4), 56.0,
                 dx_seam + 1.4, max(y_rock, y_rock + sy_sign * 2.4), 109.0, "Ink")
        hy = cy + sy_sign * 149.0
        abox(-1398.0, min(hy, hy + sy_sign * 3.4), 102.0, -1380.0, max(hy, hy + sy_sign * 3.4), 106.0, "Titanium")
        gy_rail = cy + sy_sign * 147.0
        tube((-1562.0, gy_rail, 70.0), (-1562.0, gy_rail, 102.0), 1.8, "Titanium", 6)
        tube((-1418.0, gy_rail, 70.0), (-1418.0, gy_rail, 102.0), 1.8, "Titanium", 6)
        step_y = cy + sy_sign * 158.0
        tube((ax_rear + 64.0, step_y, 33.0), (ax_front - 64.0, step_y, 33.0), 4.0, "Keel", 10)
        for sx in (ax_rear + 88.0, ax_front - 88.0):
            tube((sx, cy + sy_sign * 128.0, 42.0), (sx, step_y, 33.0), 2.8, "Keel", 8)
        # Beveled wing mirror mounted strictly OUTBOARD of cab A-pillar (never overlapping glass!)
        my_in = cy + sy_sign * 136.0
        my_out = cy + sy_sign * 172.0
        tube((-1262.0, my_in, 134.0), (-1256.0, my_out, 136.0), 1.8, "Keel", 8)
        tube((-1262.0, my_in, 118.0), (-1256.0, my_out, 120.0), 1.8, "Keel", 8)
        prism(
            [V((-1262.0, my_out, 114.0)), V((-1252.0, my_out, 114.0)),
             V((-1252.0, my_out + sy_sign * 6.0, 114.0)), V((-1262.0, my_out + sy_sign * 6.0, 114.0))],
            [V((-1262.0, my_out - sy_sign * 1.5, 140.0)), V((-1253.0, my_out - sy_sign * 1.5, 140.0)),
             V((-1253.0, my_out + sy_sign * 4.5, 140.0)), V((-1262.0, my_out + sy_sign * 4.5, 140.0))],
            "Keel",
        )

    # Rear double troop doors, hinges, vision slits, taillights & rear step bumper
    abox(-1790.0, -546.0, 46.0, -1774.0, -274.0, 62.0, "Keel")
    abox(-1796.0, -502.0, 48.0, -1788.0, -318.0, 60.0, "Titanium")
    abox(-1778.0, cy - 2.2, 64.0, -1774.0, cy + 2.2, 158.0, "Ink")
    for hy in (-512.0, -308.0):
        for hz in (82.0, 136.0):
            abox(-1781.0, hy - 8.0, hz - 4.0, -1775.0, hy + 8.0, hz + 4.0, "Titanium")
    for wy0, wy1 in ((-476.0, -424.0), (-396.0, -344.0)):
        abox(-1780.0, wy0 - 5.0, 126.0, -1774.0, wy1 + 5.0, 150.0, "Keel")
        abox(-1781.0, wy0, 130.0, -1778.5, wy1, 146.0, "Glass")
    for ly in (-510.0, -310.0):
        abox(-1780.0, ly - 16.0, 74.0, -1775.0, ly + 16.0, 88.0, "Ink")
        abox(-1781.5, ly - 13.0, 76.0, -1779.0, ly + 13.0, 86.0, "Vermilion")
    tube((-1748.0, -328.0, 166.0), (-1748.0, -328.0, 224.0), 1.6, "Keel", 6, 0.8)

    # ------------------------------------------------------------------
    # Circular bolted roof turret hatch collar (X=-1540, Y=-410)
    # ------------------------------------------------------------------
    tube((-1540.0, cy, 168.0), (-1540.0, cy, 175.0), 64.0, "Keel", 24)
    tube((-1540.0, cy, 175.0), (-1540.0, cy, 186.0), 56.0, "Titanium", 24, 52.0)
    tube((-1540.0, cy, 186.0), (-1540.0, cy, 190.0), 49.0, "Keel", 24, 46.0)
    for bi in range(12):
        a = tau * bi / 12
        bx = -1540.0 + 59.5 * cos(a)
        by = cy + 59.5 * sin(a)
        tube((bx, by, 174.5), (bx, by, 178.0), 2.1, "Titanium", 6)
    abox(-1586.0, cy - 2.5, 189.0, -1494.0, cy + 2.5, 192.5, "Ink")
    tube((-1556.0, cy - 24.0, 192.5), (-1524.0, cy - 24.0, 192.5), 1.8, "Titanium", 6)

    # ------------------------------------------------------------------
    # SINGLE continuous low-profile aerodynamic strobe lightbar
    # (integrated flush red/blue wrap-around lenses + flush corner takedowns!)
    # ------------------------------------------------------------------
    for sy in (-474.0, -346.0):
        abox(-1348.0, sy - 8.0, 169.0, -1324.0, sy + 8.0, 174.0, "Titanium")
    # Tapered anodized aluminum base & sleek roof shroud spanning Y[-504..-316]
    abox(-1352.0, -500.0, 173.0, -1320.0, -320.0, 176.0, "Keel")
    abox(-1349.0, -496.0, 184.0, -1323.0, -324.0, 187.0, "Titanium")
    # Center divider pod
    abox(-1351.0, -418.0, 175.5, -1321.0, -402.0, 184.5, "Keel")
    # Wrap-around Vermilion (port) & Cobalt (starboard) lenses VISIBLE from front-3/4 AND side!
    abox(-1351.0, -498.0, 176.0, -1321.0, -418.0, 184.0, "Vermilion")
    abox(-1352.4, -494.0, 178.0, -1350.6, -422.0, 182.0, "Rose")
    abox(-1321.4, -494.0, 178.0, -1319.6, -422.0, 182.0, "Rose")
    abox(-1351.0, -402.0, 176.0, -1321.0, -322.0, 184.0, "Cobalt")
    abox(-1352.4, -398.0, 178.0, -1350.6, -326.0, 182.0, "Ice")
    abox(-1321.4, -398.0, 178.0, -1319.6, -326.0, 182.0, "Ice")
    # Flush integrated takedown bezel lenses on outer wrap edges (side-view crisp red/blue!)
    abox(-1348.0, -502.5, 177.0, -1324.0, -497.5, 183.0, "Rose")
    abox(-1348.0, -322.5, 177.0, -1324.0, -317.5, 183.0, "Ice")
    # Flush slim front brow takedown lamps tucked inside lightbar front face
    for ty in (-460.0, -360.0):
        abox(-1320.2, ty - 10.0, 178.5, -1318.8, ty + 10.0, 181.5, "Halo")

    # ------------------------------------------------------------------
    # 4 Full Sculpted Cylindrical R=43 Off-Road Tires Resting Flush at Z=0.0
    # ------------------------------------------------------------------
    for ax in (ax_rear, ax_front):
        wheel_y(ax, -560.0, r_tire, r_tire, 40.0, n=28, side_sign=-1)
        wheel_y(ax, -260.0, r_tire, r_tire, 40.0, n=28, side_sign=1)


def _build_courtyard_props(g):
    abox, _, _, _, _, _, winter_shrub, crate_detailed, _, _ = g
    crate_detailed(-1680.0, 740.0, 0.0, -1460.0, 960.0, 118.0, snow_cap=True)
    crate_detailed(-1260.0, -1180.0, 0.0, -1080.0, -980.0, 112.0, snow_cap=True)

    # Courtyard Stone Planter Box + organic branching winter evergreen shrubs
    abox(-1060.0, 240.0, 0.0, -920.0, 520.0, 82.0, "Stone")
    abox(-1064.0, 236.0, 0.0, -916.0, 524.0, 22.0, "Rainstone")
    abox(-1066.0, 234.0, 82.0, -914.0, 258.0, 96.0, "Bone")
    abox(-1066.0, 502.0, 82.0, -914.0, 526.0, 96.0, "Bone")
    abox(-1066.0, 258.0, 82.0, -1042.0, 502.0, 96.0, "Bone")
    abox(-938.0, 258.0, 82.0, -914.0, 502.0, 96.0, "Bone")
    abox(-1042.0, 258.0, 72.0, -938.0, 502.0, 88.0, "Ivory")
    winter_shrub(-990.0, 326.0, 86.0, height=132.0, radius=48.0)
    winter_shrub(-990.0, 444.0, 86.0, height=104.0, radius=40.0)


def _build_interior_2f(h, g):
    abox, frame_rect_xy, _, _, _, _, winter_shrub, _, office_desk, office_chair = g
    tube = h.tube
    beam = h.beam

    # Elevated 2nd-floor slab (flush Z=192.0)
    abox(520.0, -2180.0, 172.0, 2980.0, 2180.0, 190.0, "Rainstone")
    abox(520.0, -2180.0, 190.0, 2980.0, 2180.0, 192.0, "Slate")
    abox(-360.0, -2180.0, 172.0, 520.0, 1120.0, 190.0, "Rainstone")
    abox(-360.0, -2180.0, 190.0, 520.0, 1120.0, 192.0, "Slate")

    # Interior drywall perimeter liners along North/East/South walls
    abox(2970.0, -2170.0, 192.0, 2980.0, 2170.0, 452.0, "Ivory")
    abox(2966.0, -2170.0, 192.0, 2970.0, 2170.0, 206.0, "Bone")
    abox(-340.0, -2180.0, 192.0, 2970.0, -2170.0, 452.0, "Ivory")
    abox(-340.0, -2170.0, 192.0, 2970.0, -2166.0, 206.0, "Bone")
    abox(-340.0, 2170.0, 192.0, 2970.0, 2180.0, 452.0, "Ivory")
    abox(-340.0, 2166.0, 192.0, 2970.0, 2170.0, 206.0, "Bone")

    # Realistic 120 cm corporate acoustic drop-ceiling T-bar grid + full grid of Halo troffers
    for gx in range(-220, 2960, 120):
        abox(gx - 1.8, -2160.0, 449.2, gx + 1.8, 2160.0, 450.5, "Titanium")
    for gy in range(-2040, 2160, 120):
        abox(-340.0, gy - 1.8, 449.2, 2960.0, gy + 1.8, 450.5, "Titanium")
    troffer_coords = [
        (-80.0, 560.0), (260.0, 560.0), (620.0, 560.0),
        (-80.0, -120.0), (340.0, -120.0), (740.0, -120.0),
        (-80.0, -880.0), (340.0, -880.0),
        (120.0, -1580.0), (540.0, -1580.0), (1020.0, -1580.0),
        (1380.0, -20.0), (1880.0, -1520.0), (1920.0, 1340.0),
        (1080.0, 1540.0), (2540.0, 180.0), (2420.0, -680.0),
    ]
    for lx, ly in troffer_coords:
        abox(lx - 58.0, ly - 28.0, 446.8, lx + 58.0, ly + 28.0, 450.5, "Titanium")
        abox(lx - 53.0, ly - 23.0, 445.0, lx + 53.0, ly + 23.0, 447.0, "Halo")

    def drywall(x0, y0, x1, y1, amber_stripe=False):
        abox(x0, y0, 192.0, x1, y1, 450.5, "Ivory")
        if x1 - x0 >= y1 - y0:
            abox(x0, y0 - 2.0, 192.0, x1, y1 + 2.0, 204.0, "Bone")
            abox(x0, y0 - 1.5, 440.5, x1, y1 + 1.5, 450.5, "Bone")
            if amber_stripe:
                abox(x0, y0 - 3.5, 292.0, x1, y1 + 3.5, 310.0, "AmberPaint")
        else:
            abox(x0 - 2.0, y0, 192.0, x1 + 2.0, y1, 204.0, "Bone")
            abox(x0 - 1.5, y0, 440.5, x1 + 1.5, y1, 450.5, "Bone")
            if amber_stripe:
                abox(x0 - 3.5, y0, 292.0, x1 + 3.5, y1, 310.0, "AmberPaint")

    def wall_art(x0, y0, z0, x1, y1, z1):
        """Framed minimalist corporate landscape/cityscape color-block artwork."""
        abox(x0, y0, z0, x1, y1, z1, "Keel")
        if y1 - y0 < x1 - x0:
            fy = (y0 + y1) * 0.5
            s = 1.0 if y0 > -1500 else -1.0
            ym = y1 if s > 0 else y0
            abox(x0 + 6.0, ym - 0.5, z0 + 6.0, x1 - 6.0, ym + 1.5, z1 - 6.0, "Ice")
            abox(x0 + 6.0, ym + 1.0, z0 + 6.0, x1 - 6.0, ym + 2.2, z0 + (z1 - z0) * 0.42, "Cobalt")
            abox(x0 + 18.0, ym + 1.2, z0 + (z1 - z0) * 0.40, x0 + (x1 - x0) * 0.45, ym + 2.4, z0 + (z1 - z0) * 0.72, "Ivory")
            abox(x0 + (x1 - x0) * 0.62, ym + 1.2, z0 + (z1 - z0) * 0.55, x0 + (x1 - x0) * 0.78, ym + 2.4, z0 + (z1 - z0) * 0.78, "AmberPaint")

    def wall_clock(cx, y_face, cz):
        tube((cx, y_face + 3.0, cz), (cx, y_face - 2.0, cz), 20.0, "Keel", 20)
        tube((cx, y_face - 1.5, cz), (cx, y_face - 3.6, cz), 17.0, "Ivory", 20)
        beam((cx, y_face - 4.2, cz), (cx, y_face - 4.2, cz + 11.0), 1.8, 1.8, "Ink")
        beam((cx, y_face - 4.2, cz), (cx + 8.0, y_face - 4.2, cz - 4.0), 1.8, 1.8, "Ink")

    # Long Hall yellow-striped Drywall + art + corkboard + clock
    drywall(60.0, -1240.0, 1020.0, -1204.0, amber_stripe=True)
    drywall(1020.0, -1240.0, 1460.0, -1204.0, amber_stripe=True)
    wall_art(240.0, -1204.0, 326.0, 440.0, -1198.0, 408.0)
    wall_art(660.0, -1204.0, 326.0, 840.0, -1198.0, 404.0)
    # Long Hall south face corkboard + clock (facing into Long Hall!)
    abox(460.0, -1246.0, 322.0, 680.0, -1240.0, 402.0, "Packing")
    abox(468.0, -1248.0, 330.0, 672.0, -1244.0, 394.0, "Flax")
    abox(486.0, -1249.5, 360.0, 526.0, -1246.5, 386.0, "Ivory")
    abox(542.0, -1249.5, 342.0, 592.0, -1246.5, 378.0, "AmberPaint")
    abox(612.0, -1249.5, 354.0, 650.0, -1246.5, 384.0, "Ivory")
    wall_clock(840.0, -1248.0, 368.0)

    # Paper / Storage Room
    drywall(540.0, 1060.0, 1140.0, 1096.0)
    drywall(1380.0, 1060.0, 1416.0, 1780.0)
    abox(1378.0, 1720.0, 192.0, 1418.0, 1780.0, 420.0, "Tangerine")
    abox(1378.0, 1720.0, 420.0, 1418.0, 2040.0, 434.0, "Tangerine")
    abox(1378.0, 2028.0, 192.0, 1418.0, 2044.0, 420.0, "Tangerine")

    # Conference Room + framed whiteboard + Tangerine door frame
    drywall(960.0, -540.0, 1580.0, -504.0)
    drywall(960.0, 444.0, 1580.0, 480.0)
    drywall(960.0, -504.0, 996.0, -140.0)
    drywall(960.0, 140.0, 996.0, 444.0)
    abox(958.0, -140.0, 192.0, 998.0, -96.0, 420.0, "Tangerine")
    abox(958.0, -140.0, 420.0, 998.0, 140.0, 434.0, "Tangerine")
    abox(958.0, 126.0, 192.0, 998.0, 144.0, 420.0, "Tangerine")
    # Whiteboard on Conference Room north wall facing table
    abox(1120.0, 438.0, 290.0, 1440.0, 444.0, 412.0, "Titanium")
    abox(1128.0, 435.5, 298.0, 1432.0, 439.5, 404.0, "Ivory")

    # Projector Room
    drywall(1460.0, -2180.0, 1496.0, -1580.0)
    drywall(1460.0, -1000.0, 2060.0, -964.0)
    drywall(2340.0, -1920.0, 2376.0, -964.0)
    abox(2334.0, -1660.0, 268.0, 2340.0, -1380.0, 412.0, "Keel")
    abox(2331.0, -1650.0, 278.0, 2335.0, -1390.0, 402.0, "Ceramica")

    # Kitchen / Back Office
    drywall(1960.0, 620.0, 1996.0, 980.0)
    drywall(1960.0, -320.0, 1996.0, 260.0, amber_stripe=True)

    # Lounge sofas + coffee table + potted plant + water cooler
    def lounge_sofa(x0, y0, z0, x1, y1, z1, back_north=True):
        for fx in (x0 + 10.0, x1 - 18.0):
            for fy in (y0 + 8.0, y1 - 16.0):
                abox(fx, fy, z0, fx + 8.0, fy + 8.0, z0 + 10.0, "Keel")
        abox(x0, y0, z0 + 10.0, x1, y1, z0 + 38.0, "Cobalt")
        abox(x0, y0, z0 + 38.0, x0 + 24.0, y1, z1 - 14.0, "Cobalt")
        abox(x1 - 24.0, y0, z0 + 38.0, x1, y1, z1 - 14.0, "Cobalt")
        if back_north:
            abox(x0 + 22.0, y1 - 26.0, z0 + 38.0, x1 - 22.0, y1, z1, "Cobalt")
        else:
            abox(x0 + 22.0, y0, z0 + 38.0, x1 - 22.0, y0 + 26.0, z1, "Cobalt")
        cx = (x0 + x1) * 0.5
        abox(cx - 1.5, y0 + 4.0, z0 + 37.5, cx + 1.5, y1 - 4.0, z0 + 39.2, "Ink")

    lounge_sofa(180.0, 480.0, 192.0, 420.0, 590.0, 268.0, back_north=False)
    lounge_sofa(180.0, 740.0, 192.0, 420.0, 850.0, 268.0, back_north=True)
    # Sleek low coffee table tucked between the two lounge sofas
    for lx in (232.0, 368.0):
        for ly in (632.0, 698.0):
            tube((lx, ly, 192.0), (lx, ly, 224.0), 2.5, "Keel", 8)
    abox(222.0, 622.0, 224.0, 378.0, 708.0, 230.0, "Packing")
    abox(254.0, 646.0, 230.0, 294.0, 682.0, 232.5, "Ivory")
    # Potted indoor ficus in sleek ceramic lobby planter (NOT brick Clay!)
    tube((88.0, 960.0, 192.0), (88.0, 960.0, 234.0), 18.0, "Ceramica", 14, 22.0)
    winter_shrub(88.0, 960.0, 232.0, height=96.0, radius=34.0)
    # Water cooler tucked flush against Paper Room south wall
    abox(492.0, 1020.0, 192.0, 530.0, 1058.0, 294.0, "Ivory")
    abox(496.0, 1022.0, 262.0, 526.0, 1026.0, 286.0, "Keel")
    tube((511.0, 1039.0, 294.0), (511.0, 1039.0, 336.0), 13.0, "Glass", 14)

    # Reception counter + chair + dual monitor + phone + paper stack
    abox(480.0, -340.0, 192.0, 620.0, 60.0, 286.0, "Packing")
    abox(474.0, -344.0, 286.0, 624.0, 64.0, 298.0, "Ceramica")
    abox(476.0, -342.0, 192.0, 481.0, 62.0, 206.0, "Keel")
    abox(474.0, -290.0, 298.0, 514.0, 10.0, 314.0, "Packing")
    for my in (-196.0, -138.0):
        abox(548.0, my - 10.0, 298.0, 566.0, my + 10.0, 302.0, "Ink")
        abox(554.0, my - 22.0, 302.0, 560.0, my + 22.0, 328.0, "Titanium")
    abox(578.0, -184.0, 298.0, 592.0, -144.0, 300.5, "Ink")
    abox(544.0, -264.0, 298.0, 574.0, -236.0, 305.0, "Ivory")
    abox(542.0, -82.0, 298.0, 564.0, -60.0, 308.0, "Keel")   # Desk phone
    office_chair(656.0, -158.0, 192.0, pi)

    # Long Hall desks + chairs + trash bin
    office_desk(360.0, -1860.0, 192.0, 540.0, -1720.0, 300.0, monitor_side="y+")
    tube((340.0, -1742.0, 192.0), (340.0, -1742.0, 224.0), 12.0, "Keel", 10, 14.0)
    office_desk(820.0, -1580.0, 192.0, 960.0, -1420.0, 300.0, monitor_side="x-")

    # Paper / Storage Room pallets & steel shelving
    def box_pallet(x0, y0, z0, x1, y1, z1):
        for py in (y0 + 8.0, (y0 + y1) * 0.5 - 8.0, y1 - 24.0):
            abox(x0, py, z0, x1, py + 16.0, z0 + 12.0, "Packing")
        abox(x0, y0, z0 + 12.0, x1, y1, z0 + 18.0, "Packing")
        mx, my = (x0 + x1) * 0.5, (y0 + y1) * 0.5
        abox(x0 + 4.0, y0 + 4.0, z0 + 18.0, mx - 3.0, my - 3.0, z1 - 38.0, "Flax")
        abox(mx + 3.0, y0 + 4.0, z0 + 18.0, x1 - 4.0, my - 3.0, z1 - 32.0, "Packing")
        abox(x0 + 4.0, my + 3.0, z0 + 18.0, mx - 3.0, y1 - 4.0, z1 - 28.0, "Packing")
        abox(mx + 3.0, my + 3.0, z0 + 18.0, x1 - 4.0, y1 - 4.0, z1 - 42.0, "Flax")
        abox(x0 + 12.0, y0 + 14.0, z1 - 38.0, x1 - 14.0, y1 - 12.0, z1, "Ivory")

    box_pallet(760.0, 1860.0, 192.0, 940.0, 2060.0, 312.0)
    box_pallet(1040.0, 1860.0, 192.0, 1220.0, 2060.0, 312.0)
    for sx in (762.0, 912.0):
        for sy in (1362.0, 1512.0):
            abox(sx, sy, 192.0, sx + 6.0, sy + 6.0, 324.0, "Keel")
    for sz in (202.0, 242.0, 282.0, 320.0):
        abox(760.0, 1360.0, sz, 920.0, 1520.0, sz + 4.0, "Titanium")
    abox(776.0, 1378.0, 246.0, 846.0, 1446.0, 278.0, "Packing")
    abox(852.0, 1442.0, 246.0, 908.0, 1502.0, 274.0, "Flax")
    abox(782.0, 1430.0, 286.0, 874.0, 1504.0, 316.0, "Ivory")

    # Conference Room table + 4 chairs + center speakerphone
    abox(1220.0, -180.0, 284.0, 1540.0, 160.0, 294.0, "Packing")
    abox(1232.0, -168.0, 294.0, 1528.0, 148.0, 295.4, "Ceramica")
    for tx in (1280.0, 1480.0):
        tube((tx, -80.0, 192.0), (tx, -80.0, 284.0), 10.0, "Keel", 10)
        tube((tx, 60.0, 192.0), (tx, 60.0, 284.0), 10.0, "Keel", 10)
        abox(tx - 18.0, -112.0, 192.0, tx + 18.0, 92.0, 200.0, "Keel")
    tube((1380.0, -10.0, 295.4), (1380.0, -10.0, 300.5), 11.0, "Ink", 8)
    for cy_ch in (-72.0, 52.0):
        office_chair(1188.0, cy_ch, 192.0, 0.0)
        office_chair(1572.0, cy_ch, 192.0, pi)

    # Projector table + projector prop
    office_desk(1740.0, -1980.0, 192.0, 1980.0, -1820.0, 298.0, monitor_side=None, chair=False)
    abox(1830.0, -1920.0, 298.0, 1890.0, -1870.0, 318.0, "Titanium")
    tube((1860.0, -1870.0, 308.0), (1860.0, -1856.0, 308.0), 6.0, "Ink", 10)

    # Kitchen counter + sink + Back Office & Hostage 1 desks
    abox(2180.0, 960.0, 192.0, 2640.0, 1100.0, 288.0, "Packing")
    abox(2174.0, 954.0, 288.0, 2646.0, 1106.0, 298.0, "Ceramica")
    abox(2320.0, 992.0, 297.0, 2440.0, 1072.0, 299.2, "Keel")
    office_desk(2180.0, -760.0, 192.0, 2520.0, -620.0, 298.0, monitor_side="y-")
    office_desk(1620.0, 1180.0, 192.0, 1780.0, 1340.0, 300.0, monitor_side="x+")

    # Subtle Marigold hostage start pad outlines (Z=192..194)
    for hx, hy in ((1880.0, -1520.0), (1920.0, 1340.0)):
        frame_rect_xy(hx - 130.0, hy - 130.0, hx + 130.0, hy + 130.0, 192.2, 194.2, 12.0, "Marigold")


def _build_skyline_towers(ctx, g):
    """Windowed mullioned corporate skyline towers with stepped setbacks, antennas & snow caps."""
    abox, _, _, _, _, _, _, _, _, _ = g
    tube = ctx.helpers.tube
    rng = ctx.rng

    def tower(cx, cy, w, d, h_tot, body_mat, trim_mat, stepped=False, antenna=False):
        x0, x1 = cx - w * 0.5, cx + w * 0.5
        y0, y1 = cy - d * 0.5, cy + d * 0.5
        # Solid opaque interior structural core behind curtain wall (prevents hollow see-through glass!)
        abox(x0 + 42.0, y0 + 42.0, -80.0, x1 - 42.0, y1 - 42.0, h_tot - 20.0, "Ink")
        abox(x0 + 10.0, y0 + 10.0, -80.0, x1 - 10.0, y1 - 10.0, h_tot - 12.0, "Glass")
        pw = 48.0
        for sx in (x0, x1 - pw):
            for sy in (y0, y1 - pw):
                abox(sx, sy, -80.0, sx + pw, sy + pw, h_tot, body_mat)
        n_my = max(2, int((d - 2 * pw) // 160.0))
        m_ys = [y0 + pw + (d - 2 * pw) * i / n_my for i in range(1, n_my)]
        for my in m_ys:
            abox(x0 + 4.0, my - 9.0, -80.0, x0 + 18.0, my + 9.0, h_tot - 12.0, body_mat)
        n_mx = max(2, int((w - 2 * pw) // 160.0))
        m_xs = [x0 + pw + (w - 2 * pw) * i / n_mx for i in range(1, n_mx)]
        for mx in m_xs:
            abox(mx - 9.0, y0 + 4.0, -80.0, mx + 9.0, y0 + 18.0, h_tot - 12.0, body_mat)
        step = 160.0
        z = 120.0
        bay_ys = [y0 + pw] + m_ys + [y1 - pw]
        bay_xs = [x0 + pw] + m_xs + [x1 - pw]
        while z < h_tot - 90.0:
            abox(x0 - 2.0, y0 - 2.0, z, x1 + 2.0, y1 + 2.0, z + 34.0, body_mat)
            if rng.random() < 0.30:
                bi = rng.randrange(len(bay_ys) - 1)
                lit_mat = "Windows" if rng.random() < 0.72 else "Ivory"
                abox(x0 + 6.0, bay_ys[bi] + 10.0, z + 36.0, x0 + 11.0, bay_ys[bi + 1] - 10.0, z + 154.0, lit_mat)
            if rng.random() < 0.25:
                bi = rng.randrange(len(bay_xs) - 1)
                lit_mat = "Windows" if rng.random() < 0.72 else "Ivory"
                abox(bay_xs[bi] + 10.0, y0 + 6.0, z + 36.0, bay_xs[bi + 1] - 10.0, y0 + 11.0, z + 154.0, lit_mat)
            z += step
        abox(x0 - 12.0, y0 - 12.0, h_tot - 28.0, x1 + 12.0, y1 + 12.0, h_tot + 8.0, trim_mat)
        abox(x0 - 6.0, y0 - 6.0, h_tot + 8.0, x1 + 6.0, y1 + 6.0, h_tot + 36.0, "Ivory")
        if stepped:
            sw, sd, sh = w * 0.68, d * 0.68, rng.uniform(220.0, 380.0)
            abox(cx - sw * 0.5, cy - sd * 0.5, h_tot + 30.0, cx + sw * 0.5, cy + sd * 0.5, h_tot + 30.0 + sh, trim_mat)
            abox(cx - sw * 0.5 + 16.0, cy - sd * 0.5 - 4.0, h_tot + 90.0, cx + sw * 0.5 - 16.0, cy - sd * 0.5 + 8.0, h_tot + 210.0, "Glass")
            abox(cx - sw * 0.5 - 6.0, cy - sd * 0.5 - 6.0, h_tot + 30.0 + sh,
                 cx + sw * 0.5 + 6.0, cy + sd * 0.5 + 6.0, h_tot + 58.0 + sh, "Ivory")
            top_z = h_tot + 58.0 + sh
        elif h_tot > 1350.0:
            ph = rng.uniform(130.0, 220.0)
            pw2, pd2 = w * 0.46, d * 0.46
            abox(cx - pw2 * 0.5, cy - pd2 * 0.5, h_tot + 30.0, cx + pw2 * 0.5, cy + pd2 * 0.5, h_tot + 30.0 + ph, trim_mat)
            abox(cx - pw2 * 0.5 - 6.0, cy - pd2 * 0.5 - 6.0, h_tot + 30.0 + ph,
                 cx + pw2 * 0.5 + 6.0, cy + pd2 * 0.5 + 6.0, h_tot + 54.0 + ph, "Ivory")
            top_z = h_tot + 54.0 + ph
        else:
            top_z = h_tot + 36.0
        if antenna:
            tube((cx, cy, top_z - 6.0), (cx, cy, top_z + 290.0), 12.0, "Keel", 8, 4.0)
            tube((cx, cy, top_z + 290.0), (cx, cy, top_z + 306.0), 6.0, "Rose", 8)

    for spec in (
        (3720.0, -2340.0, 620.0, 680.0, 1420.0, "Titanium", "Bone", False, False),
        (3680.0, -1480.0, 580.0, 700.0, 1980.0, "Titanium", "Keel", True, False),
        (3820.0, -560.0, 660.0, 740.0, 2560.0, "Bone", "Titanium", True, True),
        (3700.0, 380.0, 600.0, 680.0, 1740.0, "Bone", "Titanium", False, False),
        (3780.0, 1280.0, 680.0, 760.0, 2320.0, "Titanium", "Bone", True, True),
        (3660.0, 2240.0, 600.0, 660.0, 1520.0, "Bone", "Keel", False, False),
        (4680.0, -1820.0, 760.0, 820.0, 2240.0, "Titanium", "Bone", False, False),
        (4780.0, -60.0, 800.0, 880.0, 2940.0, "Titanium", "Bone", True, True),
        (4640.0, 1680.0, 740.0, 820.0, 2460.0, "Bone", "Titanium", False, False),
        (-2580.0, 2860.0, 780.0, 580.0, 1360.0, "Bone", "Titanium", False, False),
        (-1520.0, 2940.0, 840.0, 620.0, 2060.0, "Titanium", "Keel", True, False),
        (-420.0, 2880.0, 760.0, 580.0, 1640.0, "Bone", "Titanium", False, False),
        (680.0, 2960.0, 860.0, 640.0, 2420.0, "Titanium", "Bone", True, True),
        (1780.0, 2880.0, 780.0, 600.0, 1820.0, "Titanium", "Bone", False, False),
        (2820.0, 2980.0, 720.0, 620.0, 1560.0, "Bone", "Keel", False, False),
        (820.0, -2960.0, 760.0, 580.0, 1480.0, "Titanium", "Bone", False, False),
        (2060.0, -3020.0, 820.0, 620.0, 1940.0, "Titanium", "Bone", True, False),
    ):
        tower(*spec)


def _setup_camera_and_lighting(ctx):
    s = ctx.scene
    ctx.helpers.camera(s, (-2270.0, -1510.0, 873.0), (526.0, 0.0, 260.0))
    s.camera.data.lens = 21.0
    s.camera.data.clip_start = 5.0
    s.camera.data.clip_end = 150000.0

    s.world.use_nodes = True
    nt = s.world.node_tree
    bg = nt.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = (0.64, 0.72, 0.84, 1.0)
        bg.inputs["Strength"].default_value = 1.05

    sun = next((o for o in s.objects if o.type == "LIGHT" and o.data.type == "SUN"), None)
    if sun:
        sun.rotation_euler = (0.64, 0.36, 0.62)
        sun.data.color = (0.94, 0.96, 1.0)
        sun.data.energy = 2.9

    ctx.handled_camera = True


def build(ctx):
    _register_materials(ctx)
    g = _make_geom(ctx.helpers)
    _build_ground_and_perimeter(g)
    _build_stairs_and_ramps(ctx.helpers, g)
    _build_garage_ramp(ctx.helpers, g)
    _build_brick_facade_and_roof(ctx.helpers, g)
    _build_swat_apc(ctx.helpers, g)
    _build_courtyard_props(g)
    _build_interior_2f(ctx.helpers, g)
    _build_skyline_towers(ctx, g)

    ctx.helpers.mesh("SM_SC_Office", 0)
    ctx.handled_export = True
    _setup_camera_and_lighting(ctx)
