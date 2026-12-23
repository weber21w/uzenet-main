#!/usr/bin/env python3
"""Encode BSD-licensed Freedoom WAV sound effects into compact 4-bit IMA ADPCM
PROGMEM data (src/doom_sfx_data.h) for UzeDoom's 15,734 Hz PWM audio engine.

Freedoom sounds are copyright (c) Freedoom contributors, BSD 3-Clause License
(https://freedoom.github.io/).
"""

import math
import struct
import sys
import wave
from pathlib import Path

OUT_RATE = 15734.26  # NTSC HSync PWM rate

IMA_INDEX_TABLE = [
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8,
]

IMA_STEP_TABLE = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
]

# (enum_name, wav_filename, rate_div, max_sec)
# div=2 -> 7867 Hz, div=3 -> 5245 Hz, div=4 -> 3934 Hz
SFX_SPECS = [
    ("SFX_PISTOL",  "dspistol.wav", 3, 0.21),  # also used by Chaingun (authentic Doom)
    ("SFX_SHOTGUN", "dsshotgn.wav", 3, 0.46),  # full blast + pump cock
    ("SFX_ROCKET",  "dsrlaunc.wav", 3, 0.28),
    ("SFX_PLASMA",  "dsplasma.wav", 3, 0.22),
    ("SFX_EXPLODE", "dsbarexp.wav", 4, 0.38),
    ("SFX_PICKUP",  "dsitemup.wav", 2, 0.17),  # crisp chime
    ("SFX_DOOR",    "dsdoropn.wav", 4, 0.32),
    ("SFX_LIFT",    "dspstart.wav", 4, 0.26),
    ("SFX_HURT",    "dsplpain.wav", 3, 0.24),
    ("SFX_KILL",    "dspldeth.wav", 4, 0.35),
    ("SFX_RAIL",    "dsbfg.wav",    3, 0.26),  # railgun / particle cannon blast
    ("SFX_GIB",     "dsslop.wav",   4, 0.32),  # chunky Doom gib splat
]


def load_wav_mono_f(path: Path) -> tuple[list[float], int]:
    with wave.open(str(path), "rb") as w:
        ch = w.getnchannels()
        sw = w.getsampwidth()
        sr = w.getframerate()
        nf = w.getnframes()
        raw = w.readframes(nf)
    if sw == 1:
        samps = [(b - 128.0) / 128.0 for b in raw[::ch]]
    elif sw == 2:
        samps = [struct.unpack_from("<h", raw, i * 2 * ch)[0] / 32768.0 for i in range(nf)]
    else:
        raise ValueError(f"Unsupported sample width {sw} in {path}")
    return samps, sr


def resample_aa(samps: list[float], src_sr: int, dst_sr: float) -> list[float]:
    """Box-averaged anti-aliased downsampler / linear resampler."""
    ratio = src_sr / dst_sr
    n_out = max(2, int(round(len(samps) / ratio)))
    out = []
    half = max(0.5, ratio * 0.5)
    n_src = len(samps)
    for i in range(n_out):
        c = i * ratio
        a = max(0, int(math.floor(c - half)))
        b = min(n_src - 1, int(math.ceil(c + half)))
        if b <= a:
            out.append(samps[min(n_src - 1, max(0, int(round(c))))])
        else:
            acc = 0.0
            for k in range(a, b + 1):
                acc += samps[k]
            out.append(acc / (b - a + 1))
    return out


def prepare_pcm16(path: Path, div: int, max_sec: float) -> list[int]:
    samps, sr = load_wav_mono_f(path)
    # Trim leading silence
    peak = max((abs(x) for x in samps), default=1.0) or 1.0
    thr = peak * 0.025
    start = 0
    for i, x in enumerate(samps):
        if abs(x) >= thr:
            start = max(0, i - int(sr * 0.002))
            break
    samps = samps[start:]

    # Trim trailing silence and cap duration with smooth cosine fade-out
    end = len(samps)
    for i in range(len(samps) - 1, -1, -1):
        if abs(samps[i]) >= thr:
            end = min(len(samps), i + int(sr * 0.008))
            break
    samps = samps[:end]

    max_n = int(round(max_sec * sr))
    if len(samps) > max_n:
        samps = samps[:max_n]

    # Always apply a tiny click-free ramp-in (2 ms) and smooth cosine fade-out (14 ms)
    fade_in = min(len(samps) // 16, max(4, int(round(0.002 * sr))))
    for k in range(fade_in):
        samps[k] *= (k + 1) / float(fade_in)
    fade_out = min(len(samps) // 4, max(8, int(round(0.014 * sr))))
    for k in range(fade_out):
        g = 0.5 * (1.0 + math.cos(math.pi * (k + 1) / fade_out))
        samps[len(samps) - fade_out + k] *= g

    # Resample to OUT_RATE / div
    dst_sr = OUT_RATE / div
    rs = resample_aa(samps, sr, dst_sr)
    # Ensure even sample count (2 nibbles per byte)
    if len(rs) & 1:
        rs.append(0.0)

    # Normalize to 78% full scale (zero railing on 1 voice, clean headroom for 2-voice mixing)
    p2 = max((abs(x) for x in rs), default=1.0) or 1.0
    scale = (0.78 * 32767.0) / p2
    pcm = [max(-32768, min(32767, int(round(x * scale)))) for x in rs]
    return pcm


def ima_encode(pcm: list[int]) -> tuple[bytes, list[int]]:
    pred = 0
    idx = 0
    nibbles = []
    decoded = []
    for s in pcm:
        step = IMA_STEP_TABLE[idx]
        diff = s - pred
        code = 0
        if diff < 0:
            code = 8
            diff = -diff
        vpdiff = step >> 3
        if diff >= step:
            code |= 4
            diff -= step
            vpdiff += step
        if diff >= (step >> 1):
            code |= 2
            diff -= step >> 1
            vpdiff += step >> 1
        if diff >= (step >> 2):
            code |= 1
            vpdiff += step >> 2
        if code & 8:
            pred -= vpdiff
        else:
            pred += vpdiff
        if pred > 32767:
            pred = 32767
        elif pred < -32768:
            pred = -32768
        idx += IMA_INDEX_TABLE[code]
        if idx < 0:
            idx = 0
        elif idx > 88:
            idx = 88
        nibbles.append(code)
        decoded.append(pred)

    packed = bytearray()
    for i in range(0, len(nibbles), 2):
        hi = nibbles[i] & 0x0F
        lo = nibbles[i + 1] & 0x0F if (i + 1 < len(nibbles)) else 0
        packed.append((hi << 4) | lo)
    return bytes(packed), decoded


def snr_db(orig: list[int], dec: list[int]) -> float:
    sig = sum(x * x for x in orig)
    err = sum((a - b) * (a - b) for a, b in zip(orig, dec))
    if err <= 0:
        return 99.0
    return 10.0 * math.log10(max(1.0, sig) / err)


def main() -> None:
    if len(sys.argv) < 2:
        raise SystemExit("Usage: gen_uzedoom_sfx.py <freedoom_wav_dir> [out_header]")
    src_dir = Path(sys.argv[1])
    out_path = Path(sys.argv[2]) if len(sys.argv) > 2 else (
        Path(__file__).resolve().parents[1] / "src/doom_sfx_data.h"
    )

    blob = bytearray()
    descs = []
    for enum_name, fname, div, max_sec in SFX_SPECS:
        wav_path = src_dir / fname
        pcm = prepare_pcm16(wav_path, div, max_sec)
        packed, dec = ima_encode(pcm)
        ofs = len(blob)
        blob.extend(packed)
        descs.append((enum_name, fname, ofs, len(pcm), div, len(packed), snr_db(pcm, dec)))

    lines = [
        "/* AUTO-GENERATED by tools/gen_uzedoom_sfx.py from Freedoom WAV SFX.",
        " * Source audio: Freedoom (https://freedoom.github.io/), BSD 3-Clause License.",
        " * Format: 4-bit IMA ADPCM (high nibble first), linear-interpolated to 15,734 Hz.",
        " */",
        "#ifndef UZEDOOM_SFX_DATA_H",
        "#define UZEDOOM_SFX_DATA_H",
        "#include <stdint.h>",
        "#include <avr/pgmspace.h>",
        "",
        f"#define UZ_SFX_PACK_COUNT {len(descs)}u",
        f"#define UZ_SFX_DATA_BYTES {len(blob)}u",
        "",
        "typedef struct __attribute__((packed)) {",
        "    uint16_t offset;",
        "    uint16_t num_samples;",
        "    uint8_t  div; /* 15,734 Hz / div */",
        "} UzSfxDesc;",
        "",
        "static const UzSfxDesc uz_sfx_table[UZ_SFX_PACK_COUNT] PROGMEM = {",
    ]
    for enum_name, fname, ofs, nsamp, div, nbytes, snr in descs:
        lines.append(f"    {{{ofs}u, {nsamp}u, {div}u}}, /* {enum_name} ({fname}, {nbytes}B, {snr:.1f} dB) */")
    lines.append("};")
    lines.append("")
    lines.append("static const uint8_t uz_sfx_adpcm[UZ_SFX_DATA_BYTES] PROGMEM = {")
    for i in range(0, len(blob), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}u" for b in blob[i:i + 16]) + ",")
    lines.append("};")
    lines.append("")
    lines.append("#endif /* UZEDOOM_SFX_DATA_H */")

    out_path.write_text("\n".join(lines) + "\n")
    print(f"Generated {out_path}: {len(descs)} Freedoom SFX, total = {len(blob)} B ADPCM4")
    for enum_name, fname, ofs, nsamp, div, nbytes, snr in descs:
        print(f"  {enum_name:12s} ({fname:12s}): {nsamp:4d} samps @ {OUT_RATE/div:5.0f}Hz = {nbytes:4d} B (SNR {snr:4.1f} dB)")


if __name__ == "__main__":
    main()
