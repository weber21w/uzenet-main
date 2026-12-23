#!/usr/bin/env python3
"""Generate ArduGolf Coprocessor Edition assets:
  1. 5 x 32x32 8bpp RGB332 procedural golf textures (coproc/ag_textures.h)
  2. 6 x 4-bit IMA ADPCM golf & UI SFX in PROGMEM (coproc/ag_sfx_data.h)
  3. 3 x seamless-looping IMA ADPCM golf soundtracks (music/track_*.adpcm)
  4. Unified AGCPPAK1 pack (ARDUGOLF.DAT) + UZFILES1 bundling into ARDUGOLF.UZE
"""
import argparse
import math
import struct
import zlib
from pathlib import Path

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


def rgb332(r: int, g: int, b: int) -> int:
    r3 = max(0, min(7, r))
    g3 = max(0, min(7, g))
    b2 = max(0, min(3, b))
    return (b2 << 6) | (g3 << 3) | r3


def hash2(x: int, y: int, seed: int) -> int:
    n = (x * 374761393 + y * 668265263 + seed * 1442695041) & 0xFFFFFFFF
    n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    return (n ^ (n >> 16)) & 0xFF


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
        if pred > 32767:
            pred = 32767
        elif pred < -32768:
            pred = -32768
        idx += IMA_IDX_DELTA[nib & 7]
        if idx < 0:
            idx = 0
        elif idx > 88:
            idx = 88
        if not have_lo:
            nibble_buf = nib & 0x0F
            have_lo = True
        else:
            out.append(nibble_buf | ((nib & 0x0F) << 4))
            have_lo = False
    if have_lo:
        out.append(nibble_buf)
    return bytes(out)


def gen_textures(out_header: Path) -> None:
    """Generate 5 rich 32x32 RGB332 textures (5,120 bytes total)."""
    textures = []

    # 0: Classic Sunny Mowed Fairway Grass (bold CCC-friendly 2-tone mowed lawn stripes!)
    t0 = bytearray(32 * 32)
    for y in range(32):
        stripe = (y // 16) & 1
        for x in range(32):
            h = hash2(x >> 1, y >> 1, 11)
            if stripe == 0:
                r, g, b = (2, 7, 1) if h < 90 else (1, 7, 1)
            else:
                r, g, b = (1, 6, 0) if h < 95 else (0, 6, 0)
            t0[y * 32 + x] = rgb332(r, g, b)
    textures.append(("TEX_GRASS_CLASSIC", t0))

    # 1: Lush Deep Rough / Fringe Turf (rich contrast against sunlit fairway)
    t1 = bytearray(32 * 32)
    for y in range(32):
        for x in range(32):
            h = hash2(x >> 1, y >> 1, 23)
            if ((x // 16) ^ (y // 16)) & 1:
                r, g, b = (1, 5, 0) if h < 110 else (0, 5, 0)
            else:
                r, g, b = (0, 4, 0) if h < 140 else (0, 5, 0)
            t1[y * 32 + x] = rgb332(r, g, b)
    textures.append(("TEX_GRASS_DARK", t1))

    # 2: Warm Polished Cedar Wood Rail (clean planks, CCC-friendly)
    t2 = bytearray(32 * 32)
    for y in range(32):
        plank = y & 7
        for x in range(32):
            if plank == 0:
                r, g, b = 3, 1, 0
            elif plank == 1:
                r, g, b = 6, 4, 1
            else:
                r, g, b = (5, 3, 1) if ((x + y) & 8) else (5, 2, 0)
            t2[y * 32 + x] = rgb332(r, g, b)
    textures.append(("TEX_WOOD_TOP", t2))

    # 3: Crisp Limestone / Terracotta Course Wall (bold architectural bricks)
    t3 = bytearray(32 * 32)
    for y in range(32):
        row = y // 8
        xoff = 8 if (row & 1) else 0
        for x in range(32):
            bx = (x + xoff) & 15
            by = y & 7
            if by == 0 or bx == 0:
                r, g, b = 3, 2, 1
            elif by == 1:
                r, g, b = 7, 5, 2
            elif by == 7:
                r, g, b = 4, 2, 1
            else:
                r, g, b = (6, 4, 1) if (((x + xoff) // 16) ^ row) & 1 else (5, 3, 1)
            t3[y * 32 + x] = rgb332(r, g, b)
    textures.append(("TEX_BRICK_WALL", t3))

    # 4: Serene Twilight Emerald-Teal Mowed Fairway (lush sunset golf green!)
    t4 = bytearray(32 * 32)
    for y in range(32):
        stripe = (y // 16) & 1
        for x in range(32):
            h = hash2(x >> 1, y >> 1, 89)
            if stripe == 0:
                r, g, b = (1, 6, 1) if h < 95 else (1, 5, 1)
            else:
                r, g, b = (0, 5, 1) if h < 95 else (0, 4, 1)
            t4[y * 32 + x] = rgb332(r, g, b)
    textures.append(("TEX_GRASS_SERENE", t4))

    lines = [
        "/* Auto-generated by tools/gen_ardugolf_assets.py — textures packed in ARDUGOLF.DAT. */",
        "#ifndef AG_TEXTURES_H",
        "#define AG_TEXTURES_H",
        "#define AG_TEX_W 32u",
        "#define AG_TEX_H 32u",
        "#define AG_TEX_BYTES 1024u",
        "#define AG_TEX_COUNT 5u",
        "#endif",
    ]
    out_header.write_text("\n".join(lines) + "\n")
    return [bytes(data) for _, data in textures]


def synth_sfx() -> list[tuple[str, int, bytes]]:
    """Synthesize 6 crisp golf & UI SFX at 7,867 Hz (div=2) -> 4-bit IMA ADPCM."""
    sr = SAMPLE_RATE / 2.0  # 7,867 Hz, linearly interpolated to 15,734 Hz
    rng = 0x12345678

    def noise() -> float:
        nonlocal rng
        rng = (rng * 1664525 + 1013904223) & 0xFFFFFFFF
        return ((rng >> 16) / 32767.5) - 1.0

    # 0: AG_SFX_SHOT — crisp putter tap (bright woody transient + warm resonant body)
    n0 = int(sr * 0.11)
    s0 = []
    for i in range(n0):
        t = i / sr
        env_click = math.exp(-t * 140.0)
        env_body = math.exp(-t * 36.0)
        v = (
            0.55 * env_click * (math.sin(2 * math.pi * 1650 * t) + 0.6 * noise())
            + 0.45 * env_body * math.sin(2 * math.pi * (280 + 180 * env_click) * t)
        )
        s0.append(max(-0.95, min(0.95, v)))

    # 1: AG_SFX_IMPACT — warm wooden bumper wall bounce thud
    n1 = int(sr * 0.085)
    s1 = []
    for i in range(n1):
        t = i / sr
        env = math.exp(-t * 48.0)
        v = env * (
            0.65 * math.sin(2 * math.pi * (210 - 60 * t * 10) * t)
            + 0.30 * math.sin(2 * math.pi * 520 * t) * math.exp(-t * 95.0)
            + 0.18 * noise() * math.exp(-t * 120.0)
        )
        s1.append(max(-0.95, min(0.95, v)))

    # 2: AG_SFX_OUT_OF_BOUNDS — gentle splash + descending marimba interval
    n2 = int(sr * 0.40)
    s2 = []
    notes_oob = [(0.00, 440.0), (0.11, 349.23), (0.22, 261.63)]
    for i in range(n2):
        t = i / sr
        v = 0.25 * noise() * math.exp(-t * 14.0) * math.sin(2 * math.pi * 700 * t)
        for t0, freq in notes_oob:
            if t >= t0:
                dt = t - t0
                e = math.exp(-dt * 12.0)
                v += 0.42 * e * (
                    math.sin(2 * math.pi * freq * dt)
                    + 0.25 * math.sin(2 * math.pi * freq * 2.0 * dt) * math.exp(-dt * 20.0)
                )
        s2.append(max(-0.95, min(0.95, v)))

    # 3: AG_SFX_HOLE — realistic cup rattle + bright victorious major-9th arpeggio fanfare!
    n3 = int(sr * 0.68)
    s3 = []
    rattle_hits = [(0.00, 920.0), (0.045, 760.0), (0.095, 610.0)]
    chime_notes = [(0.14, 523.25), (0.21, 659.25), (0.28, 783.99), (0.35, 1046.50), (0.43, 1174.66)]
    for i in range(n3):
        t = i / sr
        v = 0.0
        for t0, freq in rattle_hits:
            if t >= t0:
                dt = t - t0
                e = math.exp(-dt * 75.0)
                v += 0.45 * e * (math.sin(2 * math.pi * freq * dt) + 0.4 * noise())
        for t0, freq in chime_notes:
            if t >= t0:
                dt = t - t0
                e = math.exp(-dt * 7.5)
                v += 0.28 * e * (
                    math.sin(2 * math.pi * freq * dt)
                    + 0.35 * math.sin(2 * math.pi * freq * 2.0 * dt) * math.exp(-dt * 16.0)
                    + 0.15 * math.sin(2 * math.pi * freq * 3.0 * dt) * math.exp(-dt * 25.0)
                )
        s3.append(max(-0.95, min(0.95, v)))

    # 4: AG_SFX_MENU_MOVE — crisp subtle wood tick
    n4 = int(sr * 0.032)
    s4 = []
    for i in range(n4):
        t = i / sr
        e = math.exp(-t * 150.0)
        s4.append(0.55 * e * math.sin(2 * math.pi * 880.0 * t))

    # 5: AG_SFX_MENU_OK — pleasant double chime
    n5 = int(sr * 0.14)
    s5 = []
    for i in range(n5):
        t = i / sr
        v = 0.42 * math.exp(-t * 28.0) * math.sin(2 * math.pi * 659.25 * t)
        if t >= 0.045:
            dt = t - 0.045
            v += 0.45 * math.exp(-dt * 22.0) * math.sin(2 * math.pi * 987.77 * dt)
        s5.append(max(-0.95, min(0.95, v)))

    return [
        ("AG_SFX_SHOT", 2, encode_ima_adpcm(s0)),
        ("AG_SFX_IMPACT", 2, encode_ima_adpcm(s1)),
        ("AG_SFX_OUT_OF_BOUNDS", 2, encode_ima_adpcm(s2)),
        ("AG_SFX_HOLE", 2, encode_ima_adpcm(s3)),
        ("AG_SFX_MENU_MOVE", 2, encode_ima_adpcm(s4)),
        ("AG_SFX_MENU_OK", 2, encode_ima_adpcm(s5)),
    ]


def write_sfx_header(out_header: Path, sfx_list: list[tuple[str, int, bytes]]) -> None:
    blob = bytearray()
    meta = []
    for name, div, data in sfx_list:
        ofs = len(blob)
        blob.extend(data)
        meta.append((name, ofs, len(data) * 2, div))

    lines = [
        "/* Auto-generated by tools/gen_ardugolf_assets.py — 4-bit IMA ADPCM Golf SFX. */",
        "#ifndef AG_SFX_DATA_H",
        "#define AG_SFX_DATA_H",
        "#include <stdint.h>",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        f"#define AG_SFX_COUNT {len(meta)}u",
        "typedef struct { uint16_t byte_ofs; uint16_t num_samples; uint8_t div; } AgSfxMeta;",
        "static const AgSfxMeta AG_SFX_META[AG_SFX_COUNT] PROGMEM = {",
    ]
    for name, ofs, nsam, div in meta:
        lines.append(f"    {{ {ofs}u, {nsam}u, {div}u }}, /* {name} */")
    lines.append("};")
    lines.append(f"static const uint8_t AG_SFX_BLOB[{len(blob)}] PROGMEM = {{")
    for i in range(0, len(blob), 16):
        chunk = ",".join(f"0x{b:02x}" for b in blob[i : i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    lines.append("#endif")
    out_header.write_text("\n".join(lines) + "\n")


def midi_to_hz(note: int) -> float:
    return 440.0 * (2.0 ** ((note - 69) / 12.0))


def render_golf_track(
    bpm: float,
    bars: int,
    chords: list[tuple[int, list[int]]],
    melody: list[tuple[float, float, int, float]],
    style: str,
) -> bytes:
    """Synthesize a seamless-looping multi-instrument golf soundtrack (7,867 Hz IMA ADPCM)."""
    sr = SAMPLE_RATE / 2.0  # 7,867 Hz (div=2 -> 3,933.5 B/sec!)
    beat_sec = 60.0 / bpm
    total_beats = bars * 4.0
    total_sec = total_beats * beat_sec
    n_samples = int(round(total_sec * sr))
    # Ensure even sample count so byte boundaries align cleanly
    n_samples &= ~1
    buf = [0.0] * n_samples

    def add_tone(start_beat: float, dur_beats: float, midi: int, amp: float, timbre: str) -> None:
        freq = midi_to_hz(midi)
        s0 = int(round(start_beat * beat_sec * sr))
        dur = max(1, int(round(dur_beats * beat_sec * sr)))
        for k in range(dur):
            idx = (s0 + k) % n_samples  # wrap seamlessly across loop boundary!
            t = k / sr
            att = min(1.0, t / 0.012)
            if timbre == "rhodes":
                env = att * math.exp(-t * 2.6)
                val = (
                    math.sin(2 * math.pi * freq * t)
                    + 0.28 * math.sin(2 * math.pi * freq * 2.0 * t) * math.exp(-t * 6.0)
                    + 0.10 * math.sin(2 * math.pi * freq * 3.0 * t) * math.exp(-t * 14.0)
                )
            elif timbre == "bass":
                env = att * math.exp(-t * 3.8)
                val = (
                    0.85 * math.sin(2 * math.pi * freq * t)
                    + 0.25 * math.sin(2 * math.pi * freq * 2.0 * t) * math.exp(-t * 7.0)
                )
            elif timbre == "marimba":
                env = min(1.0, t / 0.004) * math.exp(-t * 6.5)
                val = (
                    math.sin(2 * math.pi * freq * t)
                    + 0.22 * math.sin(2 * math.pi * freq * 4.0 * t) * math.exp(-t * 24.0)
                )
            elif timbre == "flute":
                vib = 1.0 + 0.004 * math.sin(2 * math.pi * 5.2 * t)
                rel = min(1.0, (dur - k) / (0.04 * sr))
                env = min(1.0, t / 0.035) * rel * math.exp(-t * 0.9)
                val = (
                    math.sin(2 * math.pi * freq * vib * t)
                    + 0.16 * math.sin(2 * math.pi * freq * 2.0 * vib * t)
                )
            else:  # vibe / pad
                rel = min(1.0, (dur - k) / (0.06 * sr))
                env = min(1.0, t / 0.025) * rel * math.exp(-t * 1.4)
                trem = 0.85 + 0.15 * math.sin(2 * math.pi * 4.2 * t)
                val = trem * (
                    math.sin(2 * math.pi * freq * t)
                    + 0.18 * math.sin(2 * math.pi * freq * 2.0 * t) * math.exp(-t * 4.0)
                )
            buf[idx] += amp * env * val

    # Render chords & bassline per bar
    rng = 0xCAFEBABE

    def add_brush(start_beat: float, amp: float, hi: bool) -> None:
        nonlocal rng
        s0 = int(round(start_beat * beat_sec * sr))
        dur = int(sr * (0.035 if hi else 0.055))
        for k in range(dur):
            rng = (rng * 1664525 + 1013904223) & 0xFFFFFFFF
            nz = ((rng >> 16) / 32767.5) - 1.0
            idx = (s0 + k) % n_samples
            t = k / sr
            e = math.exp(-t * (95.0 if hi else 50.0))
            if hi:
                buf[idx] += amp * e * nz
            else:
                buf[idx] += amp * e * (0.6 * math.sin(2 * math.pi * (95 - 35 * t * 15) * t) + 0.25 * nz)

    for bar_i in range(bars):
        b0 = bar_i * 4.0
        bass_root, chord_notes = chords[bar_i % len(chords)]
        if style == "bossa":
            # Classic bossa nova comping & bass
            for n in chord_notes:
                add_tone(b0 + 0.0, 1.4, n, 0.11, "rhodes")
                add_tone(b0 + 1.5, 1.3, n, 0.09, "rhodes")
                add_tone(b0 + 3.0, 0.9, n, 0.10, "rhodes")
            add_tone(b0 + 0.0, 1.4, bass_root, 0.26, "bass")
            add_tone(b0 + 1.5, 0.5, bass_root + 7, 0.20, "bass")
            add_tone(b0 + 2.0, 1.4, bass_root + 7, 0.22, "bass")
            add_tone(b0 + 3.5, 0.5, bass_root, 0.18, "bass")
            for step in (0.0, 0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 3.5):
                add_brush(b0 + step, 0.045 if (step % 1.0 == 0) else 0.025, True)
            add_brush(b0 + 0.0, 0.11, False)
            add_brush(b0 + 2.0, 0.09, False)
        elif style == "sunny":
            # Upbeat sunny golf fairway bounce (Rhodes + plucked bass + light shuffle)
            for n in chord_notes:
                add_tone(b0 + 0.0, 1.5, n, 0.10, "rhodes")
                add_tone(b0 + 2.0, 1.5, n, 0.09, "rhodes")
            add_tone(b0 + 0.0, 0.9, bass_root, 0.25, "bass")
            add_tone(b0 + 1.0, 0.9, bass_root + 7, 0.20, "bass")
            add_tone(b0 + 2.0, 0.9, bass_root + 4, 0.21, "bass")
            add_tone(b0 + 3.0, 0.9, bass_root + 7, 0.20, "bass")
            for step in (0.0, 1.0, 1.5, 2.0, 3.0, 3.5):
                add_brush(b0 + step, 0.04, True)
            add_brush(b0 + 0.0, 0.10, False)
            add_brush(b0 + 2.5, 0.08, False)
        else:  # serene
            # Dreamy twilight arpeggios + soft vibraphone pads
            for idx_n, n in enumerate(chord_notes):
                add_tone(b0 + idx_n * 0.5, 3.5, n, 0.10, "vibe")
            add_tone(b0 + 0.0, 3.6, bass_root, 0.22, "bass")
            add_tone(b0 + 2.0, 1.8, bass_root + 7, 0.15, "bass")

    # Render melody line
    lead_timbre = "flute" if style == "bossa" else ("marimba" if style == "sunny" else "vibe")
    for beat, dur, midi, amp in melody:
        add_tone(beat, dur, midi, amp, lead_timbre)

    # Normalize gently with warm headroom (no clipping, crisp ADPCM)
    peak = max(1e-6, max(abs(x) for x in buf))
    gain = 0.84 / peak
    samples = [x * gain for x in buf]
    return encode_ima_adpcm(samples)


def generate_music(music_dir: Path) -> list[tuple[str, bytes]]:
    music_dir.mkdir(parents=True, exist_ok=True)

    # Track 0: Clubhouse Lounge (Title — 8 bars @ 112 BPM = ~17.1s = ~67 KB? Let's do 8 bars @ 126 BPM = 15.2s = ~60 KB)
    chords_title = [
        (48, [60, 64, 67, 71]),  # Cmaj7
        (45, [57, 60, 64, 67]),  # Am7
        (50, [62, 65, 69, 72]),  # Dm7
        (43, [59, 62, 65, 69]),  # G9
        (48, [60, 64, 67, 71]),  # Cmaj7
        (52, [64, 67, 71, 74]),  # Em7
        (50, [62, 65, 69, 72]),  # Dm7
        (43, [59, 62, 67, 71]),  # G13
    ]
    mel_title = [
        (0.0, 1.5, 76, 0.30), (1.5, 0.5, 79, 0.28), (2.0, 1.5, 83, 0.30), (3.5, 0.5, 79, 0.25),
        (4.0, 1.5, 76, 0.28), (5.5, 1.0, 72, 0.27), (6.5, 1.5, 74, 0.27),
        (8.0, 1.0, 77, 0.29), (9.0, 1.0, 76, 0.28), (10.0, 1.5, 74, 0.28), (11.5, 0.5, 72, 0.25),
        (12.0, 2.0, 71, 0.29), (14.0, 1.5, 74, 0.27),
        (16.0, 1.0, 76, 0.30), (17.0, 1.0, 79, 0.29), (18.0, 1.5, 84, 0.32), (19.5, 0.5, 83, 0.26),
        (20.0, 1.5, 79, 0.29), (21.5, 1.0, 76, 0.27), (22.5, 1.5, 79, 0.28),
        (24.0, 1.0, 81, 0.30), (25.0, 1.0, 79, 0.28), (26.0, 1.0, 77, 0.28), (27.0, 1.0, 76, 0.27),
        (28.0, 2.5, 74, 0.29), (30.5, 1.0, 71, 0.25),
    ]
    t0 = render_golf_track(128.0, 8, chords_title, mel_title, "bossa")

    # Track 1: Sunny Fairway (Classic Course — 8 bars @ 132 BPM = ~14.5s = ~57 KB)
    chords_classic = [
        (53, [65, 69, 72, 76]),  # Fmaj7
        (55, [67, 71, 74, 77]),  # G7
        (52, [64, 67, 71, 74]),  # Em7
        (45, [57, 60, 64, 67]),  # Am7
        (50, [62, 65, 69, 72]),  # Dm7
        (55, [67, 71, 74, 79]),  # G6
        (48, [60, 64, 67, 71]),  # Cmaj7
        (48, [60, 64, 67, 70]),  # C7
    ]
    mel_classic = [
        (0.0, 0.5, 77, 0.34), (0.5, 0.5, 81, 0.32), (1.0, 1.0, 84, 0.35), (2.0, 0.5, 81, 0.30), (2.5, 1.0, 79, 0.32),
        (4.0, 0.5, 79, 0.34), (4.5, 0.5, 83, 0.32), (5.0, 1.0, 86, 0.35), (6.0, 1.5, 83, 0.31),
        (8.0, 0.5, 76, 0.33), (8.5, 0.5, 79, 0.32), (9.0, 1.0, 83, 0.34), (10.0, 1.0, 79, 0.31), (11.0, 1.0, 76, 0.30),
        (12.0, 1.5, 72, 0.33), (13.5, 0.5, 74, 0.29), (14.0, 1.5, 76, 0.32),
        (16.0, 0.5, 74, 0.33), (16.5, 0.5, 77, 0.32), (17.0, 1.0, 81, 0.34), (18.0, 1.0, 77, 0.31), (19.0, 1.0, 74, 0.30),
        (20.0, 0.5, 79, 0.34), (20.5, 0.5, 81, 0.33), (21.0, 1.0, 83, 0.35), (22.0, 1.5, 79, 0.31),
        (24.0, 1.0, 84, 0.35), (25.0, 0.5, 83, 0.32), (25.5, 0.5, 81, 0.32), (26.0, 1.5, 79, 0.33),
        (28.0, 1.0, 76, 0.32), (29.0, 1.0, 79, 0.32), (30.0, 1.5, 82, 0.30),
    ]
    t1 = render_golf_track(132.0, 8, chords_classic, mel_classic, "sunny")

    # Track 2: Serene Twilight (Serene Course — 8 bars @ 104 BPM = ~18.5s = ~72 KB)
    chords_serene = [
        (50, [62, 66, 69, 73]),  # Dmaj7
        (47, [59, 62, 66, 69]),  # Bm7
        (43, [59, 62, 66, 71]),  # Gmaj7
        (45, [61, 64, 67, 71]),  # A9
        (50, [62, 66, 69, 73]),  # Dmaj7
        (42, [57, 61, 64, 69]),  # F#m7
        (43, [59, 62, 66, 69]),  # Gmaj9
        (45, [59, 64, 67, 73]),  # A13
    ]
    mel_serene = [
        (0.0, 2.0, 78, 0.28), (2.0, 1.5, 81, 0.30), (3.5, 0.5, 78, 0.25),
        (4.0, 2.0, 74, 0.28), (6.0, 1.5, 78, 0.27),
        (8.0, 1.5, 79, 0.29), (9.5, 0.5, 78, 0.26), (10.0, 2.0, 74, 0.28),
        (12.0, 2.5, 73, 0.28), (14.5, 1.5, 76, 0.26),
        (16.0, 2.0, 78, 0.29), (18.0, 1.0, 81, 0.30), (19.0, 1.0, 85, 0.31),
        (20.0, 2.0, 81, 0.28), (22.0, 2.0, 78, 0.27),
        (24.0, 1.5, 79, 0.29), (25.5, 0.5, 78, 0.26), (26.0, 2.0, 76, 0.28),
        (28.0, 3.5, 73, 0.27),
    ]
    t2 = render_golf_track(104.0, 8, chords_serene, mel_serene, "serene")

    tracks = [
        ("track_0_title.adpcm", t0),
        ("track_1_classic.adpcm", t1),
        ("track_2_serene.adpcm", t2),
    ]
    for name, data in tracks:
        (music_dir / name).write_bytes(data)
    return tracks


def build_pack(course_pack: Path, tracks: list[tuple[str, bytes]], textures: list[bytes], out_dat: Path, bundle_uze: Path | None) -> None:
    """Build AGCPPAK1 v2 binary pack (courses + 5x32x32 RGB332 textures + 3 music tracks)
    and optionally bundle via UZFILES1."""
    courses_bytes = course_pack.read_bytes()
    tex_blob = b"".join(textures)
    # Header v2 (28 B + music_count * 12 B):
    #   magic[8]="AGCPPAK1", u16 version=2, u16 music_count,
    #   u32 course_ofs, u32 course_size, u32 tex_ofs, u32 tex_count,
    #   then music_count entries of { u32 ofs, u32 size, u8 div, u8 pad[3] } (12 B each)
    music_count = len(tracks)
    hdr_size = 28 + music_count * 12
    pos = (hdr_size + 15) & ~15
    course_ofs = pos
    course_size = len(courses_bytes)
    pos = (pos + course_size + 15) & ~15

    tex_ofs = pos
    pos = (pos + len(tex_blob) + 15) & ~15

    entries = []
    for _, data in tracks:
        entries.append((pos, len(data), 2))
        pos = (pos + len(data) + 15) & ~15

    out = bytearray(pos)
    struct.pack_into("<8sHHIIII", out, 0, b"AGCPPAK1", 2, music_count,
                     course_ofs, course_size, tex_ofs, len(textures))
    for i, (ofs, sz, div) in enumerate(entries):
        struct.pack_into("<IIBBBB", out, 28 + i * 12, ofs, sz, div, 0, 0, 0)
    out[course_ofs : course_ofs + course_size] = courses_bytes
    out[tex_ofs : tex_ofs + len(tex_blob)] = tex_blob
    for (_, data), (ofs, sz, _) in zip(tracks, entries):
        out[ofs : ofs + sz] = data

    out_dat.write_bytes(out)
    print(f"Wrote {out_dat.name}: {len(out)} bytes (courses={course_size} B, tex={len(tex_blob)} B, {music_count} tracks={[len(d) for _, d in tracks]})")

    if bundle_uze is not None:
        raw = bytearray(bundle_uze.read_bytes())
        assert len(raw) >= 512 and raw[:6] == b"UZEBOX"
        prog = raw[512:61952]
        if len(prog) < 61440:
            prog = prog + b"\xff" * (61440 - len(prog))
        hdr = bytearray(raw[:512])
        # UZFILES1 trailer with single file "ARDUGOLF.DAT"
        fname = b"ARDUGOLF.DAT"
        trailer = struct.pack("<8sHH12sI", b"UZFILES1", 1, 0, fname, len(out)) + bytes(out)
        # Write dependency size at UZE header offset 405 (0x195) per sd-files.js contract
        struct.pack_into("<I", hdr, 405, len(trailer))
        # Ensure SPI RAM banks = 2 at offset 0x199 (409)
        hdr[0x199] = 2
        final = bytes(hdr) + bytes(prog) + trailer
        bundle_uze.write_bytes(final)
        print(f"Bundled UZFILES1 into {bundle_uze.name}: {len(final)} bytes total (trailer={len(trailer)} B)")


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--root", type=Path, default=Path(__file__).resolve().parent.parent)
    p.add_argument("--bundle-uze", type=Path, default=None)
    args = p.parse_args()
    root = args.root.resolve()
    coproc_dir = root / "coproc"
    coproc_dir.mkdir(exist_ok=True)

    textures = gen_textures(coproc_dir / "ag_textures.h")
    sfx_list = synth_sfx()
    write_sfx_header(coproc_dir / "ag_sfx_data.h", sfx_list)
    tracks = generate_music(root / "music")

    course_pack = root / "data/ArduGolfCourses.dat"
    if course_pack.exists():
        build_pack(course_pack, tracks, textures, root / "data/ARDUGOLF.DAT", args.bundle_uze)
    else:
        print("Note: ArduGolfCourses.dat not built yet; skipping pack step.")


if __name__ == "__main__":
    main()
