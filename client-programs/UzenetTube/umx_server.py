#!/usr/bin/env python3
"""Native UMX1 UDP + WebSocket Streaming Server for UzenetTube.

Speaks the exact HMAC-SHA256 authenticated UMX1 protocol from cuzebox-ex
(`AT+UNMUX` + `AT+COPROC` + `COPROC_CMD_UMX_IO`) over UDP, AND an optional
WebSocket UMX-IO bridge (`--ws-port 8445`) for the uzenet.us `/try/` browser
emulator.

Stream mapping:
  - Stream 0 (UMX_SVC_RPC):   Zero-JSON binary control commands (PING/SEARCH/THUMB/PLAY/SEEK/STOP)
                              + 2-byte Stream-1 credit pull ([0x20, count_u8])
                              + 2-byte Stream-0 lockstep pull ([0x21, 1])
  - Stream 1 (UMX_SVC_AUDIO): Raw .uzv AvTick byte stream in <=248 B chunks
                              (248 B + 6 B coproc_rsp_umx_io_t = 254 B <= 255 B,
                              fitting inside 0xA6 short coprocessor frames!)
"""

from __future__ import annotations

import argparse
import asyncio
import os
import re
import socket
import struct
import subprocess
import threading
import time
import urllib.request
from pathlib import Path
from typing import Callable

import numpy as np

from tls_server import run_youtube_search
from uzenettube.ccc import CccDeltaEncoder
from uzenettube.pipeline import generate_demo_video, resolve_youtube_url, stream_encode_media
from uzenettube.protocol import (
    ATYPE_ADPCM4_15734,
    AUDIO_SAMPLE_RATE,
    KEYFRAME_BYTES,
    MSG_ERR,
    MSG_PING,
    MSG_PLAY,
    MSG_PLAY_ACK,
    MSG_PONG,
    MSG_SEARCH,
    MSG_SEARCH_RES,
    MSG_SEEK,
    MSG_STOP,
    MSG_THUMB,
    MSG_THUMB_DATA,
    PROTO_VERSION,
    TICK_FPS,
    TLS_HDR_FMT,
    TLS_HDR_SIZE,
    TLS_MAX_WRITE,
    VIDEO_H,
    VIDEO_W,
    pack_search_entry,
    unpack_play_req,
)
from uzenettube.umx1 import (
    UMX_ACK,
    UMX_CLOSE,
    UMX_CTRL_CREDIT,
    UMX_DATA,
    UMX_FLAG_UNRELIABLE,
    UMX_HELLO,
    UMX_HELLO_OK,
    UMX_INIT_CREDITS,
    UMX_OPEN,
    UMX_OPEN_OK,
    UMX_PING,
    UMX_PONG,
    UmxPeer,
)
from uzenettube.web_remote import RemoteState, start_web_remote

_YT_ID_RE = re.compile(r"^[A-Za-z0-9_-]{11}$")
_DEMO_NAME_RE = re.compile(r"^[A-Za-z0-9_-]{1,24}$")
UMX_CTRL_RATE = 0x22

_ACTIVE_STREAMS_LOCK = threading.Lock()
_ACTIVE_STREAMS = 0
_MAX_ACTIVE_STREAMS = 4


class DemoCatalog:
    """Safe local demo reel catalog backed by `--demo-dir`."""

    def __init__(self, demo_dir: Path | None) -> None:
        self.demo_dir = demo_dir
        if self.demo_dir is not None:
            self.demo_dir.mkdir(parents=True, exist_ok=True)
            default_demo = self.demo_dir / "demo_source.mp4"
            if not default_demo.exists() or default_demo.stat().st_size < 1024:
                print(f"[DEMO] Generating 45s default demo reel at {default_demo}...")
                generate_demo_video(str(default_demo), duration_sec=45.0)

    def resolve(self, raw_id: str, allow_local_paths: bool = False) -> str:
        s = raw_id.strip()
        if s == "demo_source":
            if self.demo_dir and (self.demo_dir / "demo_source.mp4").is_file():
                return str(self.demo_dir / "demo_source.mp4")
            if os.path.isfile("out/demo_source.mp4"):
                return "out/demo_source.mp4"
            raise RuntimeError("DEMO REEL NOT FOUND")
        if self.demo_dir and _DEMO_NAME_RE.fullmatch(s):
            for ext in (".mp4", ".webm", ".mkv"):
                cand = self.demo_dir / f"{s}{ext}"
                if cand.is_file():
                    return str(cand)
        if _YT_ID_RE.fullmatch(s):
            return f"https://www.youtube.com/watch?v={s}"
        if s.startswith(("https://www.youtube.com/", "https://youtu.be/", "https://m.youtube.com/")):
            return s
        if allow_local_paths and (os.path.isfile(s) or s.startswith(("http://", "https://"))):
            return s
        raise RuntimeError("UNSUPPORTED VIDEO SOURCE")

    def list_entries(self, max_results: int) -> list[tuple[str, str, int]]:
        out: list[tuple[str, str, int]] = []
        if not self.demo_dir or not self.demo_dir.is_dir():
            return out
        for p in sorted(self.demo_dir.iterdir()):
            if p.suffix.lower() not in (".mp4", ".webm", ".mkv"):
                continue
            stem = p.stem
            if not _DEMO_NAME_RE.fullmatch(stem):
                continue
            title = "UZENET DEMO REEL (PLAY NOW)" if stem == "demo_source" else stem.replace("_", " ").upper()
            dur = 45 if stem == "demo_source" else 60
            out.append((stem[:11], title[:31], dur))
            if len(out) >= max_results:
                break
        return out


class TubeSession:
    """Single-client UzenetTube control + A/V stream session (transport-agnostic)."""

    def __init__(
        self,
        send_cb: Callable[[int, int, int, bytes], None],
        demo_catalog: DemoCatalog,
        max_chunk: int = 248,
        max_credit_batch: int = 3,
        allow_local_paths: bool = False,
        remote_state: RemoteState | None = None,
        label: str = "UMX",
    ) -> None:
        self.send_cb = send_cb
        self.demo_catalog = demo_catalog
        self.max_chunk = max(16, min(248, max_chunk))
        self.max_credit_batch = max(1, min(16, max_credit_batch))
        self.allow_local_paths = allow_local_paths
        self.remote_state = remote_state
        self.label = label

        self.stream_lock = threading.Lock()
        self.stream_cond = threading.Condition(self.stream_lock)
        self.stream_buf = bytearray()
        self.stream_gen = None
        self.stream_gen_id = 0
        self.stream_thread: threading.Thread | None = None
        self.stream_source = ""
        self.stream_kbps = 14
        self.target_kbps_ref: list[float] = [14.0]
        self.stream_dither = 0.65
        self.stream_pos = 0.0
        self.stream_eof = True
        self.stream_slot_held = False
        self.running = True
        self.lookahead_bytes = 131072  # 128 KiB (~6-9s) absorbs CDN jitter while staying responsive to live rate shifts
        self.pending_credits = 0
        self.last_activity = time.monotonic()

        self.ctrl_rx = bytearray()
        self.ctrl_tx = bytearray()

    def _emit_data(self, stream_id: int, payload: bytes) -> None:
        self.send_cb(UMX_DATA, stream_id, UMX_FLAG_UNRELIABLE, payload)

    def _send_ctrl_next_chunk(self) -> None:
        """Emit exactly ONE Stream-0 chunk (<=60 B) so CU_UMX_EVQ_CAP=4 never overflows."""
        if not self.ctrl_tx:
            return
        ctrl_chunk = min(self.max_chunk, 60)
        part = bytes(self.ctrl_tx[:ctrl_chunk])
        del self.ctrl_tx[:ctrl_chunk]
        self._emit_data(0, part)

    def _send_ctrl_frame(self, msg_type: int, payload: bytes = b"") -> None:
        was_empty = len(self.ctrl_tx) == 0
        self.ctrl_tx += struct.pack(TLS_HDR_FMT, msg_type, len(payload)) + payload
        if was_empty:
            self._send_ctrl_next_chunk()

    def _send_error(self, code: int, message: str) -> None:
        msg = message.encode("ascii", "replace")[:32]
        self._send_ctrl_frame(MSG_ERR, struct.pack("<B", code) + msg)

    def _release_stream_slot(self) -> None:
        global _ACTIVE_STREAMS
        with _ACTIVE_STREAMS_LOCK:
            if self.stream_slot_held:
                _ACTIVE_STREAMS = max(0, _ACTIVE_STREAMS - 1)
                self.stream_slot_held = False

    def _acquire_stream_slot(self) -> bool:
        global _ACTIVE_STREAMS
        with _ACTIVE_STREAMS_LOCK:
            if self.stream_slot_held:
                return True
            if _ACTIVE_STREAMS >= _MAX_ACTIVE_STREAMS:
                return False
            _ACTIVE_STREAMS += 1
            self.stream_slot_held = True
            return True

    def _producer_loop(self, gen_id: int, gen) -> None:
        try:
            for item in gen:
                pkt = item.tick.pack()
                with self.stream_cond:
                    while (
                        self.running
                        and self.stream_gen_id == gen_id
                        and len(self.stream_buf) >= self.lookahead_bytes
                    ):
                        self.stream_cond.wait(timeout=0.05)
                    if not self.running or self.stream_gen_id != gen_id:
                        break
                    self.stream_buf += pkt
                    self.stream_pos += 1.0 / TICK_FPS
                    pos_now = self.stream_pos
                    self.stream_cond.notify_all()
                self.flush_pending_credits()
                if self.remote_state:
                    with self.remote_state.lock:
                        self.remote_state.current_pos_sec = pos_now
        except Exception as exc:
            print(f"[{self.label}] Encoder thread stopped: {exc}")
        finally:
            try:
                gen.close()
            except Exception:
                pass
            with self.stream_cond:
                if self.stream_gen_id == gen_id:
                    self.stream_eof = True
                    self.stream_cond.notify_all()
            self.flush_pending_credits()

    def stop_stream(self) -> None:
        with self.stream_cond:
            self.stream_gen_id += 1
            self.stream_gen = None
            self.stream_buf.clear()
            self.stream_eof = True
            self.pending_credits = 0
            self.stream_cond.notify_all()
        self._release_stream_slot()
        if self.remote_state:
            with self.remote_state.lock:
                self.remote_state.streaming = False

    def start_stream(self, source: str, kbps: int, dither: float, start_sec: float) -> None:
        self.stop_stream()
        if not self._acquire_stream_slot():
            raise RuntimeError("SERVER BUSY - TRY LATER")
        try:
            resolved = self.demo_catalog.resolve(source, allow_local_paths=self.allow_local_paths)
            # Pre-validate YouTube URL resolution synchronously so bot-gate errors return MSG_ERR cleanly!
            if resolved.startswith(("http://", "https://")) and ("youtube.com" in resolved or "youtu.be" in resolved):
                resolve_youtube_url(resolved)
            kbps_ref = [float(kbps)]
            gen = stream_encode_media(
                resolved,
                target_kbps=float(kbps),
                dither_strength=dither,
                start_sec=max(0.0, start_sec),
                target_kbps_ref=kbps_ref,
            )
        except Exception:
            self._release_stream_slot()
            raise

        with self.stream_cond:
            self.stream_gen_id += 1
            gen_id = self.stream_gen_id
            self.stream_source = source
            self.stream_kbps = kbps
            self.target_kbps_ref = kbps_ref
            self.stream_dither = dither
            self.stream_pos = max(0.0, start_sec)
            self.stream_eof = False
            self.stream_gen = gen
            self.stream_buf.clear()
        t = threading.Thread(target=self._producer_loop, args=(gen_id, gen), daemon=True)
        self.stream_thread = t
        t.start()
        prime_timeout = 0.4 if not resolved.startswith(("http://", "https://")) else 0.15
        with self.stream_cond:
            deadline = time.monotonic() + prime_timeout
            while (
                self.stream_gen_id == gen_id
                and len(self.stream_buf) < 4096
                and not self.stream_eof
            ):
                rem = deadline - time.monotonic()
                if rem <= 0:
                    break
                self.stream_cond.wait(timeout=rem)
        if self.remote_state:
            with self.remote_state.lock:
                self.remote_state.streaming = True
                self.remote_state.current_source = resolved
                self.remote_state.current_pos_sec = max(0.0, start_sec)
        print(f"[{self.label}] Started stream '{resolved}' @ {kbps} KB/s (start={start_sec:.1f}s)")

    def set_live_kbps(self, kbps: int) -> None:
        clamped = max(10, min(34, int(kbps)))
        with self.stream_cond:
            self.stream_kbps = clamped
            self.target_kbps_ref[0] = float(clamped)
        print(f"[{self.label}] Adaptive bitrate -> {clamped} KB/s")

    def emit_stream_chunks(self, count: int) -> None:
        cap = self.max_credit_batch
        count = max(1, min(cap, count))
        parts: list[bytes] = []
        with self.stream_cond:
            self.pending_credits = min(cap, self.pending_credits + count)
            deadline = time.monotonic() + 0.005
            while len(self.stream_buf) < self.max_chunk and not self.stream_eof:
                rem = deadline - time.monotonic()
                if rem <= 0:
                    break
                self.stream_cond.wait(timeout=rem)
            while self.pending_credits > 0 and self.stream_buf:
                if len(self.stream_buf) < self.max_chunk and not self.stream_eof:
                    break
                parts.append(bytes(self.stream_buf[: self.max_chunk]))
                del self.stream_buf[: self.max_chunk]
                self.pending_credits -= 1
            if self.stream_eof and not self.stream_buf:
                self.pending_credits = 0
            if parts:
                self.stream_cond.notify_all()
        for part in parts:
            self._emit_data(1, part)

    def flush_pending_credits(self) -> None:
        parts: list[bytes] = []
        with self.stream_cond:
            if self.pending_credits <= 0:
                return
            while self.pending_credits > 0 and self.stream_buf:
                if len(self.stream_buf) < self.max_chunk and not self.stream_eof:
                    break
                parts.append(bytes(self.stream_buf[: self.max_chunk]))
                del self.stream_buf[: self.max_chunk]
                self.pending_credits -= 1
            if parts:
                self.stream_cond.notify_all()
        for part in parts:
            self._emit_data(1, part)

    def _build_thumbnail_keyframe(self, raw_src: str) -> bytes:
        is_local_demo = raw_src.strip() == "demo_source" or (
            self.demo_catalog.demo_dir is not None
            and any((self.demo_catalog.demo_dir / f"{raw_src.strip()}{ext}").is_file() for ext in (".mp4", ".webm", ".mkv"))
        )
        m = None if is_local_demo else _YT_ID_RE.fullmatch(raw_src)
        if not m and not is_local_demo:
            m = re.search(r"[?&]v=([A-Za-z0-9_-]{11})", raw_src)
        if m:
            vid = m.group(1) if m.lastindex else m.group(0)
            url = f"https://i.ytimg.com/vi/{vid}/mqdefault.jpg"
            try:
                req = urllib.request.Request(url, headers={"User-Agent": "UzenetTube/1.0"})
                with urllib.request.urlopen(req, timeout=5.0) as resp:
                    jpg = resp.read()
                proc = subprocess.run(
                    [
                        "ffmpeg", "-hide_banner", "-loglevel", "error",
                        "-i", "pipe:0",
                        "-vf", f"scale={VIDEO_W}:{VIDEO_H}:flags=lanczos",
                        "-f", "rawvideo", "-pix_fmt", "rgb24", "-frames:v", "1", "pipe:1",
                    ],
                    input=jpg,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.PIPE,
                    timeout=5.0,
                    check=True,
                )
                expected = VIDEO_W * VIDEO_H * 3
                if len(proc.stdout) == expected:
                    rgb = np.frombuffer(proc.stdout, dtype=np.uint8).reshape(VIDEO_H, VIDEO_W, 3)
                    enc = CccDeltaEncoder(dither_strength=0.65)
                    _, payload, _ = enc.encode_frame(rgb, force_keyframe=True)
                    return payload
            except Exception as exc:
                print(f"[{self.label}] Fast YouTube thumb fetch failed ({exc}); falling back...")
        try:
            src = self.demo_catalog.resolve(raw_src, allow_local_paths=self.allow_local_paths)
            for item in stream_encode_media(src, start_sec=2.0, max_duration=2.0, force_mode=0):
                if not item.tick.is_eos and len(item.tick.video) == KEYFRAME_BYTES:
                    return item.tick.video
        except Exception as exc:
            print(f"[{self.label}] Local thumb fallback failed: {exc}")
        return b""

    def _handle_ctrl_message(self, msg_type: int, body: bytes) -> None:
        self.ctrl_tx.clear()
        if msg_type == MSG_PING:
            pong = struct.pack("<BBHH", PROTO_VERSION, 0, TLS_MAX_WRITE, AUDIO_SAMPLE_RATE)
            self._send_ctrl_frame(MSG_PONG, pong)
        elif msg_type == MSG_SEARCH and len(body) >= 2:
            max_res, qlen = struct.unpack_from("<BB", body, 0)
            query = body[2 : 2 + qlen].decode("utf-8", "replace").strip()
            results: list[tuple[str, str, int]] = []
            if query.lower() in ("", "demo", "demos", "local", "test"):
                results = self.demo_catalog.list_entries(max_res)
            else:
                try:
                    results = run_youtube_search(query, max_res)
                except Exception as exc:
                    print(f"[{self.label}] SEARCH '{query}' failed: {exc}")
                    results = self.demo_catalog.list_entries(max_res)
            print(f"[{self.label}] SEARCH '{query}' -> {len(results)} results")
            payload = bytearray(struct.pack("<B", len(results)))
            for vid, title, dur in results:
                payload += pack_search_entry(vid, title, dur)
            self._send_ctrl_frame(MSG_SEARCH_RES, bytes(payload))
        elif msg_type == MSG_THUMB and len(body) >= 1:
            slen = body[0]
            raw_src = body[1 : 1 + slen].decode("utf-8", "replace").strip()
            kf_bytes = self._build_thumbnail_keyframe(raw_src)
            print(f"[{self.label}] THUMB '{raw_src}' -> {len(kf_bytes)} B")
            if len(kf_bytes) != KEYFRAME_BYTES:
                self._send_error(0x03, "NO THUMBNAIL")
            else:
                slice_max = max(16, self.max_chunk - 5)
                for off in range(0, len(kf_bytes), slice_max):
                    self._send_ctrl_frame(
                        MSG_THUMB_DATA, struct.pack("<H", off) + kf_bytes[off : off + slice_max]
                    )
        elif msg_type == MSG_PLAY and len(body) >= 5:
            kbps, dither, start_sec, src = unpack_play_req(body)
            self.ctrl_rx.clear()
            try:
                self.start_stream(src, kbps, dither, float(start_sec))
                self._send_ctrl_frame(MSG_PLAY_ACK, struct.pack("<BBH", 0, ATYPE_ADPCM4_15734, 0))
            except Exception as exc:
                print(f"[{self.label}] PLAY '{src}' failed: {exc}")
                self._send_error(0x04, str(exc).upper())
        elif msg_type == MSG_SEEK and len(body) >= 2:
            (delta_s,) = struct.unpack_from("<h", body, 0)
            if self.stream_source:
                self.ctrl_rx.clear()
                with self.stream_cond:
                    lookahead_sec = len(self.stream_buf) / max(1.0, float(self.stream_kbps) * 1000.0)
                    cur_pos = max(0.0, self.stream_pos - lookahead_sec - 2.0)
                try:
                    self.start_stream(
                        self.stream_source,
                        self.stream_kbps,
                        self.stream_dither,
                        max(0.0, cur_pos + float(delta_s)),
                    )
                    self._send_ctrl_frame(MSG_PLAY_ACK, struct.pack("<BBH", 0, ATYPE_ADPCM4_15734, 0))
                except Exception as exc:
                    print(f"[{self.label}] SEEK failed: {exc}")
                    self._send_error(0x05, str(exc).upper())
            else:
                self._send_error(0x05, "NO ACTIVE STREAM")
        elif msg_type == MSG_STOP:
            self.stop_stream()
        else:
            self._send_error(0xFE, "BAD OPCODE")

    def on_stream0_data(self, payload: bytes) -> None:
        self.last_activity = time.monotonic()
        if len(payload) == 2 and payload[0] == UMX_CTRL_CREDIT:
            self.emit_stream_chunks(payload[1])
            return
        if len(payload) == 2 and payload[0] == 0x21:
            self._send_ctrl_next_chunk()
            return
        if len(payload) == 2 and payload[0] == UMX_CTRL_RATE:
            self.set_live_kbps(payload[1])
            return

        self.ctrl_rx += payload
        while len(self.ctrl_rx) >= TLS_HDR_SIZE:
            mtype, mlen = struct.unpack_from(TLS_HDR_FMT, self.ctrl_rx, 0)
            if len(self.ctrl_rx) < TLS_HDR_SIZE + mlen:
                break
            body = bytes(self.ctrl_rx[TLS_HDR_SIZE : TLS_HDR_SIZE + mlen])
            del self.ctrl_rx[: TLS_HDR_SIZE + mlen]
            self._handle_ctrl_message(mtype, body)

    def close(self) -> None:
        self.running = False
        self.stop_stream()


class UmxTubeServer:
    """Credit-paced UMX1 UDP server serving UzenetTube control & A/V streams."""

    def __init__(
        self,
        host: str,
        port: int,
        session_id: int,
        key: bytes,
        demo_catalog: DemoCatalog,
        max_chunk: int = 248,
        allow_local_paths: bool = False,
        remote_state: RemoteState | None = None,
    ) -> None:
        self.host = host
        self.port = port
        self.peer = UmxPeer(session_id=session_id, key=key, is_server=True)
        self.remote_state = remote_state
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind((host, port))
        self.sock.settimeout(0.02)
        self.client_addr: tuple[str, int] | None = None
        self.running = True
        self.session = TubeSession(
            send_cb=self._send_umx_cb,
            demo_catalog=demo_catalog,
            max_chunk=max_chunk,
            allow_local_paths=allow_local_paths,
            remote_state=remote_state,
            label="UMX",
        )

    def _send_umx(self, pkt_type: int, stream_id: int, flags: int, ext: int, payload: bytes = b"") -> None:
        if not self.client_addr:
            return
        wire = self.peer.seal(pkt_type, stream_id, flags, ext, payload)
        self.sock.sendto(wire, self.client_addr)

    def _send_umx_cb(self, pkt_type: int, stream_id: int, flags: int, payload: bytes) -> None:
        self._send_umx(pkt_type, stream_id, flags, 0, payload)

    def serve_forever(self) -> None:
        print(
            f"[UMX] UzenetTube UMX1 UDP server listening on {self.host}:{self.port} "
            f"(sid={self.peer.session_id:08x}, max_chunk={self.session.max_chunk} B)"
        )
        while self.running:
            self.session.flush_pending_credits()
            if self.remote_state:
                act = self.remote_state.pop_action()
                if act:
                    try:
                        if act["action"] == "play":
                            self.session.start_stream(
                                act["source"], int(act["target_kbps"]), 0.65, float(act.get("start_sec", 0))
                            )
                        elif act["action"] == "seek" and self.session.stream_source:
                            self.session.start_stream(
                                self.session.stream_source,
                                self.session.stream_kbps,
                                self.session.stream_dither,
                                max(0.0, self.session.stream_pos + float(act["delta_sec"])),
                            )
                        elif act["action"] == "stop":
                            self.session.stop_stream()
                    except Exception as exc:
                        print(f"[WEB] Action failed: {exc}")

            try:
                wire, addr = self.sock.recvfrom(512)
            except socket.timeout:
                continue
            except OSError:
                break

            pkt = self.peer.open_wire(wire)
            if pkt is None:
                continue
            self.client_addr = addr

            if pkt.pkt_type == UMX_HELLO:
                self.peer.connected = True
                if self.remote_state:
                    with self.remote_state.lock:
                        self.remote_state.connected_clients = 1
                self._send_umx(UMX_HELLO_OK, 0, UMX_FLAG_UNRELIABLE, 0)
                print(f"[UMX] HELLO from {addr} -> HELLO_OK")
            elif pkt.pkt_type == UMX_PING:
                self._send_umx(UMX_PONG, 0, UMX_FLAG_UNRELIABLE, 0, pkt.payload)
            elif pkt.pkt_type == UMX_OPEN:
                self._send_umx(UMX_OPEN_OK, pkt.stream_id, UMX_FLAG_UNRELIABLE, UMX_INIT_CREDITS)
                print(f"[UMX] OPEN stream={pkt.stream_id} from {addr} -> OPEN_OK")
            elif pkt.pkt_type == UMX_CLOSE:
                self._send_umx(UMX_ACK, pkt.stream_id, UMX_FLAG_UNRELIABLE, 0)
                if pkt.stream_id == 1:
                    self.session.stop_stream()
            elif pkt.pkt_type == UMX_DATA:
                if pkt.stream_id == 0:
                    self.session.on_stream0_data(pkt.payload)
                elif pkt.stream_id == 1 and len(pkt.payload) >= 1:
                    self.session.emit_stream_chunks(pkt.payload[0])

    def close(self) -> None:
        self.running = False
        self.session.close()
        try:
            self.sock.close()
        except OSError:
            pass


def start_ws_bridge_thread(
    ws_host: str,
    ws_port: int,
    demo_catalog: DemoCatalog,
    max_chunk: int = 248,
    allow_local_paths: bool = False,
) -> threading.Thread:
    """Start multi-session WebSocket UMX-IO bridge for uzenet.us `/try/` web emulator."""
    import websockets

    def runner() -> None:
        loop = asyncio.new_event_loop()
        asyncio.set_event_loop(loop)

        async def handle_client(ws, *_extra) -> None:
            peer = getattr(ws, "remote_address", ("?", 0))
            out_q: asyncio.Queue[bytes] = asyncio.Queue(maxsize=64)
            closed = False

            def send_cb(pkt_type: int, stream_id: int, flags: int, payload: bytes) -> None:
                if closed:
                    return
                frame = bytes([stream_id & 0xFF, pkt_type & 0xFF, flags & 0xFF]) + payload

                def _enqueue() -> None:
                    if not closed:
                        try:
                            out_q.put_nowait(frame)
                        except asyncio.QueueFull:
                            pass

                loop.call_soon_threadsafe(_enqueue)

            session = TubeSession(
                send_cb=send_cb,
                demo_catalog=demo_catalog,
                max_chunk=max_chunk,
                max_credit_batch=16,
                allow_local_paths=allow_local_paths,
                label=f"WS:{peer[0]}",
            )
            print(f"[WS] Client connected: {peer}")

            async def sender_task() -> None:
                while True:
                    frame = await out_q.get()
                    await ws.send(frame)

            async def idle_watchdog() -> None:
                while not closed:
                    await asyncio.sleep(15.0)
                    if time.monotonic() - session.last_activity > 180.0:
                        print(f"[WS] Idle timeout for {peer}")
                        await ws.close(1000, "Idle timeout")
                        break

            stask = asyncio.create_task(sender_task())
            wtask = asyncio.create_task(idle_watchdog())
            try:
                async for msg in ws:
                    if not isinstance(msg, (bytes, bytearray)) or len(msg) < 2:
                        continue
                    op = msg[0]
                    stream_id = msg[1]
                    if op == 4 and len(msg) >= 3:  # UCP_UMX_OP_SEND: [4, stream, flags, data...]
                        data = bytes(msg[3:])
                        if stream_id == 0:
                            # Run blocking search/thumb/play resolution in executor so WS stays live!
                            if len(data) == 2 and data[0] in (UMX_CTRL_CREDIT, 0x21, UMX_CTRL_RATE):
                                session.on_stream0_data(data)
                            else:
                                await loop.run_in_executor(None, session.on_stream0_data, data)
                        elif stream_id == 1 and len(data) >= 1:
                            session.emit_stream_chunks(data[0])
                    elif op == 2 and stream_id == 1:  # UCP_UMX_OP_CLOSE
                        session.stop_stream()
                    elif op == 3:  # UCP_UMX_OP_RESET
                        session.stop_stream()
            except Exception:
                pass
            finally:
                closed = True
                stask.cancel()
                wtask.cancel()
                session.close()
                print(f"[WS] Client disconnected: {peer}")

        async def serve() -> None:
            async with websockets.serve(handle_client, ws_host, ws_port, max_size=4096, ping_interval=20):
                print(f"[WS] UzenetTube WebSocket UMX-IO bridge listening on ws://{ws_host}:{ws_port}/")
                await asyncio.Future()

        loop.run_until_complete(serve())

    t = threading.Thread(target=runner, daemon=True)
    t.start()
    return t


def main() -> None:
    global _MAX_ACTIVE_STREAMS
    parser = argparse.ArgumentParser(description="UzenetTube native UMX1 UDP + WebSocket server.")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8444)
    parser.add_argument("--ws-host", default="127.0.0.1", help="WebSocket UMX-IO bridge bind host")
    parser.add_argument("--ws-port", type=int, default=0, help="WebSocket UMX-IO bridge port (0=disable)")
    parser.add_argument("--web-port", type=int, default=8080, help="Companion Web Remote HTTP port (0=disable)")
    parser.add_argument("--demo-dir", default="out", help="Directory containing demo_source.mp4 and local demos")
    parser.add_argument("--cookies", default="", help="Optional path to yt-dlp Netscape cookies.txt")
    parser.add_argument("--max-sessions", type=int, default=4, help="Max concurrent ffmpeg streaming sessions")
    parser.add_argument("--allow-local-paths", action="store_true", help="Allow arbitrary local file paths (dev only)")
    parser.add_argument("--sid", default="555a5442", help="8-hex-char UMX1 session ID (default: 555a5442 = 'UZTB')")
    parser.add_argument(
        "--key",
        default="00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff",
        help="64-hex-char 32-byte UMX1 HMAC-SHA256 key",
    )
    parser.add_argument(
        "--max-chunk",
        type=int,
        default=248,
        help="Max UMX_DATA payload bytes (248 for 0xA6 short frames; 32 for unpatched cuzebox-ex ur_mac)",
    )
    args = parser.parse_args()

    _MAX_ACTIVE_STREAMS = max(1, args.max_sessions)
    if args.cookies:
        os.environ["UZENETTUBE_COOKIES"] = args.cookies

    demo_catalog = DemoCatalog(Path(args.demo_dir))
    sid = int(args.sid, 16)
    key = bytes.fromhex(args.key)
    remote = RemoteState()
    if args.web_port > 0:
        try:
            start_web_remote(remote, host=args.host, port=args.web_port)
            print(f"[WEB] Companion remote ready: http://{args.host}:{args.web_port}/")
        except OSError as exc:
            print(f"[WEB] Skipping web remote on :{args.web_port} ({exc}); UMX1 UDP still active.")

    if args.ws_port > 0:
        start_ws_bridge_thread(
            ws_host=args.ws_host,
            ws_port=args.ws_port,
            demo_catalog=demo_catalog,
            max_chunk=args.max_chunk,
            allow_local_paths=args.allow_local_paths,
        )

    srv = UmxTubeServer(
        args.host,
        args.port,
        sid,
        key,
        demo_catalog=demo_catalog,
        max_chunk=args.max_chunk,
        allow_local_paths=args.allow_local_paths,
        remote_state=remote,
    )
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        srv.close()


if __name__ == "__main__":
    main()
