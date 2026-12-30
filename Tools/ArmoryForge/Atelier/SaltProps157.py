"""ModArena v1.5.7 — W2-3D-SaltProps AAA Tactical Prop Rebuild & 2K PBR Bake Pipeline.

Builds 6 iconic multi-material AAA PBR props in pure hard-surface / tailored Blender 5.3.1
geometry with unique non-overlapping UVs, crisp procedurally generated decal maps (C4 7-segment
LED countdown, 12-key keypad legends, ordnance stencils), and RTX 3090 Cycles-baked 2048x2048
PBR texture sets (BaseColor, Roughness, Metallic, ORM, DirectX Normal, Emissive).

Props (exported to C:\\MA-Work\\Art157_SaltProps\\FBX):
  SM_Salt_HE        - M67 ribbed frag grenade (~9.0 cm tall)
  SM_Salt_Smoke     - M18 tactical smoke canister (~14.5 cm tall)
  SM_Salt_Flash     - M84 stun grenade with REAL modeled recessed vent holes (~13.0 cm tall)
  SM_Salt_Molotov   - Glass bottle w/ amber liquid meniscus, tape collar & cloth wick (~24.0 cm tall)
  SM_Salt_C4        - CS 1.6 C4 satchel, twin OD blocks, straps, 12-key keypad, 00:35 LED (~22x14x8 cm)
  SM_Salt_DefuseKit - MOLLE pouch, insulated wire cutters, multimeter probe & carabiner (~18x12x6 cm)

CLI Usage (Windows Blender 5.3.1 headless via blender-launcher.exe + wrapper):
  SaltProps157.py -- --out C:\\MA-Work\\Art157_SaltProps --round 1 [--only all|HE,C4] [--res 2048]
"""
import sys
sys.dont_write_bytecode = True

import argparse
import hashlib
import json
import math
import traceback
from math import atan2, cos, pi, radians, sin, sqrt, tau
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector

# ---------------------------------------------------------------------------
# Prop Specs (cm, +X forward, +Z up, resting flat on Z=0)
# ---------------------------------------------------------------------------
PROP_SPECS = {
    'HE': {
        'asset': 'SM_Salt_HE',
        'label': 'M67 Frag Grenade',
        'target_cm': (6.8, 6.4, 9.0),
        'has_emissive': False,
        'has_glass': False,
    },
    'Smoke': {
        'asset': 'SM_Salt_Smoke',
        'label': 'M18 Smoke Canister',
        'target_cm': (7.2, 6.4, 14.5),
        'has_emissive': False,
        'has_glass': False,
    },
    'Flash': {
        'asset': 'SM_Salt_Flash',
        'label': 'M84 Stun Grenade',
        'target_cm': (6.0, 5.2, 13.0),
        'has_emissive': False,
        'has_glass': False,
    },
    'Molotov': {
        'asset': 'SM_Salt_Molotov',
        'label': 'Molotov Cocktail',
        'target_cm': (8.0, 7.6, 24.0),
        'has_emissive': False,
        'has_glass': True,
    },
    'C4': {
        'asset': 'SM_Salt_C4',
        'label': 'C4 Demolition Charge',
        'target_cm': (22.0, 14.0, 8.0),
        'has_emissive': True,
        'has_glass': False,
    },
    'DefuseKit': {
        'asset': 'SM_Salt_DefuseKit',
        'label': 'Tactical Defuse Kit',
        'target_cm': (18.0, 12.0, 6.0),
        'has_emissive': False,
        'has_glass': False,
    },
}

LOG_PATH = None


def log(msg):
    line = str(msg)
    print(line, flush=True)
    if LOG_PATH is not None:
        with open(LOG_PATH, 'a', encoding='utf-8') as f:
            f.write(line + '\n')


def srgb_to_lin(rgb):
    return tuple(((c + 0.055) / 1.055) ** 2.4 if c > 0.04045 else c / 12.92 for c in rgb)


# ---------------------------------------------------------------------------
# Pure-Numpy High-Res Crisp Vector Decal Generator (NO external deps!)
# ---------------------------------------------------------------------------
def _draw_rect(img, x0, y0, x1, y1, col):
    h, w, _ = img.shape
    ix0, ix1 = max(0, int(x0)), min(w, int(x1))
    iy0, iy1 = max(0, int(y0)), min(h, int(y1))
    if ix1 > ix0 and iy1 > iy0:
        img[iy0:iy1, ix0:ix1] = col


def _draw_seg_h(img, cx, cy, length, thick, col):
    hl, ht = length * 0.5, thick * 0.5
    yy, xx = np.ogrid[max(0, int(cy - ht)):min(img.shape[0], int(cy + ht + 1)),
                      max(0, int(cx - hl - ht)):min(img.shape[1], int(cx + hl + ht + 1))]
    if yy.size == 0 or xx.size == 0:
        return
    dx = np.abs(xx - cx)
    dy = np.abs(yy - cy)
    # Chamfered diamond-ended 7-segment bar
    mask = (dy <= ht) & (dx + dy <= hl + ht)
    y0, y1 = max(0, int(cy - ht)), min(img.shape[0], int(cy + ht + 1))
    x0, x1 = max(0, int(cx - hl - ht)), min(img.shape[1], int(cx + hl + ht + 1))
    sub = img[y0:y1, x0:x1]
    sub[mask] = col


def _draw_seg_v(img, cx, cy, length, thick, col):
    hl, ht = length * 0.5, thick * 0.5
    y0, y1 = max(0, int(cy - hl - ht)), min(img.shape[0], int(cy + hl + ht + 1))
    x0, x1 = max(0, int(cx - ht)), min(img.shape[1], int(cx + ht + 1))
    yy, xx = np.ogrid[y0:y1, x0:x1]
    if yy.size == 0 or xx.size == 0:
        return
    dx = np.abs(xx - cx)
    dy = np.abs(yy - cy)
    mask = (dx <= ht) & (dx + dy <= hl + ht)
    sub = img[y0:y1, x0:x1]
    sub[mask] = col


SEG_MAP = {
    '0': 'abcdef', '1': 'bc', '2': 'abdeg', '3': 'abcdg', '4': 'bcfg',
    '5': 'acdfg', '6': 'acdefg', '7': 'abc', '8': 'abcdefg', '9': 'abcdfg',
    'A': 'abcefg', 'C': 'adef', 'D': 'bcdeg', 'E': 'adefg', 'F': 'aefg',
    'L': 'def', 'O': 'abcdef', 'R': 'eg', 'S': 'acdfg', 'U': 'bcdef',
    'H': 'bcefg', 'M': 'abcef', 'N': 'ceg', 'P': 'abefg', 'B': 'cdefg',
    'T': 'defg', 'K': 'abefg', 'I': 'bc', ' ': '',
}


def _draw_7seg_char(img, ch, cx, cy, dw, dh, thick, col, off_col=None):
    """Draw a 7-segment digit centered at (cx, cy) with Blender bottom-up Y=up!"""
    segs = SEG_MAP.get(ch.upper(), '')
    # a=top, b=top-right, c=bot-right, d=bot, e=bot-left, f=top-left, g=mid
    h_len = dw - thick * 1.1
    v_len = (dh - thick * 1.2) * 0.5
    gap = thick * 0.25
    defs = {
        'a': ('h', cx, cy + dh * 0.5),
        'g': ('h', cx, cy),
        'd': ('h', cx, cy - dh * 0.5),
        'f': ('v', cx - dw * 0.5, cy + dh * 0.25 + gap * 0.1),
        'b': ('v', cx + dw * 0.5, cy + dh * 0.25 + gap * 0.1),
        'e': ('v', cx - dw * 0.5, cy - dh * 0.25 - gap * 0.1),
        'c': ('v', cx + dw * 0.5, cy - dh * 0.25 - gap * 0.1),
    }
    for k, (orient, sx, sy) in defs.items():
        if k in segs:
            if orient == 'h':
                _draw_seg_h(img, sx, sy, h_len, thick, col)
            else:
                _draw_seg_v(img, sx, sy, v_len, thick, col)
        elif off_col is not None:
            if orient == 'h':
                _draw_seg_h(img, sx, sy, h_len, thick, off_col)
            else:
                _draw_seg_v(img, sx, sy, v_len, thick, off_col)


# Clean 5x7 bitmap font for crisp keypad legends & ordnance stencils
FONT_5X7 = {
    '0': ['01110', '10001', '10011', '10101', '11001', '10001', '01110'],
    '1': ['00100', '01100', '00100', '00100', '00100', '00100', '01110'],
    '2': ['01110', '10001', '00001', '00110', '01000', '10000', '11111'],
    '3': ['11110', '00001', '00001', '01110', '00001', '00001', '11110'],
    '4': ['00010', '00110', '01010', '10010', '11111', '00010', '00010'],
    '5': ['11111', '10000', '11110', '00001', '00001', '10001', '01110'],
    '6': ['00110', '01000', '10000', '11110', '10001', '10001', '01110'],
    '7': ['11111', '00001', '00010', '00100', '01000', '01000', '01000'],
    '8': ['01110', '10001', '10001', '01110', '10001', '10001', '01110'],
    '9': ['01110', '10001', '10001', '01111', '00001', '00010', '01100'],
    '*': ['00000', '10101', '01110', '11111', '01110', '10101', '00000'],
    '#': ['01010', '01010', '11111', '01010', '11111', '01010', '01010'],
    ':': ['00000', '00100', '00100', '00000', '00100', '00100', '00000'],
    '-': ['00000', '00000', '00000', '11111', '00000', '00000', '00000'],
    '/': ['00001', '00010', '00010', '00100', '01000', '01000', '10000'],
    ' ': ['00000', '00000', '00000', '00000', '00000', '00000', '00000'],
    'A': ['01110', '10001', '10001', '11111', '10001', '10001', '10001'],
    'B': ['11110', '10001', '10001', '11110', '10001', '10001', '11110'],
    'C': ['01111', '10000', '10000', '10000', '10000', '10000', '01111'],
    'D': ['11110', '10001', '10001', '10001', '10001', '10001', '11110'],
    'E': ['11111', '10000', '10000', '11110', '10000', '10000', '11111'],
    'F': ['11111', '10000', '10000', '11110', '10000', '10000', '10000'],
    'G': ['01110', '10001', '10000', '10111', '10001', '10001', '01110'],
    'H': ['10001', '10001', '10001', '11111', '10001', '10001', '10001'],
    'I': ['01110', '00100', '00100', '00100', '00100', '00100', '01110'],
    'K': ['10001', '10010', '10100', '11000', '10100', '10010', '10001'],
    'L': ['10000', '10000', '10000', '10000', '10000', '10000', '11111'],
    'M': ['10001', '11011', '10101', '10101', '10001', '10001', '10001'],
    'N': ['10001', '11001', '10101', '10011', '10001', '10001', '10001'],
    'O': ['01110', '10001', '10001', '10001', '10001', '10001', '01110'],
    'P': ['11110', '10001', '10001', '11110', '10000', '10000', '10000'],
    'R': ['11110', '10001', '10001', '11110', '10100', '10010', '10001'],
    'S': ['01111', '10000', '10000', '01110', '00001', '00001', '11110'],
    'T': ['11111', '00100', '00100', '00100', '00100', '00100', '00100'],
    'U': ['10001', '10001', '10001', '10001', '10001', '10001', '01110'],
    'V': ['10001', '10001', '10001', '10001', '10001', '01010', '00100'],
    'W': ['10001', '10001', '10001', '10101', '10101', '11011', '10001'],
    'X': ['10001', '10001', '01010', '00100', '01010', '10001', '10001'],
    'Y': ['10001', '10001', '01010', '00100', '00100', '00100', '00100'],
    'Z': ['11111', '00001', '00010', '00100', '01000', '10000', '11111'],
}


def _draw_text(img, text, cx, cy, scale, col, spacing=1):
    """Draw smooth supersampled bitmap text (bottom-up Y=up) with clean rounded corners."""
    # Render into crisp 2x temp mask then downsample bilinearly for anti-aliased AAA stencil/keypad edges!
    ch_w = 5
    total_gw = len(text) * ch_w + max(0, len(text) - 1) * spacing
    total_gh = 7
    s = max(1, int(scale))
    mw, mh = total_gw * s * 2, total_gh * s * 2
    mask = np.zeros((mh, mw), dtype=np.float32)
    for i, ch in enumerate(text):
        glyph = FONT_5X7.get(ch.upper(), FONT_5X7[' '])
        gx = i * (ch_w + spacing) * s * 2
        for r, row in enumerate(glyph):
            for c, bit in enumerate(row):
                if bit == '1':
                    px0 = gx + c * s * 2
                    py0 = mh - (r + 1) * s * 2
                    mask[py0:py0 + s * 2, px0:px0 + s * 2] = 1.0
    # Soft 3x3 box-blur + downsample 2x for crisp anti-aliased edges (no jagged stairsteps!)
    if s >= 2:
        p = np.pad(mask, 1, mode='constant')
        blur = (p[:-2, :-2] + 2 * p[:-2, 1:-1] + p[:-2, 2:] +
                2 * p[1:-1, :-2] + 4 * p[1:-1, 1:-1] + 2 * p[1:-1, 2:] +
                p[2:, :-2] + 2 * p[2:, 1:-1] + p[2:, 2:]) / 16.0
        # Slight contrast tighten so edges stay razor-crisp
        mask = np.clip((blur - 0.18) / 0.64, 0.0, 1.0)
    down = mask.reshape(total_gh * s, 2, total_gw * s, 2).mean(axis=(1, 3))
    dh, dw = down.shape
    ih, iw, _ = img.shape
    x0 = int(cx - dw * 0.5)
    y0 = int(cy - dh * 0.5)
    sx0, sx1 = max(0, -x0), min(dw, iw - x0)
    sy0, sy1 = max(0, -y0), min(dh, ih - y0)
    if sx1 > sx0 and sy1 > sy0:
        a = down[sy0:sy1, sx0:sx1, None]
        dst = img[y0 + sy0:y0 + sy1, x0 + sx0:x0 + sx1]
        col_arr = np.asarray(col, dtype=np.float32)
        img[y0 + sy0:y0 + sy1, x0 + sx0:x0 + sx1] = dst * (1.0 - a) + col_arr * a


def save_image_array(arr_rgb, path, colorspace='sRGB'):
    h, w, _ = arr_rgb.shape
    rgba = np.ones((h, w, 4), dtype=np.float32)
    rgba[:, :, :3] = np.clip(arr_rgb, 0.0, 1.0)
    img = bpy.data.images.new('_tmp_save', width=w, height=h, alpha=False, float_buffer=False)
    img.colorspace_settings.name = colorspace
    img.pixels.foreach_set(rgba.ravel())
    img.filepath_raw = str(path)
    img.file_format = 'PNG'
    img.save()
    bpy.data.images.remove(img)


def generate_decals(decal_dir):
    decal_dir.mkdir(parents=True, exist_ok=True)
    expected = {
        'c4_lcd_bc': decal_dir / 'c4_lcd_bc.png',
        'c4_lcd_em': decal_dir / 'c4_lcd_em.png',
        'c4_keypad_bc': decal_dir / 'c4_keypad_bc.png',
        'c4_block': decal_dir / 'c4_block_stencil.png',
        'he_band': decal_dir / 'he_band.png',
        'smoke_band': decal_dir / 'smoke_band.png',
        'flash_band': decal_dir / 'flash_band.png',
        'molotov_wick': decal_dir / 'molotov_wick.png',
    }
    # Preserve ultra-crisp Pillow TrueType vector decals if pre-generated by gen_decals.py!
    if all(p.is_file() for p in expected.values()):
        log('  [Decals] Using crisp vector TrueType decal PNGs from Decals/')
        return {k: str(v) for k, v in expected.items()}
    paths = {}

    # 1. C4 Backlit LCD Screen (1024x512): dark green-olive backlit LCD + crisp red-orange 00:35 + status bar!
    w, h = 1024, 512
    lcd_bc = np.zeros((h, w, 3), dtype=np.float32)
    lcd_em = np.zeros((h, w, 3), dtype=np.float32)
    # Dark olive-emerald backlit glass background with subtle scanline grid
    lcd_bc[:, :] = np.array([0.04, 0.09, 0.05], dtype=np.float32)
    lcd_em[:, :] = np.array([0.015, 0.06, 0.025], dtype=np.float32)
    yy = np.arange(h)[:, None]
    scan = np.where((yy % 6) == 0, 0.85, 1.0).astype(np.float32)[:, :, None]
    lcd_bc *= scan
    # Crisp inner bezel hairline border
    bdr_col = np.array([0.16, 0.56, 0.24], dtype=np.float32)
    _draw_rect(lcd_bc, 20, 20, w - 20, 28, bdr_col)
    _draw_rect(lcd_bc, 20, h - 28, w - 20, h - 20, bdr_col)
    _draw_rect(lcd_bc, 20, 20, 28, h - 20, bdr_col)
    _draw_rect(lcd_bc, w - 28, 20, w - 20, h - 20, bdr_col)
    _draw_rect(lcd_em, 20, 20, w - 20, 28, bdr_col * 0.6)
    _draw_rect(lcd_em, 20, h - 28, w - 20, h - 20, bdr_col * 0.6)
    # Top status header: ARMED   CODE 7355608
    hdr_col = np.array([0.28, 0.96, 0.42], dtype=np.float32)
    _draw_text(lcd_bc, 'ARMED  7355608', w * 0.5, h - 78, 7, hdr_col, spacing=2)
    _draw_text(lcd_em, 'ARMED  7355608', w * 0.5, h - 78, 7, hdr_col * 0.85, spacing=2)
    # Subtle divider line
    _draw_rect(lcd_bc, 48, h - 122, w - 48, h - 116, bdr_col * 0.8)
    _draw_rect(lcd_em, 48, h - 122, w - 48, h - 116, bdr_col * 0.45)
    # Giant crisp 7-segment countdown "00:35" with dim ghost "88:88" segments!
    off_col = np.array([0.09, 0.14, 0.09], dtype=np.float32)
    on_bc = np.array([1.00, 0.22, 0.12], dtype=np.float32)
    on_em = np.array([1.00, 0.18, 0.08], dtype=np.float32)
    dy_c = 225
    dx_pos = [165, 360, 665, 860]
    digits = '0035'
    for px, dg in zip(dx_pos, digits):
        _draw_7seg_char(lcd_bc, dg, px, dy_c, 130, 210, 30, on_bc, off_col=off_col)
        _draw_7seg_char(lcd_em, dg, px, dy_c, 130, 210, 30, on_em, off_col=None)
    # Colon dots
    _draw_rect(lcd_bc, 495, dy_c + 34, 530, dy_c + 70, on_bc)
    _draw_rect(lcd_bc, 495, dy_c - 70, 530, dy_c - 34, on_bc)
    _draw_rect(lcd_em, 495, dy_c + 34, 530, dy_c + 70, on_em)
    _draw_rect(lcd_em, 495, dy_c - 70, 530, dy_c - 34, on_em)
    # Bottom status ticks
    _draw_text(lcd_bc, 'TMR SEC   ACTIVE', w * 0.5, 62, 5, hdr_col * 0.85, spacing=2)
    _draw_text(lcd_em, 'TMR SEC   ACTIVE', w * 0.5, 62, 5, hdr_col * 0.55, spacing=2)

    p_lcd_bc = decal_dir / 'c4_lcd_bc.png'
    p_lcd_em = decal_dir / 'c4_lcd_em.png'
    save_image_array(lcd_bc, p_lcd_bc, 'sRGB')
    save_image_array(lcd_em, p_lcd_em, 'sRGB')
    paths['c4_lcd_bc'] = str(p_lcd_bc)
    paths['c4_lcd_em'] = str(p_lcd_em)

    # 2. C4 12-Key Keypad Legend Sheet (1024x1024, 3 cols x 4 rows!)
    kw = 1024
    kp = np.zeros((kw, kw, 3), dtype=np.float32)
    kp[:, :] = np.array([0.16, 0.17, 0.19], dtype=np.float32)
    labels = [
        ['1', '2', '3'],
        ['4', '5', '6'],
        ['7', '8', '9'],
        ['*', '0', '#'],
    ]
    cw = kw / 3.0
    rh = kw / 4.0
    for r in range(4):
        for c in range(3):
            x0, x1 = int(c * cw), int((c + 1) * cw)
            # Blender UV v=1 is top row (row 0 = 1,2,3)
            y1 = int(kw - r * rh)
            y0 = int(kw - (r + 1) * rh)
            lab = labels[r][c]
            # Keycap face color (star red accent, hash green accent, digits charcoal rubber)
            if lab == '*':
                kcol = np.array([0.48, 0.12, 0.11], dtype=np.float32)
            elif lab == '#':
                kcol = np.array([0.12, 0.38, 0.19], dtype=np.float32)
            else:
                kcol = np.array([0.23, 0.24, 0.27], dtype=np.float32)
            _draw_rect(kp, x0 + 14, y0 + 14, x1 - 14, y1 - 14, kcol)
            # Subtle inner highlight border
            _draw_rect(kp, x0 + 20, y1 - 24, x1 - 20, y1 - 18, kcol * 1.25)
            _draw_text(kp, lab, (x0 + x1) * 0.5, (y0 + y1) * 0.5, 22,
                       np.array([0.94, 0.95, 0.92], dtype=np.float32), spacing=2)
    p_kp = decal_dir / 'c4_keypad_bc.png'
    save_image_array(kp, p_kp, 'sRGB')
    paths['c4_keypad_bc'] = str(p_kp)

    # 3. Ordnance Band Stencils (2048x256 wrapped around cylinder equator/band — ZERO text overlap!)
    def make_band_tex(fname, bg_rgb, fg_rgb, text, repeats=2, text_scale=7):
        bw, bh = 2048, 256
        arr = np.zeros((bh, bw, 3), dtype=np.float32)
        arr[:, :] = np.array(bg_rgb, dtype=np.float32)
        # Subtle edge wear darkening lines
        _draw_rect(arr, 0, 0, bw, 16, np.array(bg_rgb) * 0.72)
        _draw_rect(arr, 0, bh - 16, bw, bh, np.array(bg_rgb) * 0.72)
        # Center each repeat strictly within its half-width cell!
        for i in range(repeats):
            cx = bw * (i + 0.5) / repeats
            _draw_text(arr, text, cx, bh * 0.5, text_scale, np.array(fg_rgb, dtype=np.float32), spacing=2)
        p = decal_dir / fname
        save_image_array(arr, p, 'sRGB')
        return str(p)

    paths['he_band'] = make_band_tex('he_band.png', (0.92, 0.74, 0.08), (0.08, 0.08, 0.07), 'M67 COMP-B', repeats=2, text_scale=11)
    paths['smoke_band'] = make_band_tex('smoke_band.png', (0.14, 0.68, 0.70), (0.95, 0.97, 0.97), 'M18 SMOKE', repeats=2, text_scale=11)
    paths['flash_band'] = make_band_tex('flash_band.png', (0.16, 0.42, 0.86), (0.95, 0.97, 0.99), 'M84 STUN', repeats=2, text_scale=11)
    return paths


# ---------------------------------------------------------------------------
# Procedural Cycles PBR Materials (Baked to 2K PNGs!)
# ---------------------------------------------------------------------------
# key -> (base_srgb, metallic, r_lo, r_hi, wear_srgb, nscale, brush_axis, bump_str, style)
MAT_DEFS = {
    'CastOD':       ((0.36, 0.44, 0.25), 0.08, 0.56, 0.72, (0.54, 0.60, 0.48), 4.0, (2.8, 2.8, 2.8), 0.22, 'cast'),
    'HEYellow':     ((0.88, 0.72, 0.14), 0.05, 0.42, 0.56, (0.48, 0.46, 0.40), 2.8, (2.0, 2.0, 2.0), 0.05, 'paint'),
    'AluminumFuse': ((0.74, 0.77, 0.80), 0.92, 0.34, 0.46, (0.88, 0.90, 0.92), 3.4, (1.0, 16.0, 1.0), 0.04, 'metal'),
    'SpoonSteel':   ((0.42, 0.47, 0.39), 0.48, 0.38, 0.50, (0.72, 0.75, 0.77), 4.0, (1.2, 16.0, 1.2), 0.04, 'metal'),
    'PinSteel':     ((0.80, 0.82, 0.85), 0.96, 0.18, 0.28, (0.94, 0.95, 0.97), 2.4, (1.0, 10.0, 1.0), 0.03, 'metal'),
    'Brass':        ((0.84, 0.66, 0.26), 0.94, 0.22, 0.34, (0.94, 0.80, 0.48), 2.4, (1.0, 8.0, 1.0), 0.04, 'metal'),
    'CharcoalStl':  ((0.36, 0.39, 0.42), 0.36, 0.44, 0.58, (0.64, 0.67, 0.70), 3.6, (1.5, 8.0, 1.5), 0.07, 'paint'),
    'Gunmetal':     ((0.46, 0.49, 0.54), 0.82, 0.30, 0.44, (0.80, 0.83, 0.86), 3.2, (1.0, 12.0, 1.0), 0.04, 'metal'),
    'DarkSteel':    ((0.31, 0.34, 0.38), 0.78, 0.34, 0.48, (0.68, 0.72, 0.76), 3.0, (1.0, 10.0, 1.0), 0.04, 'metal'),
    'VentDark':     ((0.05, 0.055, 0.065), 0.35, 0.82, 0.94, (0.14, 0.15, 0.16), 3.0, (2.0, 2.0, 2.0), 0.08, 'cast'),
    'SmokeTeal':    ((0.12, 0.62, 0.64), 0.06, 0.42, 0.56, (0.52, 0.60, 0.62), 2.6, (2.0, 2.0, 2.0), 0.05, 'paint'),
    'FlashBlue':    ((0.14, 0.35, 0.62), 0.08, 0.38, 0.52, (0.52, 0.60, 0.72), 2.6, (2.0, 2.0, 2.0), 0.05, 'paint'),
    'DuckTape':     ((0.20, 0.21, 0.22), 0.04, 0.34, 0.48, (0.34, 0.35, 0.36), 6.0, (1.0, 22.0, 1.0), 0.22, 'fabric'),
    'WickCloth':    ((0.76, 0.69, 0.55), 0.00, 0.84, 0.96, (0.86, 0.80, 0.68), 8.0, (8.0, 8.0, 8.0), 0.38, 'fabric'),
    'WickSoaked':   ((0.40, 0.29, 0.17), 0.00, 0.48, 0.62, (0.52, 0.40, 0.25), 8.0, (8.0, 8.0, 8.0), 0.32, 'fabric'),
    'C4Olive':      ((0.37, 0.41, 0.28), 0.00, 0.70, 0.84, (0.50, 0.53, 0.40), 5.2, (3.6, 3.6, 3.6), 0.16, 'cast'),
    'C4Strap':      ((0.24, 0.25, 0.21), 0.00, 0.80, 0.92, (0.38, 0.39, 0.33), 7.0, (2.0, 16.0, 2.0), 0.30, 'fabric'),
    'TanWeb':       ((0.54, 0.48, 0.35), 0.00, 0.82, 0.94, (0.66, 0.60, 0.48), 7.0, (2.0, 16.0, 2.0), 0.28, 'fabric'),
    'BlackPlastic': ((0.14, 0.15, 0.16), 0.04, 0.44, 0.58, (0.30, 0.32, 0.34), 4.2, (2.6, 2.6, 2.6), 0.06, 'grip'),
    'RubberGrip':   ((0.11, 0.115, 0.125), 0.00, 0.68, 0.84, (0.25, 0.26, 0.28), 5.6, (3.5, 3.5, 3.5), 0.18, 'grip'),
    'WireRed':      ((0.78, 0.14, 0.10), 0.02, 0.36, 0.50, (0.90, 0.32, 0.28), 3.0, (1.5, 1.5, 1.5), 0.04, 'paint'),
    'WireYellow':   ((0.92, 0.68, 0.08), 0.02, 0.38, 0.52, (0.98, 0.80, 0.30), 3.0, (1.5, 1.5, 1.5), 0.04, 'paint'),
    'WireBlack':    ((0.12, 0.125, 0.135), 0.02, 0.40, 0.54, (0.28, 0.29, 0.31), 3.0, (1.5, 1.5, 1.5), 0.04, 'paint'),
    'WireWhite':    ((0.84, 0.83, 0.78), 0.00, 0.44, 0.58, (0.92, 0.91, 0.86), 3.0, (1.5, 1.5, 1.5), 0.04, 'paint'),
    'PouchOlive':   ((0.36, 0.42, 0.27), 0.00, 0.82, 0.94, (0.50, 0.56, 0.40), 7.5, (6.0, 6.0, 6.0), 0.32, 'cordura'),
    'PouchTrim':    ((0.22, 0.25, 0.17), 0.00, 0.82, 0.94, (0.36, 0.39, 0.30), 8.0, (6.0, 6.0, 6.0), 0.28, 'cordura'),
    'CarabinerBlu': ((0.22, 0.50, 0.78), 0.88, 0.22, 0.36, (0.70, 0.82, 0.94), 2.4, (1.0, 10.0, 1.0), 0.04, 'metal'),
}


def make_mix_rgba(nodes, links, fac_out, col_a, col_b, blend='MIX', loc=(0, 0)):
    n = nodes.new('ShaderNodeMix')
    n.data_type = 'RGBA'
    n.blend_type = blend
    n.clamp_factor = True
    n.location = loc
    if isinstance(fac_out, (int, float)):
        n.inputs[0].default_value = float(fac_out)
    else:
        links.new(fac_out, n.inputs[0])
    if isinstance(col_a, (tuple, list)):
        n.inputs[6].default_value = (*col_a[:3], 1.0)
    else:
        links.new(col_a, n.inputs[6])
    if isinstance(col_b, (tuple, list)):
        n.inputs[7].default_value = (*col_b[:3], 1.0)
    else:
        links.new(col_b, n.inputs[7])
    return n.outputs[2]


def make_decal_mat(name, bc_path, em_path=None, em_str=0.0, rough=0.35, metal=0.0, coat=0.0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nodes = nt.nodes
    links = nt.links
    nodes.clear()
    out = nodes.new('ShaderNodeOutputMaterial')
    out.location = (520, 0)
    bsdf = nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.location = (200, 0)
    links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])

    # Use explicit 'DecalUV' map (preserved before baking into unified UV0!)
    uv_node = nodes.new('ShaderNodeUVMap')
    uv_node.uv_map = 'DecalUV'
    uv_node.location = (-560, 0)

    img_bc = bpy.data.images.load(bc_path, check_existing=True)
    img_bc.colorspace_settings.name = 'sRGB'
    tex_bc = nodes.new('ShaderNodeTexImage')
    tex_bc.image = img_bc
    tex_bc.extension = 'CLIP' if 'keypad' in name.lower() or 'lcd' in name.lower() else 'REPEAT'
    tex_bc.location = (-280, 140)
    links.new(uv_node.outputs['UV'], tex_bc.inputs['Vector'])
    links.new(tex_bc.outputs['Color'], bsdf.inputs['Base Color'])

    bsdf.inputs['Roughness'].default_value = rough
    bsdf.inputs['Metallic'].default_value = metal
    if 'Coat Weight' in bsdf.inputs and coat > 0.0:
        bsdf.inputs['Coat Weight'].default_value = coat
        bsdf.inputs['Coat Roughness'].default_value = 0.05

    if em_path:
        img_em = bpy.data.images.load(em_path, check_existing=True)
        img_em.colorspace_settings.name = 'sRGB'
        tex_em = nodes.new('ShaderNodeTexImage')
        tex_em.image = img_em
        tex_em.extension = 'CLIP'
        tex_em.location = (-280, -180)
        links.new(uv_node.outputs['UV'], tex_em.inputs['Vector'])
        links.new(tex_em.outputs['Color'], bsdf.inputs['Emission Color'])
        bsdf.inputs['Emission Strength'].default_value = em_str
    return mat


def build_materials(decal_paths):
    mats = {}
    for name, spec in MAT_DEFS.items():
        base_srgb, met, r_lo, r_hi, wear_srgb, nscale, brush_axis, bump_str, style = spec
        base_lin = srgb_to_lin(base_srgb)
        wear_lin = srgb_to_lin(wear_srgb)

        mat = bpy.data.materials.new(name)
        mat.use_nodes = True
        nt = mat.node_tree
        nodes = nt.nodes
        links = nt.links
        nodes.clear()
        out = nodes.new('ShaderNodeOutputMaterial')
        out.location = (760, 0)
        bsdf = nodes.new('ShaderNodeBsdfPrincipled')
        bsdf.location = (440, 0)
        links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])

        tc = nodes.new('ShaderNodeTexCoord')
        tc.location = (-1160, 0)
        mp = nodes.new('ShaderNodeMapping')
        mp.location = (-960, 0)
        mp.inputs['Scale'].default_value = brush_axis
        links.new(tc.outputs['Object'], mp.inputs['Vector'])

        n_fine = nodes.new('ShaderNodeTexNoise')
        n_fine.location = (-740, 120)
        n_fine.inputs['Scale'].default_value = nscale * 1.4
        n_fine.inputs['Detail'].default_value = 9.0
        n_fine.inputs['Roughness'].default_value = 0.60
        links.new(mp.outputs['Vector'], n_fine.inputs['Vector'])

        n_macro = nodes.new('ShaderNodeTexNoise')
        n_macro.location = (-740, -140)
        n_macro.inputs['Scale'].default_value = 0.9
        n_macro.inputs['Detail'].default_value = 8.0
        n_macro.inputs['Roughness'].default_value = 0.62
        links.new(tc.outputs['Object'], n_macro.inputs['Vector'])

        # Edge wear strictly on crisp geometric bevels
        geo = nodes.new('ShaderNodeNewGeometry')
        geo.location = (-960, 360)
        ao = nodes.new('ShaderNodeAmbientOcclusion')
        ao.location = (-740, 420)
        ao.samples = 8
        ao.inputs['Distance'].default_value = 1.6

        # Replace vertex-interpolated Pointiness on metals/boolean shells with crisp clean subtle AO + brushing
        # (eliminates triangular zebra streaking on boolean-perforated cylinders like M84!)
        if style == 'metal':
            edge_fac = None
        else:
            edge_sub = nodes.new('ShaderNodeMath')
            edge_sub.operation = 'SUBTRACT'
            edge_sub.inputs[1].default_value = 0.548
            edge_sub.location = (-560, 340)
            links.new(geo.outputs['Pointiness'], edge_sub.inputs[0])
            edge_pos = nodes.new('ShaderNodeMath')
            edge_pos.operation = 'MAXIMUM'
            edge_pos.inputs[1].default_value = 0.0
            edge_pos.location = (-440, 340)
            links.new(edge_sub.outputs[0], edge_pos.inputs[0])
            edge_mul = nodes.new('ShaderNodeMath')
            edge_mul.operation = 'MULTIPLY'
            edge_mul.location = (-320, 340)
            links.new(edge_pos.outputs[0], edge_mul.inputs[0])
            links.new(n_macro.outputs['Fac'], edge_mul.inputs[1])
            edge_ramp = nodes.new('ShaderNodeValToRGB')
            edge_ramp.location = (-180, 340)
            edge_ramp.color_ramp.elements[0].position = 0.022
            edge_ramp.color_ramp.elements[1].position = 0.044
            links.new(edge_mul.outputs[0], edge_ramp.inputs['Fac'])
            edge_fac = edge_ramp.outputs['Color']

        # Woven cloth / TRUE bi-directional 1000D Cordura basket-weave!
        weave_out = None
        if style == 'cordura':
            chk = nodes.new('ShaderNodeTexChecker')
            chk.inputs['Scale'].default_value = 32.0
            chk.inputs['Color1'].default_value = (0.30, 0.30, 0.30, 1.0)
            chk.inputs['Color2'].default_value = (0.72, 0.72, 0.72, 1.0)
            chk.location = (-740, -400)
            links.new(tc.outputs['Object'], chk.inputs['Vector'])
            wmix = nodes.new('ShaderNodeMix')
            wmix.data_type = 'FLOAT'
            wmix.inputs[0].default_value = 0.42
            wmix.location = (-500, -420)
            links.new(chk.outputs['Fac'], wmix.inputs[2])
            links.new(n_fine.outputs['Fac'], wmix.inputs[3])
            weave_out = wmix.outputs[0]
        elif style == 'fabric':
            w1 = nodes.new('ShaderNodeTexWave')
            w1.wave_type = 'BANDS'
            w1.bands_direction = 'X'
            w1.inputs['Scale'].default_value = 28.0
            w1.inputs['Distortion'].default_value = 0.6
            w1.location = (-740, -360)
            links.new(tc.outputs['Object'], w1.inputs['Vector'])
            w2 = nodes.new('ShaderNodeTexWave')
            w2.wave_type = 'BANDS'
            w2.bands_direction = 'Y'
            w2.inputs['Scale'].default_value = 28.0
            w2.inputs['Distortion'].default_value = 0.6
            w2.location = (-740, -560)
            links.new(tc.outputs['Object'], w2.inputs['Vector'])
            wmix = nodes.new('ShaderNodeMix')
            wmix.data_type = 'FLOAT'
            wmix.inputs[0].default_value = 0.5
            wmix.location = (-500, -420)
            links.new(w1.outputs['Fac'], wmix.inputs[2])
            links.new(w2.outputs['Fac'], wmix.inputs[3])
            weave_out = wmix.outputs[0]

        col_dark = tuple(c * 0.86 for c in base_lin)
        col_light = tuple(min(1.0, c * 1.12) for c in base_lin)
        src_var = weave_out if weave_out is not None else n_fine.outputs['Fac']
        base_var = make_mix_rgba(nodes, links, src_var, col_dark, col_light, loc=(-260, 120))

        # Subtle crevice AO
        ao_map = nodes.new('ShaderNodeMapRange')
        ao_map.location = (-360, 500)
        ao_map.inputs['From Min'].default_value = 0.12
        ao_map.inputs['From Max'].default_value = 1.0
        ao_map.inputs['To Min'].default_value = 0.68
        ao_map.inputs['To Max'].default_value = 1.0
        links.new(ao.outputs['AO'], ao_map.inputs['Value'])
        base_ao = make_mix_rgba(nodes, links, 1.0, base_var, ao_map.outputs['Result'], blend='MULTIPLY', loc=(60, 120))

        if edge_fac is not None:
            final_col = make_mix_rgba(nodes, links, edge_fac, base_ao, wear_lin, loc=(240, 160))
            links.new(final_col, bsdf.inputs['Base Color'])
        else:
            links.new(base_ao, bsdf.inputs['Base Color'])

        if style in ('paint', 'cast') and edge_fac is not None:
            m_map = nodes.new('ShaderNodeMapRange')
            m_map.location = (200, -20)
            m_map.inputs['To Min'].default_value = met
            m_map.inputs['To Max'].default_value = 0.88 if style == 'paint' else 0.35
            links.new(edge_fac, m_map.inputs['Value'])
            links.new(m_map.outputs['Result'], bsdf.inputs['Metallic'])
        else:
            bsdf.inputs['Metallic'].default_value = met

        r_map = nodes.new('ShaderNodeMapRange')
        r_map.location = (20, -180)
        r_map.inputs['To Min'].default_value = r_lo
        r_map.inputs['To Max'].default_value = r_hi
        links.new(n_fine.outputs['Fac'], r_map.inputs['Value'])
        if edge_fac is not None:
            r_edge = nodes.new('ShaderNodeMix')
            r_edge.data_type = 'FLOAT'
            r_edge.location = (220, -180)
            links.new(edge_fac, r_edge.inputs[0])
            links.new(r_map.outputs['Result'], r_edge.inputs[2])
            r_edge.inputs[3].default_value = max(0.14, r_lo * 0.72)
            links.new(r_edge.outputs[0], bsdf.inputs['Roughness'])
        else:
            links.new(r_map.outputs['Result'], bsdf.inputs['Roughness'])

        if 'Coat Weight' in bsdf.inputs and style == 'paint':
            bsdf.inputs['Coat Weight'].default_value = 0.22
            bsdf.inputs['Coat Roughness'].default_value = 0.26

        if bump_str > 0.0:
            bump = nodes.new('ShaderNodeBump')
            bump.location = (220, -360)
            bump.inputs['Strength'].default_value = bump_str
            bump.inputs['Distance'].default_value = 0.06
            links.new(weave_out if weave_out is not None else n_fine.outputs['Fac'], bump.inputs['Height'])
            links.new(bump.outputs['Normal'], bsdf.inputs['Normal'])

        mats[name] = mat

    # Crisp vector decal materials (mapped via DecalUV!)
    mats['C4LCD'] = make_decal_mat('C4LCD', decal_paths['c4_lcd_bc'], decal_paths['c4_lcd_em'],
                                   em_str=3.6, rough=0.14, metal=0.0, coat=0.45)
    mats['C4Keypad'] = make_decal_mat('C4Keypad', decal_paths['c4_keypad_bc'], rough=0.58, metal=0.0)
    if 'c4_block' in decal_paths:
        mats['C4Block'] = make_decal_mat('C4Block', decal_paths['c4_block'], rough=0.74, metal=0.0)
    if 'molotov_wick' in decal_paths:
        mats['WickGrad'] = make_decal_mat('WickGrad', decal_paths['molotov_wick'], rough=0.88, metal=0.0)
    mats['HEBand'] = make_decal_mat('HEBand', decal_paths['he_band'], rough=0.46, metal=0.05)
    mats['SmokeBand'] = make_decal_mat('SmokeBand', decal_paths['smoke_band'], rough=0.46, metal=0.05)
    mats['FlashBand'] = make_decal_mat('FlashBand', decal_paths['flash_band'], rough=0.42, metal=0.06)

    # Molotov real refractive glass & crystal-clear honey-amber gasoline!
    glass = bpy.data.materials.new('MolotovGlass')
    glass.use_nodes = True
    gb = glass.node_tree.nodes.get('Principled BSDF')
    gb.inputs['Base Color'].default_value = (*srgb_to_lin((0.86, 0.95, 0.84)), 1.0)
    gb.inputs['Roughness'].default_value = 0.025
    gb.inputs['Metallic'].default_value = 0.0
    gb.inputs['IOR'].default_value = 1.50
    if 'Transmission Weight' in gb.inputs:
        gb.inputs['Transmission Weight'].default_value = 0.97
    if 'Coat Weight' in gb.inputs:
        gb.inputs['Coat Weight'].default_value = 0.50
        gb.inputs['Coat Roughness'].default_value = 0.04
    mats['MolotovGlass'] = glass

    # Molotov real refractive glass & crystal-clear golden-amber fuel!
    liq = bpy.data.materials.new('MolotovLiquid')
    liq.use_nodes = True
    lb = liq.node_tree.nodes.get('Principled BSDF')
    lb.inputs['Base Color'].default_value = (*srgb_to_lin((0.99, 0.62, 0.14)), 1.0)
    lb.inputs['Roughness'].default_value = 0.015
    lb.inputs['Metallic'].default_value = 0.0
    lb.inputs['IOR'].default_value = 1.35
    if 'Transmission Weight' in lb.inputs:
        lb.inputs['Transmission Weight'].default_value = 0.96
    if 'Coat Weight' in lb.inputs:
        lb.inputs['Coat Weight'].default_value = 0.0
    mats['MolotovLiquid'] = liq

    return mats


# ---------------------------------------------------------------------------
# Clean Manifold Geometry Builder with Explicit DecalUV Support
# ---------------------------------------------------------------------------
class GeoBuilder:
    def __init__(self):
        self.v = []
        self.f = []
        self.m = []
        self.duv = []  # per-face list of (u, v) tuples in DecalUV (or None)

    def add_bm(self, bm, mat, edge_bevel=0.0, segs=2, angle_min=0.58, decal_uv_fn=None):
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        if edge_bevel > 0.0:
            edges = [e for e in bm.edges if e.is_manifold and e.calc_face_angle(0.0) > angle_min]
            if edges:
                bmesh.ops.bevel(bm, geom=edges, offset=edge_bevel, segments=segs,
                                profile=0.55, affect='EDGES', clamp_overlap=True)
        bm.verts.ensure_lookup_table()
        bm.verts.index_update()
        base = len(self.v)
        self.v.extend([tuple(v.co) for v in bm.verts])
        for poly in bm.faces:
            if poly.calc_area() > 1e-8:
                self.f.append(tuple(base + v.index for v in poly.verts))
                self.m.append(mat)
                if decal_uv_fn is not None:
                    self.duv.append([decal_uv_fn(v.co) for v in poly.verts])
                else:
                    self.duv.append(None)
        bm.free()

    def box(self, cx, cy, cz, sx, sy, sz, mat, bevel=0.08, segs=2, rot=None):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        mx = Matrix.Diagonal((sx, sy, sz, 1.0))
        if rot is not None:
            mx = Euler(rot, 'XYZ').to_matrix().to_4x4() @ mx
        mx = Matrix.Translation((cx, cy, cz)) @ mx
        bmesh.ops.transform(bm, matrix=mx, verts=bm.verts[:])
        self.add_bm(bm, mat, edge_bevel=bevel, segs=segs)

    def decal_quad(self, p0, p1, p2, p3, mat, thickness=0.04, normal_offset=0.0):
        """Crisp outward-facing decal card (solid thin slab so zero non-manifold edges!)."""
        v0, v1, v2, v3 = Vector(p0), Vector(p1), Vector(p2), Vector(p3)
        nrm = (v1 - v0).cross(v3 - v0).normalized()
        v0 += nrm * normal_offset
        v1 += nrm * normal_offset
        v2 += nrm * normal_offset
        v3 += nrm * normal_offset
        b0, b1, b2, b3 = [p - nrm * thickness for p in (v0, v1, v2, v3)]
        base = len(self.v)
        self.v.extend([tuple(p) for p in (v0, v1, v2, v3, b0, b1, b2, b3)])
        # Front face (0,1,2,3) gets exact [0..1] DecalUV!
        self.f.append((base + 0, base + 1, base + 2, base + 3))
        self.m.append(mat)
        self.duv.append([(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)])
        # Back & sides (closed manifold solid)
        sides = [
            (base + 7, base + 6, base + 5, base + 4),
            (base + 0, base + 4, base + 5, base + 1),
            (base + 1, base + 5, base + 6, base + 2),
            (base + 2, base + 6, base + 7, base + 3),
            (base + 3, base + 7, base + 4, base + 0),
        ]
        for fc in sides:
            self.f.append(fc)
            self.m.append('BlackPlastic')
            self.duv.append(None)

    def decal_band_z(self, cx, cy, z0, z1, r_in, r_out, mat, n=36):
        """Cylindrical closed band around Z with exact wraparound DecalUV [0..1]x[0..1]."""
        bm = bmesh.new()
        angs = [tau * i / n for i in range(n)]
        bo = [bm.verts.new((cx + r_out * cos(a), cy + r_out * sin(a), z0)) for a in angs]
        to = [bm.verts.new((cx + r_out * cos(a), cy + r_out * sin(a), z1)) for a in angs]
        bi = [bm.verts.new((cx + r_in * cos(a), cy + r_in * sin(a), z0)) for a in angs]
        ti = [bm.verts.new((cx + r_in * cos(a), cy + r_in * sin(a), z1)) for a in angs]
        base = len(self.v)
        pts = [tuple(v.co) for v in (bo + to + bi + ti)]
        self.v.extend(pts)
        for i in range(n):
            j = (i + 1) % n
            u0 = i / n
            u1 = (i + 1) / n
            # Outer stencil face
            self.f.append((base + i, base + j, base + n + j, base + n + i))
            self.m.append(mat)
            self.duv.append([(u0, 0.0), (u1, 0.0), (u1, 1.0), (u0, 1.0)])
            # Inner + caps
            self.f.append((base + 3 * n + i, base + 3 * n + j, base + 2 * n + j, base + 2 * n + i))
            self.m.append(mat)
            self.duv.append([(u0, 0.0), (u1, 0.0), (u1, 0.0), (u0, 0.0)])
            self.f.append((base + n + i, base + n + j, base + 3 * n + j, base + 3 * n + i))
            self.m.append(mat)
            self.duv.append([(u0, 1.0), (u1, 1.0), (u1, 1.0), (u0, 1.0)])
            self.f.append((base + 2 * n + i, base + 2 * n + j, base + j, base + i))
            self.m.append(mat)
            self.duv.append([(u0, 0.0), (u1, 0.0), (u1, 0.0), (u0, 0.0)])
        bm.free()

    def lathe_z(self, profile_rz, mat, n=36, cx=0.0, cy=0.0, cap_bot=True, cap_top=True,
                bevel=0.0, segs=1, close_loop=False):
        """Revolve (r, z) profile around Z axis as clean closed manifold."""
        bm = bmesh.new()
        rings = []
        for r, z in profile_rz:
            rr = max(0.015, r)
            rings.append([bm.verts.new((cx + rr * cos(tau * i / n), cy + rr * sin(tau * i / n), z)) for i in range(n)])
        pairs = list(zip(rings[:-1], rings[1:]))
        if close_loop:
            pairs.append((rings[-1], rings[0]))
        for a, b in pairs:
            for i in range(n):
                j = (i + 1) % n
                bm.faces.new([a[i], a[j], b[j], b[i]])
        if not close_loop:
            if cap_bot:
                bm.faces.new(list(reversed(rings[0])))
            if cap_top:
                bm.faces.new(rings[-1])
        self.add_bm(bm, mat, edge_bevel=bevel, segs=segs, angle_min=0.72)

    def cyl(self, cx, cy, cz, length, r_outer, r_inner=0.0, mat='Gunmetal',
            n=28, axis='Z', bevel=0.04, segs=1, phase=0.0, r_outer2=None, r_inner2=None, rot=None):
        ro2 = r_outer if r_outer2 is None else r_outer2
        ri2 = r_inner if r_inner2 is None else r_inner2
        half = length * 0.5
        bm = bmesh.new()
        angs = [phase + tau * i / n for i in range(n)]
        if r_inner <= 1e-5 and ri2 <= 1e-5:
            r0 = [bm.verts.new((-half, r_outer * cos(a), r_outer * sin(a))) for a in angs]
            r1 = [bm.verts.new((half, ro2 * cos(a), ro2 * sin(a))) for a in angs]
            for i in range(n):
                j = (i + 1) % n
                bm.faces.new([r0[i], r1[i], r1[j], r0[j]])
            bm.faces.new(list(reversed(r0)))
            bm.faces.new(r1)
        else:
            ri0 = max(0.02, r_inner)
            ri1 = max(0.02, ri2)
            o0 = [bm.verts.new((-half, r_outer * cos(a), r_outer * sin(a))) for a in angs]
            o1 = [bm.verts.new((half, ro2 * cos(a), ro2 * sin(a))) for a in angs]
            i0 = [bm.verts.new((-half, ri0 * cos(a), ri0 * sin(a))) for a in angs]
            i1 = [bm.verts.new((half, ri1 * cos(a), ri1 * sin(a))) for a in angs]
            for i in range(n):
                j = (i + 1) % n
                bm.faces.new([o0[i], o1[i], o1[j], o0[j]])
                bm.faces.new([i1[i], i0[i], i0[j], i1[j]])
                bm.faces.new([o0[i], o0[j], i0[j], i0[i]])
                bm.faces.new([o1[j], o1[i], i1[i], i1[j]])
        xf = Matrix.Identity(4)
        if axis == 'Y':
            xf = Matrix.Rotation(pi * 0.5, 4, 'Z')
        elif axis == 'Z':
            xf = Matrix.Rotation(-pi * 0.5, 4, 'Y')
        if rot is not None:
            xf = Euler(rot, 'XYZ').to_matrix().to_4x4() @ xf
        xf = Matrix.Translation((cx, cy, cz)) @ xf
        bmesh.ops.transform(bm, matrix=xf, verts=bm.verts[:])
        self.add_bm(bm, mat, edge_bevel=bevel, segs=segs, angle_min=0.72)

    def prism_xz(self, pts_xz, y0, y1, mat, bevel=0.05, segs=1, xform=None):
        bm = bmesh.new()
        n = len(pts_xz)
        v0 = [bm.verts.new((x, y0, z)) for (x, z) in pts_xz]
        v1 = [bm.verts.new((x, y1, z)) for (x, z) in pts_xz]
        bm.faces.new(v0)
        bm.faces.new(list(reversed(v1)))
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new([v0[i], v0[j], v1[j], v1[i]])
        if xform is not None:
            bmesh.ops.transform(bm, matrix=xform, verts=bm.verts[:])
        self.add_bm(bm, mat, edge_bevel=bevel, segs=segs)

    def pipe(self, pts, r, mat, n=12, closed=False):
        """Swept cylindrical wire/ring/handle along polyline (open or closed loop!)."""
        bm = bmesh.new()
        rings = []
        cnt = len(pts)
        prev_b1 = None
        for idx, p in enumerate(pts):
            pv = Vector(p)
            if closed:
                p_prev = Vector(pts[(idx - 1) % cnt])
                p_next = Vector(pts[(idx + 1) % cnt])
                t = (p_next - p_prev).normalized()
            elif idx == 0:
                t = (Vector(pts[1]) - pv).normalized()
            elif idx == cnt - 1:
                t = (pv - Vector(pts[-2])).normalized()
            else:
                t = (Vector(pts[idx + 1]) - Vector(pts[idx - 1])).normalized()
            if prev_b1 is None:
                up = Vector((0, 0, 1)) if abs(t.z) < 0.9 else Vector((0, 1, 0))
                b1 = t.cross(up).normalized()
            else:
                # Parallel transport frame so closed rings never twist!
                b1 = (prev_b1 - t * prev_b1.dot(t))
                if b1.length < 1e-5:
                    up = Vector((0, 0, 1)) if abs(t.z) < 0.9 else Vector((0, 1, 0))
                    b1 = t.cross(up).normalized()
                else:
                    b1.normalize()
            b2 = t.cross(b1).normalized()
            prev_b1 = b1
            rings.append([bm.verts.new(pv + (b1 * cos(tau * k / n) + b2 * sin(tau * k / n)) * r) for k in range(n)])
        pairs = list(zip(rings[:-1], rings[1:]))
        if closed:
            pairs.append((rings[-1], rings[0]))
        for a, b in pairs:
            for k in range(n):
                j = (k + 1) % n
                bm.faces.new([a[k], b[k], b[j], a[j]])
        if not closed:
            bm.faces.new(list(reversed(rings[0])))
            bm.faces.new(rings[-1])
        self.add_bm(bm, mat, edge_bevel=0.0, segs=1)

    def strap_loop(self, cx, cy, cz, sx, sy, sz, thick, mat, corner_r=0.35, axis='X'):
        """Tight rectangular webbing strap wrapping snugly around a box of size (sx, sy, sz) along axis."""
        # Profile around loop in (y, z) if axis=='X' or (x, z) if axis=='Y'
        hy, hz = (sy * 0.5 + thick * 0.5, sz * 0.5 + thick * 0.5) if axis == 'X' else (sx * 0.5 + thick * 0.5, sz * 0.5 + thick * 0.5)
        w = sx if axis == 'X' else sy
        hw = w * 0.5
        cr = min(corner_r, hy * 0.4, hz * 0.4)
        corners = [(hy - cr, hz - cr, 0), (-hy + cr, hz - cr, 90),
                   (-hy + cr, -hz + cr, 180), (hy - cr, -hz + cr, 270)]
        ring_2d = []
        for ox, oz, start_deg in corners:
            for s in range(4):
                a = radians(start_deg + s * 30.0)
                ring_2d.append((ox + cr * cos(a), oz + cr * sin(a)))
        n = len(ring_2d)
        bm = bmesh.new()
        o0, o1, i0, i1 = [], [], [], []
        for idx, (u, v) in enumerate(ring_2d):
            pu, pv = ring_2d[(idx - 1) % n]
            nu, nv = ring_2d[(idx + 1) % n]
            du, dv = nu - pu, nv - pv
            ln = sqrt(du * du + dv * dv) + 1e-8
            # Outward normal for CCW loop
            no_u, no_v = dv / ln, -du / ln
            uo, vo = u + no_u * thick * 0.5, v + no_v * thick * 0.5
            ui, vi = u - no_u * thick * 0.5, v - no_v * thick * 0.5
            if axis == 'X':
                o0.append(bm.verts.new((cx - hw, cy + uo, cz + vo)))
                o1.append(bm.verts.new((cx + hw, cy + uo, cz + vo)))
                i0.append(bm.verts.new((cx - hw, cy + ui, cz + vi)))
                i1.append(bm.verts.new((cx + hw, cy + ui, cz + vi)))
            else:
                o0.append(bm.verts.new((cx + uo, cy - hw, cz + vo)))
                o1.append(bm.verts.new((cx + uo, cy + hw, cz + vo)))
                i0.append(bm.verts.new((cx + ui, cy - hw, cz + vi)))
                i1.append(bm.verts.new((cx + ui, cy + hw, cz + vi)))
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new([o0[i], o1[i], o1[j], o0[j]])
            bm.faces.new([i1[i], i0[i], i0[j], i1[j]])
            bm.faces.new([o0[i], o0[j], i0[j], i0[i]])
            bm.faces.new([o1[j], o1[i], i1[i], i1[j]])
        self.add_bm(bm, mat, edge_bevel=0.03, segs=1, angle_min=0.75)

    def to_object(self, name, mats, pivot=(0.0, 0.0, 0.0)):
        me = bpy.data.meshes.new(name)
        pv = Vector(pivot)
        me.from_pydata([Vector(p) - pv for p in self.v], [], self.f)
        me.update()
        used = []
        seen = set()
        for mname in self.m:
            if mname not in seen:
                seen.add(mname)
                used.append(mname)
        idx_map = {k: i for i, k in enumerate(used)}
        for k in used:
            me.materials.append(mats[k])
        for poly, mname in zip(me.polygons, self.m):
            poly.material_index = idx_map[mname]
            poly.use_smooth = True

        # Store explicit DecalUV layer for stencil/keypad/LCD baking!
        duv_layer = me.uv_layers.new(name='DecalUV')
        for poly, dlist in zip(me.polygons, self.duv):
            if dlist is not None and len(dlist) == len(poly.loop_indices):
                for li, uv in zip(poly.loop_indices, dlist):
                    duv_layer.data[li].uv = uv
            else:
                for li in poly.loop_indices:
                    duv_layer.data[li].uv = (-1.0, -1.0)

        me.set_sharp_from_angle(angle=radians(36))
        obj = bpy.data.objects.new(name, me)
        obj.location = pv
        bpy.context.scene.collection.objects.link(obj)
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        wn = obj.modifiers.new('WN', 'WEIGHTED_NORMAL')
        wn.keep_sharp = True
        wn.weight = 60
        bpy.ops.object.modifier_apply(modifier=wn.name)
        return obj


def add_split_ring_and_pin(g, ear_x, ear_y, ear_z, ring_radius=0.92, pin_axis='Y', ring_side=-1, tilt_deg=34.0):
    """Realistic cotter pull pin straight through fuse ears + split wire ring hanging CLEAR of body/lid!"""
    y_eye = ear_y + ring_side * 1.18
    y_tip = ear_y - ring_side * 1.15
    g.cyl(ear_x, (y_eye + y_tip) * 0.5, ear_z, abs(y_eye - y_tip), 0.135, 0.0, mat='PinSteel', n=12, axis='Y', bevel=0.02)
    g.pipe([
        (ear_x, y_tip, ear_z),
        (ear_x + 0.18, y_tip - ring_side * 0.28, ear_z + 0.14),
        (ear_x + 0.30, y_tip - ring_side * 0.38, ear_z + 0.28),
    ], 0.08, 'PinSteel', n=8)
    # Looped eye at pull side
    eye_r = 0.25
    eye_pts = [(ear_x + eye_r * cos(tau * k / 14), y_eye + ring_side * 0.20 + eye_r * sin(tau * k / 14) * ring_side, ear_z) for k in range(14)]
    g.pipe(eye_pts, 0.09, 'PinSteel', n=8, closed=True)
    # Split ring threaded through pin eye AND angled outward by tilt_deg so ZERO clipping into lid/collar!
    hinge = Vector((ear_x, y_eye + ring_side * 0.42, ear_z))
    tilt = radians(tilt_deg) * ring_side
    ring_pts = []
    for k in range(32):
        a = tau * k / 32
        # Local ring hangs downward along -Z from (0, 0, 0) at angle a=pi/2!
        lx = ring_radius * cos(a)
        lz = -ring_radius * (1.0 - sin(a))
        # Tilt outward in Y-Z plane away from canister body!
        ry = lz * sin(-tilt) + 0.045 * sin(a * 2.0)
        rz = lz * cos(tilt)
        ring_pts.append(tuple(hinge + Vector((lx, ry, rz))))
    g.pipe(ring_pts, 0.09, 'PinSteel', n=10, closed=True)


def _smooth_polyline(ctrl, steps=5):
    out = []
    n = len(ctrl)
    for i in range(n - 1):
        p0 = Vector(ctrl[max(0, i - 1)])
        p1 = Vector(ctrl[i])
        p2 = Vector(ctrl[i + 1])
        p3 = Vector(ctrl[min(n - 1, i + 2)])
        for s in range(steps):
            t = s / steps
            t2, t3 = t * t, t * t * t
            q = 0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2
                       + (-p0 + 3 * p1 - 3 * p2 + p3) * t3)
            out.append((q.x, q.y))
    out.append(tuple(ctrl[-1]))
    return out


def add_stamped_spoon(g, spine_xz, half_w=0.76, wall=0.11, head_x=0.16, head_z=8.2, ear_h=1.08, ear_w=1.52):
    """Thin rolled sheet-metal stamped safety spoon (smooth curves + rolled side lips, zero chunky plank!)."""
    outer = _smooth_polyline(spine_xz, steps=4)
    # Build uniform thin inner offset along spine normal
    inner = []
    for i, (px, pz) in enumerate(outer):
        p_prev = Vector(outer[max(0, i - 1)])
        p_next = Vector(outer[min(len(outer) - 1, i + 1)])
        t = (p_next - p_prev)
        if t.length < 1e-6:
            t = Vector((1, 0))
        else:
            t.normalize()
        # Inward normal pointing toward grenade body center (-X / -Z)
        n_in = Vector((-t.y, t.x))
        if n_in.dot(Vector((-px, -pz))) < 0 and i > 2:
            n_in = -n_in
        inner.append((px + n_in.x * wall, pz + n_in.y * wall))
    # Build clean U-channel profile across Y (rolled side flanges hugging down slightly!)
    poly_xz = outer + list(reversed(inner))
    g.prism_xz(poly_xz, -half_w, half_w, 'SpoonSteel', bevel=0.02, segs=1)
    # Rolled side lip flanges along upper half of spoon (authentic stamped steel rigidity ribs!)
    flange_outer = outer[2:]
    flange_inner = [(x - wall * 1.4, z - wall * 0.4) for (x, z) in flange_outer]
    f_poly = flange_outer + list(reversed(flange_inner))
    for s in (-1, 1):
        y0 = s * (half_w - 0.08)
        y1 = s * half_w
        g.prism_xz(f_poly, min(y0, y1), max(y0, y1), 'SpoonSteel', bevel=0.015, segs=1)
        # Side retention ears wrapping tightly over striker head
        g.box(head_x, s * (half_w + 0.02), head_z, ear_w, 0.10, ear_h, 'SpoonSteel', bevel=0.02, segs=1)


# ---------------------------------------------------------------------------
# 1. SM_Salt_HE — Authentic M67 Cast Olive Frag Grenade (~9.0 cm tall, resting Z=0)
# ---------------------------------------------------------------------------
def build_he(g):
    # Authentic smooth cast-iron M67 apple sphere (28 cosine-spaced latitude rings -> zero polygonal chords!)
    prof = [(0.55, 0.00), (1.02, 0.03)]
    for i in range(1, 27):
        t = i / 27.0
        ang = radians(-72.0 + t * 144.0)
        r = 3.22 * cos(ang)
        z = 3.08 + 3.08 * sin(ang)
        if z < 0.04:
            continue
        if r < 1.02 and z > 5.0:
            break
        # Single subtle cast equatorial seam recess (real M67 halves join cleanly at midplane!)
        if abs(z - 3.08) < 0.14:
            r -= 0.05
        prof.append((r, z))
    prof.append((1.02, 6.18))
    g.lathe_z(prof, 'CastOD', n=56, cap_bot=True, cap_top=True, bevel=0.0)
    # Bottom cast fill plug slightly recessed
    g.cyl(0.0, 0.0, 0.06, 0.12, 0.56, 0.0, mat='CastOD', n=28, bevel=0.02)

    # Crisp matte safety-yellow HE stencil band (exact spherical tangent fit!)
    n = 48
    z0, z1 = 4.44, 5.00
    r0_in, r0_out = 2.83, 2.94
    r1_in, r1_out = 2.46, 2.57
    angs = [tau * i / n for i in range(n)]
    base = len(g.v)
    g.v.extend([(r0_out * cos(a), r0_out * sin(a), z0) for a in angs])
    g.v.extend([(r1_out * cos(a), r1_out * sin(a), z1) for a in angs])
    g.v.extend([(r0_in * cos(a), r0_in * sin(a), z0) for a in angs])
    g.v.extend([(r1_in * cos(a), r1_in * sin(a), z1) for a in angs])
    for i in range(n):
        j = (i + 1) % n
        u0, u1 = i / n, (i + 1) / n
        g.f.append((base + i, base + j, base + n + j, base + n + i))
        g.m.append('HEBand')
        g.duv.append([(u0, 0.0), (u1, 0.0), (u1, 1.0), (u0, 1.0)])
        g.f.append((base + 3 * n + i, base + 3 * n + j, base + 2 * n + j, base + 2 * n + i))
        g.m.append('HEBand')
        g.duv.append([(u0, 0.0), (u1, 0.0), (u1, 0.0), (u0, 0.0)])
        g.f.append((base + n + i, base + n + j, base + 3 * n + j, base + 3 * n + i))
        g.m.append('HEBand')
        g.duv.append([(u0, 1.0), (u1, 1.0), (u1, 1.0), (u0, 1.0)])
        g.f.append((base + 2 * n + i, base + 2 * n + j, base + j, base + i))
        g.m.append('HEBand')
        g.duv.append([(u0, 0.0), (u1, 0.0), (u1, 0.0), (u0, 0.0)])

    # Satin machined aluminum M213 fuse neck + hex wrench collar
    g.cyl(0.0, 0.0, 6.26, 0.44, 1.18, 0.0, mat='AluminumFuse', n=28, bevel=0.04)
    g.cyl(0.0, 0.0, 6.62, 0.34, 1.14, 0.0, mat='AluminumFuse', n=6, bevel=0.04)
    g.cyl(0.0, 0.0, 7.25, 1.05, 0.92, 0.0, mat='AluminumFuse', n=28, bevel=0.03)
    g.box(0.08, 0.0, 8.20, 1.80, 1.54, 1.36, 'AluminumFuse', bevel=0.08, segs=2)
    g.cyl(-0.35, 0.0, 8.32, 1.72, 0.26, 0.0, mat='PinSteel', n=14, axis='Y', bevel=0.02)
    g.cyl(0.18, 0.0, 8.62, 0.18, 0.38, 0.0, mat='AluminumFuse', n=18, bevel=0.03)

    # Thin rolled stamped steel safety spoon curving smoothly down right flank!
    add_stamped_spoon(
        g,
        [(-0.78, 8.42), (-0.42, 8.94), (0.68, 8.94), (1.28, 8.48),
         (1.70, 7.45), (2.48, 6.18), (3.24, 4.92), (3.48, 3.55), (3.42, 1.65)],
        half_w=0.76, wall=0.11, head_x=0.16, head_z=8.20, ear_h=1.08, ear_w=1.52,
    )
    add_split_ring_and_pin(g, 0.62, 0.0, 8.15, ring_radius=0.90, ring_side=-1, tilt_deg=35.0)


# ---------------------------------------------------------------------------
# 2. SM_Salt_Smoke — M18 Tactical Smoke Canister (~14.5 cm tall, resting Z=0)
# ---------------------------------------------------------------------------
def build_smoke(g):
    # Readable matte slate-charcoal canister cylinder with rolled bottom & top crimp rims
    prof = [
        (2.85, 0.00), (3.20, 0.14), (3.26, 0.42), (3.12, 0.56),
        (3.12, 10.95), (3.28, 11.12), (3.28, 11.48), (3.00, 11.68),
        (2.88, 11.68),
    ]
    g.lathe_z(prof, 'CharcoalStl', n=48, cap_bot=True, cap_top=True, bevel=0.0)
    # Crisp circumferential stiffening ribs
    g.cyl(0.0, 0.0, 2.15, 0.28, 3.19, 3.04, mat='CharcoalStl', n=48, bevel=0.04)
    g.cyl(0.0, 0.0, 9.35, 0.28, 3.19, 3.04, mat='CharcoalStl', n=48, bevel=0.04)

    # Crisp tactical teal M18 SMOKE stencil band (phased away from spoon!)
    g.decal_band_z(0.0, 0.0, 6.40, 8.60, 3.09, 3.17, 'SmokeBand', n=48)

    # Clean flat top steel deck + 4 REAL deep recessed punched vent cavities (zero O-rings, zero pinching!)
    g.cyl(0.0, 0.0, 11.64, 0.12, 3.00, 0.96, mat='CharcoalStl', n=48, bevel=0.02)
    for k in range(4):
        a = radians(45.0 + k * 90.0)
        vx, vy = 1.92 * cos(a), 1.92 * sin(a)
        # Thin punched sheet-metal bevel lip flush with lid
        g.cyl(vx, vy, 11.71, 0.05, 0.52, 0.44, mat='DarkSteel', n=24, bevel=0.01)
        # Deep matte black emission port throat (recessed below deck surface!)
        g.cyl(vx, vy, 11.63, 0.18, 0.44, 0.0, mat='VentDark', n=24, bevel=0.0)
        # Subtle recessed internal metal cross baffle deep inside cavity
        g.box(vx, vy, 11.69, 0.80, 0.08, 0.04, 'DarkSteel', bevel=0.005, segs=1, rot=(0, 0, a))

    # Central M201A1 fuse collar & head
    g.cyl(0.0, 0.0, 12.10, 0.90, 1.04, 0.0, mat='AluminumFuse', n=28, bevel=0.04)
    g.cyl(0.0, 0.0, 12.56, 0.30, 1.12, 0.0, mat='AluminumFuse', n=6, bevel=0.03)
    g.cyl(0.0, 0.0, 13.08, 0.85, 0.86, 0.0, mat='AluminumFuse', n=28, bevel=0.03)
    g.box(0.08, 0.0, 13.84, 1.82, 1.48, 1.22, 'AluminumFuse', bevel=0.07, segs=2)
    g.cyl(-0.36, 0.0, 13.94, 1.68, 0.25, 0.0, mat='PinSteel', n=14, axis='Y', bevel=0.02)

    add_stamped_spoon(
        g,
        [(-0.76, 14.02), (-0.42, 14.48), (0.98, 14.48), (1.68, 14.00),
         (2.58, 12.35), (3.44, 11.42), (3.48, 4.40)],
        half_w=0.76, wall=0.11, head_x=0.16, head_z=13.84, ear_h=1.02, ear_w=1.52,
    )
    add_split_ring_and_pin(g, 0.62, 0.0, 13.80, ring_radius=0.92, ring_side=-1, tilt_deg=38.0)


# ---------------------------------------------------------------------------
# 3. SM_Salt_Flash — M84 Stun Grenade w/ REAL Modeled Vent Holes (~13.0 cm)
# ---------------------------------------------------------------------------
def _make_perforated_shell(cx, cy, z_bot, z_top, r_in, r_out, holes_per_row, rows_z, hole_r, mat_name):
    """Build a TRUE perforated thick-walled steel cylinder using exact Blender Boolean difference!"""
    bm = bmesh.new()
    n = 48
    angs = [tau * i / n for i in range(n)]
    bo = [bm.verts.new((cx + r_out * cos(a), cy + r_out * sin(a), z_bot)) for a in angs]
    to = [bm.verts.new((cx + r_out * cos(a), cy + r_out * sin(a), z_top)) for a in angs]
    bi = [bm.verts.new((cx + r_in * cos(a), cy + r_in * sin(a), z_bot)) for a in angs]
    ti = [bm.verts.new((cx + r_in * cos(a), cy + r_in * sin(a), z_top)) for a in angs]
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new([bo[i], bo[j], to[j], to[i]])
        bm.faces.new([ti[i], ti[j], bi[j], bi[i]])
        bm.faces.new([to[i], to[j], ti[j], ti[i]])
        bm.faces.new([bi[i], bi[j], bo[j], bo[i]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    me_shell = bpy.data.meshes.new('_tmp_m84_shell')
    bm.to_mesh(me_shell)
    bm.free()
    obj_shell = bpy.data.objects.new('_tmp_m84_shell', me_shell)
    bpy.context.scene.collection.objects.link(obj_shell)

    bm_cut = bmesh.new()
    for r_idx, z_c in enumerate(rows_z):
        phase = (pi / holes_per_row) if (r_idx % 2 == 1) else 0.0
        for k in range(holes_per_row):
            a = phase + tau * k / holes_per_row
            bm_h = bmesh.new()
            bmesh.ops.create_cone(
                bm_h, cap_ends=True, cap_tris=False, segments=20,
                radius1=hole_r, radius2=hole_r, depth=(r_out - r_in) + 1.8,
            )
            mid_r = (r_in + r_out) * 0.5
            xf = (Matrix.Translation((cx + mid_r * cos(a), cy + mid_r * sin(a), z_c))
                  @ Matrix.Rotation(a, 4, 'Z')
                  @ Matrix.Rotation(pi * 0.5, 4, 'Y'))
            bmesh.ops.transform(bm_h, matrix=xf, verts=bm_h.verts[:])
            base = len(bm_cut.verts)
            bm_h.verts.ensure_lookup_table()
            for v in bm_h.verts:
                bm_cut.verts.new(v.co)
            bm_cut.verts.ensure_lookup_table()
            for f in bm_h.faces:
                bm_cut.faces.new([bm_cut.verts[base + v.index] for v in f.verts])
            bm_h.free()
    bmesh.ops.recalc_face_normals(bm_cut, faces=bm_cut.faces[:])
    me_cut = bpy.data.meshes.new('_tmp_m84_cut')
    bm_cut.to_mesh(me_cut)
    bm_cut.free()
    obj_cut = bpy.data.objects.new('_tmp_m84_cut', me_cut)
    bpy.context.scene.collection.objects.link(obj_cut)

    mod = obj_shell.modifiers.new('VentBool', 'BOOLEAN')
    mod.operation = 'DIFFERENCE'
    mod.solver = 'EXACT'
    mod.object = obj_cut
    bpy.ops.object.select_all(action='DESELECT')
    obj_shell.select_set(True)
    bpy.context.view_layer.objects.active = obj_shell
    bpy.ops.object.modifier_apply(modifier=mod.name)

    bm_res = bmesh.new()
    bm_res.from_mesh(obj_shell.data)
    bmesh.ops.recalc_face_normals(bm_res, faces=bm_res.faces[:])

    bpy.data.objects.remove(obj_cut, do_unlink=True)
    bpy.data.meshes.remove(me_cut)
    bpy.data.objects.remove(obj_shell, do_unlink=True)
    bpy.data.meshes.remove(me_shell)
    return bm_res


def build_flash(g):
    # Inner dark flash-tube core + bright brass inner rings visible INSIDE every real vent hole!
    g.cyl(0.0, 0.0, 5.15, 9.6, 1.90, 0.0, mat='VentDark', n=32, bevel=0.02)
    for zr in (2.05, 3.35, 7.15, 8.45):
        g.cyl(0.0, 0.0, zr, 0.30, 1.98, 1.82, mat='Brass', n=24, bevel=0.02)

    # Outer thick parkerized steel jacket with REAL Boolean-cut vent holes (wall=0.52cm so bevel walls pop!)
    bm_lower = _make_perforated_shell(0.0, 0.0, 1.05, 4.65, 2.14, 2.66,
                                      holes_per_row=10, rows_z=[2.05, 3.35], hole_r=0.44, mat_name='Gunmetal')
    g.add_bm(bm_lower, 'Gunmetal', edge_bevel=0.0, segs=1)

    bm_upper = _make_perforated_shell(0.0, 0.0, 6.25, 9.55, 2.14, 2.66,
                                      holes_per_row=10, rows_z=[7.15, 8.45], hole_r=0.44, mat_name='Gunmetal')
    g.add_bm(bm_upper, 'Gunmetal', edge_bevel=0.0, segs=1)

    # Middle solid steel waist collar wrapped with muted tactical blue M84 STUN stencil band!
    g.cyl(0.0, 0.0, 5.45, 1.62, 2.66, 2.12, mat='DarkSteel', n=48, bevel=0.05)
    g.decal_band_z(0.0, 0.0, 4.78, 6.12, 2.62, 2.71, 'FlashBand', n=48)

    # Hexagonal roll-stop end caps (wider ~5.72cm steel profile, readable DarkSteel!)
    g.cyl(0.0, 0.0, 0.52, 1.04, 2.86, 0.0, mat='DarkSteel', n=6, bevel=0.10, segs=2)
    g.cyl(0.0, 0.0, 0.14, 0.28, 2.25, 0.0, mat='AluminumFuse', n=20, bevel=0.03)
    g.cyl(0.0, 0.0, 9.96, 0.84, 2.86, 0.0, mat='DarkSteel', n=6, bevel=0.10, segs=2)
    g.cyl(0.0, 0.0, 10.62, 0.52, 2.34, 0.0, mat='AluminumFuse', n=28, r_outer2=1.30, bevel=0.05)

    # Satin aluminum M201A1 top fuse head (Z = 10.88 .. 12.98)
    g.cyl(0.0, 0.0, 11.20, 0.68, 1.02, 0.0, mat='AluminumFuse', n=28, bevel=0.03)
    g.cyl(0.0, 0.0, 11.66, 0.28, 1.10, 0.0, mat='AluminumFuse', n=6, bevel=0.03)
    g.box(0.08, 0.0, 12.34, 1.72, 1.44, 1.16, 'AluminumFuse', bevel=0.07, segs=2)
    g.cyl(-0.34, 0.0, 12.42, 1.62, 0.24, 0.0, mat='PinSteel', n=14, axis='Y', bevel=0.02)

    add_stamped_spoon(
        g,
        [(-0.74, 12.50), (-0.42, 12.98), (0.94, 12.98), (1.58, 12.52),
         (2.38, 10.95), (3.06, 9.88), (3.10, 3.05)],
        half_w=0.72, wall=0.11, head_x=0.16, head_z=12.34, ear_h=0.98, ear_w=1.48,
    )
    add_split_ring_and_pin(g, 0.58, 0.0, 12.30, ring_radius=0.88, ring_side=-1, tilt_deg=38.0)


# ---------------------------------------------------------------------------
# 4. SM_Salt_Molotov — Glass Bottle, Crystal Amber Liquid, Spiral Tape & Draped Rag (~24 cm)
# ---------------------------------------------------------------------------
def build_molotov(g):
    # Thick-walled clear-olive glass bottle (64 smooth radial segments!)
    prof_glass = [
        (0.05, 0.52), (1.35, 0.44), (2.45, 0.02), (3.15, 0.00),
        (3.55, 0.25), (3.68, 0.85), (3.68, 11.40),
        (3.58, 12.60), (3.24, 13.85), (2.52, 15.25), (1.80, 16.55), (1.46, 17.65),
        (1.42, 20.60), (1.54, 21.15), (1.60, 21.55), (1.48, 21.75),
        (1.66, 22.02), (1.68, 22.40), (1.50, 22.62), (1.16, 22.62),
        (1.02, 22.40), (1.06, 17.65), (1.40, 16.40), (2.10, 15.10),
        (2.84, 13.70), (3.18, 12.40), (3.28, 11.30), (3.28, 1.00),
        (2.90, 0.62), (2.10, 0.72), (1.05, 1.02), (0.05, 1.05),
    ]
    g.lathe_z(prof_glass, 'MolotovGlass', n=64, cap_bot=True, cap_top=True, bevel=0.0)

    # Crystal-clear golden-amber fuel volume sitting CLEAR of the bottom glass punt dome (zero coplanar glitches!)
    prof_liq = [
        (0.05, 1.24), (1.05, 1.20), (2.15, 1.12), (2.98, 1.18), (3.20, 1.48),
        (3.20, 11.25), (3.12, 11.82),
        (3.22, 12.06), (2.96, 11.86), (2.05, 11.74), (0.95, 11.70), (0.05, 11.70),
    ]
    g.lathe_z(prof_liq, 'MolotovLiquid', n=64, cap_bot=True, cap_top=True, bevel=0.0)

    # Overlapping wrapped electrical/cloth tape collar (5 distinct layered helical bands!)
    for idx in range(5):
        z0 = 19.15 + idx * 0.42
        z1 = z0 + 0.56
        tilt = 0.04 * (1 if idx % 2 == 0 else -1)
        r_in = 1.43
        r_out = 1.54 + 0.04 * (idx % 2) + 0.02 * (idx == 2)
        prof_t = [(r_in, z0), (r_out, z0 + 0.03), (r_out + 0.02, (z0 + z1) * 0.5 + tilt),
                  (r_out, z1 - 0.03), (r_in, z1)]
        g.lathe_z(prof_t, 'DuckTape', n=40, close_loop=True, bevel=0.0)

    # ---- TRUE ORGANIC STUFFED, KNOTTED, PLEATED & FRAYED CLOTH RAG (Round 5 overhaul!) ----
    def _build_cloth_lobe(ctrl_pts, base_hw_fn, base_ht_fn, twist_fn, mat_name, n_sec=18,
                          v_start=0.0, v_end=1.0, phase=0.0, amp=1.0):
        spine = []
        nc = len(ctrl_pts)
        for i in range(nc - 1):
            p0 = Vector(ctrl_pts[max(0, i - 1)])
            p1 = Vector(ctrl_pts[i])
            p2 = Vector(ctrl_pts[i + 1])
            p3 = Vector(ctrl_pts[min(nc - 1, i + 2)])
            for s in range(4):
                t = s / 4.0
                t2, t3 = t * t, t * t * t
                q = 0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2
                           + (-p0 + 3 * p1 - 3 * p2 + p3) * t3)
                spine.append(q)
        spine.append(Vector(ctrl_pts[-1]))
        bm_w = bmesh.new()
        rings = []
        ns = len(spine)
        for idx, pv in enumerate(spine):
            u = idx / max(1, ns - 1)
            tang = (spine[min(ns - 1, idx + 1)] - spine[max(0, idx - 1)]).normalized()
            up_ref = Vector((0, 1, 0)) if abs(tang.y) < 0.85 else Vector((1, 0, 0))
            side = tang.cross(up_ref).normalized()
            norm = side.cross(tang).normalized()
            tw = twist_fn(u)
            cs, sn = cos(tw), sin(tw)
            sr = side * cs + norm * sn
            nr = -side * sn + norm * cs
            hw = base_hw_fn(u)
            ht = base_ht_fn(u)
            sec = []
            for k in range(n_sec):
                a = tau * k / n_sec
                # Heavy multi-frequency organic crumpled cloth pleats & irregular wavy edges!
                pleat = amp * (0.14 * sin(a * 3.0 + u * 8.4 + phase)
                               + 0.09 * cos(a * 5.0 - u * 11.2 + phase * 1.7))
                edge_wave = 1.0 + amp * (0.14 * sin(u * 14.0 + a * 2.0 + phase)
                                         + 0.09 * cos(u * 23.0 - a * 3.0))
                pinch = 0.72 + 0.28 * cos(a * 2.0 + phase)
                w_off = max(0.03, hw) * cos(a) * edge_wave
                n_off = max(0.025, ht) * sin(a) * pinch + pleat * (0.45 + 0.55 * sin(u * pi)) * min(1.0, ht / 0.16)
                t_bias = -0.22 * amp * (sin(a * 2.0 + phase) + 0.4 * cos(a)) if u > 0.84 else 0.0
                sec.append(bm_w.verts.new(pv + sr * w_off + nr * n_off + tang * t_bias))
            rings.append(sec)
        for a, b in zip(rings[:-1], rings[1:]):
            for k in range(n_sec):
                j = (k + 1) % n_sec
                bm_w.faces.new([a[k], b[k], b[j], a[j]])
        bm_w.faces.new(list(reversed(rings[0])))
        bm_w.faces.new(rings[-1])
        bmesh.ops.recalc_face_normals(bm_w, faces=bm_w.faces[:])
        bm_w.verts.ensure_lookup_table()
        bm_w.verts.index_update()
        base = len(g.v)
        g.v.extend([tuple(v.co) for v in bm_w.verts])
        for poly in bm_w.faces:
            if poly.calc_area() > 1e-8:
                idxs = [v.index for v in poly.verts]
                g.f.append(tuple(base + ix for ix in idxs))
                g.m.append(mat_name)
                duvs = []
                for ix in idxs:
                    ri = min(ns - 1, ix // n_sec)
                    ki = ix % n_sec
                    uu = abs((ki / n_sec) * 2.0 - 1.0)
                    # progress=0 -> V=1 (wet espresso!), progress=1 -> V=0 (dry linen!)
                    vv = 1.0 - (v_start + (ri / max(1, ns - 1)) * (v_end - v_start))
                    duvs.append((uu, vv))
                g.duv.append(duvs)
        bm_w.free()

    # 1. Submerged soaked cloth tail extending straight BELOW amber meniscus (Z=10.4 .. 22.8)!
    sub_ctrl = [
        (-0.35,  0.15, 10.40),
        ( 0.08, -0.18, 12.60),
        (-0.12,  0.20, 15.20),
        ( 0.14,  0.05, 17.80),
        ( 0.02, -0.06, 20.60),
        ( 0.05,  0.02, 22.50),
    ]
    _build_cloth_lobe(
        sub_ctrl,
        base_hw_fn=lambda u: 0.66 - 0.10 * sin(u * pi),
        base_ht_fn=lambda u: 0.38 + 0.10 * sin(u * pi),
        twist_fn=lambda u: u * 2.2,
        mat_name='WickGrad', n_sec=16, v_start=0.0, v_end=0.38, phase=0.4, amp=0.95,
    )

    # 2. Bulging 3-lobe crumpled cloth KNOT tightly stuffing the entire bottle mouth opening!
    knot_lobes = [
        ([(-0.48, -0.25, 22.25), (-0.18, -0.10, 23.08), (0.52,  0.22, 23.22), (1.15,  0.38, 22.85)], 0.58, 0.44, 0.0),
        ([( 0.25, -0.52, 22.20), ( 0.18, -0.12, 23.15), (0.68, -0.45, 23.05), (1.18, -0.58, 22.42)], 0.52, 0.40, 1.9),
        ([(-0.35,  0.48, 22.18), ( 0.12,  0.42, 22.98), (0.85,  0.65, 22.72), (1.42,  0.72, 22.10)], 0.48, 0.36, 3.7),
    ]
    for pts, w0, h0, ph in knot_lobes:
        _build_cloth_lobe(
            pts,
            base_hw_fn=lambda u, w0=w0: w0 * (0.78 + 0.38 * sin(u * pi)),
            base_ht_fn=lambda u, h0=h0: h0 * (0.80 + 0.34 * sin(u * pi)),
            twist_fn=lambda u, ph=ph: 0.9 * u + ph * 0.4,
            mat_name='WickGrad', n_sec=14, v_start=0.34, v_end=0.58, phase=ph, amp=1.15,
        )

    # 3. Main organic pleated/twisted hanging rag draping off the knot diagonally across bottle shoulder!
    main_ctrl = [
        (0.72,  0.25, 23.02),
        (1.36,  0.46, 22.65),
        (1.88,  0.62, 21.65),
        (2.04,  0.78, 19.95),
        (2.22,  0.98, 18.05),
        (2.68,  1.08, 16.25),
        (3.26,  1.02, 14.65),
        (3.62,  0.84, 13.05),
        (3.74,  0.62, 11.75),
    ]
    _build_cloth_lobe(
        main_ctrl,
        # Flares gracefully wider below knot then tapers raggedly toward torn bottom tip!
        base_hw_fn=lambda u: 0.56 + 0.62 * sin(min(1.0, u * 1.15) * pi * 0.85) * (1.0 - 0.62 * max(0.0, u - 0.62) / 0.38),
        base_ht_fn=lambda u: 0.30 + 0.14 * sin(u * pi * 1.4) * (1.0 - 0.45 * u),
        twist_fn=lambda u: 0.65 * sin(u * 5.8) + u * 1.15,
        mat_name='WickGrad', n_sec=18, v_start=0.46, v_end=0.92, phase=0.8, amp=1.25,
    )

    # 4. Five staggered frayed cloth strips/tassels curling organically off the torn tail & side!
    frays = [
        ([(3.52,  0.92, 13.45), (3.68,  1.12, 12.15), (3.62,  1.26, 10.95)], 0.22, 0.12, 0.2),
        ([(3.68,  0.68, 12.20), (3.84,  0.72, 10.85), (3.76,  0.60,  9.75)], 0.18, 0.10, 1.5),
        ([(3.60,  0.42, 12.60), (3.72,  0.22, 11.20), (3.58,  0.04, 10.15)], 0.19, 0.10, 2.8),
        ([(1.18, -0.58, 22.42), (1.58, -0.96, 21.65), (1.76, -1.24, 20.15), (1.88, -1.32, 18.65)], 0.28, 0.16, 4.1),
        ([(1.42,  0.72, 22.10), (1.82,  1.14, 20.85), (2.06,  1.38, 19.30), (2.18,  1.45, 18.05)], 0.24, 0.14, 5.2),
    ]
    for fpts, fw, fh, fph in frays:
        _build_cloth_lobe(
            fpts,
            base_hw_fn=lambda u, fw=fw: fw * (1.0 - 0.78 * u),
            base_ht_fn=lambda u, fh=fh: fh * (1.0 - 0.72 * u),
            twist_fn=lambda u, fph=fph: 1.4 * u * (1 if fph < 3 else -1) + fph * 0.2,
            mat_name='WickGrad', n_sec=10, v_start=0.58 if fpts[0][2] > 18 else 0.80, v_end=1.0,
            phase=fph, amp=1.1,
        )


# ---------------------------------------------------------------------------
# 5. SM_Salt_C4 — CS 1.6 C4 Demolition Satchel (~22 x 14 x 8 cm, resting Z=0)
# ---------------------------------------------------------------------------
def build_c4(g):
    # Twin olive M112 explosive blocks (soft smooth bevels so zero harsh rim seam!)
    for sy in (-3.35, 3.35):
        g.box(0.0, sy, 2.22, 21.4, 6.25, 4.44, 'C4Olive', bevel=0.40, segs=3)
        g.box(0.0, sy, 4.46, 19.8, 0.20, 0.06, 'C4Strap', bevel=0.02, segs=1)

    # Authentic M112 block stencil markings visible on front-left & right olive block vertical flanks!
    g.decal_quad((-5.6, -6.50, 1.35), (-1.4, -6.50, 1.35), (-1.4, -6.50, 3.15), (-5.6, -6.50, 3.15),
                 'C4Block', thickness=0.03, normal_offset=0.02)
    g.decal_quad((1.4, -6.50, 1.35), (5.6, -6.50, 1.35), (5.6, -6.50, 3.15), (1.4, -6.50, 3.15),
                 'C4Block', thickness=0.03, normal_offset=0.02)

    # Woven nylon webbing straps + CHAMFERED HOLLOW quick-release side buckles!
    for sx in (-7.2, 0.0, 7.2):
        g.strap_loop(sx, 0.0, 2.22, 2.15, 13.02, 4.52, 0.28, 'C4Strap', corner_r=0.42, axis='X')
        for fy in (-6.78, 6.78):
            # Hollow buckle frame rails (2 side rails + top/bot bars with recessed center slot!)
            g.box(sx - 1.05, fy, 2.22, 0.44, 0.48, 2.02, 'BlackPlastic', bevel=0.06, segs=1)
            g.box(sx + 1.05, fy, 2.22, 0.44, 0.48, 2.02, 'BlackPlastic', bevel=0.06, segs=1)
            g.box(sx, fy, 3.06, 2.48, 0.48, 0.42, 'BlackPlastic', bevel=0.06, segs=1)
            g.box(sx, fy, 1.38, 2.48, 0.48, 0.42, 'BlackPlastic', bevel=0.06, segs=1)
    g.strap_loop(0.0, 0.0, 2.22, 21.52, 1.95, 4.52, 0.24, 'TanWeb', corner_r=0.40, axis='Y')

    # Black anodized rugged electronics housing (total height = 7.98 cm -> exact 8 cm target!)
    hx, hy, hz = -1.2, 0.0, 5.88
    g.box(hx, hy, hz, 12.6, 8.8, 2.84, 'BlackPlastic', bevel=0.28, segs=2)
    g.box(hx, hy, 7.30, 11.5, 7.7, 0.30, 'DarkSteel', bevel=0.10, segs=2)
    # 4 corner hex mounting screws securing bezel!
    for bx in (-6.5, 4.1):
        for by in (-3.45, 3.45):
            g.cyl(bx, by, 7.46, 0.16, 0.30, 0.0, mat='PinSteel', n=6, bevel=0.03)

    # Recessed obsidian-green LED Countdown Window (2:1 aspect, crisp dark backlit glass!)
    g.box(-3.6,  1.88, 7.56, 5.4, 0.40, 0.36, 'BlackPlastic', bevel=0.06, segs=1)
    g.box(-3.6, -0.92, 7.56, 5.4, 0.40, 0.36, 'BlackPlastic', bevel=0.06, segs=1)
    g.box(-6.15, 0.48, 7.56, 0.40, 3.20, 0.36, 'BlackPlastic', bevel=0.06, segs=1)
    g.box(-1.05, 0.48, 7.56, 0.40, 3.20, 0.36, 'BlackPlastic', bevel=0.06, segs=1)
    g.decal_quad(
        (-6.00, -0.72, 7.48),
        (-1.20, -0.72, 7.48),
        (-1.20,  1.68, 7.48),
        (-6.00,  1.68, 7.48),
        'C4LCD', thickness=0.06, normal_offset=0.02,
    )
    # Lower control strip + matte indicator LEDs & arm rocker switch
    g.box(-3.6, -2.25, 7.50, 4.9, 1.55, 0.20, 'DarkSteel', bevel=0.05, segs=1)
    g.cyl(-5.1, -2.25, 7.64, 0.22, 0.28, 0.0, mat='WireRed', n=16, bevel=0.04)
    g.cyl(-4.2, -2.25, 7.64, 0.22, 0.28, 0.0, mat='WireYellow', n=16, bevel=0.04)
    g.box(-2.4, -2.25, 7.66, 1.8, 0.68, 0.26, 'BlackPlastic', bevel=0.04, segs=1)
    for gy in (2.55, 2.90, 3.25):
        g.box(-3.6, gy, 7.48, 4.0, 0.16, 0.10, 'VentDark', bevel=0.01, segs=1)

    # Recessed 12-Key Keypad Well with razor-sharp vector TrueType legends!
    g.box(1.90, 0.0, 7.42, 4.45, 6.15, 0.16, 'DarkSteel', bevel=0.04, segs=1)
    col_xs = [0.58, 1.90, 3.22]
    row_ys = [2.05, 0.68, -0.68, -2.05]
    kw, kh = 1.04, 1.08
    for r in range(4):
        for c in range(3):
            kx, ky = col_xs[c], row_ys[r]
            g.box(kx, ky, 7.56, kw, kh, 0.30, 'BlackPlastic', bevel=0.05, segs=1)
            u0, u1 = c / 3.0 + 0.02, (c + 1) / 3.0 - 0.02
            v1 = 1.0 - r / 4.0 - 0.02
            v0 = 1.0 - (r + 1) / 4.0 + 0.02
            hkx, hky = kw * 0.44, kh * 0.44
            base = len(g.v)
            kz = 7.72
            g.v.extend([
                (kx - hkx, ky - hky, kz), (kx + hkx, ky - hky, kz),
                (kx + hkx, ky + hky, kz), (kx - hkx, ky + hky, kz),
                (kx - hkx, ky - hky, kz - 0.04), (kx + hkx, ky - hky, kz - 0.04),
                (kx + hkx, ky + hky, kz - 0.04), (kx - hkx, ky + hky, kz - 0.04),
            ])
            g.f.append((base + 0, base + 1, base + 2, base + 3))
            g.m.append('C4Keypad')
            g.duv.append([(u0, v0), (u1, v0), (u1, v1), (u0, v1)])
            for fc in [(base + 7, base + 6, base + 5, base + 4),
                       (base + 0, base + 4, base + 5, base + 1),
                       (base + 1, base + 5, base + 6, base + 2),
                       (base + 2, base + 6, base + 7, base + 3),
                       (base + 3, base + 7, base + 4, base + 0)]:
                g.f.append(fc)
                g.m.append('BlackPlastic')
                g.duv.append(None)

    # Side terminals & toggle switch
    g.cyl(-7.62, -2.1, 5.85, 0.68, 0.48, 0.0, mat='RubberGrip', n=14, axis='X', bevel=0.04)
    g.cyl(-7.62,  2.1, 5.85, 0.68, 0.48, 0.0, mat='RubberGrip', n=14, axis='X', bevel=0.04)
    g.cyl(5.22, -1.8, 5.82, 0.62, 0.42, 0.0, mat='Brass', n=14, axis='X', bevel=0.03)
    g.cyl(5.22,  1.8, 5.82, 0.62, 0.42, 0.0, mat='Brass', n=14, axis='X', bevel=0.03)
    g.box(-7.55, 0.0, 6.02, 0.50, 0.88, 1.32, 'DarkSteel', bevel=0.06, segs=1)
    g.cyl(-7.92, 0.0, 6.32, 0.60, 0.16, 0.0, mat='WireRed', n=10, axis='X', bevel=0.03)

    # Dual brass blasting caps SEATED FLUSH inside dark putty collars & crisp tape hold-down straps!
    for by in (-3.1, 3.1):
        g.box(9.20, by, 4.54, 2.20, 1.25, 0.24, 'RubberGrip', bevel=0.08, segs=2)
        g.cyl(8.85, by, 4.78, 1.85, 0.44, 0.0, mat='Brass', n=20, axis='X', bevel=0.04)
        g.cyl(9.80, by, 4.78, 0.48, 0.50, 0.0, mat='DarkSteel', n=14, axis='X', bevel=0.03)
        # Clean matte black tape collar wrapping cleanly over brass cap barrel (zero Z-fight!)
        g.box(9.05, by, 5.26, 0.88, 1.28, 0.14, 'RubberGrip', bevel=0.03, segs=1)
        g.box(9.05, by - 0.62, 4.86, 0.88, 0.14, 0.82, 'RubberGrip', bevel=0.02, segs=1)
        g.box(9.05, by + 0.62, 4.86, 0.88, 0.14, 0.82, 'RubberGrip', bevel=0.02, segs=1)

    def smooth_pts(ctrl, steps=4):
        out = []
        n = len(ctrl)
        for i in range(n - 1):
            p0 = Vector(ctrl[max(0, i - 1)])
            p1 = Vector(ctrl[i])
            p2 = Vector(ctrl[i + 1])
            p3 = Vector(ctrl[min(n - 1, i + 2)])
            for s in range(steps):
                t = s / steps
                t2, t3 = t * t, t * t * t
                q = 0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2
                           + (-p0 + 3 * p1 - 3 * p2 + p3) * t3)
                out.append(tuple(q))
        out.append(tuple(ctrl[-1]))
        return out

    # Clean non-clipping wire routes terminating inside brass ferrules & putty terminals!
    for by in (-2.1, 2.1):
        g.cyl(-9.45, by, 4.54, 0.44, 0.34, 0.0, mat='Brass', n=14, axis='Z', bevel=0.02)
    wire_routes = [
        ('WireRed',    [(5.3, -1.8, 5.82), (6.5, -2.5, 5.72), (7.6, -3.1, 5.20), (8.2, -3.1, 4.72)]),
        ('WireYellow', [(5.3, -1.5, 5.68), (6.4, -2.0, 5.42), (7.5, -2.85, 4.98), (8.2, -3.0, 4.72)]),
        ('WireRed',    [(5.3,  1.8, 5.82), (6.5,  2.5, 5.72), (7.6,  3.1, 5.20), (8.2,  3.1, 4.72)]),
        ('WireWhite',  [(5.3,  1.5, 5.68), (6.4,  2.0, 5.42), (7.5,  2.85, 4.98), (8.2,  3.0, 4.72)]),
        ('WireBlack',  [(-7.8, -2.1, 5.85), (-8.85, -2.1, 5.55), (-9.35, -2.1, 4.98), (-9.45, -2.1, 4.58)]),
        ('WireYellow', [(-7.8,  2.1, 5.85), (-8.85,  2.1, 5.55), (-9.35,  2.1, 4.98), (-9.45,  2.1, 4.58)]),
    ]
    for wmat, pts in wire_routes:
        g.pipe(smooth_pts(pts, steps=4), 0.16, wmat, n=10)


# ---------------------------------------------------------------------------
# 6. SM_Salt_DefuseKit — Soft Cordura MOLLE Pouch, Cutters, Probe & Carabiner (~18x12x6 cm)
# ---------------------------------------------------------------------------
def build_defuse_kit(g):
    # Soft puffy rounded 1000D Cordura tactical pouch — exact outer clearance so ZERO clipping w/ straps/zipper!
    px_c = 0.6
    # Use clean rounded beveled soft box (top at Z=3.92) + subtle padded dome crown well below MOLLE strips!
    g.box(px_c, 0.0, 2.00, 16.0, 11.2, 3.84, 'PouchOlive', bevel=0.68, segs=4)

    # Perimeter stitched horizontal zipper welt around ALL 4 sides + real miniature metallic teeth ribs!
    z_zip = 2.00
    g.box(px_c, -5.66, z_zip, 14.8, 0.22, 0.36, 'BlackPlastic', bevel=0.05, segs=1)
    g.box(px_c,  5.66, z_zip, 14.8, 0.22, 0.36, 'BlackPlastic', bevel=0.05, segs=1)
    g.box(px_c - 8.06, 0.0, z_zip, 0.22, 10.0, 0.36, 'BlackPlastic', bevel=0.05, segs=1)
    g.box(px_c + 8.06, 0.0, z_zip, 0.22, 10.0, 0.36, 'BlackPlastic', bevel=0.05, segs=1)
    # Miniature machined metallic zipper teeth along front & rear walls!
    for tx in range(-68, 70, 5):
        g.box(px_c + tx * 0.1, -5.78, z_zip, 0.22, 0.08, 0.16, 'Gunmetal', bevel=0.01, segs=1)
        g.box(px_c + tx * 0.1,  5.78, z_zip, 0.22, 0.08, 0.16, 'Gunmetal', bevel=0.01, segs=1)
    # Realistic corner zipper sliders + cord pull loops resting flat along +X side seam!
    for zy in (-1.1, 1.1):
        g.box(px_c + 8.16, zy, z_zip, 0.28, 0.56, 0.30, 'Gunmetal', bevel=0.04, segs=1)
        g.pipe([
            (px_c + 8.24, zy - 0.12, z_zip - 0.04),
            (px_c + 8.32, zy - 0.20, z_zip - 0.58),
            (px_c + 8.32, zy + 0.20, z_zip - 0.58),
            (px_c + 8.24, zy + 0.12, z_zip - 0.04),
        ], 0.06, 'C4Strap', n=6)

    # 3 raised horizontal 3D PALS/MOLLE webbing loops sitting cleanly ON TOP of Z=3.92 deck!
    for my in (-3.2, 0.0, 3.2):
        g.box(px_c + 0.0, my, 4.02, 12.6, 1.38, 0.22, 'TanWeb', bevel=0.05, segs=1)
        for sx in (-5.4, -1.8, 1.8, 5.4):
            g.box(px_c + sx, my, 4.15, 0.20, 1.40, 0.08, 'PouchTrim', bevel=0.01, segs=1)

    # Left-side stitched velcro retention patch (flush on Z=3.94, clear of MOLLE!)
    g.box(px_c - 6.9, 0.0, 3.96, 1.2, 8.2, 0.14, 'PouchTrim', bevel=0.04, segs=1)
    # Brass drainage grommet on corner with real DARK pierced eyelet interior!
    g.cyl(px_c + 6.9, -4.5, 3.98, 0.18, 0.42, 0.22, mat='Brass', n=18, axis='Z', bevel=0.02)
    g.cyl(px_c + 6.9, -4.5, 3.96, 0.16, 0.22, 0.0, mat='VentDark', n=16, axis='Z', bevel=0.0)

    # ---- TOOL 1: Sharp Diagonal Insulated Wire Cutters (seated flush on Z=4.13 MOLLE deck!) ----
    cx, cy, cz = px_c + 0.5, -2.55, 4.62
    h1_pts = [(cx - 0.1, cy - 0.34, cz), (cx + 1.6, cy - 1.05, cz + 0.04),
              (cx + 3.8, cy - 1.50, cz + 0.04), (cx + 5.7, cy - 1.62, cz)]
    h2_pts = [(cx - 0.1, cy + 0.34, cz), (cx + 1.6, cy + 1.05, cz + 0.04),
              (cx + 3.8, cy + 1.50, cz + 0.04), (cx + 5.7, cy + 1.62, cz)]
    g.pipe(h1_pts, 0.50, 'WireRed', n=16)
    g.pipe(h2_pts, 0.50, 'WireRed', n=16)
    g.cyl(cx + 5.82, cy - 1.62, cz, 0.38, 0.48, 0.0, mat='WireRed', n=16, axis='X', r_outer2=0.18, bevel=0.06)
    g.cyl(cx + 5.82, cy + 1.62, cz, 0.38, 0.48, 0.0, mat='WireRed', n=16, axis='X', r_outer2=0.18, bevel=0.06)
    # Smooth rounded yellow insulated finger-guard bolsters!
    g.cyl(cx + 0.48, cy - 0.65, cz, 0.58, 0.64, 0.0, mat='WireYellow', n=20, axis='X', bevel=0.10, rot=(0, 0, -0.35))
    g.cyl(cx + 0.48, cy + 0.65, cz, 0.58, 0.64, 0.0, mat='WireYellow', n=20, axis='X', bevel=0.10, rot=(0, 0, 0.35))
    # Forged steel pivot head + rivet
    g.cyl(cx - 0.62, cy, cz, 0.72, 0.86, 0.0, mat='Gunmetal', n=20, axis='Z', bevel=0.08)
    g.cyl(cx - 0.48, cy, cz, 0.88, 0.30, 0.0, mat='PinSteel', n=16, axis='Z', bevel=0.03)
    # Crisp tapered diagonal steel cutting jaws meeting sharply at center!
    j1 = [(cx - 0.9, cy - 0.06), (cx - 3.35, cy - 0.04), (cx - 2.65, cy - 0.76), (cx - 0.9, cy - 0.66)]
    j2 = [(cx - 0.9, cy + 0.06), (cx - 3.35, cy + 0.04), (cx - 2.65, cy + 0.76), (cx - 0.9, cy + 0.66)]
    for jpts in (j1, j2):
        bm_j = bmesh.new()
        v0 = [bm_j.verts.new((x, y, cz - 0.28)) for (x, y) in jpts]
        v1 = [bm_j.verts.new((x, y, cz + 0.28)) for (x, y) in jpts]
        # Taper front blade tip to sharp chisel edge!
        v1[1].co.z = cz + 0.06
        v0[1].co.z = cz - 0.06
        bm_j.faces.new(v0); bm_j.faces.new(list(reversed(v1)))
        for i in range(4):
            j = (i + 1) % 4
            bm_j.faces.new([v0[i], v0[j], v1[j], v1[i]])
        g.add_bm(bm_j, 'PinSteel', edge_bevel=0.03, segs=1)
    # Clean conformant arched nylon elastic loop hugging smoothly OVER both handles (ZERO spikes!)
    strap_c = [
        (cx + 3.0, cy - 2.18, 4.18),
        (cx + 3.0, cy - 2.10, 4.88),
        (cx + 3.0, cy - 1.48, 5.34),
        (cx + 3.0, cy + 0.00, 5.30),
        (cx + 3.0, cy + 1.48, 5.34),
        (cx + 3.0, cy + 2.10, 4.88),
        (cx + 3.0, cy + 2.18, 4.18),
    ]
    g.strap_loop(cx + 3.0, cy, 4.66, 1.05, 4.12, 1.08, 0.16, 'C4Strap', corner_r=0.46, axis='X')

    # ---- TOOL 2: Multimeter Test Probe + Proper Shrouded Banana Plug Tucked in Pocket! ----
    px, py, pz = px_c - 1.8, 3.05, 4.58
    g.cyl(px + 2.4, py, pz, 5.8, 0.50, 0.0, mat='BlackPlastic', n=20, axis='X', bevel=0.06)
    for rx in (px + 0.35, px + 1.0, px + 1.65):
        g.cyl(rx, py, pz, 0.22, 0.58, 0.0, mat='RubberGrip', n=20, axis='X', bevel=0.03)
    g.cyl(px - 0.52, py, pz, 0.34, 0.80, 0.0, mat='WireRed', n=24, axis='X', bevel=0.06)
    g.cyl(px - 1.45, py, pz, 1.65, 0.36, 0.0, mat='WireRed', n=20, axis='X', r_outer2=0.20, bevel=0.04)
    g.cyl(px - 3.15, py, pz, 1.95, 0.13, 0.0, mat='PinSteel', n=14, axis='X', r_outer2=0.05, bevel=0.01)
    # Molded rear strain-relief boot -> smooth sweeping insulated cable -> shrouded banana plug!
    g.cyl(px + 5.55, py, pz, 0.65, 0.34, 0.0, mat='RubberGrip', n=14, axis='X', r_outer2=0.22, bevel=0.03)
    lead_ctrl = [
        (px + 5.82, py, pz),
        (px + 7.20, py + 0.25, 4.55),
        (px + 8.05, py - 0.65, 4.20),
        (px + 7.80, py - 1.80, 4.18),
        (px + 6.45, py - 2.05, 4.34),
    ]
    # 3D Catmull-Rom smooth flexible test lead
    lead_pts = []
    nl = len(lead_ctrl)
    for i in range(nl - 1):
        p0, p1 = Vector(lead_ctrl[max(0, i - 1)]), Vector(lead_ctrl[i])
        p2, p3 = Vector(lead_ctrl[i + 1]), Vector(lead_ctrl[min(nl - 1, i + 2)])
        for s in range(4):
            t = s / 4.0
            q = 0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t
                       + (-p0 + 3 * p1 - 3 * p2 + p3) * t * t * t)
            lead_pts.append(tuple(q))
    lead_pts.append(lead_ctrl[-1])
    g.pipe(lead_pts, 0.16, 'WireBlack', n=10)
    # Proper red shrouded banana plug seated flush on pouch deck!
    g.cyl(px + 6.05, py - 2.05, 4.24, 0.85, 0.30, 0.0, mat='WireRed', n=14, axis='X', bevel=0.04)
    g.cyl(px + 5.45, py - 2.05, 4.24, 0.42, 0.14, 0.0, mat='Brass', n=12, axis='X', bevel=0.02)
    # Conformant thin elastic retention loop around probe shaft (zero thick square brick!)
    g.strap_loop(px + 2.3, py, pz, 1.05, 1.08, 1.08, 0.14, 'TanWeb', corner_r=0.44, axis='X')

    # ---- TOOL 3: Gravity-Resting Blue D-Ring Carabiner on Open Nylon D-Loop (~18.6 cm total!) ----
    # Open sewn webbing loop protruding straight off -X edge (X = -7.5 .. -8.25)
    g.strap_loop(px_c - 8.20, 0.0, 2.05, 1.10, 0.42, 1.25, 0.22, 'TanWeb', corner_r=0.18, axis='Y')
    # Remove dead temp list & seat carabiner so SOLID SPINE hooks the D-loop and GATE faces OUTER (-X)!
    # D-loop sits at x = px_c - 8.75 .. px_c - 7.65, z = 1.42 .. 2.68 (open along Y!)
    d_curve = [
        (px_c - 9.65,  0.00, 1.72),  # gate top nose (outer -X free side!)
        (px_c - 9.05, -0.04, 2.18),
        (px_c - 8.42, -0.06, 2.08),  # SOLID spine passes straight through open webbing loop!
        (px_c - 8.32,  0.00, 1.35),
        (px_c - 8.58,  0.04, 0.48),
        (px_c - 9.18,  0.04, 0.28),  # rests cleanly near ground Z=0!
        (px_c - 9.72,  0.00, 0.62),  # gate bottom hinge (outer -X free side!)
    ]
    g.pipe(d_curve, 0.23, 'CarabinerBlu', n=12, closed=False)
    # Free hinged silver gate bar + knurled locking barrel sleeve on OUTER (-X) side!
    g.pipe([d_curve[0], d_curve[-1]], 0.18, 'PinSteel', n=10)
    g.cyl((d_curve[0][0] + d_curve[-1][0]) * 0.5, 0.0,
          (d_curve[0][2] + d_curve[-1][2]) * 0.5, 0.58, 0.25, 0.0, mat='Gunmetal', n=14, axis='Z', bevel=0.03)
    g.cyl(d_curve[-1][0], d_curve[-1][1], d_curve[-1][2], 0.40, 0.18, 0.0, mat='Brass', n=10, axis='Y', bevel=0.02)


BUILDERS = {
    'HE': build_he,
    'Smoke': build_smoke,
    'Flash': build_flash,
    'Molotov': build_molotov,
    'C4': build_c4,
    'DefuseKit': build_defuse_kit,
}


# ---------------------------------------------------------------------------
# Cycles Config, Smart UV0 Pack (with Priority Texel Boost on Decals!), Bake
# ---------------------------------------------------------------------------
def configure_cycles(scene, samples=16, use_gpu=True):
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = samples
    scene.cycles.use_denoising = False
    scene.cycles.max_bounces = 4
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 2
    if use_gpu:
        try:
            prefs = bpy.context.preferences.addons['cycles'].preferences
            prefs.compute_device_type = 'OPTIX'
            prefs.get_devices()
            gpus = [d for d in prefs.devices if d.type == 'OPTIX']
            if not gpus:
                prefs.compute_device_type = 'CUDA'
                prefs.get_devices()
                gpus = [d for d in prefs.devices if d.type == 'CUDA']
            if gpus:
                for d in prefs.devices:
                    d.use = (d in gpus)
                scene.cycles.device = 'GPU'
                return f'GPU({gpus[0].name})'
        except Exception as exc:
            log(f'WARN GPU init failed, using CPU: {exc}')
    scene.cycles.device = 'CPU'
    return 'CPU'


def unwrap_uv0_preserving_decal_priority(obj, exclude_mats=()):
    """Unwrap unified non-overlapping UV0 (keep DecalUV intact for baking!).
       Boosts LCD/Keypad/Band UV island scale so digits & stencils bake razor-sharp at 2K!
    """
    me = obj.data
    uv0 = me.uv_layers.get('UV0')
    if uv0 is None:
        uv0 = me.uv_layers.new(name='UV0')
    me.uv_layers.active = uv0
    uv0.active_render = True

    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=radians(66.0), island_margin=0.004,
                             area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode='OBJECT')

    # Scale up UV islands belonging to crisp decal faces BEFORE packing so LCD/keypad get 3x-5x texels!
    boost_map = {'C4LCD': 4.8, 'C4Keypad': 2.6, 'C4Block': 2.0, 'WickGrad': 1.5,
                 'HEBand': 2.2, 'SmokeBand': 2.2, 'FlashBand': 2.2,
                 'MolotovGlass': 0.03, 'MolotovLiquid': 0.03}
    mat_names = [m.name.split('.')[0] if m else '' for m in me.materials]
    uv_data = me.uv_layers['UV0'].data
    for p in me.polygons:
        mn = mat_names[p.material_index] if p.material_index < len(mat_names) else ''
        if mn in boost_map:
            s = boost_map[mn]
            uvs = [uv_data[li].uv for li in p.loop_indices]
            cu = sum(u[0] for u in uvs) / len(uvs)
            cv = sum(u[1] for u in uvs) / len(uvs)
            for li in p.loop_indices:
                u, v = uv_data[li].uv
                uv_data[li].uv = (cu + (u - cu) * s, cv + (v - cv) * s)

    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(margin=0.003, rotate=True)
    bpy.ops.object.mode_set(mode='OBJECT')


def bake_pass_to_array(obj, img, bake_type, samples=16, margin=16, skip_mats=()):
    scene = bpy.context.scene
    scene.cycles.samples = samples
    scene.render.bake.margin = margin
    scene.render.bake.margin_type = 'EXTEND'
    scene.render.bake.use_clear = True
    scene.render.bake.use_selected_to_active = False

    temp_nodes = []
    seen = set()
    for slot in obj.material_slots:
        mat = slot.material
        if mat is None or mat in seen or not mat.use_nodes:
            continue
        if mat.name.split('.')[0] in skip_mats:
            continue
        seen.add(mat)
        nt = mat.node_tree
        node = nt.nodes.new('ShaderNodeTexImage')
        node.image = img
        for n in nt.nodes:
            n.select = False
        node.select = True
        nt.nodes.active = node
        temp_nodes.append((nt, node))

    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.bake(type=bake_type)
    w, h = img.size
    arr = np.array(img.pixels[:], dtype=np.float32).reshape((h, w, 4))
    for nt, node in temp_nodes:
        nt.nodes.remove(node)
    return arr


def bake_socket_as_emit(obj, img, input_name, default_val, samples=4, margin=16, is_color=False, skip_mats=()):
    saved = []
    seen = set()
    for slot in obj.material_slots:
        mat = slot.material
        if mat is None or mat in seen or not mat.use_nodes:
            continue
        if mat.name.split('.')[0] in skip_mats:
            continue
        seen.add(mat)
        nt = mat.node_tree
        out = next((n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL'), None)
        bsdf = next((n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'), None)
        if out is None or bsdf is None:
            continue
        orig_links = [(l.from_socket, l.to_socket) for l in list(out.inputs['Surface'].links)]
        for l in list(out.inputs['Surface'].links):
            nt.links.remove(l)
        emit = nt.nodes.new('ShaderNodeEmission')
        inp = bsdf.inputs.get(input_name)
        if inp is not None and inp.is_linked:
            nt.links.new(inp.links[0].from_socket, emit.inputs['Color'])
        else:
            if is_color and inp is not None:
                emit.inputs['Color'].default_value = inp.default_value
            else:
                v = float(inp.default_value) if inp is not None else float(default_val)
                emit.inputs['Color'].default_value = (v, v, v, 1.0)
        nt.links.new(emit.outputs['Emission'], out.inputs['Surface'])
        saved.append((nt, out, emit, orig_links))
    try:
        arr = bake_pass_to_array(obj, img, 'EMIT', samples=samples, margin=margin, skip_mats=skip_mats)
    finally:
        for nt, out, emit, orig_links in saved:
            nt.nodes.remove(emit)
            for fs, ts in orig_links:
                nt.links.new(fs, ts)
    return arr


def bake_prop_pbr(name, obj, tex_dir, res=2048, samples=16):
    """Bake 2K BaseColor, Roughness, Metallic, ORM, DirectX Normal, Emissive PNGs."""
    # Ensure UV0 is active render & bake target during baking (while DecalUV feeds decal textures!)
    me = obj.data
    me.uv_layers.active = me.uv_layers['UV0']
    me.uv_layers['UV0'].active_render = True

    t_bc = tex_dir / f'T_Salt_{name}_BaseColor.png'
    t_rgh = tex_dir / f'T_Salt_{name}_Roughness.png'
    t_met = tex_dir / f'T_Salt_{name}_Metallic.png'
    t_orm = tex_dir / f'T_Salt_{name}_ORM.png'
    t_nrm = tex_dir / f'T_Salt_{name}_Normal.png'
    t_em = tex_dir / f'T_Salt_{name}_Emissive.png'

    img = bpy.data.images.new(f'_bake_{name}', width=res, height=res, alpha=False, float_buffer=True)
    img.colorspace_settings.name = 'Non-Color'

    # Keep glass/liquid from polluting opaque bake raycast normals if Molotov
    skip = ('MolotovGlass', 'MolotovLiquid') if name == 'Molotov' else ()

    log(f'  [{name}] Baking {res}x{res} BaseColor...')
    bc = bake_socket_as_emit(obj, img, 'Base Color', 0.5, samples=max(4, samples // 2), margin=16, is_color=True, skip_mats=skip)
    save_image_array(bc[:, :, :3], t_bc, 'sRGB')

    log(f'  [{name}] Baking {res}x{res} Emissive...')
    if PROP_SPECS[name]['has_emissive']:
        em = bake_pass_to_array(obj, img, 'EMIT', samples=4, margin=8, skip_mats=skip)
        em_max = float(np.max(em[:, :, :3]))
        em_scale = max(1.0, em_max)
        save_image_array(em[:, :, :3] / em_scale, t_em, 'sRGB')
    else:
        em_scale = 0.0
        save_image_array(np.zeros((res, res, 3), dtype=np.float32), t_em, 'sRGB')

    log(f'  [{name}] Baking {res}x{res} Roughness & Metallic...')
    rgh = bake_socket_as_emit(obj, img, 'Roughness', 0.5, samples=4, margin=16, skip_mats=skip)
    met = bake_socket_as_emit(obj, img, 'Metallic', 0.0, samples=4, margin=16, skip_mats=skip)
    rgh_c = np.clip(rgh[:, :, 0], 0.05, 1.0)
    met_c = np.clip(met[:, :, 0], 0.0, 1.0)
    save_image_array(np.stack([rgh_c, rgh_c, rgh_c], axis=-1), t_rgh, 'Non-Color')
    save_image_array(np.stack([met_c, met_c, met_c], axis=-1), t_met, 'Non-Color')

    log(f'  [{name}] Baking {res}x{res} AO & ORM...')
    ao = bake_pass_to_array(obj, img, 'AO', samples=max(10, samples), margin=16, skip_mats=skip)
    ao_c = np.clip(ao[:, :, 0] * 0.62 + 0.38, 0.38, 1.0)
    orm = np.stack([ao_c, rgh_c, met_c], axis=-1)
    save_image_array(orm, t_orm, 'Non-Color')

    log(f'  [{name}] Baking {res}x{res} Normal (DirectX G-down for UE5)...')
    nrm = bake_pass_to_array(obj, img, 'NORMAL', samples=4, margin=16, skip_mats=skip)
    nrm_dx = nrm[:, :, :3].copy()
    nrm_dx[:, :, 1] = 1.0 - nrm_dx[:, :, 1]
    save_image_array(nrm_dx, t_nrm, 'Non-Color')

    bpy.data.images.remove(img)
    return {
        'base_color': str(t_bc),
        'roughness': str(t_rgh),
        'metallic': str(t_met),
        'orm': str(t_orm),
        'normal': str(t_nrm),
        'emissive': str(t_em),
        'emissive_scale': round(em_scale, 3),
        'resolution': res,
    }


def assign_baked_materials_for_export(name, obj, tex_info):
    """Replace procedural multi-slots with clean baked 2K PBR slot(s) (+ Glass/Liquid on Molotov!)."""
    me = obj.data
    orig_mats = [m.name.split('.')[0] if m else '' for m in me.materials]
    poly_tags = []
    for p in me.polygons:
        mn = orig_mats[p.material_index] if p.material_index < len(orig_mats) else ''
        if name == 'Molotov' and mn == 'MolotovGlass':
            poly_tags.append('glass')
        elif name == 'Molotov' and mn == 'MolotovLiquid':
            poly_tags.append('liquid')
        else:
            poly_tags.append('baked')

    # Drop DecalUV now that decals are baked into UV0!
    d_layer = me.uv_layers.get('DecalUV')
    if d_layer is not None:
        me.uv_layers.remove(d_layer)

    body_name = f'M_Salt_{name}'
    existing = bpy.data.materials.get(body_name)
    if existing is not None:
        existing.name = f'_old_{body_name}'
    mat_b = bpy.data.materials.new(body_name)
    mat_b.use_nodes = True
    nt = mat_b.node_tree
    nodes = nt.nodes
    links = nt.links
    nodes.clear()
    out = nodes.new('ShaderNodeOutputMaterial')
    out.location = (620, 0)
    bsdf = nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.location = (280, 0)
    links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])

    img_bc = bpy.data.images.load(tex_info['base_color'], check_existing=False)
    img_bc.colorspace_settings.name = 'sRGB'
    img_orm = bpy.data.images.load(tex_info['orm'], check_existing=False)
    img_orm.colorspace_settings.name = 'Non-Color'
    img_nrm = bpy.data.images.load(tex_info['normal'], check_existing=False)
    img_nrm.colorspace_settings.name = 'Non-Color'
    img_em = bpy.data.images.load(tex_info['emissive'], check_existing=False)
    img_em.colorspace_settings.name = 'sRGB'

    n_bc = nodes.new('ShaderNodeTexImage'); n_bc.image = img_bc; n_bc.location = (-440, 260)
    n_orm = nodes.new('ShaderNodeTexImage'); n_orm.image = img_orm; n_orm.location = (-440, 0)
    n_nrm = nodes.new('ShaderNodeTexImage'); n_nrm.image = img_nrm; n_nrm.location = (-440, -280)
    n_em = nodes.new('ShaderNodeTexImage'); n_em.image = img_em; n_em.location = (-440, -560)

    sep = nodes.new('ShaderNodeSeparateColor'); sep.location = (-140, 20)
    links.new(n_orm.outputs['Color'], sep.inputs['Color'])
    links.new(sep.outputs['Green'], bsdf.inputs['Roughness'])
    links.new(sep.outputs['Blue'], bsdf.inputs['Metallic'])
    links.new(n_bc.outputs['Color'], bsdf.inputs['Base Color'])

    # Convert DirectX Normal (G-down) back to OpenGL (G-up) for accurate Blender Cycles preview!
    sep_n = nodes.new('ShaderNodeSeparateColor'); sep_n.location = (-160, -280)
    inv_g = nodes.new('ShaderNodeMath'); inv_g.operation = 'SUBTRACT'; inv_g.inputs[0].default_value = 1.0; inv_g.location = (0, -280)
    com_n = nodes.new('ShaderNodeCombineColor'); com_n.location = (130, -280)
    nm = nodes.new('ShaderNodeNormalMap'); nm.location = (130, -430)
    links.new(n_nrm.outputs['Color'], sep_n.inputs['Color'])
    links.new(sep_n.outputs['Red'], com_n.inputs['Red'])
    links.new(sep_n.outputs['Green'], inv_g.inputs[1])
    links.new(inv_g.outputs[0], com_n.inputs['Green'])
    links.new(sep_n.outputs['Blue'], com_n.inputs['Blue'])
    links.new(com_n.outputs['Color'], nm.inputs['Color'])
    links.new(nm.outputs['Normal'], bsdf.inputs['Normal'])

    em_s = float(tex_info.get('emissive_scale', 0.0))
    if em_s > 0.0:
        links.new(n_em.outputs['Color'], bsdf.inputs['Emission Color'])
        bsdf.inputs['Emission Strength'].default_value = em_s

    me.materials.clear()
    me.materials.append(mat_b)
    tag_idx = {'baked': 0}

    if name == 'Molotov':
        mg = bpy.data.materials.new('M_Salt_Molotov_Glass')
        mg.use_nodes = True
        gb = mg.node_tree.nodes.get('Principled BSDF')
        gb.inputs['Base Color'].default_value = (*srgb_to_lin((0.86, 0.95, 0.84)), 1.0)
        gb.inputs['Roughness'].default_value = 0.025
        gb.inputs['Metallic'].default_value = 0.0
        gb.inputs['IOR'].default_value = 1.50
        if 'Transmission Weight' in gb.inputs:
            gb.inputs['Transmission Weight'].default_value = 0.97
        if 'Coat Weight' in gb.inputs:
            gb.inputs['Coat Weight'].default_value = 0.50

        ml = bpy.data.materials.new('M_Salt_Molotov_Liquid')
        ml.use_nodes = True
        lb = ml.node_tree.nodes.get('Principled BSDF')
        lb.inputs['Base Color'].default_value = (*srgb_to_lin((0.99, 0.62, 0.14)), 1.0)
        lb.inputs['Roughness'].default_value = 0.015
        lb.inputs['Metallic'].default_value = 0.0
        lb.inputs['IOR'].default_value = 1.35
        if 'Transmission Weight' in lb.inputs:
            lb.inputs['Transmission Weight'].default_value = 0.96
        if 'Coat Weight' in lb.inputs:
            lb.inputs['Coat Weight'].default_value = 0.0

        me.materials.append(mg)
        me.materials.append(ml)
        tag_idx['glass'] = 1
        tag_idx['liquid'] = 2

    for p, tag in zip(me.polygons, poly_tags):
        p.material_index = tag_idx[tag]


def export_fbx(obj, path):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.ops.export_scene.fbx(
        filepath=str(path),
        use_selection=True,
        apply_unit_scale=True,
        mesh_smooth_type='FACE',
        axis_forward='-Y',
        axis_up='Z',
        add_leaf_bones=False,
        bake_anim=False,
        use_triangles=True,
    )
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


# ---------------------------------------------------------------------------
# Independent Empty-Scene FBX Re-Import Audit
# ---------------------------------------------------------------------------
def audit_exported_prop(name, fbx_path, tex_info):
    spec = PROP_SPECS[name]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(fbx_path), use_custom_normals=True, use_anim=False)

    meshes = [o for o in bpy.data.objects if o.type == 'MESH']
    assert len(meshes) == 1, f'Expected 1 mesh in {fbx_path}, got {len(meshes)}'
    o = meshes[0]
    me = o.data

    tris = sum(max(1, len(p.vertices) - 2) for p in me.polygons)
    verts = len(me.vertices)
    # Re-imported FBX in empty meter scene: multiply by 100 to read cm!
    pts_cm = [o.matrix_world @ v.co * 100.0 for v in me.vertices]
    mn = [round(min(p[i] for p in pts_cm), 3) for i in range(3)]
    mx = [round(max(p[i] for p in pts_cm), 3) for i in range(3)]
    sz = [round(mx[i] - mn[i], 3) for i in range(3)]

    bm = bmesh.new()
    bm.from_mesh(me)
    bm.edges.ensure_lookup_table()
    nm_edges = sum(1 for e in bm.edges if not e.is_manifold)

    # Check connected components & inverted signed volumes!
    visited = set()
    islands = []
    inv_islands = 0
    for f in bm.faces:
        if f.index in visited:
            continue
        stack = [f]
        comp = []
        visited.add(f.index)
        while stack:
            cur = stack.pop()
            comp.append(cur)
            for e in cur.edges:
                for lf in e.link_faces:
                    if lf.index not in visited:
                        visited.add(lf.index)
                        stack.append(lf)
        # Signed volume of island
        vol = 0.0
        for fc in comp:
            vs = [o.matrix_world @ v.co * 100.0 for v in fc.verts]
            v0 = vs[0]
            for i in range(1, len(vs) - 1):
                vol += v0.dot(vs[i].cross(vs[i + 1])) / 6.0
        # Island bbox
        ivs = [o.matrix_world @ v.co * 100.0 for fc in comp for v in fc.verts]
        z_min = min(p.z for p in ivs)
        z_max = max(p.z for p in ivs)
        islands.append((len(comp), round(vol, 4), round(z_min, 2), round(z_max, 2)))
        if vol < -1e-4:
            inv_islands += 1
    bm.free()

    # Check UV bounds & coverage
    uv_layers = [u.name for u in me.uv_layers]
    u_min = v_min = 999.0
    u_max = v_max = -999.0
    if me.uv_layers:
        ud = me.uv_layers[0].data
        for l in ud:
            u, v = l.uv
            if u < u_min: u_min = u
            if u > u_max: u_max = u
            if v < v_min: v_min = v
            if v > v_max: v_max = v
    uv_bounds = [round(u_min, 4), round(v_min, 4), round(u_max, 4), round(v_max, 4)]

    # Measure true atlas occupancy from baked BaseColor PNG
    uv_cov_pct = 0.0
    if tex_info and Path(tex_info['base_color']).is_file():
        tmp_i = bpy.data.images.load(tex_info['base_color'], check_existing=False)
        tw, th = tmp_i.size
        px = np.array(tmp_i.pixels[:], dtype=np.float32).reshape((th, tw, 4))[:, :, :3]
        bpy.data.images.remove(tmp_i)
        uv_cov_pct = round(float(np.count_nonzero(np.max(px, axis=2) > 0.005)) / float(tw * th) * 100.0, 2)

    slots = sorted({m.name.split('.')[0] for m in me.materials if m})
    return {
        'name': name,
        'asset': spec['asset'],
        'label': spec['label'],
        'tris': tris,
        'verts': verts,
        'bounds_min_cm': mn,
        'bounds_max_cm': mx,
        'size_cm': sz,
        'target_cm': list(spec['target_cm']),
        'origin_cm': [round(float(c), 4) for c in (o.location * 100.0)],
        'scale': [round(float(c), 4) for c in o.scale],
        'non_manifold_edges': nm_edges,
        'island_count': len(islands),
        'inverted_volume_islands': inv_islands,
        'materials': slots,
        'uv_layers': uv_layers,
        'uv_bounds': uv_bounds,
        'uv_coverage_pct': uv_cov_pct,
        'fbx_path': str(fbx_path),
        'textures': tex_info,
    }


# ---------------------------------------------------------------------------
# Cycles Studio Multi-Angle Renders (left, right, front, rear, top, 3/4 + closeup)
# USING ACTUAL BAKED 2K PBR PNGs!
# ---------------------------------------------------------------------------
def setup_studio(samples=24, gpu=True):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.unit_settings.system = 'METRIC'
    sc.unit_settings.scale_length = 0.01
    configure_cycles(sc, samples=samples, use_gpu=gpu)
    sc.cycles.use_denoising = True
    sc.cycles.max_bounces = 8
    sc.cycles.diffuse_bounces = 3
    sc.cycles.glossy_bounces = 4
    sc.cycles.transmission_bounces = 8
    sc.cycles.transparent_max_bounces = 8
    sc.view_settings.view_transform = 'AgX'
    sc.view_settings.look = 'AgX - Medium High Contrast'
    sc.view_settings.exposure = 0.25

    world = bpy.data.worlds.new('StudioWorld')
    world.use_nodes = True
    bg = world.node_tree.nodes.get('Background')
    bg.inputs['Color'].default_value = (0.16, 0.18, 0.21, 1.0)
    bg.inputs['Strength'].default_value = 1.25
    sc.world = world

    # Ground matte grid plane at Z=0 so grounding/shadows read immediately!
    bm_g = bmesh.new()
    bmesh.ops.create_grid(bm_g, x_segments=4, y_segments=4, size=120.0)
    me_g = bpy.data.meshes.new('_StudioFloor')
    bm_g.to_mesh(me_g)
    bm_g.free()
    floor = bpy.data.objects.new('_StudioFloor', me_g)
    mf = bpy.data.materials.new('_FloorMat')
    mf.use_nodes = True
    fb = mf.node_tree.nodes.get('Principled BSDF')
    fb.inputs['Base Color'].default_value = (0.14, 0.15, 0.17, 1.0)
    fb.inputs['Roughness'].default_value = 0.85
    me_g.materials.append(mf)
    sc.collection.objects.link(floor)

    for lname, loc, sx, sy, col, energy in [
        ('Key',  (28, -46, 42),  45, 30, (1.00, 0.96, 0.91), 24000),
        ('Fill', (-36, 42, 26),  50, 32, (0.78, 0.88, 1.00), 16000),
        ('Rim',  (36, 38, 30),   32, 22, (0.90, 0.95, 1.00), 18000),
    ]:
        ld = bpy.data.lights.new(lname, type='AREA')
        ld.shape = 'RECTANGLE'
        ld.size = sx
        ld.size_y = sy
        ld.color = col
        ld.energy = energy
        lo = bpy.data.objects.new(lname, ld)
        lo.location = loc
        lo.rotation_euler = (Vector((0, 0, 5)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
        sc.collection.objects.link(lo)

    cam_d = bpy.data.cameras.new('Cam')
    cam_d.clip_start = 0.2
    cam_d.clip_end = 5000.0
    cam = bpy.data.objects.new('Cam', cam_d)
    sc.collection.objects.link(cam)
    sc.camera = cam
    return sc, cam, world, floor


def point_cam(cam, eye, tgt, lens=50.0, ortho_scale=None):
    cam.location = Vector(eye)
    cam.rotation_euler = (Vector(tgt) - Vector(eye)).to_track_quat('-Z', 'Y').to_euler()
    if ortho_scale is not None:
        cam.data.type = 'ORTHO'
        cam.data.ortho_scale = ortho_scale
    else:
        cam.data.type = 'PERSP'
        cam.data.lens = lens


def load_png_rgb(path):
    img = bpy.data.images.load(str(path), check_existing=False)
    w, h = img.size
    arr = np.array(img.pixels[:], dtype=np.float32).reshape((h, w, 4))[:, :, :3]
    bpy.data.images.remove(img)
    return arr


def _wire_baked_preview_mats(name, obj, tex_info):
    """Re-bind the exact baked 2K PNGs (with DirectX->OpenGL G flip) onto re-imported FBX."""
    me = obj.data
    m_body = bpy.data.materials.get(f'M_Salt_{name}')
    if m_body is not None:
        nt = m_body.node_tree
        nodes, links = nt.nodes, nt.links
        nodes.clear()
        out = nodes.new('ShaderNodeOutputMaterial')
        bsdf = nodes.new('ShaderNodeBsdfPrincipled')
        links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])

        img_bc = bpy.data.images.load(tex_info['base_color'], check_existing=True)
        img_bc.colorspace_settings.name = 'sRGB'
        img_orm = bpy.data.images.load(tex_info['orm'], check_existing=True)
        img_orm.colorspace_settings.name = 'Non-Color'
        img_nrm = bpy.data.images.load(tex_info['normal'], check_existing=True)
        img_nrm.colorspace_settings.name = 'Non-Color'
        img_em = bpy.data.images.load(tex_info['emissive'], check_existing=True)
        img_em.colorspace_settings.name = 'sRGB'

        n_bc = nodes.new('ShaderNodeTexImage'); n_bc.image = img_bc
        n_orm = nodes.new('ShaderNodeTexImage'); n_orm.image = img_orm
        n_nrm = nodes.new('ShaderNodeTexImage'); n_nrm.image = img_nrm
        n_em = nodes.new('ShaderNodeTexImage'); n_em.image = img_em

        sep = nodes.new('ShaderNodeSeparateColor')
        links.new(n_orm.outputs['Color'], sep.inputs['Color'])
        links.new(sep.outputs['Green'], bsdf.inputs['Roughness'])
        links.new(sep.outputs['Blue'], bsdf.inputs['Metallic'])
        links.new(n_bc.outputs['Color'], bsdf.inputs['Base Color'])

        sep_n = nodes.new('ShaderNodeSeparateColor')
        inv_g = nodes.new('ShaderNodeMath'); inv_g.operation = 'SUBTRACT'; inv_g.inputs[0].default_value = 1.0
        com_n = nodes.new('ShaderNodeCombineColor')
        nm = nodes.new('ShaderNodeNormalMap')
        links.new(n_nrm.outputs['Color'], sep_n.inputs['Color'])
        links.new(sep_n.outputs['Red'], com_n.inputs['Red'])
        links.new(sep_n.outputs['Green'], inv_g.inputs[1])
        links.new(inv_g.outputs[0], com_n.inputs['Green'])
        links.new(sep_n.outputs['Blue'], com_n.inputs['Blue'])
        links.new(com_n.outputs['Color'], nm.inputs['Color'])
        links.new(nm.outputs['Normal'], bsdf.inputs['Normal'])

        if float(tex_info.get('emissive_scale', 0.0)) > 0.0:
            links.new(n_em.outputs['Color'], bsdf.inputs['Emission Color'])
            bsdf.inputs['Emission Strength'].default_value = float(tex_info['emissive_scale'])

    if name == 'Molotov':
        mg = bpy.data.materials.get('M_Salt_Molotov_Glass')
        if mg is not None:
            gb = mg.node_tree.nodes.get('Principled BSDF')
            gb.inputs['Base Color'].default_value = (*srgb_to_lin((0.86, 0.95, 0.84)), 1.0)
            gb.inputs['Roughness'].default_value = 0.025
            gb.inputs['IOR'].default_value = 1.50
            if 'Transmission Weight' in gb.inputs:
                gb.inputs['Transmission Weight'].default_value = 0.97
            if 'Coat Weight' in gb.inputs:
                gb.inputs['Coat Weight'].default_value = 0.50
        ml = bpy.data.materials.get('M_Salt_Molotov_Liquid')
        if ml is not None:
            lb = ml.node_tree.nodes.get('Principled BSDF')
            lb.inputs['Base Color'].default_value = (*srgb_to_lin((0.99, 0.62, 0.14)), 1.0)
            lb.inputs['Roughness'].default_value = 0.015
            lb.inputs['IOR'].default_value = 1.35
            if 'Transmission Weight' in lb.inputs:
                lb.inputs['Transmission Weight'].default_value = 0.96
            if 'Coat Weight' in lb.inputs:
                lb.inputs['Coat Weight'].default_value = 0.0


def _rescale_imported(obj):
    raw_pts = [obj.matrix_world @ v.co for v in obj.data.vertices]
    span = max(max(p[i] for p in raw_pts) - min(p[i] for p in raw_pts) for i in range(3))
    if span < 2.0:
        obj.scale = obj.scale * 100.0
    bpy.context.view_layer.update()


def _relight_around(center, span):
    for lname, rel, energy in [
        ('Key',  (0.9, -1.7, 1.35), 24000 * (span / 18.0) ** 1.7),
        ('Fill', (-1.2, 1.5, 0.95), 16000 * (span / 18.0) ** 1.7),
        ('Rim',  (1.1, 1.3, 1.15),  18000 * (span / 18.0) ** 1.7),
    ]:
        lo = bpy.data.objects[lname]
        lo.location = center + Vector(rel) * span
        lo.rotation_euler = (center - lo.location).to_track_quat('-Z', 'Y').to_euler()
        lo.data.energy = energy


def render_prop_review_pack(name, fbx_path, tex_info, rev_dir):
    rev_dir.mkdir(parents=True, exist_ok=True)
    sc, cam, world, floor = setup_studio(samples=28, gpu=True)

    bpy.ops.import_scene.fbx(filepath=str(fbx_path), use_custom_normals=True, use_anim=False)
    obj = next(o for o in bpy.data.objects if o.type == 'MESH' and o.name != '_StudioFloor')
    _rescale_imported(obj)
    _wire_baked_preview_mats(name, obj, tex_info)

    pts = [obj.matrix_world @ v.co for v in obj.data.vertices]
    mn = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    mx = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    center = (mn + mx) * 0.5
    ext = mx - mn
    span = max(ext.x, ext.y, ext.z)
    _relight_around(center, span)

    # 1. Hero 3/4 Render (1280x720) — generous padding so ZERO clipping on any prop!
    sc.render.resolution_x = 1280
    sc.render.resolution_y = 720
    sc.cycles.samples = 36
    hero_eye = center + Vector((span * 0.95, -span * 2.15, span * 0.85))
    if name in ('C4', 'DefuseKit'):
        hero_eye = center + Vector((span * 0.38, -span * 1.45, span * 1.38))
    elif name == 'Molotov':
        hero_eye = center + Vector((span * 0.72, -span * 2.18, span * 0.38))
    hero_path = rev_dir / f'Salt_{name}_hero.png'
    point_cam(cam, hero_eye, center, lens=45.0)
    sc.render.filepath = str(hero_path)
    bpy.ops.render.render(write_still=True)

    # 2. 6-View Contact Sheet (left, right, front, rear, top, 3/4 -> 3x2 tiles @ 640x480 = 1920x960)
    tw, th = 640, 480
    sc.render.resolution_x = tw
    sc.render.resolution_y = th
    sc.cycles.samples = 24
    os_scale = span * 1.62
    views = [
        ('left',  center + Vector((0.0, -span * 2.2, 0.0)), center, os_scale, None),
        ('right', center + Vector((0.0,  span * 2.2, 0.0)), center, os_scale, None),
        ('front', center + Vector((span * 2.2, 0.0, 0.0)),  center, os_scale, None),
        ('rear',  center + Vector((-span * 2.2, 0.0, 0.0)), center, os_scale, None),
        ('top',   center + Vector((0.0, 0.0, span * 2.2)),  center, os_scale, None),
        ('3q',    hero_eye,                                 center, None,     45.0),
    ]
    sheet = np.zeros((th * 2, tw * 3, 3), dtype=np.float32)
    tmp_tile = rev_dir / f'_tile_{name}.png'
    for idx, (lab, eye, tgt, osc, ln) in enumerate(views):
        if lab == 'top':
            floor.hide_render = False
        else:
            floor.hide_render = False
        point_cam(cam, eye, tgt, lens=ln or 48.0, ortho_scale=osc)
        # Ensure top ortho camera doesn't flip weirdly
        if lab == 'top':
            cam.rotation_euler = Euler((0.0, 0.0, 0.0), 'XYZ')
        sc.render.filepath = str(tmp_tile)
        bpy.ops.render.render(write_still=True)
        tile = load_png_rgb(tmp_tile)
        row, col = divmod(idx, 3)
        y0 = (1 - row) * th
        x0 = col * tw
        sheet[y0:y0 + th, x0:x0 + tw, :] = tile
    if tmp_tile.exists():
        tmp_tile.unlink()
    sheet_path = rev_dir / f'Salt_{name}_sheet.png'
    save_image_array(sheet, sheet_path, 'sRGB')
    return {'hero': str(hero_path), 'sheet': str(sheet_path)}


def render_lineup(manifest, rev_dir):
    """Side-by-side scale lineup contact sheet showing ALL 6 props together on Z=0!"""
    sc, cam, world, floor = setup_studio(samples=36, gpu=True)
    # Place props spaced cleanly left-to-right on Z=0 plane!
    order = ['HE', 'Smoke', 'Flash', 'Molotov', 'C4', 'DefuseKit']
    x_offsets = [-36.0, -25.5, -15.5, -4.5, 11.5, 39.0]
    for name, xo in zip(order, x_offsets):
        if name not in manifest:
            continue
        meta = manifest[name]
        bpy.ops.import_scene.fbx(filepath=meta['fbx_path'], use_custom_normals=True, use_anim=False)
        obj = next(o for o in bpy.data.objects if o.type == 'MESH' and o.name == meta['asset'] or (o.type == 'MESH' and meta['asset'] in o.name and o != floor))
        _rescale_imported(obj)
        _wire_baked_preview_mats(name, obj, meta['textures'])
        obj.location = Vector((xo, 0.0, 0.0))
        if name == 'Molotov':
            # Rotate wick forward-right for clear lineup silhouette
            obj.rotation_euler = Euler((0.0, 0.0, radians(-20.0)), 'XYZ')
    bpy.context.view_layer.update()

    # Wide studio lighting over entire 80 cm lineup!
    for lname, loc, sx, sy, energy in [
        ('Key',  (15, -85, 62), 95, 55, 110000),
        ('Fill', (-45, 70, 42), 95, 55, 72000),
        ('Rim',  (55, 60, 48),  65, 38, 78000),
    ]:
        lo = bpy.data.objects[lname]
        lo.location = loc
        lo.data.size = sx
        lo.data.size_y = sy
        lo.data.energy = energy
        lo.rotation_euler = (Vector((0, 0, 8)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()

    sc.render.resolution_x = 1920
    sc.render.resolution_y = 720
    sc.cycles.samples = 40
    point_cam(cam, (3.0, -118.0, 38.0), (3.0, 0.0, 8.5), lens=36.0)
    lineup_path = rev_dir / 'SaltProps_lineup.png'
    sc.render.filepath = str(lineup_path)
    bpy.ops.render.render(write_still=True)
    return str(lineup_path)


# ---------------------------------------------------------------------------
# Build Orchestrator
# ---------------------------------------------------------------------------
def build_prop(name, out_dir, round_num, decal_paths, res=2048, samples=16, skip_renders=False):
    log(f'=== BUILDING SM_Salt_{name} (Round {round_num}) ===')
    fbx_dir = out_dir / 'FBX'
    blend_dir = out_dir / 'Blend'
    tex_dir = out_dir / 'Textures'
    rev_dir = out_dir / f'Review_R{round_num}'
    for d in (fbx_dir, blend_dir, tex_dir, rev_dir):
        d.mkdir(parents=True, exist_ok=True)

    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.unit_settings.system = 'METRIC'
    sc.unit_settings.scale_length = 0.01
    bpy.context.preferences.filepaths.save_version = 0
    dev = configure_cycles(sc, samples=samples, use_gpu=True)
    log(f'  [{name}] Cycles device: {dev}')

    mats = build_materials(decal_paths)
    gb = GeoBuilder()
    BUILDERS[name](gb)
    obj = gb.to_object(f'SM_Salt_{name}', mats, pivot=(0.0, 0.0, 0.0))

    # Ground exact bottom vertex at Z = 0.0!
    min_z = min(v.co.z for v in obj.data.vertices)
    if abs(min_z) > 1e-4:
        for v in obj.data.vertices:
            v.co.z -= min_z
        obj.data.update()

    log(f'  [{name}] Polys={len(obj.data.polygons)} Verts={len(obj.data.vertices)}')
    unwrap_uv0_preserving_decal_priority(obj)

    tex_info = bake_prop_pbr(name, obj, tex_dir, res=res, samples=samples)
    assign_baked_materials_for_export(name, obj, tex_info)

    fbx_path = fbx_dir / f'SM_Salt_{name}.fbx'
    sha = export_fbx(obj, fbx_path)
    blend_path = blend_dir / f'SM_Salt_{name}.blend'
    bpy.ops.wm.save_as_mainfile(filepath=str(blend_path), compress=True)
    log(f'  [{name}] Exported {fbx_path.name} + {blend_path.name}')

    audit = audit_exported_prop(name, fbx_path, tex_info)
    audit['sha256_fbx'] = sha
    log(f'  [{name}] Audit: size={audit["size_cm"]}cm tris={audit["tris"]} verts={audit["verts"]} '
        f'nm={audit["non_manifold_edges"]} inv={audit["inverted_volume_islands"]} '
        f'mats={audit["materials"]} uv_cov={audit["uv_coverage_pct"]}%')

    if not skip_renders:
        renders = render_prop_review_pack(name, fbx_path, tex_info, rev_dir)
        audit['renders'] = renders
    return audit


def parse_cli():
    argv = sys.argv
    if '--' in argv:
        argv = argv[argv.index('--') + 1:]
    else:
        argv = []
    p = argparse.ArgumentParser()
    p.add_argument('--out', default=r'C:\MA-Work\Art157_SaltProps')
    p.add_argument('--round', type=int, default=1)
    p.add_argument('--only', default='all')
    p.add_argument('--res', type=int, default=2048)
    p.add_argument('--samples', type=int, default=16)
    p.add_argument('--skip-renders', action='store_true')
    return p.parse_args(argv)


def main():
    global LOG_PATH
    args = parse_cli()
    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)
    LOG_PATH = out_dir / f'build_r{args.round}.log'
    if LOG_PATH.exists():
        LOG_PATH.unlink()
    done_file = out_dir / f'build_r{args.round}.done'
    err_file = out_dir / f'build_r{args.round}.err'
    for f in (done_file, err_file):
        if f.exists():
            f.unlink()

    try:
        decal_paths = generate_decals(out_dir / 'Decals')
        names = list(PROP_SPECS.keys()) if args.only == 'all' else [n.strip() for n in args.only.split(',') if n.strip()]
        log(f'SaltProps157.py Round {args.round}: targets={names} res={args.res} samples={args.samples}')
        manifest_path = out_dir / 'manifest.json'
        manifest = json.loads(manifest_path.read_text(encoding='utf-8')) if manifest_path.exists() else {}
        for name in names:
            manifest[name] = build_prop(name, out_dir, args.round, decal_paths,
                                        res=args.res, samples=args.samples, skip_renders=args.skip_renders)
        manifest_path.write_text(json.dumps(manifest, indent=2), encoding='utf-8')
        if not args.skip_renders:
            rev_dir = out_dir / f'Review_R{args.round}'
            lineup = render_lineup(manifest, rev_dir)
            log(f'Lineup rendered: {lineup}')
        audit_path = out_dir / f'audit_r{args.round}.json'
        audit_path.write_text(json.dumps({k: manifest[k] for k in names}, indent=2), encoding='utf-8')
        log(f'ALL DONE! Wrote {audit_path}')
        done_file.write_text('OK', encoding='utf-8')
    except Exception:
        tb = traceback.format_exc()
        log('FATAL:\n' + tb)
        err_file.write_text(tb, encoding='utf-8')
        done_file.write_text('ERR', encoding='utf-8')


if __name__ == '__main__':
    main()
