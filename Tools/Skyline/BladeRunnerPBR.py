"""Procedural 2K Blade Runner 2027 PBR texture generator for Morpheus (r02 GATE-2 polish).

Generates seamless 2048x2048 TGA maps (uncompressed BGRA):
  - BR_WetDeck:  Dark rain-damp brutalist concrete slabs with broad, organically
                 feathered rain puddles (albedo darkening restrained so puddles
                 read via mirror specular roughness 0.06 vs 0.78, zero ink-blot spots).
  - BR_Facade:   Monolithic dark brutalist steel/concrete curtain wall with sparse
                 (~14%) horizontal-clustered muted warm-tungsten & rare slate-cool
                 occupied windows (zero saturated cyan/orange checkerboard noise).
  - BR_Holo:     Multi-panel Blade Runner 2027 holographic atlas (1024x1024) with
                 3 distinct aspect-matched graphics:
                   * Top half (2:1):   Wide Sector-09 Orbital telemetry display
                   * Bottom-left (5:4): Morpheus Low-G tower schematic & warning panel
                   * Bottom-right:     Split vertical skyline banner (1:2.4) & wide ticker
"""
from pathlib import Path
import struct
import numpy as np


def write_tga_rgba(path: Path, rgba: np.ndarray) -> str:
    """Write an uncompressed 32-bit bottom-up BGRA TGA from float [0,1] HxWx4 array."""
    h, w, c = rgba.shape
    assert c == 4, f'Expected RGBA array, got {rgba.shape}'
    u8 = np.clip(np.round(rgba * 255.0), 0, 255).astype(np.uint8)
    bgra = u8[::-1, :, [2, 1, 0, 3]]
    header = struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, w, h, 32, 8)
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open('wb') as f:
        f.write(header)
        f.write(bgra.tobytes())
    return str(path)


def _tile_noise(rng, n: int, nx: int, ny: int = None) -> np.ndarray:
    """Smooth tileable cubic-interpolated value noise of shape (n, n)."""
    ny = ny or nx
    grid = rng.standard_normal((ny, nx)).astype(np.float32)
    ax = np.arange(n, dtype=np.float32) / n
    vx = ax * nx
    ix = vx.astype(np.int32)
    fx = vx - ix
    fx = fx * fx * (3.0 - 2.0 * fx)
    jx = (ix + 1) % nx

    vy = ax * ny
    iy = vy.astype(np.int32)
    fy = vy - iy
    fy = fy * fy * (3.0 - 2.0 * fy)
    jy = (iy + 1) % ny

    row = grid[:, ix] * (1.0 - fx) + grid[:, jx] * fx
    return row[iy] * (1.0 - fy[:, None]) + row[jy] * fy[:, None]


def _height_to_normal(height: np.ndarray, strength: float = 1.0) -> np.ndarray:
    """Convert periodic height field to DirectX tangent-space normal map in [0,1]."""
    dx = (np.roll(height, 1, axis=1) - np.roll(height, -1, axis=1)) * strength
    dy = (np.roll(height, 1, axis=0) - np.roll(height, -1, axis=0)) * strength
    nx = dx
    ny = -dy
    nz = np.ones_like(height, dtype=np.float32)
    inv = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz + 1e-8)
    return np.dstack((nx * inv * 0.5 + 0.5, ny * inv * 0.5 + 0.5, nz * inv * 0.5 + 0.5, np.ones_like(height, dtype=np.float32)))


def generate_wet_deck(out_dir: Path, n: int = 2048):
    """Broad, cohesive rain-slick brutalist concrete roof slabs (no spotty ink blotches)."""
    rng = np.random.default_rng(20492)
    axis = np.arange(n, dtype=np.float32) / n

    fine = _tile_noise(rng, n, 512) * 0.55 + _tile_noise(rng, n, 1024) * 0.35
    med = _tile_noise(rng, n, 48) * 0.65 + _tile_noise(rng, n, 128) * 0.35
    # Very broad, sweeping low-frequency puddle basins (2..6 cycles per tile)
    basin = 0.72 * _tile_noise(rng, n, 2) + 0.45 * _tile_noise(rng, n, 4) + 0.22 * _tile_noise(rng, n, 8)
    streak = _tile_noise(rng, n, 180, 10) * 0.55 + _tile_noise(rng, n, 10, 180) * 0.45
    pits = np.maximum(0.0, _tile_noise(rng, n, 512) - 1.35)

    # 4x4 brutalist concrete expansion-joint slab grid
    u_raw, v_raw = np.meshgrid(axis * 4.0, axis * 4.0)
    u_slab = (u_raw + 0.5 * (np.floor(v_raw) % 2.0)) % 1.0
    v_slab = v_raw % 1.0
    du = np.minimum(u_slab, 1.0 - u_slab)
    dv = np.minimum(v_slab, 1.0 - v_slab)
    edge = np.minimum(du, dv) + 0.0018 * med + 0.001 * fine

    seam = np.clip(2.0 - edge * 240.0, 0.0, 1.0)
    bevel = np.clip(1.0 - np.abs(edge - 0.011) * 160.0, 0.0, 1.0)
    pin_d = np.hypot(du - 0.075, dv - 0.075)
    pin = np.clip((0.013 - pin_d) * 420.0, 0.0, 1.0)

    # Broad cohesive puddles with ultra-soft feathered damp transition (zero hard cow-spots!)
    puddle_field = basin + 0.14 * med + 0.22 * seam
    wet_mask = np.clip((puddle_field - 0.18) * 0.95, 0.0, 1.0)
    wet_mask = wet_mask * wet_mask * (3.0 - 2.0 * wet_mask)
    damp_halo = np.clip((puddle_field + 0.45) * 0.78, 0.0, 1.0)
    damp_halo = damp_halo * damp_halo * (3.0 - 2.0 * damp_halo)

    # Subtle concrete weathering; puddles darken gently (~14% total) so they read via specular mirror!
    base_val = 0.205 + 0.026 * basin + 0.018 * med + 0.015 * fine + 0.014 * streak
    base_val = base_val - 0.085 * seam + 0.024 * bevel - 0.055 * pin - 0.045 * pits
    base_val = base_val * (1.0 - 0.08 * damp_halo - 0.10 * wet_mask)
    base_val = np.clip(base_val, 0.075, 0.30)

    stain = np.clip(_tile_noise(rng, n, 6) * 0.45 + 0.25, 0.0, 1.0)
    r = np.clip(base_val * (0.95 + 0.08 * stain), 0.06, 0.34)
    g = np.clip(base_val * (0.98 + 0.04 * stain), 0.06, 0.34)
    b = np.clip(base_val * (1.05 - 0.04 * stain + 0.04 * wet_mask), 0.07, 0.38)

    # Dramatic physically grounded roughness separation: dry damp ~0.76 -> wet sheen ~0.34 -> mirror puddle ~0.06
    rough = 0.78 + 0.05 * med + 0.03 * fine + 0.07 * seam
    rough = rough * (1.0 - 0.46 * damp_halo)
    rough = rough * (1.0 - wet_mask) + (0.062 + 0.018 * np.abs(fine)) * wet_mask
    rough = np.clip(rough, 0.055, 0.90)

    dry_h = fine * 0.15 + med * 0.22 + streak * 0.07 - 0.28 * pits - 1.75 * seam + 0.28 * bevel - 0.80 * pin
    height = dry_h * (1.0 - 0.94 * wet_mask)

    col_path = write_tga_rgba(out_dir / 'T_SC_BR_WetDeck.tga', np.dstack((r, g, b, rough)))
    nrm_path = write_tga_rgba(out_dir / 'T_SC_BR_WetDeck_N.tga', _height_to_normal(height, 1.3))
    return col_path, nrm_path


def generate_blade_facade(out_dir: Path, n: int = 2048):
    """Monolithic dark brutalist curtain wall with sparse (~14%), muted warm-amber office bands."""
    rng = np.random.default_rng(20772)
    axis = np.arange(n, dtype=np.float32) / n

    cols_n, rows_n = 10, 8
    u, v = np.meshgrid(axis * cols_n, axis * rows_n)
    ci = np.floor(u).astype(np.int32) % cols_n
    ri = np.floor(v).astype(np.int32) % rows_n
    fu = u % 1.0
    fv = v % 1.0

    in_glass_u = (fu > 0.14) & (fu < 0.86)
    in_glass_v = (fv > 0.28) & (fv < 0.88)
    in_glass = in_glass_u & in_glass_v
    sub_v = np.abs(fu - 0.50) < 0.024
    sub_h = np.abs(fv - 0.62) < 0.028
    frame_bevel = ((np.abs(fu - 0.14) < 0.026) | (np.abs(fu - 0.86) < 0.026) |
                   (np.abs(fv - 0.28) < 0.030) | (np.abs(fv - 0.88) < 0.030)) & (fu >= 0.11) & (fu <= 0.89) & (fv >= 0.24) & (fv <= 0.91)
    is_glass = in_glass & ~(sub_v | sub_h)

    grit = _tile_noise(rng, n, 512) * 0.4 + _tile_noise(rng, n, 128) * 0.6
    rain_streak = _tile_noise(rng, n, 384, 14) * 0.7 + _tile_noise(rng, n, 96, 8) * 0.3
    spandrel_groove = np.exp(-np.abs(fv - 0.13) * 55.0)
    mullion_rib = np.exp(-np.abs(fu - 0.06) * 65.0) + np.exp(-np.abs(fu - 0.94) * 65.0)

    # Realistic horizontal office clustering: some floors mostly dark, a few clusters softly lit (~14% total!)
    floor_activity = rng.choice([0.04, 0.08, 0.18, 0.30], size=(rows_n, 1))
    cell_rnd = rng.random((rows_n, cols_n))
    # Smooth adjacent bays so office suites read as contiguous 2-3 window bands instead of polka dots
    suite_rnd = 0.55 * cell_rnd + 0.45 * np.roll(cell_rnd, 1, axis=1)
    cell_lit = suite_rnd < floor_activity
    cell_cool = cell_lit & (rng.random((rows_n, cols_n)) > 0.84)  # 84% muted warm tungsten, 16% pale slate-white
    cell_warm = cell_lit & ~cell_cool
    cell_bright = rng.uniform(0.32, 0.78, (rows_n, cols_n)).astype(np.float32)

    warm_mask = cell_warm[ri, ci] & is_glass
    cool_mask = cell_cool[ri, ci] & is_glass
    lit_bright = cell_bright[ri, ci]

    blinds = 0.76 + 0.24 * np.sin(fv * 82.0)
    room_grad = np.clip(0.45 + 0.65 * (fv - 0.28) / 0.60, 0.30, 1.05)
    interior_pat = blinds * room_grad * lit_bright

    # Readable dark brutalist slate-concrete facade (catches rim/nebula light instead of crushing to pure black)
    conc = np.clip(0.165 + 0.025 * grit + 0.018 * rain_streak - 0.040 * spandrel_groove + 0.028 * mullion_rib, 0.08, 0.29)
    r = conc * 0.95
    g = conc * 0.98
    b = conc * 1.06

    metal_mask = frame_bevel | (in_glass & (sub_v | sub_h))
    r = np.where(metal_mask, 0.095 + 0.014 * grit, r)
    g = np.where(metal_mask, 0.105 + 0.014 * grit, g)
    b = np.where(metal_mask, 0.122 + 0.014 * grit, b)

    # Dark architectural glass catching sky/Lumen reflections
    r = np.where(is_glass, 0.042 + 0.010 * grit, r)
    g = np.where(is_glass, 0.056 + 0.012 * grit, g)
    b = np.where(is_glass, 0.078 + 0.016 * grit, b)

    # Muted warm tungsten & pale slate-white lit window albedo
    r = np.where(warm_mask, 0.74 * interior_pat, r)
    g = np.where(warm_mask, 0.56 * interior_pat, g)
    b = np.where(warm_mask, 0.34 * interior_pat, b)
    r = np.where(cool_mask, 0.46 * interior_pat, r)
    g = np.where(cool_mask, 0.60 * interior_pat, g)
    b = np.where(cool_mask, 0.68 * interior_pat, b)

    rough = np.full((n, n), 0.74, dtype=np.float32) + 0.05 * grit - 0.07 * np.clip(rain_streak, 0.0, 1.0)
    rough = np.where(metal_mask, 0.36 + 0.04 * grit, rough)
    rough = np.where(is_glass, 0.12 + 0.02 * np.abs(grit), rough)
    rough = np.clip(rough, 0.08, 0.92)

    # Restrained, desaturated emissive (prevents neon checkerboard noise!)
    er = np.zeros((n, n), dtype=np.float32)
    eg = np.zeros((n, n), dtype=np.float32)
    eb = np.zeros((n, n), dtype=np.float32)
    er = np.where(warm_mask, 0.85 * interior_pat, er)
    eg = np.where(warm_mask, 0.58 * interior_pat, eg)
    eb = np.where(warm_mask, 0.28 * interior_pat, eb)
    er = np.where(cool_mask, 0.42 * interior_pat, er)
    eg = np.where(cool_mask, 0.60 * interior_pat, eg)
    eb = np.where(cool_mask, 0.70 * interior_pat, eb)

    height = 0.65 + 0.09 * grit - 0.28 * spandrel_groove + 0.22 * mullion_rib
    height = np.where(frame_bevel, 0.45, height)
    height = np.where(is_glass, 0.0, height)
    height = np.where(in_glass & (sub_v | sub_h), 0.28, height)

    col_path = write_tga_rgba(out_dir / 'T_SC_BR_Facade.tga', np.dstack((np.clip(r, 0, 1), np.clip(g, 0, 1), np.clip(b, 0, 1), rough)))
    nrm_path = write_tga_rgba(out_dir / 'T_SC_BR_Facade_N.tga', _height_to_normal(height, 2.2))
    emi_path = write_tga_rgba(out_dir / 'T_SC_BR_Facade_E.tga', np.dstack((np.clip(er, 0, 1), np.clip(eg, 0, 1), np.clip(eb, 0, 1), np.ones((n, n), dtype=np.float32))))
    return col_path, nrm_path, emi_path


def _draw_block_text(r, g, b, a, u, v, text, x0, y0, cw, ch, col):
    """Crisp 5x7 geometric cyberpunk bitmap lettering in normalized atlas space."""
    FONT = {
        'A': ['01110', '10001', '10001', '11111', '10001', '10001', '10001'],
        'B': ['11110', '10001', '10001', '11110', '10001', '10001', '11110'],
        'C': ['01111', '10000', '10000', '10000', '10000', '10000', '01111'],
        'E': ['11111', '10000', '10000', '11110', '10000', '10000', '11111'],
        'G': ['01111', '10000', '10000', '10111', '10001', '10001', '01110'],
        'H': ['10001', '10001', '10001', '11111', '10001', '10001', '10001'],
        'I': ['11111', '00100', '00100', '00100', '00100', '00100', '11111'],
        'L': ['10000', '10000', '10000', '10000', '10000', '10000', '11111'],
        'M': ['10001', '11011', '10101', '10001', '10001', '10001', '10001'],
        'N': ['10001', '11001', '10101', '10011', '10001', '10001', '10001'],
        'O': ['01110', '10001', '10001', '10001', '10001', '10001', '01110'],
        'P': ['11110', '10001', '10001', '11110', '10000', '10000', '10000'],
        'R': ['11110', '10001', '10001', '11110', '10100', '10010', '10001'],
        'S': ['01111', '10000', '10000', '01110', '00001', '00001', '11110'],
        'T': ['11111', '00100', '00100', '00100', '00100', '00100', '00100'],
        'U': ['10001', '10001', '10001', '10001', '10001', '10001', '01110'],
        'W': ['10001', '10001', '10001', '10001', '10101', '11011', '10001'],
        '0': ['01110', '10011', '10101', '10101', '11001', '10001', '01110'],
        '2': ['01110', '10001', '00001', '00110', '01000', '10000', '11111'],
        '7': ['11111', '00001', '00010', '00100', '01000', '01000', '01000'],
        '9': ['01110', '10001', '10001', '01111', '00001', '00010', '01100'],
        '-': ['00000', '00000', '00000', '11111', '00000', '00000', '00000'],
        '/': ['00001', '00010', '00010', '00100', '01000', '01000', '10000'],
        ' ': ['00000', '00000', '00000', '00000', '00000', '00000', '00000'],
    }
    step_x = cw * 1.24
    pw = cw / 5.0
    ph = ch / 7.0
    for idx, ch_c in enumerate(text.upper()):
        glyph = FONT.get(ch_c, FONT[' '])
        gx = x0 + idx * step_x
        for ry, row in enumerate(glyph):
            for rx, bit in enumerate(row):
                if bit == '1':
                    m = (u >= gx + rx * pw) & (u <= gx + (rx + 1) * pw) & (v >= y0 + ry * ph) & (v <= y0 + (ry + 1) * ph)
                    r[m], g[m], b[m], a[m] = col[0], col[1], col[2], 1.0


def generate_holo_atlas(out_dir: Path, n: int = 1024):
    """Distinct aspect-matched Blade Runner 2027 holographic signage atlas (1024x1024).

    Atlas layout (v=0 top in TGA image space -> Blender UV v=1 top):
      - Top region    u=[0.02..0.98], v=[0.02..0.48] (aspect 2.08:1): Main Wide Lobby Display "MORPHEUS // SECTOR 09"
      - Bottom-Left   u=[0.02..0.56], v=[0.52..0.94] (aspect 1.28:1): Angled NW Lobby Display "LOW-G TRANSIT // 0.35G"
      - Bottom-Right  u=[0.60..0.78], v=[0.52..0.98] (aspect 1:2.55): Vertical Skyline Cyberpunk Neon Banner (clean geometric kanji-inspired bars)
      - Strip Mid-R   u=[0.80..0.98], v=[0.52..0.98]:                 Amber/Cyan Hazard Lintel Ticker
    """
    ax = np.linspace(0.0, 1.0, n, dtype=np.float32)
    u, v = np.meshgrid(ax, ax)  # v=0 top of image

    r = np.zeros((n, n), dtype=np.float32)
    g = np.zeros((n, n), dtype=np.float32)
    b = np.zeros((n, n), dtype=np.float32)
    a = np.zeros((n, n), dtype=np.float32)

    scan = 0.78 + 0.22 * np.sin(v * n * 0.62)

    def rect(u0, v0, u1, v1, col, alpha=1.0):
        m = (u >= u0) & (u <= u1) & (v >= v0) & (v <= v1)
        r[m], g[m], b[m] = col[0], col[1], col[2]
        a[m] = np.maximum(a[m], alpha)

    def frame(u0, v0, u1, v1, bw, col):
        outer = (u >= u0) & (u <= u1) & (v >= v0) & (v <= v1)
        inner = (u >= u0 + bw) & (u <= u1 - bw) & (v >= v0 + bw) & (v <= v1 - bw)
        m = outer & ~inner
        r[m], g[m], b[m], a[m] = col[0], col[1], col[2], 1.0

    # --- 1. MAIN WIDE LOBBY DISPLAY (2.08:1) ---
    rect(0.02, 0.02, 0.98, 0.48, (0.015, 0.055, 0.095), 0.88)
    frame(0.02, 0.02, 0.98, 0.48, 0.009, (0.14, 0.76, 0.94))
    # Subtle technical grid lines inside main screen
    gx = (np.abs((u * 16.0) % 1.0 - 0.5) < 0.015) & (u > 0.03) & (u < 0.97) & (v > 0.03) & (v < 0.47)
    gy = (np.abs((v * 16.0) % 1.0 - 0.5) < 0.015) & (u > 0.03) & (u < 0.97) & (v > 0.03) & (v < 0.47)
    gm = gx | gy
    r[gm], g[gm], b[gm] = 0.04, 0.16, 0.24
    # Top status bar
    rect(0.04, 0.045, 0.96, 0.095, (0.06, 0.26, 0.38), 0.92)
    _draw_block_text(r, g, b, a, u, v, 'SECTOR 09 // ORBITAL', 0.06, 0.055, 0.026, 0.030, (0.20, 0.92, 1.0))
    # Hero title text
    _draw_block_text(r, g, b, a, u, v, 'MORPHEUS', 0.06, 0.14, 0.058, 0.095, (0.94, 0.98, 1.0))
    _draw_block_text(r, g, b, a, u, v, 'THE MATCH // 2027', 0.06, 0.265, 0.030, 0.042, (1.0, 0.68, 0.18))
    # Right-side stepped 3-tower wireframe elevation graphic (iconic Morpheus silhouette!)
    rect(0.68, 0.13, 0.94, 0.43, (0.02, 0.08, 0.13), 0.92)
    frame(0.68, 0.13, 0.94, 0.43, 0.005, (0.14, 0.66, 0.85))
    rect(0.71, 0.30, 0.77, 0.42, (0.12, 0.70, 0.92), 0.95)  # T1 Helipad
    rect(0.785, 0.24, 0.845, 0.42, (0.18, 0.84, 1.0), 0.95)  # T2 Lobby
    rect(0.86, 0.17, 0.92, 0.42, (1.0, 0.54, 0.14), 0.95)   # T3 Canopy
    rect(0.888, 0.138, 0.894, 0.17, (1.0, 0.18, 0.12), 1.0) # Spire
    # Bottom waveform telemetry bar
    wave_y = 0.38 + 0.028 * np.sin(u * 42.0) * np.cos(u * 11.0)
    wm = (u > 0.06) & (u < 0.64) & (np.abs(v - wave_y) < 0.006)
    r[wm], g[wm], b[wm], a[wm] = 0.20, 0.92, 1.0, 1.0
    rect(0.06, 0.425, 0.64, 0.442, (1.0, 0.22, 0.32), 0.90)

    # --- 2. SECONDARY ANGLED LOBBY DISPLAY (1.28:1 aspect — Amber/Crimson Orbital Transit) ---
    rect(0.02, 0.52, 0.56, 0.94, (0.075, 0.032, 0.018), 0.90)
    frame(0.02, 0.52, 0.56, 0.94, 0.009, (1.0, 0.58, 0.12))
    rect(0.04, 0.545, 0.54, 0.61, (0.88, 0.48, 0.08), 0.95)
    _draw_block_text(r, g, b, a, u, v, 'LOW-G ALERT', 0.06, 0.558, 0.032, 0.038, (0.04, 0.02, 0.01))
    _draw_block_text(r, g, b, a, u, v, 'SPIRE', 0.06, 0.645, 0.056, 0.072, (1.0, 0.84, 0.46))
    _draw_block_text(r, g, b, a, u, v, 'TRANSIT 09', 0.06, 0.745, 0.034, 0.048, (0.96, 0.34, 0.18))
    # Diagonal amber/dark caution chevron footer
    chev = ((u * 22.0 + v * 22.0) % 1.0) < 0.48
    cm = (u > 0.04) & (u < 0.54) & (v > 0.84) & (v < 0.91) & chev
    r[cm], g[cm], b[cm], a[cm] = 1.0, 0.62, 0.08, 1.0

    # --- 3. VERTICAL SKYLINE CYBERPUNK BANNER (u=0.60..0.78, v=0.52..0.98 — clean architectural neon blocks) ---
    rect(0.60, 0.52, 0.78, 0.98, (0.055, 0.012, 0.045), 0.86)
    frame(0.60, 0.52, 0.78, 0.98, 0.008, (0.92, 0.16, 0.44))
    # Clean bold geometric emblem + vertical cyberpunk monogram bars (NO messy 'rh' artifacts!)
    for bi, by0 in enumerate((0.55, 0.65, 0.75, 0.85)):
        col_b = (0.96, 0.22, 0.52) if bi % 2 == 0 else (0.14, 0.86, 0.96)
        rect(0.635, by0, 0.745, by0 + 0.018, col_b, 0.98)
        rect(0.655, by0 + 0.028, 0.725, by0 + 0.065, col_b, 0.95)
        rect(0.678, by0 + 0.038, 0.702, by0 + 0.055, (0.055, 0.012, 0.045), 0.86)

    # --- 4. OVERHEAD LINTEL TICKER STRIP (u=0.81..0.98, v=0.52..0.98, rotated/mapped along lintel) ---
    rect(0.81, 0.52, 0.98, 0.98, (0.14, 0.08, 0.01), 0.90)
    frame(0.81, 0.52, 0.98, 0.98, 0.007, (1.0, 0.68, 0.10))
    for k in range(8):
        yk = 0.54 + k * 0.054
        rect(0.835, yk, 0.955, yk + 0.028, (1.0, 0.74, 0.14), 0.96)

    r = np.clip(r * scan, 0.0, 1.0)
    g = np.clip(g * scan, 0.0, 1.0)
    b = np.clip(b * scan, 0.0, 1.0)
    a = np.clip(a * (0.86 + 0.14 * scan), 0.0, 1.0)
    return write_tga_rgba(out_dir / 'T_SC_BR_Holo.tga', np.dstack((r, g, b, a)))


def generate_all(out_dir: Path) -> dict:
    """Generate all Blade Runner Morpheus 2K PBR textures and return their file paths."""
    out_dir = Path(out_dir)
    wd_c, wd_n = generate_wet_deck(out_dir, 2048)
    fa_c, fa_n, fa_e = generate_blade_facade(out_dir, 2048)
    holo = generate_holo_atlas(out_dir, 1024)
    return {
        'BR_WetDeck': (wd_c, wd_n),
        'BR_Facade': (fa_c, fa_n, fa_e),
        'BR_Holo': (holo,),
    }
