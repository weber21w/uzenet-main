#!/usr/bin/env python3
"""Generate FreeTennis 16-Color 4bpp Coprocessor Edition assets:
  1. 28 x 16-color indexed player poses (14 back 16x22 + 14 front 12x18 = 7,952 B)
     converted from original Free Tennis 0.4.8 frames (fits in 8 KiB online arena!)
  2. 8 x 4-bit IMA ADPCM tennis & UI SFX in PROGMEM (coproc/ft_sfx_data.h)
  3. 3 x seamless-looping IMA ADPCM soundtracks (music/track_*.adpcm)
  4. Unified FTCPPAK1 pack (data/FREETEN.DAT) + UZFILES1 bundling into FreeTennis.uze
"""
import argparse
import math
import struct
import zlib
from pathlib import Path
from PIL import Image, ImageDraw

SAMPLE_RATE = 15734.0

IMA_IDX_DELTA = [-1, -1, -1, -1, 2, 4, 6, 8]
IMA_STEPS = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31,
    34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
    157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
    3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
]

# Semantic 16-color palette (Hard/Cement reference RGB for quantization & preview)
PALETTE_RGB = [
    (  0,   0,   0),  #  0: COL_BLACK (transparent key in sprites)
    ( 24,  72, 170),  #  1: COL_SKY_TOP
    ( 64, 145, 225),  #  2: COL_SKY_MID
    (160, 215, 250),  #  3: COL_SKY_HORIZ
    ( 28,  92,  48),  #  4: COL_SURROUND
    ( 60, 148, 124),  #  5: COL_COURT_A
    ( 42, 116,  98),  #  6: COL_COURT_B
    ( 96, 108, 120),  #  7: COL_STADIUM
    ( 38,  42,  48),  #  8: COL_SHADE (dark hair / outlines / shorts / shadow)
    (228, 176, 132),  #  9: COL_SKIN (skin / warm tan)
    ( 32,  96, 232),  # 10: COL_P1_MAIN (Royal Blue)
    ( 72, 224, 248),  # 11: COL_P1_HI (Bright Cyan)
    (216,  42,  42),  # 12: COL_P2_MAIN (Crimson Red)
    (244, 196,  48),  # 13: COL_GOLD (Gold / Amber)
    (228, 248,  48),  # 14: COL_BALL (Optic Yellow-Green)
    (252, 252, 252),  # 15: COL_WHITE (Pure White)
]

# Ordered pose list (14 back-facing + 14 front-facing = 28 poses)
POSE_KEYS = [
    "idle", "move0", "move1",
    "prep_f", "hit_f", "prep_b", "hit_b",
    "volley_f", "volley_b",
    "serve_trophy", "serve_hit", "smash",
    "stretch_f", "dive_f",
]

BACK_FILES = {
    "idle": "Battesa/1.png",
    "move0": "Bdestra/1.png",
    "move1": "Bdestra/3.png",
    "prep_f": "Bdritto/01.bmp.png",
    "hit_f": "Bdritto/05.bmp.png",
    "prep_b": "Brovescio/01.bmp.png",
    "hit_b": "Brovescio/08.bmp.png",
    "volley_f": "Bdrittov/4.bmp.png",
    "volley_b": "Brovesciov/4.bmp.png",
    "serve_trophy": "Bservizio/08.png",
    "serve_hit": "Bservizio/10.png",
    "smash": "Bsmash/3.bmp.png",
    "stretch_f": "Bdrittoforwardstretch/02.png",
    "dive_f": "Bdrittoallungo/4.bmp.png",
}

FRONT_FILES = {
    "idle": "Aattesa/1.bmp.png",
    "move0": "Adestra/1.bmp.png",
    "move1": "Adestra/3.bmp.png",
    "prep_f": "Adritto/01.bmp.png",
    "hit_f": "Adritto/06.bmp.png",
    "prep_b": "Arovescio/01.bmp.png",
    "hit_b": "Arovescio/07.bmp.png",
    "volley_f": "Adrittov/4.bmp.png",
    "volley_b": "Arovesciov/4.bmp.png",
    "serve_trophy": "Aservizio/09.png",
    "serve_hit": "Aservizio/16.png",
    "smash": "Asmash/3.bmp.png",
    "stretch_f": "Adrittoforwardstretch/2.png",
    "dive_f": "Adrittoallungo/4.bmp.png",
}

BACK_STAND_W, BACK_STAND_H = 16, 22
BACK_DIVE_W, BACK_DIVE_H = 22, 16
FRONT_STAND_W, FRONT_STAND_H = 12, 18
FRONT_DIVE_W, FRONT_DIVE_H = 18, 12


def load_source(src_dir: Path, rel: str) -> Image.Image:
    im = Image.open(src_dir / rel).convert("RGBA")
    p = im.load()
    corner = p[0, 0][:3]
    same = 0
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = p[x, y]
            if a > 240 and abs(r - corner[0]) <= 3 and abs(g - corner[1]) <= 3 and abs(b - corner[2]) <= 3:
                same += 1
    if same > (im.width * im.height) // 5:
        for y in range(im.height):
            for x in range(im.width):
                r, g, b, a = p[x, y]
                if abs(r - corner[0]) <= 10 and abs(g - corner[1]) <= 10 and abs(b - corner[2]) <= 10:
                    p[x, y] = (r, g, b, 0)
    mask = im.getchannel("A").point(lambda v: 255 if v >= 140 else 0)
    bbox = mask.getbbox()
    if bbox:
        im = im.crop(bbox)
    return im


def classify_player_pixel(r: int, g: int, b: int, x: int, y: int, w: int, h: int, is_p1: bool, is_dive: bool) -> int:
    """Map an opaque Free Tennis pixel cleanly to semantic 16-color indices 1..15 (never 0)."""
    lum = (r * 30 + g * 59 + b * 11) // 100
    mx = max(r, g, b)
    mn = min(r, g, b)
    sat = mx - mn

    # Very dark pixels -> dark charcoal shade (hair, shoes, racket frame, outlines)
    if lum < 68:
        return 8  # COL_SHADE

    # Warm skin detection (peachy / tan tones: R > G > B)
    if r > g + 14 and g > b + 8 and r > 118 and b < 170:
        return 9  # COL_SKIN

    # Torso jersey zone: tint light/neutral clothing into crisp P1 Blue or P2 Red!
    if is_dive:
        in_jersey = (w * 0.24 <= x <= w * 0.74) and (h * 0.14 <= y <= h * 0.76)
    else:
        in_jersey = (abs(x - w * 0.5) <= w * 0.32) and (h * 0.16 <= y <= h * 0.56)

    if in_jersey and sat < 72 and lum >= 95:
        if is_p1:
            return 11 if lum > 205 else 10  # COL_P1_HI / COL_P1_MAIN
        else:
            return 15 if lum > 228 else 12  # COL_WHITE highlight / COL_P2_MAIN crimson

    # Shorts / lower-torso darker neutral -> slate or team dark
    if not is_dive and (abs(x - w * 0.5) <= w * 0.30) and (h * 0.54 < y <= h * 0.72) and lum < 145:
        return 8  # COL_SHADE

    # Already blue/red accents from source
    if b > r + 28 and b > g + 10:
        return 10 if is_p1 else 12
    if r > b + 40 and r > g + 25:
        return 12 if not is_p1 else 13

    # Bright white (socks, shoes, racket rim, headband, shirt trim)
    if lum >= 178 and sat < 55:
        return 15  # COL_WHITE

    # Mid-gray (racket mesh / shading / clothes shadows)
    if sat < 45:
        return 7 if lum >= 110 else 8  # COL_STADIUM / COL_SHADE

    # Warm yellow/brown (racket handle, hair)
    if r > b + 20 and g > b + 10:
        return 13 if lum > 155 else 9

    return 7


def build_sprite_sheet(src_dir: Path, preview_path: Path) -> bytes:
    """Convert all 28 poses into a flat indexed byte blob (7,952 B total)."""
    chunks = []
    preview_cells = []

    for group_idx, (files, is_p1, sw, sh, dw, dh) in enumerate([
        (BACK_FILES, True, BACK_STAND_W, BACK_STAND_H, BACK_DIVE_W, BACK_DIVE_H),
        (FRONT_FILES, False, FRONT_STAND_W, FRONT_STAND_H, FRONT_DIVE_W, FRONT_DIVE_H),
    ]):
        for key in POSE_KEYS:
            is_dive = key.startswith("dive")
            w, h = (dw, dh) if is_dive else (sw, sh)
            src = load_source(src_dir, files[key])
            scale = min((w - 1) / src.width, h / src.height)
            nw = max(1, round(src.width * scale))
            nh = max(1, round(src.height * scale))
            rr = src.resize((nw, nh), Image.Resampling.LANCZOS)
            canvas = Image.new("RGBA", (w, h), (0, 0, 0, 0))
            ox = (w - nw) // 2
            oy = h - nh
            canvas.alpha_composite(rr, (ox, oy))

            px = canvas.load()
            buf = bytearray(w * h)
            for y in range(h):
                for x in range(w):
                    r, g, b, a = px[x, y]
                    if a < 80:
                        buf[y * w + x] = 0  # Transparent key
                    else:
                        buf[y * w + x] = classify_player_pixel(r, g, b, x, y, w, h, is_p1, is_dive)
            chunks.append(bytes(buf))
            preview_cells.append((f"{'P1' if is_p1 else 'P2'}:{key}", w, h, buf))

    sheet = b"".join(chunks)
    assert len(sheet) == 14 * (BACK_STAND_W * BACK_STAND_H) + 14 * (FRONT_STAND_W * FRONT_STAND_H)
    assert len(sheet) <= 8192, f"Sprite sheet {len(sheet)} B exceeds 8 KiB online arena!"

    # Save 4x preview sheet
    cols = 7
    rows = 4
    cw, ch = 96, 112
    prev = Image.new("RGB", (cols * cw, rows * ch), (46, 108, 72))
    draw = ImageDraw.Draw(prev)
    for i, (label, w, h, buf) in enumerate(preview_cells):
        gx = (i % cols) * cw
        gy = (i // cols) * ch
        sp = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        sp_px = sp.load()
        for y in range(h):
            for x in range(w):
                idx = buf[y * w + x]
                if idx != 0:
                    sp_px[x, y] = (*PALETTE_RGB[idx], 255)
        big = sp.resize((w * 3, h * 3), Image.Resampling.NEAREST)
        prev.paste(big.convert("RGB"), (gx + (cw - w * 3) // 2, gy + 8), big.getchannel("A"))
        draw.text((gx + 6, gy + ch - 18), label, fill=(255, 255, 255))
    prev.save(preview_path)
    return sheet


def encode_ima_adpcm(samples: list[float]) -> bytes:
    """Encode float samples in [-1.0, 1.0] to 4-bit IMA ADPCM (low nibble first)."""
    pred = 0
    idx = 0
    out = bytearray()
    nibble_buf = 0
    have_lo = False
    for s in samples:
        target = int(max(-32767, min(32767, round(s * 29000.0))))
        step = IMA_STEPS[idx]
        diff = target - pred
        nib = 0
        if diff < 0:
            nib = 8
            diff = -diff
        delta = step >> 3
        if diff >= step:
            nib |= 4
            diff -= step
            delta += step
        if diff >= (step >> 1):
            nib |= 2
            diff -= (step >> 1)
            delta += (step >> 1)
        if diff >= (step >> 2):
            nib |= 1
            delta += (step >> 2)
        pred = pred - delta if (nib & 8) else pred + delta
        pred = max(-32768, min(32767, pred))
        idx = max(0, min(88, idx + IMA_IDX_DELTA[nib & 7]))
        if not have_lo:
            nibble_buf = nib & 0x0F
            have_lo = True
        else:
            out.append(nibble_buf | ((nib & 0x0F) << 4))
            have_lo = False
    if have_lo:
        out.append(nibble_buf)
    return bytes(out)


def lcg_noise(seed: int, n: int) -> list[float]:
    vals = []
    s = seed & 0xFFFFFFFF
    for _ in range(n):
        s = (s * 1664525 + 1013904223) & 0xFFFFFFFF
        vals.append(((s >> 16) / 32768.0) - 1.0)
    return vals


def synth_sfx() -> list[tuple[str, int, bytes, int]]:
    """Synthesize 8 realistic tennis & UI SFX clips in 4-bit IMA ADPCM."""
    sfx = []

    # 0: HIT_NORM - crisp gut-string tennis pop (div=2 -> 7867 Hz, ~85 ms)
    sr = SAMPLE_RATE / 2.0
    n = int(sr * 0.085)
    nz = lcg_noise(101, n)
    s0 = []
    for i in range(n):
        t = i / sr
        env = math.exp(-t * 48.0)
        body = math.sin(2.0 * math.pi * (340.0 * math.exp(-t * 14.0) + 160.0) * t)
        snap = nz[i] * math.exp(-t * 120.0) * 0.55
        s0.append(max(-0.95, min(0.95, (body * 0.72 + snap) * env)))
    sfx.append(("FT_SFX_HIT_NORM", 2, encode_ima_adpcm(s0), len(s0)))

    # 1: HIT_HARD - booming serve / overhead smash thwack (div=2, ~115 ms)
    n = int(sr * 0.115)
    nz = lcg_noise(202, n)
    s1 = []
    for i in range(n):
        t = i / sr
        env = math.exp(-t * 32.0)
        thump = math.sin(2.0 * math.pi * (240.0 * math.exp(-t * 16.0) + 95.0) * t)
        crack = nz[i] * math.exp(-t * 95.0) * 0.75
        ring = math.sin(2.0 * math.pi * 620.0 * t) * math.exp(-t * 60.0) * 0.25
        s1.append(max(-0.98, min(0.98, (thump * 0.85 + crack + ring) * env)))
    sfx.append(("FT_SFX_HIT_HARD", 2, encode_ima_adpcm(s1), len(s1)))

    # 2: BOUNCE - hollow rubber court bounce (div=2, ~60 ms)
    n = int(sr * 0.060)
    nz = lcg_noise(303, n)
    s2 = []
    for i in range(n):
        t = i / sr
        env = math.exp(-t * 65.0)
        pop = math.sin(2.0 * math.pi * (290.0 * math.exp(-t * 20.0) + 195.0) * t)
        grit = nz[i] * math.exp(-t * 150.0) * 0.30
        s2.append(max(-0.90, min(0.90, (pop * 0.65 + grit) * env)))
    sfx.append(("FT_SFX_BOUNCE", 2, encode_ima_adpcm(s2), len(s2)))

    # 3: NET - nylon cord thud + rattle (div=2, ~95 ms)
    n = int(sr * 0.095)
    nz = lcg_noise(404, n)
    s3 = []
    for i in range(n):
        t = i / sr
        env = math.exp(-t * 36.0)
        thud = math.sin(2.0 * math.pi * 130.0 * t) * 0.55
        rattle = nz[i] * (0.45 + 0.3 * math.sin(2.0 * math.pi * 55.0 * t)) * math.exp(-t * 30.0)
        s3.append(max(-0.92, min(0.92, (thud + rattle) * env)))
    sfx.append(("FT_SFX_NET", 2, encode_ima_adpcm(s3), len(s3)))

    # 4: CHEER - warm stadium applause burst (div=3 -> 5245 Hz, ~320 ms)
    sr3 = SAMPLE_RATE / 3.0
    n = int(sr3 * 0.32)
    nz = lcg_noise(505, n)
    s4 = []
    lp = 0.0
    for i in range(n):
        t = i / sr3
        attack = min(1.0, t / 0.045)
        decay = math.exp(-max(0.0, t - 0.05) * 5.8)
        mod = 0.78 + 0.22 * math.sin(2.0 * math.pi * 19.0 * t)
        lp = lp * 0.45 + nz[i] * 0.55
        s4.append(max(-0.85, min(0.85, lp * attack * decay * mod * 0.85)))
    sfx.append(("FT_SFX_CHEER", 3, encode_ima_adpcm(s4), len(s4)))

    # 5: FAULT - crisp double-tone line judge call (div=2, ~140 ms)
    n = int(sr * 0.140)
    s5 = []
    for i in range(n):
        t = i / sr
        f = 420.0 if t < 0.065 else 310.0
        env = 0.75 if (t < 0.058 or (0.072 < t < 0.132)) else 0.0
        w = math.sin(2.0 * math.pi * f * t) * 0.65 + math.sin(2.0 * math.pi * f * 2.0 * t) * 0.25
        s5.append(max(-0.90, min(0.90, w * env)))
    sfx.append(("FT_SFX_FAULT", 2, encode_ima_adpcm(s5), len(s5)))

    # 6: MENU_MOVE - crisp UI tick (div=2, ~32 ms)
    n = int(sr * 0.032)
    s6 = []
    for i in range(n):
        t = i / sr
        env = math.exp(-t * 110.0)
        s6.append(math.sin(2.0 * math.pi * 880.0 * t) * env * 0.65)
    sfx.append(("FT_SFX_MENU_MOVE", 2, encode_ima_adpcm(s6), len(s6)))

    # 7: MENU_OK - bright two-note championship chime (div=2, ~110 ms)
    n = int(sr * 0.110)
    s7 = []
    for i in range(n):
        t = i / sr
        f = 784.0 if t < 0.045 else 1046.5
        lt = t if t < 0.045 else (t - 0.045)
        env = math.exp(-lt * 28.0)
        w = math.sin(2.0 * math.pi * f * t) * 0.7 + math.sin(2.0 * math.pi * f * 2.0 * t) * 0.18
        s7.append(max(-0.90, min(0.90, w * env)))
    sfx.append(("FT_SFX_MENU_OK", 2, encode_ima_adpcm(s7), len(s7)))

    return sfx


def write_sfx_header(out_path: Path, sfx_list: list[tuple[str, int, bytes, int]]) -> None:
    blob = bytearray()
    meta = []
    for name, div, data, nsamples in sfx_list:
        meta.append((name, len(blob), nsamples, div))
        blob.extend(data)

    lines = [
        "/* Auto-generated by tools/gen_freetennis_assets.py - DO NOT EDIT */",
        "#ifndef FT_SFX_DATA_H",
        "#define FT_SFX_DATA_H",
        "#include <stdint.h>",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        "",
        "enum {",
    ]
    for i, (name, _, _, _) in enumerate(meta):
        lines.append(f"    {name} = {i}u,")
    lines.append(f"    FT_SFX_COUNT = {len(meta)}u")
    lines.append("};")
    lines.append("")
    lines.append("typedef struct { uint16_t byte_ofs; uint16_t num_samples; uint8_t div; } FtSfxMeta;")
    lines.append("static const FtSfxMeta FT_SFX_META[FT_SFX_COUNT] PROGMEM = {")
    for name, ofs, ns, div in meta:
        lines.append(f"    {{ {ofs}u, {ns}u, {div}u }}, /* {name} */")
    lines.append("};")
    lines.append("")
    lines.append(f"static const uint8_t FT_SFX_BLOB[{len(blob)}] PROGMEM = {{")
    for i in range(0, len(blob), 16):
        chunk = ",".join(f"0x{b:02X}" for b in blob[i : i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    lines.append("#endif /* FT_SFX_DATA_H */")
    out_path.write_text("\n".join(lines) + "\n")
    print(f"Wrote {out_path.name}: {len(meta)} SFX clips ({len(blob)} B PROGMEM)")


def midi_hz(note: int) -> float:
    return 440.0 * (2.0 ** ((note - 69) / 12.0))


def render_tennis_track(bpm: float, bars: int, chords, melody, style: str) -> bytes:
    """Render an original seamless-looping 7,867 Hz (div=2) IMA ADPCM tennis soundtrack."""
    sr = SAMPLE_RATE / 2.0
    beat_sec = 60.0 / bpm
    total_beats = bars * 4.0
    total_sec = total_beats * beat_sec
    nsamp = int(round(total_sec * sr))
    buf = [0.0] * nsamp
    nz = lcg_noise(777 if style == "title" else (888 if style == "match" else 999), nsamp)

    # Chord pad + syncopated walking bass + crisp percussion
    for bar in range(bars):
        bass_root, chord_notes = chords[bar % len(chords)]
        # Warm electric piano / brass pad
        t0 = bar * 4.0 * beat_sec
        dur = 4.0 * beat_sec
        i0 = int(t0 * sr)
        i1 = min(nsamp, int((t0 + dur) * sr))
        freqs = [midi_hz(n) for n in chord_notes]
        for i in range(i0, i1):
            lt = (i - i0) / sr
            env = min(1.0, lt / 0.03) * math.exp(-lt * 1.15)
            v = 0.0
            for f in freqs:
                v += math.sin(2.0 * math.pi * f * lt) * 0.065
                if style == "title":
                    v += math.sin(4.0 * math.pi * f * lt) * 0.025
            buf[i] += v * env

        # Punchy bass on beats 0, 1.5, 2, 3, 3.5
        bass_pat = [(0.0, bass_root, 0.8), (1.5, bass_root + 7, 0.5),
                    (2.0, bass_root, 0.8), (3.0, bass_root + 5, 0.5), (3.5, bass_root + 7, 0.45)]
        for boff, bnote, bdur in bass_pat:
            bt0 = (bar * 4.0 + boff) * beat_sec
            bi0 = int(bt0 * sr)
            bi1 = min(nsamp, int((bt0 + bdur * beat_sec) * sr))
            bf = midi_hz(bnote)
            for i in range(bi0, bi1):
                lt = (i - bi0) / sr
                env = min(1.0, lt / 0.008) * math.exp(-lt * 5.2)
                w = math.sin(2.0 * math.pi * bf * lt) * 0.24 + math.sin(4.0 * math.pi * bf * lt) * 0.08
                buf[i] += w * env

        # Light stadium groove drums (kick on 0,2; crisp hihat on 8ths; light snare on 1,3)
        for step in range(8):
            st0 = (bar * 4.0 + step * 0.5) * beat_sec
            si0 = int(st0 * sr)
            # Hi-hat
            hi1 = min(nsamp, si0 + int(0.028 * sr))
            hgain = 0.08 if (step & 1) else 0.05
            if style == "match":
                hgain *= 0.65
            for i in range(si0, hi1):
                lt = (i - si0) / sr
                buf[i] += nz[i] * math.exp(-lt * 110.0) * hgain
            # Kick
            if step in (0, 4) or (style == "title" and step == 6):
                ki1 = min(nsamp, si0 + int(0.085 * sr))
                kgain = 0.28 if style != "match" else 0.18
                for i in range(si0, ki1):
                    lt = (i - si0) / sr
                    f = 130.0 * math.exp(-lt * 34.0) + 46.0
                    buf[i] += math.sin(2.0 * math.pi * f * lt) * math.exp(-lt * 26.0) * kgain
            # Snare
            if step in (2, 6):
                sn1 = min(nsamp, si0 + int(0.070 * sr))
                sgain = 0.14 if style != "match" else 0.09
                for i in range(si0, sn1):
                    lt = (i - si0) / sr
                    buf[i] += (nz[i] * 0.7 + math.sin(2.0 * math.pi * 210.0 * lt) * 0.3) * math.exp(-lt * 42.0) * sgain

    # Lead melody
    for bstart, bdur, note, vel in melody:
        mt0 = bstart * beat_sec
        mi0 = int(mt0 * sr)
        mi1 = min(nsamp, int((mt0 + bdur * beat_sec) * sr))
        mf = midi_hz(note)
        for i in range(mi0, mi1):
            lt = (i - mi0) / sr
            env = min(1.0, lt / 0.015) * math.exp(-lt * 2.4)
            vib = 1.0 + 0.004 * math.sin(2.0 * math.pi * 5.5 * lt)
            if style == "title":
                # Energetic championship synth-brass lead
                w = (math.sin(2.0 * math.pi * mf * vib * lt) * 0.60
                     + math.sin(4.0 * math.pi * mf * vib * lt) * 0.26
                     + math.sin(6.0 * math.pi * mf * vib * lt) * 0.10)
            elif style == "victory":
                # Triumphant bright fanfare horn
                w = (math.sin(2.0 * math.pi * mf * lt) * 0.58
                     + math.sin(4.0 * math.pi * mf * lt) * 0.28
                     + math.sin(6.0 * math.pi * mf * lt) * 0.14)
            else:
                # Smooth electric-keys lead for rally focus
                w = (math.sin(2.0 * math.pi * mf * lt) * 0.76
                     + math.sin(4.0 * math.pi * mf * lt) * 0.18)
            buf[i] += w * vel * env

    # Soft limiter + seamless loop crossfade at edges
    peak = max(0.001, max(abs(x) for x in buf))
    scale = 0.86 / peak
    buf = [math.tanh(x * scale * 1.15) * 0.88 for x in buf]
    fade = min(96, nsamp // 20)
    for i in range(fade):
        w = i / fade
        buf[i] *= w
        buf[nsamp - 1 - i] *= w
    return encode_ima_adpcm(buf)


def generate_music(music_dir: Path) -> list[tuple[str, bytes]]:
    music_dir.mkdir(exist_ok=True)

    # Track 0: Grand Slam Championship Title Theme (8 bars @ 126 BPM, ~15.2 s)
    chords_title = [
        (48, [60, 64, 67, 71]),  # Cmaj7
        (45, [57, 60, 64, 67]),  # Am7
        (41, [57, 60, 65, 69]),  # Fmaj7
        (43, [59, 62, 67, 71]),  # G6
        (48, [60, 64, 67, 72]),  # C
        (40, [59, 64, 67, 71]),  # Em7
        (41, [57, 60, 65, 69]),  # Fmaj7
        (43, [59, 62, 65, 67]),  # G7
    ]
    mel_title = [
        (0.0, 0.5, 72, 0.36), (0.5, 0.5, 76, 0.34), (1.0, 1.0, 79, 0.38), (2.0, 0.5, 76, 0.32), (2.5, 1.5, 84, 0.40),
        (4.0, 1.0, 81, 0.36), (5.0, 0.5, 79, 0.33), (5.5, 0.5, 76, 0.32), (6.0, 1.5, 72, 0.35),
        (8.0, 0.5, 74, 0.34), (8.5, 0.5, 77, 0.34), (9.0, 1.0, 81, 0.38), (10.0, 1.0, 79, 0.35), (11.0, 1.0, 77, 0.33),
        (12.0, 1.5, 79, 0.38), (13.5, 0.5, 76, 0.32), (14.0, 1.5, 74, 0.34),
        (16.0, 0.5, 72, 0.36), (16.5, 0.5, 76, 0.35), (17.0, 1.0, 79, 0.38), (18.0, 1.0, 84, 0.40), (19.0, 1.0, 83, 0.37),
        (20.0, 1.5, 79, 0.36), (21.5, 0.5, 76, 0.33), (22.0, 1.5, 79, 0.36),
        (24.0, 1.0, 81, 0.38), (25.0, 0.5, 84, 0.38), (25.5, 0.5, 81, 0.35), (26.0, 1.5, 77, 0.35),
        (28.0, 1.0, 79, 0.38), (29.0, 0.5, 83, 0.36), (29.5, 0.5, 81, 0.34), (30.0, 1.5, 79, 0.37),
    ]
    t0 = render_tennis_track(126.0, 8, chords_title, mel_title, "title")

    # Track 1: Center Court Rally Groove (8 bars @ 118 BPM, ~16.3 s)
    chords_match = [
        (43, [59, 62, 67, 71]),  # Gmaj7
        (45, [60, 64, 67, 72]),  # Am7
        (47, [59, 62, 66, 69]),  # Bm7
        (48, [60, 64, 67, 71]),  # Cmaj7
        (43, [59, 62, 67, 71]),  # Gmaj7
        (40, [59, 64, 67, 71]),  # Em7
        (45, [60, 64, 67, 72]),  # Am7
        (50, [62, 66, 69, 72]),  # D7
    ]
    mel_match = [
        (0.0, 1.0, 74, 0.28), (1.5, 0.5, 79, 0.30), (2.0, 1.5, 78, 0.28),
        (4.0, 1.0, 76, 0.28), (5.5, 0.5, 74, 0.26), (6.0, 1.5, 72, 0.28),
        (8.0, 1.0, 74, 0.28), (9.0, 1.0, 78, 0.30), (10.0, 1.5, 81, 0.31),
        (12.0, 1.5, 79, 0.30), (14.0, 1.5, 76, 0.28),
        (16.0, 1.0, 79, 0.30), (17.5, 0.5, 83, 0.31), (18.0, 1.5, 81, 0.29),
        (20.0, 1.0, 79, 0.29), (21.5, 0.5, 76, 0.27), (22.0, 1.5, 74, 0.28),
        (24.0, 1.0, 76, 0.29), (25.0, 1.0, 79, 0.30), (26.0, 1.5, 81, 0.30),
        (28.0, 2.0, 78, 0.30), (30.0, 1.5, 74, 0.28),
    ]
    t1 = render_tennis_track(118.0, 8, chords_match, mel_match, "match")

    # Track 2: Championship Trophy Victory Fanfare (4 bars @ 120 BPM, ~8.0 s)
    chords_win = [
        (48, [60, 64, 67, 72]),  # C
        (41, [60, 65, 69, 72]),  # F
        (43, [62, 67, 71, 74]),  # G
        (48, [60, 64, 67, 72]),  # C
    ]
    mel_win = [
        (0.0, 0.5, 72, 0.38), (0.5, 0.5, 76, 0.38), (1.0, 0.5, 79, 0.40), (1.5, 0.5, 84, 0.42), (2.0, 1.8, 84, 0.40),
        (4.0, 1.0, 81, 0.38), (5.0, 0.5, 84, 0.38), (5.5, 0.5, 81, 0.36), (6.0, 1.8, 79, 0.38),
        (8.0, 0.5, 79, 0.37), (8.5, 0.5, 83, 0.38), (9.0, 1.0, 86, 0.41), (10.0, 1.5, 83, 0.38),
        (12.0, 0.5, 84, 0.42), (12.5, 0.5, 79, 0.38), (13.0, 2.8, 84, 0.44),
    ]
    t2 = render_tennis_track(120.0, 4, chords_win, mel_win, "victory")

    tracks = [
        ("track_0_title.adpcm", t0),
        ("track_1_match.adpcm", t1),
        ("track_2_victory.adpcm", t2),
    ]
    for name, data in tracks:
        (music_dir / name).write_bytes(data)
    return tracks


def build_pack(sprite_sheet: bytes, tracks: list[tuple[str, bytes]], out_dat: Path, bundle_uze: Path | None) -> None:
    """Build FTCPPAK1 binary pack (sprite sheet + 3 music tracks) and optionally bundle via UZFILES1."""
    # Header (28 B + music_count * 12 B):
    #   magic[8]="FTCPPAK1", u16 version=1, u16 music_count,
    #   u32 sprite_ofs, u32 sprite_size, u32 sprite_crc32, u32 reserved,
    #   then music_count entries of { u32 ofs, u32 size, u8 div, u8 pad[3] } (12 B each)
    music_count = len(tracks)
    hdr_size = 28 + music_count * 12
    pos = (hdr_size + 15) & ~15
    sprite_ofs = pos
    sprite_size = len(sprite_sheet)
    sprite_crc = zlib.crc32(sprite_sheet) & 0xFFFFFFFF
    pos = (pos + sprite_size + 15) & ~15

    entries = []
    for _, data in tracks:
        entries.append((pos, len(data), 2))
        pos = (pos + len(data) + 15) & ~15

    out = bytearray(pos)
    struct.pack_into("<8sHHIIII", out, 0, b"FTCPPAK1", 1, music_count,
                     sprite_ofs, sprite_size, sprite_crc, 0)
    for i, (ofs, sz, div) in enumerate(entries):
        struct.pack_into("<IIBBBB", out, 28 + i * 12, ofs, sz, div, 0, 0, 0)
    out[sprite_ofs : sprite_ofs + sprite_size] = sprite_sheet
    for (_, data), (ofs, sz, _) in zip(tracks, entries):
        out[ofs : ofs + sz] = data

    out_dat.write_bytes(out)
    print(f"Wrote {out_dat.name}: {len(out)} B (sprites={sprite_size} B crc=0x{sprite_crc:08X}, tracks={[len(d) for _, d in tracks]})")

    if bundle_uze is not None:
        raw = bytearray(bundle_uze.read_bytes())
        assert len(raw) >= 512 and raw[:6] == b"UZEBOX"
        prog = raw[512:61952]
        if len(prog) < 61440:
            prog = prog + b"\xff" * (61440 - len(prog))
        hdr = bytearray(raw[:512])
        fname = b"FREETEN.DAT\x00"
        assert len(fname) == 12
        trailer = struct.pack("<8sHH12sI", b"UZFILES1", 1, 0, fname, len(out)) + bytes(out)
        struct.pack_into("<I", hdr, 405, len(trailer))
        hdr[0x199] = 2  # 2 x 64 KiB = 128 KiB SPI RAM
        final = bytes(hdr) + bytes(prog) + trailer
        bundle_uze.write_bytes(final)
        print(f"Bundled UZFILES1 into {bundle_uze.name}: {len(final)} B total (trailer={len(trailer)} B)")


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--root", type=Path, default=Path(__file__).resolve().parent.parent)
    p.add_argument("--bundle-uze", type=Path, default=None)
    args = p.parse_args()
    root = args.root.resolve()
    coproc_dir = root / "coproc"
    coproc_dir.mkdir(exist_ok=True)
    data_dir = root / "data"
    data_dir.mkdir(exist_ok=True)

    sprite_sheet = build_sprite_sheet(root / "tools/source_frames", root / "tools/preview_sprites_4bpp.png")
    sfx_list = synth_sfx()
    write_sfx_header(coproc_dir / "ft_sfx_data.h", sfx_list)
    tracks = generate_music(root / "music")
    build_pack(sprite_sheet, tracks, data_dir / "FREETEN.DAT", args.bundle_uze)


if __name__ == "__main__":
    main()
