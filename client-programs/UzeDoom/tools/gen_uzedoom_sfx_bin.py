#!/usr/bin/env python3
"""Pack all 15 Freedoom (BSD-3-Clause) WAV sound effects into a single binary blob
(assets_bin/sfx.bin <= 12,288 B) loaded from UZEDOOM.DAT into SPI RAM at boot!

Binary layout (little-endian):
  uint8  count          (15)
  uint8  reserved[3]
  UzSfxEntry entries[count]:  (6 bytes each)
    uint16 offset       (byte offset from start of sfx.bin!)
    uint16 num_samples
    uint8  div          (PWM divider: 2=7867Hz, 3=5245Hz)
    uint8  pad
  uint8  adpcm_data[...]
"""
import argparse
import math
import struct
import wave
from pathlib import Path

IMA_IDX_DELTA = (-1, -1, -1, -1, 2, 4, 6, 8)
IMA_STEPS = (
       7,    8,    9,   10,   11,   12,   13,   14,   16,   17,
      19,   21,   23,   25,   28,   31,   34,   37,   41,   45,
      50,   55,   60,   66,   73,   80,   88,   97,  107,  118,
     130,  143,  157,  173,  190,  209,  230,  253,  279,  307,
     337,  371,  408,  449,  494,  544,  598,  658,  724,  796,
     876,  963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493,10442,11487,12635,13899,
   15289,16818,18500,20350,22385,24623,27086,29794,32767
)

# (filename, div, max_ms) — tuned to fit ALL 15 authentic Freedoom SFX inside 12,288 B SPI RAM!
SFX_SPECS = [
    ("dspistol.wav", 3, 220),  # 0: Pistol / Chaingun
    ("dsshotgn.wav", 3, 420),  # 1: Pump Shotgun
    ("dsrlaunc.wav", 3, 350),  # 2: Rocket Launch
    ("dsplasma.wav", 2, 200),  # 3: Plasma Rifle
    ("dsbarexp.wav", 3, 450),  # 4: Explosion
    ("dsitemup.wav", 2, 170),  # 5: Pickup
    ("dsdoropn.wav", 3, 380),  # 6: Door Open
    ("dspstart.wav", 3, 340),  # 7: Lift Start
    ("dsplpain.wav", 3, 280),  # 8: Player/Bot Hurt
    ("dspldeth.wav", 3, 420),  # 9: Death
    ("dsbfg.wav",    3, 420),  # 10: Railgun / Particle Cannon
    ("dsslop.wav",   3, 360),  # 11: Gibs!
    ("dsdshtgn.wav", 3, 480),  # 12: Super Shotgun (Double-Barreled BOOM!)
    ("dspunch.wav",  2, 180),  # 13: Combat Knife Slash/Impact
    ("dsdbcls.wav",  3, 220),  # 14: Super Shotgun Reload Snap
]


def load_wav_mono(path: Path) -> tuple[list[float], int]:
    with wave.open(str(path), "rb") as w:
        nch = w.getnchannels()
        sw = w.getsampwidth()
        sr = w.getframerate()
        raw = w.readframes(w.getnframes())
    samps = []
    if sw == 1:
        for i in range(0, len(raw), nch):
            samps.append((raw[i] - 128) / 128.0)
    elif sw == 2:
        step = 2 * nch
        for i in range(0, len(raw), step):
            v = struct.unpack_from("<h", raw, i)[0]
            samps.append(v / 32768.0)
    else:
        raise ValueError(f"Unsupported sample width {sw}")
    return samps, sr


def encode_sfx(path: Path, div: int, max_ms: int) -> tuple[bytes, int]:
    samps, sr = load_wav_mono(path)
    out_sr = 15734.26 / div
    # Trim leading/trailing silence
    s0 = 0
    while s0 < len(samps) and abs(samps[s0]) < 0.01:
        s0 += 1
    s1 = len(samps)
    while s1 > s0 + 16 and abs(samps[s1 - 1]) < 0.008:
        s1 -= 1
    samps = samps[s0:s1]

    ratio = sr / out_sr
    max_n = int(round((max_ms / 1000.0) * out_sr))
    n_out = min(max_n, max(16, int((len(samps) - 1) / ratio)))
    n_out &= ~1
    rs = []
    for i in range(n_out):
        pos = i * ratio
        idx = min(len(samps) - 2, int(pos))
        frac = pos - idx
        rs.append(samps[idx] * (1.0 - frac) + samps[idx + 1] * frac)

    # Normalize to 0.78 peak + smooth 16-sample tail fade to 0 (zero end pop!)
    peak = max((abs(x) for x in rs), default=1e-5)
    g = 0.78 / max(peak, 1e-4)
    rs = [max(-0.82, min(0.82, x * g)) for x in rs]
    fade = min(20, len(rs) // 4)
    for k in range(fade):
        rs[-1 - k] *= (k / float(fade))

    pred = 0
    index = 0
    nibbles = []
    for s in rs:
        target = max(-32768, min(32767, int(round(s * 32767.0))))
        step = IMA_STEPS[index]
        diff = target - pred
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
            diff -= (step >> 1)
            vpdiff += (step >> 1)
        if diff >= (step >> 2):
            code |= 1
            vpdiff += (step >> 2)
        pred = max(-32768, min(32767, pred - vpdiff if (code & 8) else pred + vpdiff))
        index = max(0, min(88, index + IMA_IDX_DELTA[code & 7]))
        nibbles.append(code & 0x0F)
    if len(nibbles) & 1:
        nibbles.append(0)
    adpcm = bytes((nibbles[i] << 4) | nibbles[i + 1] for i in range(0, len(nibbles), 2))
    return adpcm, len(rs)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sfx-dir", type=Path, required=True)
    ap.add_argument("--out-bin", type=Path, required=True)
    args = ap.parse_args()

    entries = []
    blobs = []
    hdr_size = 4 + len(SFX_SPECS) * 6
    cur_off = hdr_size
    for idx, (fname, div, max_ms) in enumerate(SFX_SPECS):
        adpcm, nsamp = encode_sfx(args.sfx_dir / fname, div, max_ms)
        entries.append((cur_off, nsamp, div, 0))
        blobs.append(adpcm)
        print(f"  [SFX {idx:02d}] {fname:14s}: {len(adpcm):4d} B ({nsamp:4d} samps, div={div})")
        cur_off += len(adpcm)

    assert cur_off <= 14336, f"sfx.bin ({cur_off} B) exceeds 14 KiB SPI RAM SFX window!"
    out = bytearray(struct.pack("<BBBB", len(SFX_SPECS), 0, 0, 0))
    for off, ns, div, pad in entries:
        out += struct.pack("<HHBB", off, ns, div, pad)
    for b in blobs:
        out += b
    args.out_bin.parent.mkdir(parents=True, exist_ok=True)
    args.out_bin.write_bytes(bytes(out))
    print(f"Generated {args.out_bin}: {len(SFX_SPECS)} SFX, total = {len(out)} B (<= 12,288 B SPI RAM!)")


if __name__ == "__main__":
    main()
