#!/usr/bin/env python3
"""Render official Freedoom (BSD-3-Clause) MIDI tracks via libfluidsynth + TimGM6mb.sf2
into seamless looping 4-bit IMA ADPCM blobs for UzeDoom's 80 KiB SPI RAM music buffer."""
import argparse
import ctypes
import math
import struct
import wave
from pathlib import Path

# 8 distinct Freedoom tracks covering Title + Episode 1 + Doom 2 + DM
TRACKS = [
    ("d_dm2ttl.mid", "TITLE"),   # 0: Title / Map Selector
    ("d_e1m1.mid",   "E1M1"),    # 1: E1M1 Hangar
    ("d_e1m2.mid",   "E1M2"),    # 2: E1M2 Nuclear Plant, E1M5 Phobos Lab
    ("d_e1m3.mid",   "E1M3"),    # 3: E1M3 Toxin Refinery, E1M6 Central Proc
    ("d_e1m4.mid",   "E1M4"),    # 4: E1M4 Command Ctrl, E1M7 Computer Stn
    ("d_e1m8.mid",   "E1M8"),    # 5: E1M8 Phobos Anomaly, GDM01/03 Gothic DM
    ("d_map02.mid",  "MAP02"),   # 6: MAP02 Underhalls, MAP08 Tricks n Traps
    ("d_map07.mid",  "MAP07"),   # 7: MAP07 Dead Simple, DW501/02 Dwango5 DM
]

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


def render_midi_fluidsynth(mid_path: Path, sf2_path: Path, sr: int = 22050, max_sec: float = 42.0) -> list[float]:
    lib = ctypes.CDLL("libfluidsynth.so.3")
    c_vp = ctypes.c_void_p
    c_cp = ctypes.c_char_p
    c_int = ctypes.c_int
    c_dbl = ctypes.c_double

    lib.new_fluid_settings.restype = c_vp
    lib.delete_fluid_settings.argtypes = [c_vp]
    lib.fluid_settings_setnum.argtypes = [c_vp, c_cp, c_dbl]
    lib.fluid_settings_setint.argtypes = [c_vp, c_cp, c_int]
    lib.new_fluid_synth.argtypes = [c_vp]
    lib.new_fluid_synth.restype = c_vp
    lib.delete_fluid_synth.argtypes = [c_vp]
    lib.fluid_synth_sfload.argtypes = [c_vp, c_cp, c_int]
    lib.fluid_synth_sfload.restype = c_int
    lib.new_fluid_player.argtypes = [c_vp]
    lib.new_fluid_player.restype = c_vp
    lib.delete_fluid_player.argtypes = [c_vp]
    lib.fluid_player_add.argtypes = [c_vp, c_cp]
    lib.fluid_player_add.restype = c_int
    lib.fluid_player_play.argtypes = [c_vp]
    lib.fluid_player_play.restype = c_int
    lib.fluid_player_get_status.argtypes = [c_vp]
    lib.fluid_player_get_status.restype = c_int
    lib.fluid_synth_write_s16.argtypes = [c_vp, c_int, c_vp, c_int, c_int, c_vp, c_int, c_int]
    lib.fluid_synth_write_s16.restype = c_int

    settings = lib.new_fluid_settings()
    lib.fluid_settings_setnum(settings, b"synth.sample-rate", float(sr))
    lib.fluid_settings_setnum(settings, b"synth.gain", 0.55)
    lib.fluid_settings_setint(settings, b"synth.reverb.active", 0)
    lib.fluid_settings_setint(settings, b"synth.chorus.active", 0)

    synth = lib.new_fluid_synth(settings)
    sf_id = lib.fluid_synth_sfload(synth, str(sf2_path).encode(), 1)
    assert sf_id >= 0, f"Failed to load soundfont {sf2_path}"

    player = lib.new_fluid_player(synth)
    assert lib.fluid_player_add(player, str(mid_path).encode()) == 0
    assert lib.fluid_player_play(player) == 0

    chunk = 1024
    buf = (ctypes.c_int16 * (chunk * 2))()
    max_samples = int(sr * max_sec)
    out = []
    # FLUID_PLAYER_PLAYING == 1
    while len(out) < max_samples:
        st = lib.fluid_player_get_status(player)
        lib.fluid_synth_write_s16(synth, chunk, buf, 0, 2, buf, 1, 2)
        for i in range(0, chunk * 2, 2):
            out.append((buf[i] + buf[i + 1]) * (0.5 / 32768.0))
        if st != 1 and len(out) > sr * 8:
            break

    lib.delete_fluid_player(player)
    lib.delete_fluid_synth(synth)
    lib.delete_fluid_settings(settings)
    return out


def resample_and_master(samples: list[float], in_sr: int, out_sr: int, target_sec: float) -> list[float]:
    # 1. Trim leading silence
    start = 0
    for i, s in enumerate(samples):
        if abs(s) > 0.015:
            start = max(0, i - int(in_sr * 0.02))
            break
    samples = samples[start:]

    # 2. High-pass at ~70 Hz (removes sub-bass mud on 8-bit PWM) + gentle 1-pole LPF before decimation
    hp_a = 0.98
    lp_a = min(0.95, 2.0 * math.pi * (out_sr * 0.44) / in_sr)
    hp_prev_x = 0.0
    hp_prev_y = 0.0
    lp_y = 0.0
    filt = []
    for x in samples:
        hp = hp_a * (hp_prev_y + x - hp_prev_x)
        hp_prev_x = x
        hp_prev_y = hp
        lp_y += lp_a * (hp - lp_y)
        filt.append(lp_y)

    # 3. Linear resample to exact target sample rate
    ratio = in_sr / float(out_sr)
    n_avail = int((len(filt) - 2) / ratio)
    rs = []
    for i in range(n_avail):
        pos = i * ratio
        idx = int(pos)
        frac = pos - idx
        rs.append(filt[idx] * (1.0 - frac) + filt[idx + 1] * frac)

    # 4. Select seamless looping window with crossfade tail
    xfade = int(out_sr * 0.18)  # 180 ms smooth equal-power crossfade
    want_n = int(round(target_sec * out_sr)) & ~1  # even sample count (exact byte count)
    if len(rs) < want_n + xfade + 64:
        # Track shorter than target: loop full non-silent body cleanly
        end = len(rs) - 1
        while end > out_sr * 4 and abs(rs[end]) < 0.008:
            end -= 1
        want_n = max(out_sr * 4, (end - xfade) & ~1)

    # Pick a clean loop start near a positive zero crossing
    s0 = 0
    for i in range(min(256, len(rs) - want_n - xfade - 1)):
        if rs[i] <= 0.0 < rs[i + 1]:
            s0 = i + 1
            break

    body = rs[s0:s0 + want_n]
    tail = rs[s0 + want_n:s0 + want_n + xfade]
    if len(tail) < xfade:
        tail = tail + [0.0] * (xfade - len(tail))

    # Crossfade the tail smoothly onto the start of the loop so end->start is click-free!
    for i in range(xfade):
        t = i / float(xfade)
        w_in = math.sin(t * math.pi * 0.5)
        w_out = math.cos(t * math.pi * 0.5)
        body[i] = body[i] * w_in + tail[i] * w_out

    # Soft compress + normalize to 0.88 peak for maximum 4-bit IMA ADPCM SNR
    peak = max((abs(x) for x in body), default=1e-6)
    gain = 1.35 / max(peak, 1e-4)
    out = [math.tanh(x * gain) * 0.88 for x in body]
    # Gentle 4-sample zero-taper at very start/end so pred=0,index=0 wrap is 100% silent
    for k in range(4):
        f = k / 4.0
        out[k] *= f
        out[-1 - k] *= f
    return out


def encode_ima_adpcm(samples: list[float]) -> bytes:
    pred = 0
    index = 0
    nibbles = []
    for s in samples:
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
        if code & 8:
            pred -= vpdiff
        else:
            pred += vpdiff
        pred = max(-32768, min(32767, pred))
        index = max(0, min(88, index + IMA_IDX_DELTA[code & 7]))
        nibbles.append(code & 0x0F)
    if len(nibbles) & 1:
        nibbles.append(0)
    out = bytearray(len(nibbles) // 2)
    for i in range(0, len(nibbles), 2):
        out[i // 2] = (nibbles[i] << 4) | nibbles[i + 1]
    return bytes(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--midi-dir", required=True)
    ap.add_argument("--sf2", default="/usr/share/sounds/sf2/TimGM6mb.sf2")
    ap.add_argument("--out-dir", required=True)
    ap.add_argument("--div", type=int, default=3, help="PWM divider: 2=7867Hz, 3=5244Hz")
    ap.add_argument("--max-bytes", type=int, default=61440, help="Max ADPCM bytes per track (<= 81920 SPI RAM)")
    args = ap.parse_args()

    out_sr = int(round(15734.26 / args.div))
    target_sec = (args.max_bytes * 2) / float(out_sr)
    midi_dir = Path(args.midi_dir)
    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    sf2 = Path(args.sf2)

    print(f"Rendering {len(TRACKS)} Freedoom tracks: div={args.div} ({out_sr} Hz), target={target_sec:.1f}s (<= {args.max_bytes} B)")
    total_b = 0
    for idx, (fname, tag) in enumerate(TRACKS):
        mp = midi_dir / fname
        raw = render_midi_fluidsynth(mp, sf2, sr=22050, max_sec=target_sec + 8.0)
        pcm = resample_and_master(raw, 22050, out_sr, target_sec)
        adpcm = encode_ima_adpcm(pcm)
        if len(adpcm) > args.max_bytes:
            adpcm = adpcm[:args.max_bytes]
        op = out_dir / f"track_{idx:02d}_{tag.lower()}.adpcm"
        # Headerless raw IMA ADPCM nibbles; metadata stored in UZEDOOM.DAT music table
        op.write_bytes(adpcm)
        total_b += len(adpcm)
        print(f"  [{idx:02d}] {tag:6s} ({fname:12s}): {len(adpcm):6d} B ({len(adpcm)*2/out_sr:5.1f} s)")
    print(f"Total music ADPCM: {total_b} B ({total_b/1024.0:.1f} KiB)")


if __name__ == "__main__":
    main()
