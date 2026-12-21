#!/usr/bin/env python3
"""Encode any video/YouTube URL (or --demo reel) to .uzv, simulate 128 KiB SPI RAM, and render PC preview."""

from __future__ import annotations

import argparse
import os
import subprocess
import tempfile
import time
import wave
import numpy as np
from PIL import Image, ImageDraw

from uzenettube.adpcm import ImaAdpcmDecoder
from uzenettube.ccc import CccDeltaDecoder
from uzenettube.pipeline import generate_demo_video, stream_encode_media
from uzenettube.protocol import (
    AUDIO_SAMPLE_RATE,
    SPIRAM_SIZE,
    TICK_FPS,
    VIDEO_H,
    VIDEO_W,
    VTYPE_DELTA_LIST,
    VTYPE_DELTA_MASK,
    VTYPE_KEYFRAME,
    VTYPE_SKIP,
    pack_uzv_header,
    unpack_ticks,
)
from uzenettube.simulator import SimReport, simulate_spiram_playback

VTYPE_NAMES = {
    VTYPE_SKIP: "SKIP",
    VTYPE_KEYFRAME: "KEY",
    VTYPE_DELTA_MASK: "DMASK",
    VTYPE_DELTA_LIST: "DLIST",
}


def render_hud_frame(
    src_rgb: np.ndarray | None,
    uze_rgb: np.ndarray,
    tick_idx: int,
    vtype: int,
    dirty_blocks: int,
    tick_bytes: int,
    buf_bytes: int,
    psnr_db: float,
    scale: int = 4,
    scanlines: bool = True,
) -> np.ndarray:
    """Create a side-by-side Original vs Uzebox CCC preview frame with live HUD."""
    pw, ph = VIDEO_W * scale, VIDEO_H * scale
    hud_h = 44
    gap = 12 if src_rgb is not None else 0
    total_w = (pw * 2 + gap) if src_rgb is not None else pw
    total_h = ph + hud_h

    canvas = Image.new("RGB", (total_w, total_h), (18, 20, 26))
    uze_up = np.repeat(np.repeat(uze_rgb, scale, axis=0), scale, axis=1)
    if scanlines and scale >= 2:
        # Subtle CRT scanline darkening on alternate lines
        uze_up = uze_up.copy()
        uze_up[1::2] = (uze_up[1::2].astype(np.uint16) * 215 // 256).astype(np.uint8)

    if src_rgb is not None:
        src_up = np.repeat(np.repeat(src_rgb, scale, axis=0), scale, axis=1)
        canvas.paste(Image.fromarray(src_up), (0, 0))
        canvas.paste(Image.fromarray(uze_up), (pw + gap, 0))
    else:
        canvas.paste(Image.fromarray(uze_up), (0, 0))

    draw = ImageDraw.Draw(canvas)
    if src_rgb is not None:
        draw.rectangle([0, 0, 128, 16], fill=(0, 0, 0))
        draw.text((4, 3), "ORIGINAL 128x72", fill=(210, 210, 210))
        draw.rectangle([pw + gap, 0, pw + gap + 196, 16], fill=(0, 0, 0))
        draw.text((pw + gap + 4, 3), "UZENETTUBE CCC (RGB332)", fill=(120, 240, 160))

    # Bottom HUD bar
    y0 = ph
    draw.rectangle([0, y0, total_w, total_h], fill=(14, 16, 22))
    buf_pct = 100.0 * buf_bytes / SPIRAM_SIZE
    inst_kbps = (tick_bytes * TICK_FPS) / 1000.0
    info = (
        f"T={tick_idx / TICK_FPS:5.2f}s  "
        f"Type={VTYPE_NAMES.get(vtype, '?'):5s}  "
        f"Dirty={dirty_blocks:3d}/576  "
        f"Tick={tick_bytes:4d}B ({inst_kbps:4.1f} KB/s)  "
        f"PSNR={psnr_db:4.1f}dB  "
        f"SPI RAM={buf_bytes // 1024:3d}/128 KiB ({buf_pct:4.1f}%)"
    )
    draw.text((8, y0 + 6), info, fill=(230, 235, 245))

    # SPI RAM fill bar
    bar_x0, bar_y0 = 8, y0 + 24
    bar_x1, bar_y1 = total_w - 8, y0 + 36
    draw.rectangle([bar_x0, bar_y0, bar_x1, bar_y1], outline=(80, 90, 110), fill=(28, 32, 42))
    fill_w = int((bar_x1 - bar_x0 - 2) * min(1.0, max(0.0, buf_bytes / SPIRAM_SIZE)))
    bar_col = (70, 210, 120) if buf_pct > 25 else (235, 175, 50) if buf_pct > 8 else (235, 70, 70)
    if fill_w > 0:
        draw.rectangle([bar_x0 + 1, bar_y0 + 1, bar_x0 + 1 + fill_w, bar_y1 - 1], fill=bar_col)

    return np.asarray(canvas, dtype=np.uint8)


def build_contact_sheet(
    pairs: list[tuple[float, np.ndarray, np.ndarray, str]],
    sim: SimReport,
    out_png: str,
) -> None:
    """Render a clean PNG summary with Original vs Uzebox sample frames + SPI RAM & bitrate chart."""
    scale = 3
    pw, ph = VIDEO_W * scale, VIDEO_H * scale
    pad = 12
    cols = 2
    rows = len(pairs)
    chart_h = 180
    header_h = 34
    sheet_w = cols * pw + (cols + 1) * pad
    sheet_h = header_h + rows * (ph + 24) + chart_h + pad * 2

    img = Image.new("RGB", (sheet_w, sheet_h), (16, 18, 24))
    draw = ImageDraw.Draw(img)
    draw.text(
        (pad, 10),
        f"UzenetTube 128x72 CCC Preview  |  Avg {sim.avg_stream_kbps:.1f} KB/s  |  "
        f"SPI RAM Min {sim.min_buffer_bytes/1024:.1f} KiB  |  Underruns: {sim.underrun_count}",
        fill=(235, 240, 250),
    )

    y = header_h
    for ts, src, uze, label in pairs:
        src_up = np.repeat(np.repeat(src, scale, axis=0), scale, axis=1)
        uze_up = np.repeat(np.repeat(uze, scale, axis=0), scale, axis=1)
        img.paste(Image.fromarray(src_up), (pad, y))
        img.paste(Image.fromarray(uze_up), (pad * 2 + pw, y))
        draw.text((pad, y + ph + 4), f"Original @ {ts:.2f}s", fill=(180, 190, 205))
        draw.text((pad * 2 + pw, y + ph + 4), f"UzenetTube CCC  ({label})", fill=(130, 240, 170))
        y += ph + 24

    # Draw bitrate + SPI RAM occupancy graph
    gx0, gy0 = pad + 42, y + 16
    gx1, gy1 = sheet_w - pad, y + chart_h - 24
    gw, gh = gx1 - gx0, gy1 - gy0
    draw.rectangle([gx0, gy0, gx1, gy1], fill=(24, 28, 36), outline=(70, 80, 100))
    draw.text((gx0, y + 2), "Green: SPI RAM Buffer (0-128 KiB)   |   Cyan: Tick Size (0-2.7 KiB)", fill=(200, 210, 225))
    draw.text((pad, gy0), "128K", fill=(120, 220, 150))
    draw.text((pad, gy0 + gh // 2 - 6), " 64K", fill=(120, 220, 150))
    draw.text((pad, gy1 - 10), "  0K", fill=(120, 220, 150))

    n = len(sim.buffer_level_per_tick)
    if n > 1:
        # 96 KiB & 112 KiB reference lines
        for ref_kb, col in ((96, (50, 70, 60)), (112, (70, 60, 50))):
            ry = gy1 - int(gh * (ref_kb * 1024 / SPIRAM_SIZE))
            draw.line([(gx0, ry), (gx1, ry)], fill=col, width=1)

        # Cyan bars for tick size (scaled to 2700 B max)
        pts_rate = []
        pts_buf = []
        for i in range(n):
            x = gx0 + int(gw * i / (n - 1))
            tb = sim.tick_bytes_history[i]
            ty = gy1 - int(gh * min(1.0, tb / 2700.0))
            pts_rate.append((x, ty))
            by = gy1 - int(gh * min(1.0, sim.buffer_level_per_tick[i] / SPIRAM_SIZE))
            pts_buf.append((x, by))
        draw.line(pts_rate, fill=(70, 185, 230), width=1)
        draw.line(pts_buf, fill=(90, 235, 130), width=2)

    img.save(out_png)


def main() -> None:
    parser = argparse.ArgumentParser(description="UzenetTube CCC + IMA-ADPCM prototype encoder & previewer.")
    parser.add_argument("source", nargs="?", help="Input video file path or YouTube URL (omit with --demo)")
    parser.add_argument("--demo", action="store_true", help="Generate and test a synthetic 12s multi-scene reel")
    parser.add_argument("--out-dir", default="out", help="Output directory (default: out)")
    parser.add_argument("--target-kbps", type=float, default=34.0, help="Target total stream KB/s incl. audio (default: 34.0)")
    parser.add_argument("--burst-bytes", type=int, default=640, help="Simulated UART burst bytes per 60 Hz field (512 or 640)")
    parser.add_argument("--dither", type=float, default=0.65, help="Ordered Bayer dither strength 0.0-1.0 (default: 0.65)")
    parser.add_argument("--hysteresis", type=float, default=1800.0, help="Block change hysteresis threshold (default: 1800)")
    parser.add_argument("--duration", type=float, default=12.0, help="Max clip duration in seconds (default: 12.0)")
    parser.add_argument("--no-scanlines", action="store_true", help="Disable CRT scanline effect in preview MP4")
    args = parser.parse_args()

    os.makedirs(args.out_dir, exist_ok=True)
    if args.demo:
        src_path = os.path.join(args.out_dir, "demo_source.mp4")
        print(f"Generating synthetic multi-scene demo video ({args.duration:.1f}s)...")
        generate_demo_video(src_path, duration_sec=args.duration)
    elif args.source:
        src_path = args.source
    else:
        parser.error("Provide an input video/URL or pass --demo")

    t0 = time.perf_counter()
    uzv_path = os.path.join(args.out_dir, "stream.uzv")
    raw_chunks = [pack_uzv_header()]
    src_frames: list[np.ndarray] = []
    enc_stats = []

    print(f"Encoding '{src_path}' -> {uzv_path} (target={args.target_kbps:.1f} KB/s, dither={args.dither})...")
    for item in stream_encode_media(
        src_path,
        target_kbps=args.target_kbps,
        dither_strength=args.dither,
        hysteresis=args.hysteresis,
        max_duration=args.duration,
        keep_source_frames=True,
    ):
        raw_chunks.append(item.tick.pack())
        if not item.tick.is_eos:
            assert item.source_rgb is not None
            src_frames.append(item.source_rgb)
            enc_stats.append(item.stats)

    uzv_bytes = b"".join(raw_chunks)
    with open(uzv_path, "wb") as f:
        f.write(uzv_bytes)
    enc_dt = time.perf_counter() - t0

    # Decode bit-exact from the .uzv file just as ATmega644 will
    ticks = unpack_ticks(uzv_bytes)
    sim = simulate_spiram_playback(ticks, burst_bytes_per_field=args.burst_bytes)

    vdec = CccDeltaDecoder()
    adec = ImaAdpcmDecoder()
    uze_frames: list[np.ndarray] = []
    pcm_u8_chunks: list[np.ndarray] = []
    vtype_counts = {VTYPE_SKIP: 0, VTYPE_KEYFRAME: 0, VTYPE_DELTA_MASK: 0, VTYPE_DELTA_LIST: 0}

    data_ticks = [t for t in ticks if not t.is_eos]
    for tick in data_ticks:
        vtype_counts[tick.vtype] = vtype_counts.get(tick.vtype, 0) + 1
        vdec.apply(tick.vtype, tick.video)
        uze_frames.append(vdec.render_rgb24())
        pcm_u8_chunks.append(adec.decode_to_uzebox_pwm_u8(tick.audio, has_sync=tick.has_adpcm_sync))

    # Write decoded Uzebox 8-bit unsigned 15,734 Hz WAV
    wav_path = os.path.join(args.out_dir, "uzebox_audio.wav")
    all_u8 = np.concatenate(pcm_u8_chunks) if pcm_u8_chunks else np.zeros(0, dtype=np.uint8)
    with wave.open(wav_path, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(1)
        wf.setframerate(AUDIO_SAMPLE_RATE)
        wf.writeframes(all_u8.tobytes())

    # Render side-by-side preview MP4 with decoded audio
    preview_mp4 = os.path.join(args.out_dir, "preview_side_by_side.mp4")
    sample_hud = render_hud_frame(
        src_frames[0], uze_frames[0], 0, data_ticks[0].vtype,
        enc_stats[0].dirty_blocks, sim.tick_bytes_history[0],
        sim.buffer_level_per_tick[0], enc_stats[0].psnr_db,
        scanlines=not args.no_scanlines,
    )
    out_h, out_w = sample_hud.shape[:2]

    ff_cmd = [
        "ffmpeg", "-y", "-hide_banner", "-loglevel", "error",
        "-f", "rawvideo", "-pix_fmt", "rgb24",
        "-s", f"{out_w}x{out_h}", "-r", f"{TICK_FPS:.6f}", "-i", "pipe:0",
        "-i", wav_path,
        "-c:v", "libx264", "-preset", "fast", "-crf", "18", "-pix_fmt", "yuv420p",
        "-c:a", "aac", "-b:a", "96k",
        "-shortest",
        preview_mp4,
    ]
    ff = subprocess.Popen(ff_cmd, stdin=subprocess.PIPE)
    assert ff.stdin is not None
    for i in range(len(data_ticks)):
        hud = render_hud_frame(
            src_frames[i],
            uze_frames[i],
            i,
            data_ticks[i].vtype,
            enc_stats[i].dirty_blocks,
            sim.tick_bytes_history[i],
            sim.buffer_level_per_tick[i],
            enc_stats[i].psnr_db,
            scanlines=not args.no_scanlines,
        )
        ff.stdin.write(hud.tobytes())
    ff.stdin.close()
    ff.wait()

    # Build PNG contact sheet (4 representative frames across the clip)
    sheet_png = os.path.join(args.out_dir, "preview_report.png")
    sample_indices = sorted(set(int(p * (len(data_ticks) - 1)) for p in (0.05, 0.38, 0.68, 0.90)))
    pairs = []
    for idx in sample_indices:
        st = enc_stats[idx]
        lbl = f"{VTYPE_NAMES[st.vtype]}, {st.dirty_blocks} blk, {st.psnr_db:.1f} dB"
        pairs.append((idx / TICK_FPS, src_frames[idx], uze_frames[idx], lbl))
    build_contact_sheet(pairs, sim, sheet_png)

    avg_psnr = float(np.mean([s.psnr_db for s in enc_stats])) if enc_stats else 0.0
    print("\n=== UzenetTube Stream Summary ===")
    print(f"Frames encoded       : {len(data_ticks)} ({len(data_ticks)/TICK_FPS:.2f}s) in {enc_dt:.2f}s ({len(data_ticks)/enc_dt:.1f} enc fps)")
    print(f"Stream size          : {len(uzv_bytes)/1024:.1f} KiB ({sim.avg_stream_kbps:.2f} KB/s avg, peak tick {sim.peak_tick_bytes} B)")
    print(f"Mean RGB PSNR        : {avg_psnr:.2f} dB (against 128x72 RGB24 source)")
    print(f"Frame types          : KEY={vtype_counts[VTYPE_KEYFRAME]}, DMASK={vtype_counts[VTYPE_DELTA_MASK]}, DLIST={vtype_counts[VTYPE_DELTA_LIST]}, SKIP={vtype_counts[VTYPE_SKIP]}")
    print(f"SPI RAM (128 KiB)    : burst={args.burst_bytes} B/field ({args.burst_bytes*60.054/1000:.1f} KB/s cap), prebuffer={sim.prebuffer_seconds:.2f}s")
    print(f"Buffer occupancy     : min={sim.min_buffer_bytes/1024:.1f} KiB, avg={sim.avg_buffer_bytes/1024:.1f} KiB, max={sim.max_buffer_bytes/1024:.1f} KiB, underruns={sim.underrun_count}")
    print(f"\nOutputs:")
    print(f"  Stream binary : {uzv_path}")
    print(f"  Preview video : {preview_mp4}")
    print(f"  Visual report : {sheet_png}")
    print(f"  Uzebox audio  : {wav_path}")


if __name__ == "__main__":
    main()
