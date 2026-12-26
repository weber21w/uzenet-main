"""Media ingestion (single-process ffmpeg / yt-dlp / synthetic demo) -> live Uzebox AvTick stream."""

from __future__ import annotations

import json
import os
import queue
import shutil
import subprocess
import tempfile
import threading
import time
from dataclasses import dataclass
from typing import Iterator
import numpy as np

_YT_URL_CACHE: dict[str, tuple[float, list[str], str, str]] = {}
_YT_URL_CACHE_LOCK = threading.Lock()
_YT_URL_CACHE_TTL_SEC = 300.0

_DEFAULT_HTTP_HEADERS = (
    "User-Agent: Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36\r\n"
    "Accept: text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8\r\n"
    "Accept-Language: en-us,en;q=0.5\r\n"
    "Sec-Fetch-Mode: navigate\r\n"
)

from uzenettube.adpcm import ImaAdpcmEncoder
from uzenettube.ccc import CccDeltaEncoder, EncodeFrameStats
from uzenettube.fast_core import FastCccDeltaEncoder, FastImaAdpcmEncoder, HAS_C_CORE
from uzenettube.protocol import (
    ATYPE_ADPCM4_15734,
    ATYPE_ADPCM4_7867,
    ATYPE_SHIFT,
    ATYPE_SILENCE,
    AUDIO_SAMPLE_RATE,
    AUDIO_SAMPLES_PER_TICK,
    AvTick,
    FLAG_ADPCM_SYNC,
    FLAG_EOS,
    FLAG_MODE_HIRES,
    FLAG_ROW_MODES,
    TICK_FPS,
    VIDEO_H,
    VIDEO_SRC_H,
    VIDEO_SRC_W,
    VIDEO_W,
)


@dataclass
class EncodedTickResult:
    tick_index: int
    tick: AvTick
    stats: EncodeFrameStats
    source_rgb: np.ndarray | None = None


def find_ytdlp_cmd() -> list[str] | None:
    """Locate yt-dlp binary (PATH or ~/.local/bin) or `python3 -m yt_dlp`."""
    for candidate in (
        shutil.which("yt-dlp"),
        os.path.expanduser("~/.local/bin/yt-dlp"),
        os.path.expanduser("~/.local/pipx/venvs/yt-dlp/bin/yt-dlp"),
    ):
        if candidate and os.path.isfile(candidate) and os.access(candidate, os.X_OK):
            return [candidate]
    # Check python module
    res = subprocess.run(
        ["python3", "-c", "import yt_dlp"],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    if res.returncode == 0:
        return ["python3", "-m", "yt_dlp"]
    return None


def resolve_youtube_url(url: str) -> tuple[list[str], str, str]:
    """Resolve a YouTube URL via yt-dlp into ([media_url(s)], title, http_headers_crlf).

    Uses `tv_downgraded` first (non-PO-token-gated muxed fmt 18, ~5.5s single Node solve)
    with `web` fallback, and captures yt-dlp's exact HTTP headers so ffmpeg avoids 403s.
    Results are cached for 5 minutes so thumbnails, playback, and seeks are instant.
    """
    cookies_file = os.environ.get("UZENETTUBE_COOKIES", "").strip()
    cookie_mtime = 0.0
    if cookies_file and os.path.isfile(cookies_file):
        try:
            cookie_mtime = os.path.getmtime(cookies_file)
        except OSError:
            cookie_mtime = 0.0
    cache_key = f"{url}|{cookie_mtime}"

    now = time.monotonic()
    with _YT_URL_CACHE_LOCK:
        cached = _YT_URL_CACHE.get(cache_key)
        if cached and (now - cached[0]) < _YT_URL_CACHE_TTL_SEC:
            return list(cached[1]), cached[2], cached[3]

    ytdlp_cmd = find_ytdlp_cmd()
    if not ytdlp_cmd:
        raise RuntimeError(
            "yt-dlp is not installed. Install it with `pipx install yt-dlp` or "
            "`pip3 install --user yt-dlp` to stream YouTube URLs directly."
        )
    tmp_cookie_path: str | None = None
    cookie_args: list[str] = []
    if cookies_file and os.path.isfile(cookies_file) and os.path.getsize(cookies_file) > 0:
        # yt-dlp writes back to --cookies on exit; copy to a private temp file so
        # /etc/uzenet/tube-cookies.txt stays read-only (0640 root:uzenet) and race-free!
        fd, tmp_cookie_path = tempfile.mkstemp(prefix="uztb-ck-", suffix=".txt")
        os.close(fd)
        os.chmod(tmp_cookie_path, 0o600)
        shutil.copyfile(cookies_file, tmp_cookie_path)
        cookie_args = ["--cookies", tmp_cookie_path]

    # yt-dlp 2025/2026+ requires a JS runtime (Node 20+ or Deno) for YouTube n-challenge.
    ejs_args: list[str] = []
    for node_cand in (
        "/opt/uzenet/runtimes/node-v24.24.0/bin/node",
        shutil.which("deno"),
        shutil.which("node"),
    ):
        if node_cand and os.path.isfile(node_cand) and os.access(node_cand, os.X_OK):
            rt = "deno" if os.path.basename(node_cand) == "deno" else f"node:{node_cand}"
            ejs_args = ["--js-runtimes", rt]
            break

    # Prefer `tv_downgraded` first (avoids PO-token 403s on fmt 18 while keeping a single
    # ~5.5s Node solve), falling back to `web` if needed.
    fmt_selector = (
        "18/best[height<=360][ext=mp4][vcodec!=none][acodec!=none]/"
        "best[height<=360][vcodec!=none][acodec!=none]/"
        "bestvideo[height<=240][vcodec^=avc1][protocol=m3u8_native]+bestaudio[protocol=m3u8_native]/"
        "bestvideo[height<=240][vcodec^=avc1][protocol=https]+bestaudio[abr<=96][protocol=https]/"
        "bestvideo[height<=240][protocol=https]+bestaudio[protocol=https]/"
        "worst"
    )
    res = None
    last_err = ""
    try:
        for client in ("tv_downgraded", "web"):
            cmd = ytdlp_cmd + cookie_args + ejs_args + [
                "--extractor-args",
                f"youtube:player_client={client}",
                "--no-playlist",
                "--no-warnings",
                "-f",
                fmt_selector,
                "--print",
                "%(title)s",
                "--print",
                "%(http_headers)j",
                "--get-url",
                url,
            ]
            try:
                res = subprocess.run(cmd, check=True, capture_output=True, text=True, timeout=30)
                break
            except subprocess.TimeoutExpired as exc:
                last_err = "timeout"
                if client == "web":
                    raise RuntimeError("YT RESOLVE TIMEOUT - TRY AGAIN") from exc
            except subprocess.CalledProcessError as exc:
                err = (exc.stderr or exc.stdout or "").lower()
                last_err = err
                if "no longer valid" in err or "rotated" in err:
                    raise RuntimeError("YT COOKIE EXPIRED - TRY DEMO") from exc
                if "not a bot" in err or "sign in to confirm" in err or "login_required" in err:
                    raise RuntimeError("YT NEEDS COOKIES - TRY DEMO") from exc
                if client == "web":
                    raise RuntimeError("YOUTUBE STREAM UNAVAILABLE") from exc
    finally:
        if tmp_cookie_path:
            try:
                os.unlink(tmp_cookie_path)
            except OSError:
                pass
    if res is None:
        raise RuntimeError("YT RESOLVE TIMEOUT - TRY AGAIN" if last_err == "timeout" else "YOUTUBE STREAM UNAVAILABLE")
    lines = [ln.strip() for ln in res.stdout.splitlines() if ln.strip()]
    if len(lines) < 3:
        raise RuntimeError(f"Unexpected yt-dlp output: {res.stdout!r}")
    title = lines[0]
    http_headers_crlf = _DEFAULT_HTTP_HEADERS
    try:
        hdr_dict = json.loads(lines[1])
        if isinstance(hdr_dict, dict) and hdr_dict:
            http_headers_crlf = "\r\n".join(f"{k}: {v}" for k, v in hdr_dict.items()) + "\r\n"
    except Exception:
        pass
    urls = [ln for ln in lines[2:] if ln.startswith(("http://", "https://"))]
    if not urls:
        raise RuntimeError(f"No media URL returned by yt-dlp for {url!r}")
    urls = urls[:2]
    with _YT_URL_CACHE_LOCK:
        _YT_URL_CACHE[cache_key] = (time.monotonic(), list(urls), title, http_headers_crlf)
    return urls, title, http_headers_crlf


def generate_demo_video(output_path: str, duration_sec: float = 45.0) -> str:
    """Create a rich multi-scene 16:9 test reel via ffmpeg (gradients, motion, text, scene cuts, synth audio)."""
    seg = duration_sec / 3.0
    # Scene 1: testsrc2 (high-contrast moving counter, gradients, checkerboard)
    # Scene 2: Rotating-hue SMPTE HD bars (hard scene cut + smooth color sweep)
    # Scene 3: Scrolling testsrc (sharp text + large calm color blocks, tests delta savings)
    # Audio: clean musical C-major/A-minor retro synth arpeggio (tests 15.7 kHz ADPCM fidelity)
    aeval = (
        "0.28*sin(2*PI*t*(261.63*eq(floor(mod(t*4,4)),0)+329.63*eq(floor(mod(t*4,4)),1)"
        "+392.00*eq(floor(mod(t*4,4)),2)+523.25*eq(floor(mod(t*4,4)),3)))"
        "+0.18*sin(2*PI*t*(130.81*lt(mod(t,4),2)+110.00*gte(mod(t,4),2)))"
    )
    filter_complex = (
        f"testsrc2=size=320x180:rate=30:duration={seg:.3f}[v0];"
        f"smptehdbars=size=320x180:rate=30:duration={seg:.3f},hue=H=2*PI*t/3[v1];"
        f"testsrc=size=320x180:rate=30:duration={seg:.3f},scroll=horizontal=0.008[v2];"
        f"[v0][v1][v2]concat=n=3:v=1:a=0[vout];"
        f"aevalsrc='{aeval}':s=16000:d={duration_sec:.3f}[aout]"
    )
    cmd = [
        "ffmpeg",
        "-y",
        "-hide_banner",
        "-loglevel",
        "error",
        "-filter_complex",
        filter_complex,
        "-map",
        "[vout]",
        "-map",
        "[aout]",
        "-t",
        f"{duration_sec:.3f}",
        "-c:v",
        "libx264",
        "-preset",
        "ultrafast",
        "-pix_fmt",
        "yuv420p",
        "-c:a",
        "aac",
        "-b:a",
        "96k",
        output_path,
    ]
    subprocess.run(cmd, check=True)
    return output_path


def _pipe_reader_worker(fd_or_file, chunk_bytes: int, out_q: queue.Queue[bytes | None], pad_tail: bool) -> None:
    """Drain a raw ffmpeg pipe in fixed-size chunks so dual-pipe ffmpeg NEVER deadlocks."""
    f = os.fdopen(fd_or_file, "rb", buffering=0) if isinstance(fd_or_file, int) else fd_or_file
    try:
        while True:
            chunk = _read_exact(f, chunk_bytes)
            if not chunk:
                break
            if len(chunk) < chunk_bytes:
                if not pad_tail:
                    break
                chunk = chunk + bytes(chunk_bytes - len(chunk))
            out_q.put(chunk)
    except Exception:
        pass
    finally:
        try:
            f.close()
        except Exception:
            pass
        out_q.put(None)


def stream_encode_media(
    source: str,
    target_kbps: float = 34.0,
    dither_strength: float = 0.65,
    hysteresis: float = 1800.0,
    start_sec: float = 0.0,
    max_duration: float | None = None,
    keep_source_frames: bool = False,
    adpcm_sync_interval: int = 30,
    use_c_core: bool = True,
    target_kbps_ref: list[float] | None = None,
    force_mode: int = -1,
) -> Iterator[EncodedTickResult]:
    """Transcode a local file or URL using a SINGLE ffmpeg process -> live AvTick stream."""
    media_inputs = [source]
    http_headers_crlf = _DEFAULT_HTTP_HEADERS
    is_youtube = source.startswith(("http://", "https://")) and (
        "youtube.com" in source or "youtu.be" in source
    )
    if is_youtube:
        media_inputs, _, http_headers_crlf = resolve_youtube_url(source)

    audio_bps = AUDIO_SAMPLE_RATE / 2.0
    header_bps = 6.0 * TICK_FPS
    active_kbps = float(target_kbps_ref[0]) if target_kbps_ref else float(target_kbps)
    target_video_bps = max(3000.0, active_kbps * 1000.0 - audio_bps - header_bps)
    target_vbytes_per_tick = target_video_bps / TICK_FPS

    using_c = bool(use_c_core and HAS_C_CORE)
    if using_c:
        encoder = FastCccDeltaEncoder(
            target_video_bytes_per_tick=target_vbytes_per_tick,
            dither_strength=dither_strength,
            hysteresis_threshold=hysteresis,
            force_mode=force_mode,
        )
        adpcm = FastImaAdpcmEncoder()
        in_w, in_h = VIDEO_SRC_W, VIDEO_SRC_H
    else:
        encoder = CccDeltaEncoder(
            target_video_bytes_per_tick=target_vbytes_per_tick,
            dither_strength=dither_strength,
            hysteresis_threshold=hysteresis,
        )
        adpcm = ImaAdpcmEncoder()
        in_w, in_h = VIDEO_W, VIDEO_H

    vf = (
        f"setpts=PTS-STARTPTS,"
        f"fps={TICK_FPS:.6f},"
        f"scale={in_w}:{in_h}:force_original_aspect_ratio=increase:flags=lanczos,"
        f"crop={in_w}:{in_h},"
        f"unsharp=3:3:0.55:3:3:0.0,"
        f"eq=saturation=1.12:contrast=1.04"
    )
    af = (
        "asetpts=PTS-STARTPTS,"
        "highpass=f=45,"
        "acompressor=threshold=-18dB:ratio=2.5:attack=10:release=100:makeup=2.0,"
        "alimiter=limit=0.85:attack=3:release=50,"
        "lowpass=f=6800,"
        f"aresample={AUDIO_SAMPLE_RATE}"
    )

    use_ytdlp_pipe = False

    def _spawn_ffmpeg_pipeline(pipe_mode: bool):
        a_r_loc, a_w_loc = os.pipe()
        yt_proc = None
        yt_tmp_ck = None
        cmd_loc = ["ffmpeg", "-hide_banner", "-loglevel", "error"]
        if pipe_mode:
            ytdlp_cmd = find_ytdlp_cmd() or ["yt-dlp"]
            ck_file = os.environ.get("UZENETTUBE_COOKIES", "").strip()
            ck_args: list[str] = []
            if ck_file and os.path.isfile(ck_file) and os.path.getsize(ck_file) > 0:
                fd_ck, yt_tmp_ck = tempfile.mkstemp(prefix="uztb-pipe-ck-", suffix=".txt")
                os.close(fd_ck)
                os.chmod(yt_tmp_ck, 0o600)
                shutil.copyfile(ck_file, yt_tmp_ck)
                ck_args = ["--cookies", yt_tmp_ck]
            ejs_loc: list[str] = []
            for node_cand in (
                "/opt/uzenet/runtimes/node-v24.24.0/bin/node",
                shutil.which("deno"),
                shutil.which("node"),
            ):
                if node_cand and os.path.isfile(node_cand) and os.access(node_cand, os.X_OK):
                    rt = "deno" if os.path.basename(node_cand) == "deno" else f"node:{node_cand}"
                    ejs_loc = ["--js-runtimes", rt]
                    break
            yt_cmd = ytdlp_cmd + ck_args + ejs_loc + [
                "--extractor-args", "youtube:player_client=tv_downgraded",
                "--no-playlist", "--no-warnings", "-q",
                "-f", "18/92/91/best[height<=360][vcodec!=none][acodec!=none]/worst",
                "-o", "-", source,
            ]
            yt_proc = subprocess.Popen(yt_cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
            if start_sec > 0.0:
                cmd_loc += ["-ss", f"{start_sec:.3f}"]
            cmd_loc += ["-i", "pipe:0"]
            audio_map_loc = "0:a:0?"
        else:
            for m_in in media_inputs:
                if m_in.startswith(("http://", "https://")):
                    cmd_loc += ["-headers", http_headers_crlf]
                    if ".m3u8" not in m_in:
                        cmd_loc += ["-reconnect", "1", "-reconnect_streamed", "1", "-reconnect_delay_max", "5"]
                if start_sec > 0.0:
                    cmd_loc += ["-ss", f"{start_sec:.3f}"]
                cmd_loc += ["-i", m_in]
            audio_map_loc = "1:a:0?" if len(media_inputs) >= 2 else "0:a:0?"
        t_args = ["-t", f"{max_duration:.3f}"] if max_duration is not None else []
        cmd_loc += [
            "-map", "0:v:0", "-an",
            *t_args,
            "-vf", vf, "-pix_fmt", "rgb24", "-f", "rawvideo", "pipe:1",
            "-map", audio_map_loc, "-vn",
            *t_args,
            "-ac", "1", "-af", af, "-f", "s16le", f"pipe:{a_w_loc}",
        ]
        ff_proc = subprocess.Popen(
            cmd_loc,
            stdin=(yt_proc.stdout if yt_proc is not None else None),
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            pass_fds=(a_w_loc,),
        )
        if yt_proc is not None and yt_proc.stdout is not None:
            yt_proc.stdout.close()
        os.close(a_w_loc)
        vq: queue.Queue[bytes | None] = queue.Queue(maxsize=128)
        aq: queue.Queue[bytes | None] = queue.Queue(maxsize=1024)
        vt = threading.Thread(target=_pipe_reader_worker, args=(ff_proc.stdout, frame_bytes, vq, False), daemon=True)
        at = threading.Thread(target=_pipe_reader_worker, args=(a_r_loc, audio_pcm_bytes, aq, True), daemon=True)
        vt.start()
        at.start()
        return ff_proc, yt_proc, yt_tmp_ck, vq, aq, vt, at

    def _cleanup_pipeline(ff_proc, yt_proc, yt_tmp_ck, vt, at) -> None:
        if ff_proc.poll() is None:
            ff_proc.terminate()
            try:
                ff_proc.wait(timeout=2)
            except subprocess.TimeoutExpired:
                ff_proc.kill()
        if yt_proc is not None and yt_proc.poll() is None:
            yt_proc.terminate()
            try:
                yt_proc.wait(timeout=2)
            except subprocess.TimeoutExpired:
                yt_proc.kill()
        if yt_tmp_ck:
            try:
                os.unlink(yt_tmp_ck)
            except OSError:
                pass
        vt.join(timeout=1.0)
        at.join(timeout=1.0)

    frame_bytes = in_w * in_h * 3
    audio_pcm_bytes = AUDIO_SAMPLES_PER_TICK * 2

    proc, yt_pipe_proc, yt_pipe_ck, video_q, audio_q, v_thread, a_thread = _spawn_ffmpeg_pipeline(False)

    tick_idx = 0
    audio_eof = False
    prev_atype = -1
    zero_audio = bytes(audio_pcm_bytes)

    try:
        while True:
            raw_v = video_q.get()
            if raw_v is None:
                if tick_idx == 0:
                    with _YT_URL_CACHE_LOCK:
                        for k in [k for k in _YT_URL_CACHE if k.startswith(f"{source}|")]:
                            _YT_URL_CACHE.pop(k, None)
                    if proc.stderr:
                        err_txt = proc.stderr.read().decode("utf-8", "replace").strip()
                        if err_txt:
                            print(f"[PIPELINE] ffmpeg exited with 0 frames: {err_txt[-400:]}")
                    if is_youtube and not use_ytdlp_pipe:
                        print(f"[PIPELINE] Retrying YouTube stream via yt-dlp pipe fallback: {source}")
                        _cleanup_pipeline(proc, yt_pipe_proc, yt_pipe_ck, v_thread, a_thread)
                        use_ytdlp_pipe = True
                        audio_eof = False
                        proc, yt_pipe_proc, yt_pipe_ck, video_q, audio_q, v_thread, a_thread = _spawn_ffmpeg_pipeline(True)
                        continue
                break

            if not audio_eof:
                raw_a = audio_q.get()
                if raw_a is None:
                    audio_eof = True
                    raw_a = zero_audio
            else:
                raw_a = zero_audio

            frame_rgb = np.frombuffer(raw_v, dtype=np.uint8).reshape(in_h, in_w, 3)
            pcm_i16 = np.frombuffer(raw_a, dtype="<i2")

            if target_kbps_ref is not None:
                cur_kbps = float(target_kbps_ref[0])
                if cur_kbps != active_kbps:
                    active_kbps = cur_kbps
                    new_vbps = max(3000.0, active_kbps * 1000.0 - audio_bps - header_bps)
                    encoder.set_target_video_bytes_per_tick(new_vbps / TICK_FPS)

            # Dynamic audio bitrate borrowing: hand silence (+262 B) and low-HF speech (+131 B)
            # straight into the video VBV reservoir while staying at 15.7 kHz for music/SFX!
            pcm_i32 = pcm_i16.astype(np.int32)
            peak = int(np.max(np.abs(pcm_i32)))
            bonus_vbytes = 0.0
            if peak < 140:
                atype = ATYPE_SILENCE
                sync_adpcm = False
                apayload = b""
                bonus_vbytes = 262.0
            else:
                mean_abs = float(np.mean(np.abs(pcm_i32)))
                hf_diff = float(np.mean(np.abs(np.diff(pcm_i32))))
                hf_ratio = hf_diff / (mean_abs + 1.0)
                if hf_ratio < 0.24 and (encoder.bucket < 10000.0 or active_kbps <= 18.0):
                    atype = ATYPE_ADPCM4_7867
                    sync_adpcm = (prev_atype != atype) or (tick_idx % adpcm_sync_interval == 0)
                    pcm_half = ((pcm_i32[0::2] + pcm_i32[1::2]) >> 1).astype("<i2")
                    apayload = adpcm.encode_chunk(pcm_half, include_sync=sync_adpcm)
                    bonus_vbytes = 131.0
                else:
                    atype = ATYPE_ADPCM4_15734
                    sync_adpcm = (prev_atype != atype) or (tick_idx % adpcm_sync_interval == 0)
                    apayload = adpcm.encode_chunk(pcm_i16, include_sync=sync_adpcm)
            prev_atype = atype

            if bonus_vbytes > 0.0 and hasattr(encoder, "add_bonus_video_bytes"):
                encoder.add_bonus_video_bytes(bonus_vbytes)

            vtype, vpayload, stats = encoder.encode_frame(frame_rgb)

            flags = vtype | (atype << ATYPE_SHIFT)
            if sync_adpcm:
                flags |= FLAG_ADPCM_SYNC
            if stats.mode_hires & 1:
                flags |= FLAG_MODE_HIRES
            if stats.mode_hires & 2:
                flags |= FLAG_ROW_MODES

            tick = AvTick(flags=flags, audio=apayload, video=vpayload)
            yield EncodedTickResult(
                tick_index=tick_idx,
                tick=tick,
                stats=stats,
                source_rgb=frame_rgb.copy() if keep_source_frames else None,
            )
            tick_idx += 1

        eos_tick = AvTick(
            flags=FLAG_EOS | (ATYPE_ADPCM4_15734 << ATYPE_SHIFT),
            audio=b"",
            video=b"",
        )
        yield EncodedTickResult(
            tick_index=tick_idx,
            tick=eos_tick,
            stats=EncodeFrameStats(
                vtype=0,
                dirty_blocks=0,
                video_bytes=0,
                psnr_db=0.0,
                bucket_bytes=encoder.bucket,
            ),
            source_rgb=None,
        )
    finally:
        if proc.stderr:
            try:
                proc.stderr.close()
            except Exception:
                pass
        # Drain queues in case reader workers are blocked on put()
        for q in (video_q, audio_q):
            while not q.empty():
                try:
                    q.get_nowait()
                except queue.Empty:
                    break
        _cleanup_pipeline(proc, yt_pipe_proc, yt_pipe_ck, v_thread, a_thread)


def _read_exact(pipe, n: int) -> bytes:
    chunks = bytearray()
    while len(chunks) < n:
        part = pipe.read(n - len(chunks))
        if not part:
            break
        chunks += part
    return bytes(chunks)
