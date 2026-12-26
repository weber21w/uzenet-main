#!/usr/bin/env python3
"""Build MegaBomber Coprocessor Edition audio assets (ESP Flash pack + C header).

Produces:
  - COPROC_AUDIO.DAT:
      * 32-byte header ("MBCPAUD1", total_bytes, crc32, counts, offsets)
      * Sample directory (sample_count x 16 B)
      * Sample payloads:
          - IDs 0..16:  17 SFX (15,734 Hz ADPCM4_FAST16)
          - IDs 17..21: 5 announcer voice clips (15,734 Hz ADPCM4_FAST16)
          - ID  22:     PREGAME cue (ready.flac, 15,734 Hz ADPCM4_FAST16)
          - IDs 23..N:  Deduplicated authentic SNES BRR4 samples from data/music/spc/*.spc
      * 8-voice SNES song sequence streams (10 tracks)
  - coproc_audio.inc:
      * PROGMEM sample directory, track directory, and metadata defines for AVR.

Every battle theme pair (normal + critical) fits comfortably inside the 35.5 KiB
SPI RAM Bank 0 sequence window (0x0200..0x8FFF) so mid-match critical transitions
switch with zero UART stall.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS_DIR))
from adpcm_assets import AUX_TAIL_SAMPLES, ONESHOT_TAIL_SAMPLES, SFX_SOURCES, VOICE_SOURCES, trim_edges
from adpcm_codec import encode_adpcm4_fast16

COPROC_RATE = 15734
COPROC_APU_SRC_ADPCM4_FAST16 = 9
COPROC_APU_SRC_BRR4 = 10
COPROC_APU_SAMP_LOOP = 1 << 0
COPROC_APU_SAMP_FLASH = 1 << 2

# Event opcodes in compact 8-voice SNES sequence streams:
#   0x00            : END / LOOP
#   0x01..0x7F      : WAIT N frames (1..127 @ 60 Hz)
#   0x80..0x87      : KEY OFF voice ch
#   0x90..0x97      : KEY ON FULL voice ch -> [u8 local_slot][u8 vol][u16 pitch_le]
#   0xA0..0xA7      : KEY ON SAME-SLOT+VOL voice ch -> [u16 pitch_le]
#   0xB0..0xB7      : PITCH UPDATE voice ch -> [u16 pitch_le]
#   0xC0..0xC7      : VOL UPDATE voice ch -> [u8 vol]
#   0xD0..0xD7      : ADSR UPDATE voice ch -> [u8 a][u8 d][u8 s][u8 r]
#   0xE0..0xE7      : KEY ON REPEAT (same slot, vol, and pitch) -> 1 byte!

TRACK_ORDER = [
    ("TITLE", "03 Bomberman is Back!", False, 0),
    ("SETUP", "04 Pre-Battle Preparations", True, 1),
    ("PREGAME", None, False, 2),
    ("TROPHY", "09 Trophy", False, 3),
    ("DRAW", "08 Bad Luck", False, 4),
    ("MATCHWIN", "10b The Winner!", True, 5),
    ("STAGE", "06a Bombing Melee", True, 6),
    ("STAGE_CRITICAL", "06b Bombing Melee (Critical)", True, 7),
    ("STAGE_ALT", "07a Extreme Chaos", True, 8),
    ("STAGE_ALT_CRITICAL", "07b Extreme Chaos (Critical)", True, 9),
]

# APU envelope tick clock configured in coproc_audio.c (cfg.tick_hz = 960u).
# COPROC_APU_ENV_ADSR_EXP updates lvl *= (1 - rate / 4096) at APU_TICK_HZ,
# giving exact exponential time constant tau = 4096 / (APU_TICK_HZ * rate).
APU_TICK_HZ = 960.0

# SNES ADSR attack rate table (seconds to full scale, approx)
_SNES_AR_SEC = [
    4.1, 2.6, 1.5, 1.0, 0.64, 0.38, 0.26, 0.16,
    0.096, 0.064, 0.040, 0.024, 0.016, 0.010, 0.006, 0.000,
]
# SNES S-DSP counter periods (in 32 kHz samples) for rate index 0..31
_SNES_RATE_PERIOD = [
    0, 2048, 1536, 1280, 1024, 768, 640, 512,
    384, 320, 256, 192, 160, 128, 96, 80,
    64, 48, 40, 32, 24, 20, 16, 12,
    10, 8, 6, 5, 4, 3, 2, 1,
]


def decode_pcm_at_rate(path: Path, rate: int, target_peak: float = 0.72) -> bytes:
    with tempfile.NamedTemporaryFile(suffix=".raw") as tmp:
        subprocess.check_call(
            ["ffmpeg", "-v", "error", "-y", "-i", str(path), "-ac", "1", "-ar", str(rate), "-f", "s16le", tmp.name]
        )
        raw = Path(tmp.name).read_bytes()
    s16 = struct.unpack(f"<{len(raw) // 2}h", raw)
    pk = max((abs(x) for x in s16), default=1) or 1
    gain = min(4.0, (target_peak * 32767.0) / pk)
    out = bytearray(len(s16))
    for i, x in enumerate(s16):
        v = int(round(128.0 + (x * gain) / 256.0))
        out[i] = 0 if v < 0 else (255 if v > 255 else v)
    return bytes(out)


def _snes_exp_rate_to_apu(rate_idx: int) -> int:
    """Convert SNES S-DSP exponential decay rate index (1..31) to APU ADSR_EXP rate at APU_TICK_HZ."""
    if rate_idx <= 0:
        return 0
    per = _SNES_RATE_PERIOD[min(31, rate_idx)]
    # SNES S-DSP decays by 1/256 every `per` 32 kHz samples -> tau = 256 * per / 32000 s.
    # APU decays by rate/4096 every 1/APU_TICK_HZ s -> rate = 4096 / (APU_TICK_HZ * tau).
    tau = (256.0 * per) / 32000.0
    return max(1, min(255, int(round(4096.0 / (APU_TICK_HZ * tau)))))


def snes_adsr_to_apu(adsr1: int, adsr2: int, gain: int) -> tuple[int, int, int, int]:
    """Map SNES ADSR1/ADSR2/GAIN registers to COPROC_APU_ENV_ADSR_EXP (a, d, s, r) @ APU_TICK_HZ."""
    if adsr1 & 0x80:
        ar = adsr1 & 0x0F
        dr = (adsr1 >> 4) & 0x07
        sl = (adsr2 >> 5) & 0x07
        sr = adsr2 & 0x1F
        a_sec = _SNES_AR_SEC[ar]
        env_a = 255 if a_sec <= 0.004 else max(1, min(255, int(round(255.0 / (a_sec * APU_TICK_HZ)))))
        if sl == 7 and sr > 0:
            # SNES SL=7 decays continuously from 100% -> 0% at exponential rate SR
            # (e.g. Extreme Chaos lead ch4 ADSR2=0xED, Setup ch3 ADSR2=0xEF).
            env_d = _snes_exp_rate_to_apu(sr)
            env_s = 0
        else:
            # SNES DR 0..7 maps to S-DSP exponential rate index (2 * DR + 16)
            env_d = _snes_exp_rate_to_apu(dr * 2 + 16)
            env_s = 255 if sl == 7 else (sl + 1) * 32 - 1
            if sl == 0 and sr >= 18:
                # Percussive / staccato decay (e.g. Setup ch0/ch2 ADSR2=0x14, Trophy ADSR2=0x1F)
                env_s = 0
            elif sr >= 16 and env_s > 24:
                env_s = max(24, env_s - 56)
        # Match Hudson's crisp staccato release (GAIN=0xBF tau=8ms / 0x9F 2ms -> 16.7ms @ 960 Hz)
        env_r = 255
    else:
        env_a = 255
        env_d = 255
        env_s = 255 if (gain & 0x80) else min(255, (gain & 0x7F) * 2)
        env_r = 255
    return env_a, env_d, env_s, env_r


def extract_brr_sample(ram: bytes, dir_addr: int, src: int) -> tuple[bytes, int, bool]:
    start, loop = struct.unpack_from("<HH", ram, dir_addr + src * 4)
    pos = start
    blocks = 0
    hdr = 0
    while pos + 9 <= 0x10000 and blocks < 4096:
        hdr = ram[pos]
        pos += 9
        blocks += 1
        if hdr & 1:
            break
    raw = bytes(ram[start:pos])
    is_loop = bool(hdr & 2)
    loop_off = (loop - start) if (is_loop and start <= loop < pos and ((loop - start) % 9 == 0)) else 0
    return raw, loop_off, is_loop


def compile_spc_track(
    spc_path: Path,
    csv_path: Path,
    duration_frames: int,
    loop: bool,
    brr_pool: dict[str, int],
    brr_records: list[dict],
    vol_scale: float = 1.55,
) -> tuple[bytes, dict]:
    spc = spc_path.read_bytes()
    ram = spc[0x100:0x10100]
    init_regs = list(spc[0x10100:0x10180])
    dir_addr = init_regs[0x5D] << 8

    # First pass: collect per-frame 60 Hz state transitions across all 8 voices.
    regs = list(init_regs)
    frame_events: list[list[tuple]] = [[] for _ in range(duration_frames + 1)]
    used_srcs: list[int] = []
    used_src_set: set[int] = set()

    # Track echo settings from the middle/active part of the song (vote so fade-outs don't win)
    eon_votes: dict[int, int] = {}
    edl_votes: dict[int, int] = {}
    efb_votes: dict[int, int] = {}
    evol_votes: dict[int, int] = {}
    edl_val = init_regs[0x7D] & 0x0F
    efb_val = struct.unpack("b", bytes([init_regs[0x0D]]))[0]
    evol_l = struct.unpack("b", bytes([init_regs[0x2C]]))[0]
    evol_r = struct.unpack("b", bytes([init_regs[0x3C]]))[0]

    active_pitch = [0] * 8
    active_vol = [0] * 8
    active_on = [False] * 8

    # Collect raw DSP events grouped by 60 Hz frame
    raw_by_frame: list[list[tuple[int, int]]] = [[] for _ in range(duration_frames + 1)]
    with csv_path.open() as fh:
        for line in fh:
            parts = line.strip().split(",")
            if len(parts) != 3:
                continue
            clk, reg, val = int(parts[0]), int(parts[1]), int(parts[2])
            if reg >= 128:
                continue
            f = int(round((clk / 1024000.0) * 60.0))
            if f >= duration_frames:
                break
            raw_by_frame[f].append((reg, val))

    for f in range(duration_frames):
        kon_mask = 0
        koff_mask = 0
        # Apply DSP writes in chronological order within the frame; handle multiple KONs cleanly
        for reg, val in raw_by_frame[f]:
            regs[reg] = val
            if reg == 0x4C and val:
                kon_mask |= val
            elif reg == 0x5C and val:
                koff_mask |= val
            elif reg == 0x4D:
                eon_votes[val] = eon_votes.get(val, 0) + 1
            elif reg == 0x7D:
                edl_val = val & 0x0F
                edl_votes[edl_val] = edl_votes.get(edl_val, 0) + 1
            elif reg == 0x0D:
                efb_val = struct.unpack("b", bytes([val]))[0]
                efb_votes[abs(efb_val)] = efb_votes.get(abs(efb_val), 0) + 1
            elif reg == 0x2C:
                evol_l = struct.unpack("b", bytes([val]))[0]
                ev = (abs(evol_l) + abs(evol_r)) >> 1
                if ev > 0:
                    evol_votes[ev] = evol_votes.get(ev, 0) + 1
            elif reg == 0x3C:
                evol_r = struct.unpack("b", bytes([val]))[0]
                ev = (abs(evol_l) + abs(evol_r)) >> 1
                if ev > 0:
                    evol_votes[ev] = evol_votes.get(ev, 0) + 1
            elif (reg & 0x0F) in (5, 7):
                ch = reg >> 4
                b = ch * 16
                # Hudson driver writes GAIN=0xBF/0x9F BEFORE clearing ADSR1 bit 7!
                # Detect release whenever EITHER write leaves ADSR1 bit 7 == 0 with decay/mute GAIN.
                gval = regs[b + 7]
                if not (regs[b + 5] & 0x80) and (gval == 0 or (gval & 0xE0) in (0x80, 0xA0)):
                    if not (kon_mask & (1 << ch)):
                        koff_mask |= 1 << ch

        for ch in range(8):
            b = ch * 16
            if kon_mask & (1 << ch):
                src = regs[b + 4]
                if src not in used_src_set:
                    used_src_set.add(src)
                    used_srcs.append(src)
                pitch = regs[b + 2] | ((regs[b + 3] & 0x3F) << 8)
                vl = struct.unpack("b", bytes([regs[b]]))[0]
                vr = struct.unpack("b", bytes([regs[b + 1]]))[0]
                # Exact signed mono fold (handles opposite-phase surround channels cleanly)
                mag = abs(vl + vr) if (vl * vr >= 0) else max(abs(vl), abs(vr))
                vol = min(255, int(round(mag * vol_scale)))
                if vol < 12 and mag > 0:
                    vol = 12
                adsr = snes_adsr_to_apu(regs[b + 5], regs[b + 6], regs[b + 7])
                frame_events[f].append(("kon", ch, src, vol, pitch, adsr))
                active_on[ch] = True
                active_pitch[ch] = pitch
                active_vol[ch] = vol
            elif (koff_mask & (1 << ch)) and active_on[ch]:
                frame_events[f].append(("koff", ch))
                active_on[ch] = False
            elif active_on[ch]:
                pitch = regs[b + 2] | ((regs[b + 3] & 0x3F) << 8)
                if pitch > 0 and abs(pitch - active_pitch[ch]) >= 6:
                    frame_events[f].append(("pitch", ch, pitch))
                    active_pitch[ch] = pitch
                vl = struct.unpack("b", bytes([regs[b]]))[0]
                vr = struct.unpack("b", bytes([regs[b + 1]]))[0]
                mag = abs(vl + vr) if (vl * vr >= 0) else max(abs(vl), abs(vr))
                vol = min(255, int(round(mag * vol_scale)))
                if abs(vol - active_vol[ch]) >= 14:
                    frame_events[f].append(("vol", ch, vol))
                    active_vol[ch] = vol

    # Map song-local BRR slots (0..15) -> deduplicated global BRR pool IDs
    assert len(used_srcs) <= 16, f"{spc_path.name} uses {len(used_srcs)} BRR samples (>16)"
    local_slot_for_src: dict[int, int] = {}
    song_global_ids: list[int] = []
    for slot, src in enumerate(used_srcs):
        raw, loop_off, is_loop = extract_brr_sample(ram, dir_addr, src)
        h = hashlib.sha256(raw + loop_off.to_bytes(2, "little") + bytes([int(is_loop)])).hexdigest()
        if h not in brr_pool:
            gid = 23 + len(brr_records)
            brr_pool[h] = gid
            brr_records.append(
                {
                    "id": gid,
                    "raw": raw,
                    "loop_start": loop_off,
                    "is_loop": is_loop,
                    "codec": COPROC_APU_SRC_BRR4,
                    "base_rate": 32000,
                    "name": f"BRR_{gid}_{spc_path.stem[:8]}_s{src}",
                }
            )
        local_slot_for_src[src] = slot
        song_global_ids.append(brr_pool[h])

    # Serialize compact 60 Hz stream
    out = bytearray()
    last_slot = [-1] * 8
    last_vol = [-1] * 8
    last_pitch = [-1] * 8
    last_adsr = [None] * 8
    pending_wait = 0

    def flush_wait() -> None:
        nonlocal pending_wait
        while pending_wait > 0:
            step = min(127, pending_wait)
            out.append(step)
            pending_wait -= step

    for f in range(duration_frames):
        evs = frame_events[f]
        if evs:
            flush_wait()
            for ev in evs:
                kind = ev[0]
                ch = ev[1]
                if kind == "koff":
                    out.append(0x80 | ch)
                elif kind == "kon":
                    _, _, src, vol, pitch, adsr = ev
                    slot = local_slot_for_src[src]
                    if last_adsr[ch] != adsr:
                        out.append(0xD0 | ch)
                        out.extend(adsr)
                        last_adsr[ch] = adsr
                    if last_slot[ch] == slot and last_vol[ch] == vol and last_pitch[ch] == pitch:
                        out.append(0xE0 | ch)
                    elif last_slot[ch] == slot and last_vol[ch] == vol:
                        out.append(0xA0 | ch)
                        out.extend(struct.pack("<H", pitch))
                        last_pitch[ch] = pitch
                    else:
                        out.append(0x90 | ch)
                        out.append(slot)
                        out.append(vol)
                        out.extend(struct.pack("<H", pitch))
                        last_slot[ch] = slot
                        last_vol[ch] = vol
                        last_pitch[ch] = pitch
                elif kind == "pitch":
                    _, _, pitch = ev
                    out.append(0xB0 | ch)
                    out.extend(struct.pack("<H", pitch))
                    last_pitch[ch] = pitch
                elif kind == "vol":
                    _, _, vol = ev
                    out.append(0xC0 | ch)
                    out.append(vol)
                    last_vol[ch] = vol
        pending_wait += 1

    flush_wait()
    out.append(0x00)  # END / LOOP

    eon = max(eon_votes.items(), key=lambda kv: kv[1])[0] if eon_votes else init_regs[0x4D]
    edl_best = max(edl_votes.items(), key=lambda kv: kv[1])[0] if edl_votes else edl_val
    efb_best = max(efb_votes.items(), key=lambda kv: kv[1])[0] if efb_votes else abs(efb_val)
    evol_best = max(evol_votes.items(), key=lambda kv: kv[1])[0] if evol_votes else ((abs(evol_l) + abs(evol_r)) >> 1)
    echo_delay_ms = max(16, min(240, edl_best * 16)) if edl_best > 0 else 64
    echo_fb = max(0, min(180, efb_best))
    # Scale SNES 7-bit echo vol (0..127) to APU 8-bit echo vol (0..255)
    echo_vol = max(0, min(140, int(round(evol_best * 1.8))))

    meta = {
        "loop": loop,
        "loop_offset": 0 if loop else 0xFFFF,
        "echo_mask": eon & 0xFF,
        "echo_delay_ms": echo_delay_ms,
        "echo_feedback": echo_fb,
        "echo_vol": echo_vol,
        "sample_ids": song_global_ids,
        "duration_frames": duration_frames,
    }
    return bytes(out), meta


def build(asset_root: Path, trace_dir: Path, out_dat: Path, out_inc: Path) -> None:
    manifest = json.loads((asset_root / "data/music/sequences/manifest.json").read_text())

    # 1. Encode 17 SFX + 5 announcer voices + 1 PREGAME cue as 15,734 Hz ADPCM4_FAST16
    fixed_samples: list[dict] = []
    for name, wav_name in SFX_SOURCES:
        pcm = trim_edges(decode_pcm_at_rate(asset_root / "data/sfx" / wav_name, COPROC_RATE), True, AUX_TAIL_SAMPLES)
        enc = encode_adpcm4_fast16(pcm)
        fixed_samples.append(
            {
                "id": len(fixed_samples),
                "name": f"SFX_{name}",
                "raw": enc,
                "loop_start": 0,
                "is_loop": False,
                "codec": COPROC_APU_SRC_ADPCM4_FAST16,
                "base_rate": COPROC_RATE,
            }
        )

    for name, wav_name in VOICE_SOURCES:
        pcm = trim_edges(decode_pcm_at_rate(asset_root / "data/voice" / wav_name, COPROC_RATE), True, AUX_TAIL_SAMPLES)
        enc = encode_adpcm4_fast16(pcm)
        fixed_samples.append(
            {
                "id": len(fixed_samples),
                "name": f"VOICE_{name}",
                "raw": enc,
                "loop_start": 0,
                "is_loop": False,
                "codec": COPROC_APU_SRC_ADPCM4_FAST16,
                "base_rate": COPROC_RATE,
            }
        )

    # Sample 22: PREGAME one-shot cue (ready.flac)
    pregame_pcm = trim_edges(
        decode_pcm_at_rate(asset_root / "data/music/ready.flac", COPROC_RATE), True, ONESHOT_TAIL_SAMPLES
    )
    pregame_enc = encode_adpcm4_fast16(pregame_pcm)
    pregame_frames = max(30, int(round(len(pregame_pcm) / (COPROC_RATE / 60.0))))
    fixed_samples.append(
        {
            "id": 22,
            "name": "SONG_PREGAME",
            "raw": pregame_enc,
            "loop_start": 0,
            "is_loop": False,
            "codec": COPROC_APU_SRC_ADPCM4_FAST16,
            "base_rate": COPROC_RATE,
        }
    )

    # 2. Compile all 10 tracks (9 SNES 8-voice BRR4 tracks + PREGAME one-shot)
    brr_pool: dict[str, int] = {}
    brr_records: list[dict] = []
    track_blobs: list[bytes] = []
    track_metas: list[dict] = []

    for label, spc_stem, loop, tid in TRACK_ORDER:
        if spc_stem is None:
            # PREGAME: trigger local slot 0 (= sample 22) at 1.0x native rate (special pitch 0xFFFF -> 0x10000)
            seq = bytearray([0xD0, 255, 255, 255, 255, 0x90, 0, 240, 0xFF, 0xFF])
            rem = pregame_frames
            while rem > 0:
                step = min(127, rem)
                seq.append(step)
                rem -= step
            seq.append(0x00)
            track_blobs.append(bytes(seq))
            track_metas.append(
                {
                    "label": label,
                    "tid": tid,
                    "loop": False,
                    "loop_offset": 0xFFFF,
                    "echo_mask": 0,
                    "echo_delay_ms": 0,
                    "echo_feedback": 0,
                    "echo_vol": 0,
                    "sample_ids": [22],
                    "duration_frames": pregame_frames,
                }
            )
        else:
            info = manifest[label]
            dur = int(info["duration_frames"])
            # Per-track balanced scale so every track hits ~-10 to -12 dBFS with clean SFX headroom
            vscale = {
                "TITLE": 1.18,
                "SETUP": 1.48,
                "TROPHY": 1.35,
                "DRAW": 1.50,
                "MATCHWIN": 1.40,
                "STAGE": 1.22,
                "STAGE_CRITICAL": 1.05,
                "STAGE_ALT": 1.28,
                "STAGE_ALT_CRITICAL": 1.18,
            }.get(label, 1.25)
            blob, meta = compile_spc_track(
                asset_root / "data/music/spc" / f"{spc_stem}.spc",
                trace_dir / f"{spc_stem}.csv",
                dur,
                loop,
                brr_pool,
                brr_records,
                vol_scale=vscale,
            )
            meta["label"] = label
            meta["tid"] = tid
            track_blobs.append(blob)
            track_metas.append(meta)

    all_samples = fixed_samples + brr_records
    sample_count = len(all_samples)
    sample_table_off = 32
    sample_table_bytes = sample_count * 12
    track_table_off = sample_table_off + sample_table_bytes
    track_table_bytes = len(TRACK_ORDER) * 30
    base_after_tables = (track_table_off + track_table_bytes + 15) & ~15

    # Assemble payload (samples + sequences)
    payload = bytearray()
    sample_offsets: list[int] = []
    for s in all_samples:
        sample_offsets.append(base_after_tables + len(payload))
        payload.extend(s["raw"])
        # 4-byte align each sample in flash
        while len(payload) & 3:
            payload.append(0)

    seq_base_offset = base_after_tables + len(payload)
    track_offsets: list[int] = []
    for blob in track_blobs:
        track_offsets.append(base_after_tables + len(payload))
        payload.extend(blob)
        while len(payload) & 3:
            payload.append(0)

    # Build packed AVR-native MbCoprocSampleDef[73] (12 B each) + MbCoprocTrackDef[10] (30 B each)
    sample_tbl = bytearray()
    for s, off in zip(all_samples, sample_offsets):
        flags = COPROC_APU_SAMP_FLASH | (COPROC_APU_SAMP_LOOP if s["is_loop"] else 0)
        sample_tbl.extend(
            struct.pack("<IIHBB", off, len(s["raw"]), s["loop_start"], s["codec"], flags)
        )
    assert len(sample_tbl) == sample_table_bytes

    track_tbl = bytearray()
    for meta, blob, off in zip(track_metas, track_blobs, track_offsets):
        sids = bytes(list(meta["sample_ids"]) + [0] * (16 - len(meta["sample_ids"])))
        if meta["echo_mask"] and meta["echo_vol"] and meta["echo_delay_ms"]:
            dbytes = ((meta["echo_delay_ms"] * 15734) // 1000) & ~1
            dbytes = max(64, min(8192, dbytes))
        else:
            dbytes = 0
        track_tbl.extend(
            struct.pack(
                "<IHHHBBBB16s",
                off,
                len(blob),
                meta["loop_offset"],
                dbytes,
                meta["echo_mask"],
                meta["echo_feedback"],
                meta["echo_vol"],
                len(meta["sample_ids"]),
                sids,
            )
        )
    assert len(track_tbl) == track_table_bytes

    pad_before_payload = b"\x00" * (base_after_tables - (track_table_off + track_table_bytes))
    body = bytes(sample_tbl) + bytes(track_tbl) + pad_before_payload + bytes(payload)
    total_unpadded = 32 + len(body)
    crc = zlib.crc32(body) & 0xFFFFFFFF

    hdr = struct.pack(
        "<8sIIHHBBBBII",
        b"MBCPAUD1",
        total_unpadded,
        crc,
        sample_count,
        sample_table_off,
        len(SFX_SOURCES),
        len(VOICE_SOURCES),
        len(TRACK_ORDER),
        0,
        seq_base_offset,
        track_table_off,
    )
    assert len(hdr) == 32
    image = bytearray(hdr + body)
    # Pad to 512-byte sector boundary for SD bundle packaging
    while len(image) % 512:
        image.append(0xFF)
    file_crc = zlib.crc32(image) & 0xFFFFFFFF

    out_dat.parent.mkdir(parents=True, exist_ok=True)
    out_dat.write_bytes(image)

    # Verify battle pairs fit inside SPI RAM Bank 0 sequence window (0x0200..0x8FFF = 36,352 B)
    pair_bomb = len(track_blobs[6]) + len(track_blobs[7])
    pair_ext = len(track_blobs[8]) + len(track_blobs[9])
    assert pair_bomb <= 36352, f"Bomb battle pair too large for Bank 0: {pair_bomb} B"
    assert pair_ext <= 36352, f"Extreme battle pair too large for Bank 0: {pair_ext} B"

    # Emit zero-PROGMEM C header data/coproc_audio.inc (metadata tables live in ESP Flash!)
    inc_lines = [
        "/* Generated by tools/build_coproc_audio.py — do not edit by hand. */",
        "#ifndef MEGABOMBER_COPROC_AUDIO_INC",
        "#define MEGABOMBER_COPROC_AUDIO_INC",
        f"#define MB_COPROC_AUDIO_BYTES        {total_unpadded}UL",
        f"#define MB_COPROC_AUDIO_FILE_BYTES   {len(image)}UL",
        f"#define MB_COPROC_AUDIO_SECTORS      {len(image) // 512}U",
        f"#define MB_COPROC_AUDIO_CRC32        0x{crc:08X}UL",
        f"#define MB_COPROC_AUDIO_FILE_CRC32   0x{file_crc:08X}UL",
        f"#define MB_COPROC_SAMPLE_COUNT       {sample_count}U",
        f"#define MB_COPROC_SFX_COUNT          {len(SFX_SOURCES)}U",
        f"#define MB_COPROC_VOICE_COUNT        {len(VOICE_SOURCES)}U",
        f"#define MB_COPROC_PREGAME_SAMPLE_ID  22U",
        f"#define MB_COPROC_TRACK_COUNT        {len(TRACK_ORDER)}U",
        f"#define MB_COPROC_SAMPLE_TABLE_OFF   {sample_table_off}UL",
        f"#define MB_COPROC_TRACK_TABLE_OFF    {track_table_off}UL",
        f"#define MB_COPROC_SEQ_BASE_OFFSET    {seq_base_offset}UL",
        "",
        "typedef struct {",
        "    u32 flash_offset;",
        "    u32 byte_len;",
        "    u16 loop_start;",
        "    u8  codec;",
        "    u8  flags;",
        "} MbCoprocSampleDef; /* 12 bytes, stored at MB_COPROC_SAMPLE_TABLE_OFF in ESP Flash */",
        "",
        "typedef struct {",
        "    u32 seq_flash_offset;",
        "    u16 seq_bytes;",
        "    u16 loop_offset;",
        "    u16 echo_delay_bytes;",
        "    u8  echo_mask;",
        "    u8  echo_feedback;",
        "    u8  echo_vol;",
        "    u8  sample_count;",
        "    u8  sample_ids[16];",
        "} MbCoprocTrackDef; /* 30 bytes, stored at MB_COPROC_TRACK_TABLE_OFF in ESP Flash */",
        "",
        "#endif /* MEGABOMBER_COPROC_AUDIO_INC */",
    ]
    out_inc.parent.mkdir(parents=True, exist_ok=True)
    out_inc.write_text("\n".join(inc_lines) + "\n")

    sfx_b = sum(len(s["raw"]) for s in fixed_samples[:17])
    vox_b = sum(len(s["raw"]) for s in fixed_samples[17:22])
    brr_b = sum(len(s["raw"]) for s in brr_records)
    seq_b = sum(len(b) for b in track_blobs)
    print(f"Built {out_dat} ({total_unpadded:,} B, {len(image)//512} sectors, CRC32=0x{crc:08X})")
    print(f"  Samples ({sample_count}): 17 SFX={sfx_b:,} B, 5 Voices={vox_b:,} B, PreGame={len(pregame_enc):,} B, {len(brr_records)} BRR4={brr_b:,} B")
    print(f"  Sequences (10 tracks): total={seq_b:,} B | Bomb pair={pair_bomb:,} B | Extreme pair={pair_ext:,} B (Bank 0 limit 36,352 B)")
    for meta, blob in zip(track_metas, track_blobs):
        print(f"    [{meta['tid']}] {meta['label']:18s}: {len(blob):5d} B, {len(meta['sample_ids']):2d} BRR, echo=0x{meta['echo_mask']:02x}/d{meta['echo_delay_ms']}/fb{meta['echo_feedback']}/v{meta['echo_vol']}")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--asset-root", type=Path, default=TOOLS_DIR.parent)
    ap.add_argument("--trace-dir", type=Path, default=TOOLS_DIR / "spc_traces")
    ap.add_argument("--out-dat", type=Path, default=TOOLS_DIR.parent / "data/COPROC_AUDIO.DAT")
    ap.add_argument("--out-inc", type=Path, default=TOOLS_DIR.parent / "data/coproc_audio.inc")
    a = ap.parse_args()
    build(a.asset_root, a.trace_dir, a.out_dat, a.out_inc)


if __name__ == "__main__":
    main()
