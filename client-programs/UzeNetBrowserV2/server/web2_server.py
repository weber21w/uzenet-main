#!/usr/bin/env python3
"""UzeNetBrowser v2 Server — UMX1 UDP + WebSocket Visual/Reader Chromium & Video Bridge.

Reuses the exact HMAC-SHA256 UMX1 protocol and 0xA6 short coprocessor bridge of
UzenetTube (UDP :8452 + WebSocket :8453 at /web2/ws).

Streams:
  - Stream 0 (UMX_SVC_RPC):   Binary browser control (NAV/CLICK/SCROLL/ACTION/TYPE/VIDEO)
                              + lockstep Stream-0 pull ([0x21, 1]) + Stream-1 credit pull ([0x20, N])
  - Stream 1 (UMX_SVC_AUDIO): Live 30fps UzenetTube .uzv AvTick stream when playing embedded YouTube/video!
"""
from __future__ import annotations

import argparse
import base64
import hashlib
import html
import io
import ipaddress
import json
import os
import re
import select
import socket
import struct
import subprocess
import sys
import threading
import time
import urllib.parse
import urllib.request
from pathlib import Path
from typing import Any, Callable

from PIL import Image, ImageDraw

from web2_encoder import (
    M0_VP_BYTES,
    M1_VP_BYTES,
    build_reader_layout,
    diff_viewport_delta,
    encode_reader_mode1,
    encode_visual_mode0,
)

# Reuse UzenetTube's UMX1 + video streaming pipeline if available on the host
_p_parents = Path(__file__).resolve().parents
_cands = ["/opt/uzenet/uzenet-tube"]
if len(_p_parents) > 4:
    _cands.append(str(_p_parents[4] / "uzenet-main-vmcc/client-programs/UzenetTube"))
for _cand in _cands:
    if os.path.isdir(_cand) and _cand not in sys.path:
        sys.path.insert(0, _cand)

from uzenettube.umx1 import (  # type: ignore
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

try:
    from uzenettube.pipeline import generate_demo_video, resolve_youtube_url, stream_encode_media  # type: ignore
    HAS_TUBE_PIPELINE = True
except Exception:
    HAS_TUBE_PIPELINE = False

# Browser v2 Binary Control Opcodes (Stream 0)
BMSG_PING        = 0x01
BMSG_NAV         = 0x10
BMSG_CLICK       = 0x11
BMSG_SCROLL      = 0x12
BMSG_ACTION      = 0x13
BMSG_TYPE_TEXT   = 0x14
BMSG_VIDEO_CMD   = 0x15

BMSG_PONG        = 0x81
BMSG_PAGE_INFO   = 0x90
BMSG_FRAME_SLICE = 0x91
BMSG_VIDEO_START = 0x92
BMSG_FORM_PROMPT = 0x93
BMSG_ERR         = 0xFF

UMX_CTRL_S0_PULL = 0x21
UMX_CTRL_RATE    = 0x22

HDR_FMT = "<BH"
HDR_SIZE = 3

# Actions (BMSG_ACTION)
ACT_BACK      = 0
ACT_FORWARD   = 1
ACT_RELOAD    = 2
ACT_TOGGLE_VR = 3
ACT_NEXT_LINK = 4
ACT_PREV_LINK = 5
ACT_OPEN_LINK = 6
ACT_HOME      = 7

WS_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
WEB2_SID = 0x55574542  # "UWEB"
WEB2_KEY = bytes.fromhex("557a654e657454756265554d58315f323032365f4b65795f3031323334353637")

SCRIPT_DIR = Path(__file__).resolve().parent


def normalize_url(raw: str) -> str:
    s = raw.strip()
    if not s:
        return "https://uzenet.us/"
    if s.lower().startswith("youtube:"):
        return s
    if re.match(r"^https?://", s, re.I):
        return s
    if " " not in s and ("." in s or s.startswith("localhost")):
        scheme = "http://" if s.startswith(("127.0.0.1", "localhost")) else "https://"
        return scheme + s
    return "https://lite.duckduckgo.com/lite/?q=" + urllib.parse.quote_plus(s)


def check_url_safe(url: str, allow_local: bool) -> None:
    if url.lower().startswith("youtube:"):
        return
    parsed = urllib.parse.urlparse(url)
    if parsed.scheme.lower() not in ("http", "https"):
        raise ValueError("ONLY HTTP/HTTPS ALLOWED")
    host = (parsed.hostname or "").lower()
    if not host:
        raise ValueError("MISSING HOST")
    if allow_local:
        return
    if host in ("localhost",) or host.endswith((".localhost", ".local")):
        raise ValueError("BLOCKED HOST")
    infos = socket.getaddrinfo(host, parsed.port or (443 if parsed.scheme == "https" else 80), type=socket.SOCK_STREAM)
    for _fam, _st, _pr, _cn, sa in infos:
        ip = ipaddress.ip_address(sa[0])
        if ip.is_private or ip.is_loopback or ip.is_link_local or ip.is_multicast or ip.is_reserved or ip.is_unspecified:
            raise ValueError("BLOCKED PRIVATE IP")


class StaticFallbackBackend:
    """Zero-Chromium fallback backend (also renders crisp visual PNGs via Pillow for local testing)."""

    def __init__(self, allow_local: bool = False) -> None:
        self.allow_local = allow_local
        self.history: list[str] = []
        self.hist_idx = -1
        self.cur_url = ""
        self.cur_title = "UzeNetBrowser v2"
        self.cur_blocks: list[dict[str, Any]] = []
        self.scroll_y = 0

    def _render_png(self) -> bytes:
        img = Image.new("RGB", (384, 256), (18, 26, 46))
        draw = ImageDraw.Draw(img)
        draw.rectangle([0, 0, 383, 28], fill=(32, 74, 150))
        draw.text((8, 8), self.cur_title[:46], fill=(255, 255, 255))
        y = 36 - self.scroll_y
        for blk in self.cur_blocks:
            if y > 256:
                break
            kind = blk.get("kind", "text")
            txt = str(blk.get("text", ""))[:58]
            col = (255, 230, 80) if kind == "heading" else (80, 235, 255) if kind == "link" else (235, 235, 240)
            if y >= 24:
                draw.text((8, y), txt, fill=col)
            y += 16
        buf = io.BytesIO()
        img.save(buf, format="PNG")
        return buf.getvalue()

    def _parse_html(self, url: str, body: str) -> dict[str, Any]:
        m_title = re.search(r"<title[^>]*>(.*?)</title>", body, re.I | re.S)
        title = html.unescape(re.sub(r"\s+", " ", m_title.group(1))).strip() if m_title else url
        cleaned = re.sub(r"<(script|style|noscript)[^>]*>.*?</\1>", " ", body, flags=re.I | re.S)
        blocks: list[dict[str, Any]] = []
        idx = 0
        for m in re.finditer(r"<(h[1-6]|a|p|li|input)([^>]*)>(.*?)</\1>|<input([^>]*)>", cleaned, re.I | re.S):
            if m.group(1):
                tag = m.group(1).lower()
                attrs = m.group(2) or ""
                inner = html.unescape(re.sub(r"<[^>]+>", " ", m.group(3) or ""))
                inner = re.sub(r"\s+", " ", inner).strip()
                if not inner:
                    continue
                if tag.startswith("h"):
                    blocks.append({"kind": "heading", "text": inner[:140]})
                elif tag == "a":
                    hm = re.search(r'href=["\']([^"\']+)["\']', attrs, re.I)
                    href = urllib.parse.urljoin(url, html.unescape(hm.group(1))) if hm else ""
                    if href:
                        blocks.append({"kind": "link", "id": f"st-{idx}", "url": href, "text": inner[:100]})
                        idx += 1
                else:
                    blocks.append({"kind": "text", "text": inner[:400]})
            else:
                attrs = m.group(4) or ""
                if re.search(r'type=["\']hidden["\']', attrs, re.I):
                    continue
                pm = re.search(r'(?:placeholder|name)=["\']([^"\']+)["\']', attrs, re.I)
                blocks.append({"kind": "input", "id": f"st-{idx}", "text": pm.group(1) if pm else "input", "value": ""})
                idx += 1
        self.cur_url = url
        self.cur_title = title[:80]
        self.cur_blocks = blocks
        self.scroll_y = 0
        return self._state()

    def _state(self, include_png: bool = True) -> dict[str, Any]:
        return {
            "url": self.cur_url,
            "title": self.cur_title,
            "scrollPct": min(100, self.scroll_y // 4),
            "inputFocused": False,
            "inputValue": "",
            "youtubeUrl": "",
            "blocks": self.cur_blocks,
            "png_b64": base64.b64encode(self._render_png()).decode("ascii") if include_png else "",
        }

    def command(self, cmd: dict[str, Any]) -> dict[str, Any]:
        op = cmd.get("op")
        if op == "load":
            url = str(cmd["url"])
            check_url_safe(url, self.allow_local)
            req = urllib.request.Request(url, headers={"User-Agent": "UzeNetBrowserV2/1.0"})
            with urllib.request.urlopen(req, timeout=8) as r:
                raw = r.read(262144).decode("utf-8", "replace")
                final_url = r.geturl()
            self.history = self.history[: self.hist_idx + 1] + [final_url]
            self.hist_idx = len(self.history) - 1
            return self._parse_html(final_url, raw)
        if op == "scroll":
            self.scroll_y = max(0, self.scroll_y + int(cmd.get("dy", 0)))
            return self._state()
        if op == "back" and self.hist_idx > 0:
            self.hist_idx -= 1
            return self.command({"op": "load", "url": self.history[self.hist_idx]})
        if op == "forward" and self.hist_idx + 1 < len(self.history):
            self.hist_idx += 1
            return self.command({"op": "load", "url": self.history[self.hist_idx]})
        if op == "activate_link":
            lid = cmd.get("id", "")
            for b in self.cur_blocks:
                if b.get("id") == lid and b.get("url"):
                    return self.command({"op": "load", "url": b["url"]})
            return self._state()
        return self._state()

    def close(self) -> None:
        pass


class ChromiumBackend:
    """Manages persistent Node/Playwright web2_chromium.cjs subprocess."""

    def __init__(self, allow_local: bool = False) -> None:
        self.allow_local = allow_local
        self.lock = threading.Lock()
        self.proc = subprocess.Popen(
            ["node", str(SCRIPT_DIR / "web2_chromium.cjs")],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            text=True,
            bufsize=1,
        )
        res = self.command({"op": "init", "width": 384, "height": 256, "allowLocal": allow_local})
        if res.get("error"):
            self.close()
            raise RuntimeError(res["error"])

    def command(self, cmd: dict[str, Any]) -> dict[str, Any]:
        with self.lock:
            if self.proc.poll() is not None or not self.proc.stdin or not self.proc.stdout:
                raise RuntimeError("CHROMIUM WORKER STOPPED")
            self.proc.stdin.write(json.dumps(cmd) + "\n")
            self.proc.stdin.flush()
            line = self.proc.stdout.readline()
            if not line:
                raise RuntimeError("CHROMIUM WORKER EOF")
            res = json.loads(line)
            if res.get("error"):
                raise RuntimeError(res["error"])
            return res

    def close(self) -> None:
        try:
            if self.proc.poll() is None and self.proc.stdin:
                self.proc.stdin.write(json.dumps({"op": "close"}) + "\n")
                self.proc.stdin.flush()
                self.proc.wait(timeout=2)
        except Exception:
            try:
                self.proc.kill()
            except Exception:
                pass


class BrowserV2Session:
    """Transport-agnostic UzeNetBrowser v2 session (UDP UMX1 or Browser WebSocket)."""

    def __init__(
        self,
        send_cb: Callable[[int, int, int, bytes], None],
        allow_local: bool = False,
        demo_dir: Path | None = None,
        cookies_path: Path | None = None,
        use_chromium: bool = True,
        label: str = "WEB2",
        s0_chunk_max: int = 32,
        s1_chunk_max: int = 248,
        s0_burst: bool = False,
    ) -> None:
        self.send_cb = send_cb
        self.allow_local = allow_local
        self.demo_dir = demo_dir
        self.cookies_path = cookies_path
        self.use_chromium = use_chromium
        self.label = label
        self.s0_chunk_max = max(16, min(240, s0_chunk_max))
        self.s1_chunk_max = max(24, min(248, s1_chunk_max))
        self.s0_burst = s0_burst

        self.backend: ChromiumBackend | StaticFallbackBackend | None = None
        self.s0_rx = bytearray()
        self.s0_tx_chunks: list[bytes] = []
        self.s0_lock = threading.Lock()
        self.work_lock = threading.Lock()

        self.view_mode = 0  # 0=Visual (Mode 0 192x128), 1=Reader (Mode 1 224x128)
        self.last_fb_mode = -1
        self.last_vp_bytes: bytes | None = None
        self.last_state: dict[str, Any] = {}
        self.reader_lines: list[tuple[str, int, int, str | None]] = []
        self.reader_links: list[dict[str, Any]] = []
        self.reader_scroll = 0
        self.sel_link_idx = 0

        # Embedded UzenetTube Stream-1 video state
        self.video_active = False
        self.video_stop = threading.Event()
        self.video_thread: threading.Thread | None = None
        self.s1_chunks: list[bytes] = []
        self.s1_lock = threading.Lock()
        self.s1_credits = 0
        self.s1_target_kbps = 24
        self.cur_video_src = ""
        self.cur_video_pos = 0

    def _ensure_backend(self) -> ChromiumBackend | StaticFallbackBackend:
        if self.backend is not None:
            return self.backend
        if self.use_chromium:
            try:
                self.backend = ChromiumBackend(allow_local=self.allow_local)
                print(f"[{self.label}] Playwright Chromium ready", flush=True)
                return self.backend
            except Exception as exc:
                print(f"[{self.label}] Chromium unavailable ({exc}), using static fallback", flush=True)
        self.backend = StaticFallbackBackend(allow_local=self.allow_local)
        return self.backend

    def _queue_s0_frame(self, msg_type: int, payload: bytes) -> None:
        self._queue_s0_batch([(msg_type, payload)])

    def _queue_s0_batch(self, frames: list[tuple[int, bytes]]) -> None:
        blob = b"".join(struct.pack(HDR_FMT, mt, len(pl)) + pl for mt, pl in frames)
        csz = self.s0_chunk_max
        pieces = [blob[i : i + csz] for i in range(0, len(blob), csz)] or [blob]
        if self.s0_burst:
            # Reliable WebSocket transport: burst all chunks in one flight (JS unmuxRxQueue handles backpressure!)
            for p in pieces:
                self.send_cb(0, UMX_DATA, UMX_FLAG_UNRELIABLE, p)
            return
        with self.s0_lock:
            was_empty = len(self.s0_tx_chunks) == 0
            self.s0_tx_chunks.extend(pieces)
            first = self.s0_tx_chunks.pop(0) if was_empty else None
        if first is not None:
            self.send_cb(0, UMX_DATA, UMX_FLAG_UNRELIABLE, first)

    def _pump_s0_pull(self) -> None:
        nxt = None
        rem = 0
        with self.s0_lock:
            if self.s0_tx_chunks:
                nxt = self.s0_tx_chunks.pop(0)
                rem = len(self.s0_tx_chunks)
        if nxt is not None:
            if rem == 0 or rem % 25 == 0:
                print(f"[{self.label}] S0_PULL sent {len(nxt)}B rem={rem}", flush=True)
            self.send_cb(0, UMX_DATA, UMX_FLAG_UNRELIABLE, nxt)

    def _send_err(self, msg: str) -> None:
        print(f"[{self.label}] ERR: {msg}", flush=True)
        raw = msg[:60].encode("ascii", "replace")
        self._queue_s0_frame(BMSG_ERR, bytes([1]) + raw)

    def _build_page_info_frames(self, state: dict[str, Any], status_msg: str = "") -> list[tuple[int, bytes]]:
        title = str(state.get("title", "Page"))[:40].encode("ascii", "replace")
        url = str(state.get("url", ""))[:64].encode("ascii", "replace")
        status = (status_msg or ("READER" if self.view_mode == 1 else "VISUAL"))[:44].encode("ascii", "replace")
        flags = 0
        if state.get("inputFocused"):
            flags |= 0x01
        if self.video_active:
            flags |= 0x08
        scroll_pct = max(0, min(100, int(state.get("scrollPct", 0))))
        link_cnt = min(255, len(self.reader_links))
        link_idx = min(link_cnt, self.sel_link_idx)
        fb_mode = 1 if self.view_mode == 1 else 0
        body = (
            bytes([self.view_mode, fb_mode, flags, scroll_pct, link_idx, link_cnt, len(title)])
            + title
            + bytes([len(url)])
            + url
            + bytes([len(status)])
            + status
        )
        out: list[tuple[int, bytes]] = [(BMSG_PAGE_INFO, body)]
        if state.get("inputFocused"):
            val = str(state.get("inputValue", ""))[:60].encode("ascii", "replace")
            out.append((BMSG_FORM_PROMPT, val))
        return out

    def _build_viewport_frames(self, vp_bytes: bytes, fb_mode: int, force_keyframe: bool = False) -> list[tuple[int, bytes]]:
        prev = None if (force_keyframe or fb_mode != self.last_fb_mode) else self.last_vp_bytes
        is_delta, blob = diff_viewport_delta(prev, vp_bytes, fb_mode)
        self.last_fb_mode = fb_mode
        self.last_vp_bytes = vp_bytes

        data = blob[2:] if is_delta else blob
        slice_cap = 1008 if is_delta else 1024
        total = len(data)
        if total == 0:
            return [(BMSG_FRAME_SLICE, struct.pack("<BBH", fb_mode, (1 if is_delta else 0) | 2, 0))]
        out: list[tuple[int, bytes]] = []
        for off in range(0, total, slice_cap):
            chunk = data[off : off + slice_cap]
            fl = (1 if is_delta else 0) | (2 if (off + len(chunk) >= total) else 0)
            out.append((BMSG_FRAME_SLICE, struct.pack("<BBH", fb_mode, fl, off) + chunk))
        return out

    def _render_and_send(self, state: dict[str, Any], force_kf: bool = False, status_msg: str = "") -> None:
        self.last_state = state
        yt = state.get("youtubeUrl", "")
        if yt:
            self._start_video(yt)
            return

        self.reader_lines, self.reader_links = build_reader_layout(state.get("blocks", []), width_chars=56)
        if self.sel_link_idx >= len(self.reader_links):
            self.sel_link_idx = 0

        if self.view_mode == 1:
            sel_id = self.reader_links[self.sel_link_idx]["id"] if self.reader_links else None
            vp = encode_reader_mode1(self.reader_lines, self.reader_scroll, sel_id)
            fb_mode = 1
        else:
            png_b64 = state.get("png_b64", "")
            if png_b64:
                vp = encode_visual_mode0(base64.b64decode(png_b64))
                fb_mode = 0
            else:
                vp = encode_reader_mode1(self.reader_lines, self.reader_scroll, None)
                fb_mode = 1

        frames = self._build_page_info_frames(state, status_msg=status_msg)
        frames.extend(self._build_viewport_frames(vp, fb_mode, force_keyframe=force_kf))
        print(f"[{self.label}] RENDER mode={fb_mode} vp={len(vp)}B frames={len(frames)} title={state.get('title')!r}", flush=True)
        self._queue_s0_batch(frames)

    def _stop_video(self) -> None:
        self.video_stop.set()
        if self.video_thread and self.video_thread.is_alive():
            self.video_thread.join(timeout=1.5)
        self.video_thread = None
        self.video_active = False
        with self.s1_lock:
            self.s1_chunks.clear()
            self.s1_credits = 0

    def _pump_s1(self) -> None:
        to_send: list[bytes] = []
        with self.s1_lock:
            while self.s1_credits > 0 and self.s1_chunks:
                to_send.append(self.s1_chunks.pop(0))
                self.s1_credits -= 1
        for ch in to_send:
            self.send_cb(1, UMX_DATA, UMX_FLAG_UNRELIABLE, ch)

    def _start_video(self, target: str, start_sec: int = 0) -> None:
        self._stop_video()
        if not HAS_TUBE_PIPELINE:
            self._send_err("VIDEO PIPELINE UNAVAILABLE")
            return

        src = target.strip()
        if src.lower().startswith("youtube:"):
            src = src[8:].strip()
        if src == "demo_source":
            if self.demo_dir and (self.demo_dir / "demo_source.mp4").is_file():
                src = str(self.demo_dir / "demo_source.mp4")
            else:
                tmp_demo = Path("/tmp/uzenet_web2_demo.mp4")
                if not tmp_demo.is_file():
                    generate_demo_video(str(tmp_demo), duration_sec=30.0)
                src = str(tmp_demo)

        self.cur_video_src = target
        self.cur_video_pos = max(0, start_sec)
        self.video_stop.clear()
        self.video_active = True
        self._queue_s0_frame(BMSG_VIDEO_START, struct.pack("<BH", 0, 120))

        def _worker() -> None:
            gen = None
            try:
                media_url = src
                if src.startswith(("http://", "https://")):
                    if self.cookies_path and self.cookies_path.is_file():
                        os.environ["UZENETTUBE_COOKIES"] = str(self.cookies_path)
                    resolved = resolve_youtube_url(src)
                    media_url = resolved[0][0] if isinstance(resolved, tuple) and resolved[0] else str(resolved)
                gen = stream_encode_media(
                    media_url,
                    target_kbps=float(self.s1_target_kbps),
                    dither_strength=0.65,
                    start_sec=float(start_sec),
                )
                for item in gen:
                    if self.video_stop.is_set():
                        break
                    tick_bytes = item.tick.pack() if hasattr(item, "tick") else bytes(item)
                    s1c = self.s1_chunk_max
                    for off in range(0, len(tick_bytes), s1c):
                        while len(self.s1_chunks) > 400 and not self.video_stop.is_set():
                            time.sleep(0.01)
                        if self.video_stop.is_set():
                            break
                        with self.s1_lock:
                            self.s1_chunks.append(tick_bytes[off : off + s1c])
                        self._pump_s1()
            except Exception as exc:
                self._send_err(f"VIDEO: {exc}")
                self.video_active = False
            finally:
                if gen is not None:
                    try:
                        gen.close()
                    except Exception:
                        pass

        self.video_thread = threading.Thread(target=_worker, daemon=True)
        self.video_thread.start()

    def _handle_ctrl(self, msg_type: int, pl: bytes) -> None:
        print(f"[{self.label}] CTRL op=0x{msg_type:02X} len={len(pl)}", flush=True)
        if msg_type == BMSG_PING:
            self._queue_s0_frame(BMSG_PONG, bytes([1, 0x03 if HAS_TUBE_PIPELINE else 0x01]))
            return

        def _run() -> None:
            with self.work_lock:
                try:
                    if msg_type == BMSG_NAV and len(pl) >= 2:
                        self._stop_video()
                        self.view_mode = 1 if pl[0] == 1 else 0
                        self.reader_scroll = 0
                        self.sel_link_idx = 0
                        raw_url = pl[1:].decode("utf-8", "replace").strip()
                        url = normalize_url(raw_url)
                        if url.lower().startswith("youtube:"):
                            self._start_video(url)
                            return
                        check_url_safe(url, self.allow_local)
                        b = self._ensure_backend()
                        st = b.command({"op": "load", "url": url, "visual": (self.view_mode == 0)})
                        self._render_and_send(st, force_kf=True)
                    elif msg_type == BMSG_CLICK and len(pl) >= 3:
                        vx, vy, btn = pl[0], pl[1], pl[2]
                        if self.view_mode == 1:
                            # Reader click -> map row to link
                            tr = self.reader_scroll + (vy // 8)
                            if 0 <= tr < len(self.reader_lines):
                                lid = self.reader_lines[tr][3]
                                if lid:
                                    b = self._ensure_backend()
                                    st = b.command({"op": "activate_link", "id": lid, "visual": False})
                                    self.reader_scroll = 0
                                    self.sel_link_idx = 0
                                    self._render_and_send(st, force_kf=False)
                        else:
                            b = self._ensure_backend()
                            st = b.command({
                                "op": "click",
                                "x": vx * 2,
                                "y": vy * 2,
                                "button": "right" if btn == 1 else "left",
                                "visual": True,
                            })
                            self._render_and_send(st, force_kf=False)
                    elif msg_type == BMSG_SCROLL and len(pl) >= 2:
                        (dy,) = struct.unpack("<h", pl[:2])
                        if self.view_mode == 1:
                            step = 4 if dy > 0 else -4
                            max_s = max(0, len(self.reader_lines) - 16)
                            self.reader_scroll = max(0, min(max_s, self.reader_scroll + step))
                            self._render_and_send(self.last_state, force_kf=False)
                        else:
                            b = self._ensure_backend()
                            st = b.command({"op": "scroll", "dy": dy, "visual": True})
                            self._render_and_send(st, force_kf=False)
                    elif msg_type == BMSG_ACTION and len(pl) >= 1:
                        act = pl[0]
                        if act == ACT_TOGGLE_VR:
                            self.view_mode = 0 if self.view_mode == 1 else 1
                            b = self._ensure_backend()
                            st = b.command({"op": "screenshot"}) if self.view_mode == 0 else self.last_state
                            self._render_and_send(st, force_kf=True)
                        elif act == ACT_BACK:
                            self._stop_video()
                            b = self._ensure_backend()
                            st = b.command({"op": "back", "visual": (self.view_mode == 0)})
                            self.reader_scroll = 0
                            self._render_and_send(st, force_kf=True)
                        elif act == ACT_FORWARD:
                            self._stop_video()
                            b = self._ensure_backend()
                            st = b.command({"op": "forward", "visual": (self.view_mode == 0)})
                            self.reader_scroll = 0
                            self._render_and_send(st, force_kf=True)
                        elif act == ACT_RELOAD:
                            self._stop_video()
                            b = self._ensure_backend()
                            st = b.command({"op": "reload", "visual": (self.view_mode == 0)})
                            self._render_and_send(st, force_kf=True)
                        elif act in (ACT_NEXT_LINK, ACT_PREV_LINK) and self.reader_links:
                            if act == ACT_NEXT_LINK:
                                self.sel_link_idx = (self.sel_link_idx + 1) % len(self.reader_links)
                            else:
                                self.sel_link_idx = (self.sel_link_idx - 1) % len(self.reader_links)
                            ln = self.reader_links[self.sel_link_idx]["line"]
                            if ln < self.reader_scroll or ln >= self.reader_scroll + 16:
                                self.reader_scroll = max(0, ln - 3)
                            self._render_and_send(self.last_state, force_kf=False)
                        elif act == ACT_OPEN_LINK and self.reader_links:
                            lk = self.reader_links[self.sel_link_idx]
                            b = self._ensure_backend()
                            st = b.command({"op": "activate_link", "id": lk["id"], "visual": (self.view_mode == 0)})
                            self.reader_scroll = 0
                            self.sel_link_idx = 0
                            self._render_and_send(st, force_kf=True)
                    elif msg_type == BMSG_TYPE_TEXT and len(pl) >= 1:
                        submit = bool(pl[0])
                        text = pl[1:].decode("utf-8", "replace")
                        b = self._ensure_backend()
                        st = b.command({"op": "type", "text": text, "submit": submit, "visual": (self.view_mode == 0)})
                        self._render_and_send(st, force_kf=False)
                    elif msg_type == BMSG_VIDEO_CMD and len(pl) >= 3:
                        sub, arg = struct.unpack("<Bh", pl[:3])
                        if sub == 0:
                            self._stop_video()
                            if self.last_state:
                                self._render_and_send(self.last_state, force_kf=True)
                        elif sub == 1 and self.cur_video_src:
                            self._start_video(self.cur_video_src, start_sec=max(0, self.cur_video_pos + arg))
                except Exception as exc:
                    self._send_err(str(exc))

        threading.Thread(target=_run, daemon=True).start()

    def on_s0_data(self, pl: bytes) -> None:
        if not pl:
            return
        if len(pl) == 2 and pl[0] == UMX_CTRL_CREDIT:
            with self.s1_lock:
                self.s1_credits = min(32, self.s1_credits + pl[1])
            self._pump_s1()
            return
        if len(pl) == 2 and pl[0] == UMX_CTRL_S0_PULL:
            self._pump_s0_pull()
            return
        if len(pl) == 2 and pl[0] == UMX_CTRL_RATE:
            self.s1_target_kbps = max(10, min(28, pl[1]))
            return

        self.s0_rx.extend(pl)
        while len(self.s0_rx) >= HDR_SIZE:
            mtype, mlen = struct.unpack_from(HDR_FMT, self.s0_rx, 0)
            if mlen > 512:
                self.s0_rx.clear()
                break
            if len(self.s0_rx) < HDR_SIZE + mlen:
                break
            body = bytes(self.s0_rx[HDR_SIZE : HDR_SIZE + mlen])
            del self.s0_rx[: HDR_SIZE + mlen]
            self._handle_ctrl(mtype, body)

    def close(self) -> None:
        self._stop_video()
        if self.backend:
            self.backend.close()
            self.backend = None


# ---- Zero-dependency RFC-6455 WebSocket Server (for https://uzenet.us/try/) ----
def _ws_send_frame(conn: socket.socket, opcode: int, payload: bytes) -> None:
    n = len(payload)
    if n < 126:
        hdr = struct.pack("!BB", 0x80 | opcode, n)
    elif n < 65536:
        hdr = struct.pack("!BBH", 0x80 | opcode, 126, n)
    else:
        hdr = struct.pack("!BBQ", 0x80 | opcode, 127, n)
    conn.sendall(hdr + payload)


def _ws_recv_exact(conn: socket.socket, n: int) -> bytes | None:
    buf = bytearray()
    while len(buf) < n:
        ch = conn.recv(n - len(buf))
        if not ch:
            return None
        buf.extend(ch)
    return bytes(buf)


def _ws_recv_frame(conn: socket.socket) -> tuple[int, bytes] | None:
    h = _ws_recv_exact(conn, 2)
    if not h:
        return None
    op = h[0] & 0x0F
    masked = (h[1] & 0x80) != 0
    ln = h[1] & 0x7F
    if ln == 126:
        ext = _ws_recv_exact(conn, 2)
        if not ext:
            return None
        ln = struct.unpack("!H", ext)[0]
    elif ln == 127:
        ext = _ws_recv_exact(conn, 8)
        if not ext:
            return None
        ln = struct.unpack("!Q", ext)[0]
    mask = _ws_recv_exact(conn, 4) if masked else b""
    if masked and not mask:
        return None
    data = _ws_recv_exact(conn, ln) if ln else b""
    if ln and data is None:
        return None
    if masked and data:
        data = bytes(b ^ mask[i & 3] for i, b in enumerate(data))
    return op, data or b""


def run_ws_server(host: str, port: int, args: argparse.Namespace) -> None:
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind((host, port))
    srv.listen(8)
    print(f"[WEB2-WS] Listening on {host}:{port} (/web2/ws)", flush=True)

    def _client(conn: socket.socket, addr: Any) -> None:
        send_lock = threading.Lock()
        sess: BrowserV2Session | None = None
        try:
            conn.settimeout(5.0)
            req = b""
            while b"\r\n\r\n" not in req and len(req) < 8192:
                c = conn.recv(4096)
                if not c:
                    return
                req += c
            key = None
            for line in req.decode("latin1", "ignore").split("\r\n"):
                if line.lower().startswith("sec-websocket-key:"):
                    key = line.split(":", 1)[1].strip()
                    break
            if not key:
                conn.sendall(b"HTTP/1.1 400 Bad Request\r\n\r\n")
                return
            acc = base64.b64encode(hashlib.sha1((key + WS_GUID).encode("ascii")).digest()).decode("ascii")
            conn.sendall(
                f"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                f"Sec-WebSocket-Accept: {acc}\r\n\r\n".encode("ascii")
            )

            def _send(sid: int, ev_type: int, flags: int, pl: bytes = b"") -> None:
                with send_lock:
                    _ws_send_frame(conn, 0x02, bytes([sid, ev_type, flags]) + pl)

            sess = BrowserV2Session(
                _send,
                allow_local=args.allow_local,
                demo_dir=Path(args.demo_dir) if args.demo_dir else None,
                cookies_path=Path(args.cookies) if args.cookies else None,
                use_chromium=not args.no_chromium,
                label=f"WS-{addr[1]}",
                s0_chunk_max=240,
                s1_chunk_max=248,
                s0_burst=True,
            )
            print(f"[WEB2-WS] Connected {addr}", flush=True)
            conn.settimeout(300.0)
            while True:
                fr = _ws_recv_frame(conn)
                if fr is None:
                    break
                op, msg = fr
                if op == 0x08:
                    break
                if op == 0x09:
                    with send_lock:
                        _ws_send_frame(conn, 0x0A, msg)
                elif op == 0x02 and len(msg) >= 2:
                    sub, sid = msg[0], msg[1]
                    if sub == 1:
                        _send(sid, UMX_OPEN_OK, UMX_INIT_CREDITS)
                    elif sub == 4 and len(msg) >= 3 and sid == 0:
                        sess.on_s0_data(msg[3:])
        except Exception as exc:
            print(f"[WEB2-WS] Disconnect {addr}: {exc}", flush=True)
        finally:
            if sess:
                sess.close()
            try:
                conn.close()
            except Exception:
                pass

    while True:
        conn, addr = srv.accept()
        threading.Thread(target=_client, args=(conn, addr), daemon=True).start()


def run_udp_server(host: str, port: int, args: argparse.Namespace) -> None:
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.bind((host, port))
    print(f"[WEB2-UDP] UMX1 listening on {host}:{port}", flush=True)
    peers: dict[Any, tuple[UmxPeer, BrowserV2Session]] = {}

    while True:
        data, addr = sock.recvfrom(2048)
        entry = peers.get(addr)
        if entry is None:
            peer = UmxPeer(WEB2_SID, WEB2_KEY, is_server=True)
            def _make_send(a: Any, p: UmxPeer):
                def _s(sid: int, ev: int, fl: int, pl: bytes = b"") -> None:
                    try:
                        sock.sendto(p.seal(ev, sid, fl, 0, pl), a)
                    except OSError:
                        pass
                return _s
            sess = BrowserV2Session(
                _make_send(addr, peer),
                allow_local=args.allow_local,
                demo_dir=Path(args.demo_dir) if args.demo_dir else None,
                cookies_path=Path(args.cookies) if args.cookies else None,
                use_chromium=not args.no_chromium,
                label=f"UDP-{addr[1]}",
                s0_chunk_max=args.udp_s0_chunk,
                s1_chunk_max=args.udp_s1_chunk,
            )
            peers[addr] = (peer, sess)
        else:
            peer, sess = entry

        pkt = peer.open_wire(data)
        if pkt is None:
            continue
        if pkt.pkt_type == UMX_HELLO:
            sock.sendto(peer.seal(UMX_HELLO_OK, 0, UMX_FLAG_UNRELIABLE, 0), addr)
        elif pkt.pkt_type == UMX_PING:
            sock.sendto(peer.seal(UMX_PONG, 0, UMX_FLAG_UNRELIABLE, 0, pkt.payload), addr)
        elif pkt.pkt_type == UMX_OPEN:
            sock.sendto(peer.seal(UMX_OPEN_OK, pkt.stream_id, UMX_FLAG_UNRELIABLE, UMX_INIT_CREDITS), addr)
        elif pkt.pkt_type == UMX_DATA and pkt.stream_id == 0:
            sess.on_s0_data(pkt.payload)
        elif pkt.pkt_type == UMX_CLOSE:
            sock.sendto(peer.seal(UMX_ACK, pkt.stream_id, UMX_FLAG_UNRELIABLE, 0), addr)


def main() -> None:
    p = argparse.ArgumentParser(description="UzeNetBrowser v2 UMX1 UDP + WebSocket server")
    p.add_argument("--host", default="0.0.0.0")
    p.add_argument("--port", type=int, default=8452)
    p.add_argument("--ws-host", default="127.0.0.1")
    p.add_argument("--ws-port", type=int, default=8453)
    p.add_argument("--demo-dir", default="/var/lib/uzenet-tube/demos")
    p.add_argument("--cookies", default="/etc/uzenet/tube-cookies.txt")
    p.add_argument("--allow-local", action="store_true")
    p.add_argument("--no-chromium", action="store_true")
    p.add_argument("--udp-s0-chunk", type=int, default=32)
    p.add_argument("--udp-s1-chunk", type=int, default=32)
    args = p.parse_args()

    if args.ws_port > 0:
        threading.Thread(target=run_ws_server, args=(args.ws_host, args.ws_port, args), daemon=True).start()
    if args.port > 0:
        run_udp_server(args.host, args.port, args)
    else:
        while True:
            time.sleep(3600)


if __name__ == "__main__":
    main()
