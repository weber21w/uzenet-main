#!/usr/bin/env python3
"""Visual (192x128 256-color Mode 0 CCC) + Crisp Reader (224x128 Mode 1 Hi-Res CCC)
framebuffer encoder and temporal delta differ for UzeNetBrowser v2.

Matches the exact SPI RAM framebuffer layout of UzenetTube's video_ccc.S:
  - Mode 0 (192x144, 4x4 CCC): 48 blocks/row x 36 block-rows, 192 B/row
      [fg0,bg0,...,fg47,bg47 (96 B), pat_hi[48], pat_lo[48]]
      Viewport rows 2..33 (32 block-rows = 128 px) -> 6,144 B full keyframe
  - Mode 1 (224x144, 8x4 Hi-Res CCC): 28 blocks/row x 36 block-rows, 168 B/row
      [fg0,bg0,...,fg27,bg27 (56 B), pat_r0[28], pat_r1[28], pat_r2[28], pat_r3[28]]
      Viewport rows 2..33 (32 block-rows = 128 px) -> 5,376 B full keyframe
      Fits 56 crisp 4x8 characters per line x 16 lines with per-cell RGB332 colors!
"""
from __future__ import annotations

import io
import struct
import textwrap
from typing import Any

import numpy as np
from PIL import Image, ImageEnhance, ImageFilter

# Viewport block geometry (rows 0..1 = top chrome bar, rows 2..33 = viewport, rows 34..35 = status)
VP_TOP_ROW = 2
VP_ROWS = 32          # 32 * 4 = 128 px tall
M0_BLOCKS_X = 48      # 48 * 4 = 192 px wide
M0_ROW_BYTES = 192
M0_VP_BYTES = VP_ROWS * M0_ROW_BYTES  # 6,144 B
M1_BLOCKS_X = 28      # 28 * 8 = 224 px wide
M1_ROW_BYTES = 168
M1_VP_BYTES = VP_ROWS * M1_ROW_BYTES  # 5,376 B

# Uzebox RGB332 (BBGGGRRR) palette lookup
_BAYER_4X4 = (
    np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], dtype=np.float32) / 16.0 - 0.5
)
_QSTEPS = np.array([255.0 / 7.0, 255.0 / 7.0, 255.0 / 3.0], dtype=np.float32)

# Exact 4x8 bitmap font (ASCII 0x20..0x5F, matches avr/src/font4x8.h 1:1!)
def _g(r0, r1, r2, r3, r4, r5, r6, r7):
    return (r0, r1, r2, r3, r4, r5, r6, r7)

FONT_4X8 = [
    _g(0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0), # ' '
    _g(0x4,0x4,0x4,0x4,0x4,0x0,0x4,0x0), # '!'
    _g(0xA,0xA,0x0,0x0,0x0,0x0,0x0,0x0), # '"'
    _g(0xA,0xE,0xA,0xA,0xE,0xA,0x0,0x0), # '#'
    _g(0x4,0xE,0x8,0xE,0x2,0xE,0x4,0x0), # '$'
    _g(0xA,0x2,0x4,0x4,0x8,0xA,0x0,0x0), # '%'
    _g(0x4,0xA,0x4,0xA,0xA,0x6,0x0,0x0), # '&'
    _g(0x4,0x4,0x0,0x0,0x0,0x0,0x0,0x0), # '''
    _g(0x2,0x4,0x8,0x8,0x8,0x4,0x2,0x0), # '('
    _g(0x8,0x4,0x2,0x2,0x2,0x4,0x8,0x0), # ')'
    _g(0x0,0xA,0x4,0xE,0x4,0xA,0x0,0x0), # '*'
    _g(0x0,0x4,0x4,0xE,0x4,0x4,0x0,0x0), # '+'
    _g(0x0,0x0,0x0,0x0,0x0,0x4,0x8,0x0), # ','
    _g(0x0,0x0,0x0,0xE,0x0,0x0,0x0,0x0), # '-'
    _g(0x0,0x0,0x0,0x0,0x0,0x4,0x4,0x0), # '.'
    _g(0x2,0x2,0x4,0x4,0x8,0x8,0x0,0x0), # '/'
    _g(0xE,0xA,0xA,0xA,0xA,0xA,0xE,0x0), # '0'
    _g(0x4,0xC,0x4,0x4,0x4,0x4,0xE,0x0), # '1'
    _g(0xE,0x2,0x2,0xE,0x8,0x8,0xE,0x0), # '2'
    _g(0xE,0x2,0x2,0x6,0x2,0x2,0xE,0x0), # '3'
    _g(0xA,0xA,0xA,0xE,0x2,0x2,0x2,0x0), # '4'
    _g(0xE,0x8,0x8,0xE,0x2,0x2,0xE,0x0), # '5'
    _g(0xE,0x8,0x8,0xE,0xA,0xA,0xE,0x0), # '6'
    _g(0xE,0x2,0x2,0x4,0x4,0x4,0x4,0x0), # '7'
    _g(0xE,0xA,0xA,0xE,0xA,0xA,0xE,0x0), # '8'
    _g(0xE,0xA,0xA,0xE,0x2,0x2,0xE,0x0), # '9'
    _g(0x0,0x4,0x4,0x0,0x4,0x4,0x0,0x0), # ':'
    _g(0x0,0x4,0x4,0x0,0x4,0x4,0x8,0x0), # ';'
    _g(0x0,0x2,0x4,0x8,0x4,0x2,0x0,0x0), # '<'
    _g(0x0,0x0,0xE,0x0,0xE,0x0,0x0,0x0), # '='
    _g(0x0,0x8,0x4,0x2,0x4,0x8,0x0,0x0), # '>'
    _g(0xE,0x2,0x2,0x4,0x4,0x0,0x4,0x0), # '?'
    _g(0xE,0xA,0xE,0xE,0x8,0x8,0xE,0x0), # '@'
    _g(0x4,0xA,0xA,0xE,0xA,0xA,0xA,0x0), # 'A'
    _g(0xC,0xA,0xA,0xC,0xA,0xA,0xC,0x0), # 'B'
    _g(0x6,0x8,0x8,0x8,0x8,0x8,0x6,0x0), # 'C'
    _g(0xC,0xA,0xA,0xA,0xA,0xA,0xC,0x0), # 'D'
    _g(0xE,0x8,0x8,0xC,0x8,0x8,0xE,0x0), # 'E'
    _g(0xE,0x8,0x8,0xC,0x8,0x8,0x8,0x0), # 'F'
    _g(0x6,0x8,0x8,0xA,0xA,0xA,0x6,0x0), # 'G'
    _g(0xA,0xA,0xA,0xE,0xA,0xA,0xA,0x0), # 'H'
    _g(0xE,0x4,0x4,0x4,0x4,0x4,0xE,0x0), # 'I'
    _g(0x2,0x2,0x2,0x2,0xA,0xA,0x4,0x0), # 'J'
    _g(0xA,0xA,0xC,0xC,0xA,0xA,0xA,0x0), # 'K'
    _g(0x8,0x8,0x8,0x8,0x8,0x8,0xE,0x0), # 'L'
    _g(0xA,0xE,0xE,0xA,0xA,0xA,0xA,0x0), # 'M'
    _g(0xE,0xA,0xA,0xA,0xA,0xA,0xA,0x0), # 'N'
    _g(0x4,0xA,0xA,0xA,0xA,0xA,0x4,0x0), # 'O'
    _g(0xC,0xA,0xA,0xC,0x8,0x8,0x8,0x0), # 'P'
    _g(0x4,0xA,0xA,0xA,0xA,0xE,0x6,0x0), # 'Q'
    _g(0xC,0xA,0xA,0xC,0xA,0xA,0xA,0x0), # 'R'
    _g(0x6,0x8,0x8,0x4,0x2,0x2,0xC,0x0), # 'S'
    _g(0xE,0x4,0x4,0x4,0x4,0x4,0x4,0x0), # 'T'
    _g(0xA,0xA,0xA,0xA,0xA,0xA,0xE,0x0), # 'U'
    _g(0xA,0xA,0xA,0xA,0xA,0x4,0x4,0x0), # 'V'
    _g(0xA,0xA,0xA,0xA,0xE,0xE,0xA,0x0), # 'W'
    _g(0xA,0xA,0x4,0x4,0x4,0xA,0xA,0x0), # 'X'
    _g(0xA,0xA,0xA,0x4,0x4,0x4,0x4,0x0), # 'Y'
    _g(0xE,0x2,0x2,0x4,0x8,0x8,0xE,0x0), # 'Z'
    _g(0x6,0x4,0x4,0x4,0x4,0x4,0x6,0x0), # '['
    _g(0x8,0x8,0x4,0x4,0x2,0x2,0x0,0x0), # '\'
    _g(0xC,0x4,0x4,0x4,0x4,0x4,0xC,0x0), # ']'
    _g(0x4,0xA,0x0,0x0,0x0,0x0,0x0,0x0), # '^'
    _g(0x0,0x0,0x0,0x0,0x0,0x0,0xE,0x0), # '_'
]


def rgb24_to_rgb332(rgb: np.ndarray) -> np.ndarray:
    """Convert (..., 3) float/uint8 RGB to Uzebox BBGGGRRR uint8."""
    r = np.clip(np.rint(rgb[..., 0] * (7.0 / 255.0)), 0, 7).astype(np.uint8)
    g = np.clip(np.rint(rgb[..., 1] * (7.0 / 255.0)), 0, 7).astype(np.uint8)
    b = np.clip(np.rint(rgb[..., 2] * (3.0 / 255.0)), 0, 3).astype(np.uint8)
    return (b << 6) | (g << 3) | r


def encode_visual_mode0(png_bytes: bytes, dither: float = 0.35) -> bytes:
    """Encode a Chromium PNG screenshot into a 192x128 Mode 0 (4x4 CCC) viewport buffer (6,144 B)."""
    img = Image.open(io.BytesIO(png_bytes)).convert("RGB")
    if img.size != (192, 128):
        img = img.resize((192, 128), Image.Resampling.LANCZOS)
    img = img.filter(ImageFilter.UnsharpMask(radius=0.8, percent=90, threshold=2))
    img = ImageEnhance.Contrast(img).enhance(1.08)
    arr = np.asarray(img, dtype=np.float32)  # (128, 192, 3)

    # Reshape into (32*48 = 1536, 16, 3) 4x4 blocks
    blocks = arr.reshape(VP_ROWS, 4, M0_BLOCKS_X, 4, 3).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 3)
    if dither > 0.0:
        # Suppress dither on flat solid web backgrounds so CSS colors stay crisp (no checkerboard!)
        spread = (blocks.max(axis=1) - blocks.min(axis=1)).max(axis=1)  # (N,)
        d_scale = np.where(spread < 12.0, 0.0, dither).astype(np.float32)[:, None, None]
        bayer = _BAYER_4X4.reshape(1, 16, 1) * (_QSTEPS.reshape(1, 1, 3) * d_scale)
        work = np.clip(blocks + bayer, 0.0, 255.0)
    else:
        work = blocks

    # Perceptual luma split (2R + 4G + 1B)
    luma = work[..., 0] * 2.0 + work[..., 1] * 4.0 + work[..., 2]
    mean_l = luma.mean(axis=1, keepdims=True)
    hi_mask = luma >= mean_l  # (N, 16)

    # Compute cluster RGB means
    hi_cnt = np.maximum(hi_mask.sum(axis=1, keepdims=True), 1)
    lo_mask = ~hi_mask
    lo_cnt = np.maximum(lo_mask.sum(axis=1, keepdims=True), 1)

    fg_rgb = (work * hi_mask[..., None]).sum(axis=1) / hi_cnt
    bg_rgb = (work * lo_mask[..., None]).sum(axis=1) / lo_cnt
    # Handle uniform blocks cleanly
    all_hi = (lo_mask.sum(axis=1) == 0)
    bg_rgb[all_hi] = fg_rgb[all_hi]

    fg_c = rgb24_to_rgb332(fg_rgb)
    bg_c = rgb24_to_rgb332(bg_rgb)

    # Re-assign each pixel to nearest quantized fg/bg endpoint
    fg_q = np.stack([(fg_c & 7) * (255.0 / 7.0), ((fg_c >> 3) & 7) * (255.0 / 7.0), ((fg_c >> 6) & 3) * (255.0 / 3.0)], axis=-1)
    bg_q = np.stack([(bg_c & 7) * (255.0 / 7.0), ((bg_c >> 3) & 7) * (255.0 / 7.0), ((bg_c >> 6) & 3) * (255.0 / 3.0)], axis=-1)
    d_fg = ((work - fg_q[:, None, :]) ** 2).sum(axis=-1)
    d_bg = ((work - bg_q[:, None, :]) ** 2).sum(axis=-1)
    bits = (d_fg <= d_bg).astype(np.uint8)  # (N, 16)

    # Pack 16 bits into pat_hi (rows 0..1) and pat_lo (rows 2..3), MSB-first
    w8 = np.array([128, 64, 32, 16, 8, 4, 2, 1], dtype=np.uint8)
    pat_hi = (bits[:, :8] * w8).sum(axis=1).astype(np.uint8)
    pat_lo = (bits[:, 8:] * w8).sum(axis=1).astype(np.uint8)

    # Pack into striped Mode 0 rows: [fg0,bg0,...,fg47,bg47 (96B), pat_hi(48B), pat_lo(48B)]
    out = bytearray(M0_VP_BYTES)
    fg_c = fg_c.reshape(VP_ROWS, M0_BLOCKS_X)
    bg_c = bg_c.reshape(VP_ROWS, M0_BLOCKS_X)
    pat_hi = pat_hi.reshape(VP_ROWS, M0_BLOCKS_X)
    pat_lo = pat_lo.reshape(VP_ROWS, M0_BLOCKS_X)

    for r in range(VP_ROWS):
        base = r * M0_ROW_BYTES
        pairs = np.empty(M0_BLOCKS_X * 2, dtype=np.uint8)
        pairs[0::2] = fg_c[r]
        pairs[1::2] = bg_c[r]
        out[base : base + 96] = pairs.tobytes()
        out[base + 96 : base + 144] = pat_hi[r].tobytes()
        out[base + 144 : base + 192] = pat_lo[r].tobytes()
    return bytes(out)


def _glyph_rows(ch: str) -> tuple[int, ...]:
    c = ord(ch)
    if 97 <= c <= 122:
        c -= 32
    if c < 32 or c > 95:
        c = 32
    return FONT_4X8[c - 32]


def build_reader_layout(blocks: list[dict[str, Any]], width_chars: int = 56) -> tuple[list[tuple[str, int, int, str | None]], list[dict[str, Any]]]:
    """Flatten DOM blocks into 56-column colored Reader lines + clickable link map.

    Each line is (text_56, fg_rgb332, bg_rgb332, link_id_or_None).
    """
    COL_BG = 0x00       # crisp black background
    COL_HEAD = 0x3F     # bright yellow headings
    COL_TEXT = 0xED     # crisp light gray/white body
    COL_LINK = 0xF8     # bright cyan links
    COL_BTN = 0x38      # bright green buttons
    COL_INPUT = 0xC7    # bright magenta form inputs

    lines: list[tuple[str, int, int, str | None]] = []
    links: list[dict[str, Any]] = []

    for blk in blocks:
        kind = blk.get("kind", "text")
        raw = str(blk.get("text", "")).strip()
        if not raw and kind != "input":
            continue
        if kind == "heading":
            if lines and lines[-1][0].strip():
                lines.append(("", COL_TEXT, COL_BG, None))
            for w in textwrap.wrap(raw.upper(), width=width_chars)[:3]:
                lines.append((w, COL_HEAD, COL_BG, None))
            lines.append(("-" * min(width_chars, max(8, len(raw))), 0x49, COL_BG, None))
        elif kind == "link":
            idx = len(links)
            tag = f"[{idx + 1}] {raw}"
            links.append({"id": blk.get("id", ""), "kind": "link", "url": blk.get("url", ""), "text": raw, "line": len(lines)})
            for w in textwrap.wrap(tag, width=width_chars)[:2]:
                lines.append((w, COL_LINK, COL_BG, blk.get("id", "")))
        elif kind == "button":
            idx = len(links)
            tag = f"<{idx + 1}: {raw}>"
            links.append({"id": blk.get("id", ""), "kind": "button", "url": "", "text": raw, "line": len(lines)})
            lines.append((tag[:width_chars], COL_BTN, COL_BG, blk.get("id", "")))
        elif kind == "input":
            idx = len(links)
            val = str(blk.get("value", ""))
            tag = f"[{idx + 1} IN: {val or raw or 'type here'}]"
            links.append({"id": blk.get("id", ""), "kind": "input", "url": "", "text": raw, "value": val, "line": len(lines)})
            lines.append((tag[:width_chars], COL_INPUT, COL_BG, blk.get("id", "")))
        else:
            for w in textwrap.wrap(raw, width=width_chars):
                lines.append((w, COL_TEXT, COL_BG, None))
                if len(lines) >= 240:
                    break
        if len(lines) >= 240:
            break

    if not lines:
        lines.append(("(EMPTY PAGE - PRESS X FOR VISUAL MODE)", COL_HEAD, COL_BG, None))
    return lines, links


def encode_reader_mode1(
    lines: list[tuple[str, int, int, str | None]],
    scroll_line: int,
    selected_link_id: str | None,
) -> bytes:
    """Render 16 text lines (56 chars wide) directly into Mode 1 Hi-Res 224x128 CCC (5,376 B).

    Each Mode 1 block is 8x4 pixels = 2 side-by-side 4x4 half-glyphs!
    1 text row (8 px tall) = 2 block-rows (top half rows 0..3, bottom half rows 4..7).
    """
    out = bytearray(M1_VP_BYTES)
    COL_SEL_BG = 0x38  # bright green selection highlight
    COL_SEL_FG = 0x00  # crisp black text on selection

    for tr in range(16):
        li = scroll_line + tr
        if 0 <= li < len(lines):
            txt, fg, bg, lid = lines[li]
            if lid and selected_link_id and lid == selected_link_id:
                fg, bg = COL_SEL_FG, COL_SEL_BG
        else:
            txt, fg, bg = "", 0xED, 0x00
        padded = txt[:56].ljust(56)

        for half in range(2):
            br = tr * 2 + half
            base = br * M1_ROW_BYTES
            r_off = half * 4
            for bx in range(M1_BLOCKS_X):
                out[base + bx * 2 + 0] = fg
                out[base + bx * 2 + 1] = bg
                g_l = _glyph_rows(padded[bx * 2])
                g_r = _glyph_rows(padded[bx * 2 + 1])
                for y in range(4):
                    out[base + 56 + y * M1_BLOCKS_X + bx] = ((g_l[r_off + y] & 0x0F) << 4) | (g_r[r_off + y] & 0x0F)
    return bytes(out)


def diff_viewport_delta(prev: bytes | None, cur: bytes, mode: int) -> tuple[bool, bytes]:
    """Compare previous & current viewport buffers; emit delta block list if smaller than keyframe.

    Returns (is_delta, payload_bytes):
      - If keyframe (is_delta=False): raw viewport bytes (6,144 B Mode 0 or 5,376 B Mode 1)
      - If delta (is_delta=True): [count_u16_le, entries...]
          Mode 0 entry (6 B): [row_u8, bx_u8, fg, bg, pat_hi, pat_lo]
          Mode 1 entry (8 B): [row_u8, bx_u8, fg, bg, r0, r1, r2, r3]
    """
    if prev is None or len(prev) != len(cur):
        return False, cur

    blocks_x = M1_BLOCKS_X if mode == 1 else M0_BLOCKS_X
    row_bytes = M1_ROW_BYTES if mode == 1 else M0_ROW_BYTES
    entry_sz = 8 if mode == 1 else 6
    max_delta_blocks = (len(cur) * 3) // (4 * entry_sz)

    changed = bytearray()
    count = 0
    for r in range(VP_ROWS):
        base = r * row_bytes
        if prev[base : base + row_bytes] == cur[base : base + row_bytes]:
            continue
        if mode == 0:
            for bx in range(blocks_x):
                fg = cur[base + bx * 2]
                bg = cur[base + bx * 2 + 1]
                hi = cur[base + 96 + bx]
                lo = cur[base + 144 + bx]
                if (fg != prev[base + bx * 2] or bg != prev[base + bx * 2 + 1] or
                        hi != prev[base + 96 + bx] or lo != prev[base + 144 + bx]):
                    changed.extend((r, bx, fg, bg, hi, lo))
                    count += 1
                    if count > max_delta_blocks:
                        return False, cur
        else:
            for bx in range(blocks_x):
                fg = cur[base + bx * 2]
                bg = cur[base + bx * 2 + 1]
                r0 = cur[base + 56 + bx]
                r1 = cur[base + 84 + bx]
                r2 = cur[base + 112 + bx]
                r3 = cur[base + 140 + bx]
                if (fg != prev[base + bx * 2] or bg != prev[base + bx * 2 + 1] or
                        r0 != prev[base + 56 + bx] or r1 != prev[base + 84 + bx] or
                        r2 != prev[base + 112 + bx] or r3 != prev[base + 140 + bx]):
                    changed.extend((r, bx, fg, bg, r0, r1, r2, r3))
                    count += 1
                    if count > max_delta_blocks:
                        return False, cur
    return True, struct.pack("<H", count) + bytes(changed)
