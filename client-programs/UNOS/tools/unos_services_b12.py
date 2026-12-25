#!/usr/bin/env python3
"""UNOS Build 12 Server Services (pure Python stdlib, imported by unos_radio_server.py).

Provides:
  1. Web2BridgeSession — Bridges UNOS WEB.UAP directly into the live uzenet-web2.service
                         (Playwright Chromium at ws://127.0.0.1:8453/web2/ws), decoding
                         Mode 0 Visual (192x128 CCC) & Mode 1 Reader (224x128 CCC) frames
                         into crisp 80x44 4-color (2bpp) UNOS frames with real mouse clicks,
                         scrolling, Back/Reload, Visual/Reader toggle, and form input!
  2. CalendarSession   — Persistent per-day event notes in H:/.unos_cal.json for CLOCK.UAP.
"""
from __future__ import annotations

import base64
import json
import os
import pathlib
import re
import secrets
import select
import socket
import struct
import threading
import time
import urllib.parse


# =========================================================================
# 1. UzeNetBrowser v2 (Chromium) Live Bridge ('web2')
# =========================================================================
BMSG_PING        = 0x01
BMSG_NAV         = 0x10
BMSG_CLICK       = 0x11
BMSG_SCROLL      = 0x12
BMSG_ACTION      = 0x13
BMSG_TYPE_TEXT   = 0x14

BMSG_PAGE_INFO   = 0x90
BMSG_FRAME_SLICE = 0x91
BMSG_FORM_PROMPT = 0x93
BMSG_ERR         = 0xFF

M0_VP_BYTES = 32 * 192  # 6,144 B (192x128 4x4 CCC)
M1_VP_BYTES = 32 * 168  # 5,376 B (224x128 8x4 CCC)

# Precomputed RGB332 -> UNOS 2bpp color index (0=Ink/Blk, 1=Paper/Wht, 2=Gray, 3=Accent)
def _build_rgb332_to_2bpp() -> bytes:
    tbl = bytearray(256)
    for c in range(256):
        r = ((c & 0x07) * 255) // 7
        g = (((c >> 3) & 0x07) * 255) // 7
        b = (((c >> 6) & 0x03) * 255) // 3
        luma = (r * 30 + g * 59 + b * 11) // 100
        sat = max(r, g, b) - min(r, g, b)
        if sat >= 85 and luma >= 45:
            tbl[c] = 3  # Colored links, buttons, headings, banners -> Theme Accent!
        elif luma >= 195:
            tbl[c] = 1  # Bright paper -> White
        elif luma >= 95:
            tbl[c] = 2  # Midtone -> Gray
        else:
            tbl[c] = 0  # Dark text/background -> Black
    return bytes(tbl)


_RGB332_2BPP = _build_rgb332_to_2bpp()


def decode_web2_ccc_to_unos_80x44(vp: bytes, fb_mode: int) -> list[bytes]:
    """Decode uzenet-web2 Mode 0 (192x128 4x4 CCC) or Mode 1 (224x128 8x4 CCC) -> 44 rows x 20B (80x44 2bpp)."""
    UW, UH = 80, 44
    lut = _RGB332_2BPP
    rows_out: list[bytes] = []

    if fb_mode == 1 and len(vp) >= M1_VP_BYTES:
        # Mode 1 Hi-Res Reader: 224x128, 28 blocks x 32 block-rows, 168 B/row:
        # [fg0,bg0..fg27,bg27 (56B), pat_r0[28], pat_r1[28], pat_r2[28], pat_r3[28]]
        for uy in range(UH):
            sy = (uy * 128) // UH
            br = sy >> 2
            sub_y = sy & 3
            rbase = br * 168
            pat_off = rbase + 56 + sub_y * 28
            out_r = bytearray(UW // 4)
            for bx in range(UW // 4):
                byte_v = 0
                for px in range(4):
                    ux = (bx << 2) + px
                    sx = (ux * 224) // UW
                    blk = sx >> 3
                    bit = 7 - (sx & 7)
                    is_fg = (vp[pat_off + blk] >> bit) & 1
                    col_raw = vp[rbase + (blk << 1) + (0 if is_fg else 1)]
                    # Reader mode uses dark BG (0x00) & bright text -> invert neutral dark/bright for crisp paper look?
                    # Keep native high-contrast Reader colors mapped via LUT!
                    c2 = lut[col_raw]
                    byte_v = (byte_v << 2) | c2
                out_r[bx] = byte_v
            rows_out.append(bytes(out_r))
        return rows_out

    # Mode 0 Visual Chromium: 192x128, 48 blocks x 32 block-rows, 192 B/row:
    # [fg0,bg0..fg47,bg47 (96B), pat_hi[48] (rows 0..1), pat_lo[48] (rows 2..3)]
    if len(vp) < M0_VP_BYTES:
        return [bytes([0x55] * 20) for _ in range(UH)]
    for uy in range(UH):
        sy = (uy * 128) // UH
        br = sy >> 2
        sub_y = sy & 3
        rbase = br * 192
        pat_off = rbase + (96 if sub_y < 2 else 144)
        row_shift = 4 if (sub_y & 1) == 0 else 0
        out_r = bytearray(UW // 4)
        for bx in range(UW // 4):
            byte_v = 0
            for px in range(4):
                ux = (bx << 2) + px
                sx = (ux * 192) // UW
                blk = sx >> 2
                bit = row_shift + (3 - (sx & 3))
                is_fg = (vp[pat_off + blk] >> bit) & 1
                col_raw = vp[rbase + (blk << 1) + (0 if is_fg else 1)]
                byte_v = (byte_v << 2) | lut[col_raw]
            out_r[bx] = byte_v
        rows_out.append(bytes(out_r))
    return rows_out


class Web2BridgeSession:
    """Bridges UNOS Stream 4 'web2' <-> live uzenet-web2.service WS (127.0.0.1:8453)."""

    def __init__(self, send_raw_fn, ws_host: str = "127.0.0.1", ws_port: int = 8453):
        self._send_raw = send_raw_fn
        self.ws_host = os.environ.get("UNOS_WEB2_HOST", ws_host)
        self.ws_port = int(os.environ.get("UNOS_WEB2_PORT", str(ws_port)))
        self.sock: socket.socket | None = None
        self.stop_ev = threading.Event()
        self.tx_lock = threading.Lock()
        self.rx_stream = bytearray()
        self.vp_m0 = bytearray(M0_VP_BYTES)
        self.vp_m1 = bytearray(M1_VP_BYTES)
        self.view_mode = 0
        self.connected = False

    def _ws_send(self, payload: bytes):
        if not self.sock:
            return
        mask = secrets.token_bytes(4)
        n = len(payload)
        if n < 126:
            hdr = struct.pack("!BB", 0x82, 0x80 | n)
        else:
            hdr = struct.pack("!BBH", 0x82, 0x80 | 126, n)
        masked = bytes(b ^ mask[i & 3] for i, b in enumerate(payload))
        with self.tx_lock:
            self.sock.sendall(hdr + mask + masked)

    def _send_bmsg(self, op: int, pl: bytes = b""):
        if not self._ensure_connected():
            self._send_raw(b"T0web2 service offline\n")
            return
        frame = struct.pack("<BH", op, len(pl)) + pl
        # Send in <= 240B Stream-0 WS chunks matching web2_server.py
        for off in range(0, len(frame), 240):
            self._ws_send(bytes([4, 0, 0]) + frame[off:off + 240])

    def _ensure_connected(self) -> bool:
        if self.connected and self.sock is not None:
            return True
        try:
            sk = socket.create_connection((self.ws_host, self.ws_port), timeout=3.0)
            key = base64.b64encode(secrets.token_bytes(16)).decode("ascii")
            req = (
                f"GET /web2/ws HTTP/1.1\r\nHost: {self.ws_host}:{self.ws_port}\r\n"
                f"Upgrade: websocket\r\nConnection: Upgrade\r\n"
                f"Sec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n"
            ).encode("ascii")
            sk.sendall(req)
            resp = b""
            while b"\r\n\r\n" not in resp and len(resp) < 4096:
                ch = sk.recv(1024)
                if not ch:
                    break
                resp += ch
            if b"101 " not in resp.split(b"\r\n", 1)[0]:
                sk.close()
                return False
            sk.settimeout(0.25)
            self.sock = sk
            self.connected = True
            self.stop_ev.clear()
            # Open Stream 0 on web2_server
            self._ws_send(bytes([1, 0, 0]))
            threading.Thread(target=self._rx_loop, daemon=True).start()
            return True
        except Exception:
            self.connected = False
            return False

    def _ws_recv_one(self) -> tuple[int, bytes] | None:
        if not self.sock:
            return None
        def _ex(n: int) -> bytes | None:
            buf = bytearray()
            while len(buf) < n:
                ch = self.sock.recv(n - len(buf))
                if not ch:
                    return None
                buf.extend(ch)
            return bytes(buf)
        h = _ex(2)
        if not h:
            return None
        op = h[0] & 0x0F
        ln = h[1] & 0x7F
        if ln == 126:
            e = _ex(2)
            if not e:
                return None
            ln = struct.unpack("!H", e)[0]
        elif ln == 127:
            e = _ex(8)
            if not e:
                return None
            ln = struct.unpack("!Q", e)[0]
        data = _ex(ln) if ln else b""
        return op, (data or b"")

    def _rx_loop(self):
        try:
            while not self.stop_ev.is_set() and self.sock is not None:
                r, _, _ = select.select([self.sock], [], [], 0.2)
                if not r:
                    continue
                fr = self._ws_recv_one()
                if fr is None:
                    break
                op, msg = fr
                if op == 0x08:
                    break
                if op == 0x09:
                    self._ws_send(msg)
                    continue
                if op == 0x02 and len(msg) >= 3 and msg[0] == 0 and msg[1] == 0x03:
                    self.rx_stream.extend(msg[3:])
                    self._drain_bmsgs()
        except Exception:
            pass
        finally:
            self.connected = False

    def _drain_bmsgs(self):
        while len(self.rx_stream) >= 3:
            mtype, plen = struct.unpack_from("<BH", self.rx_stream, 0)
            if len(self.rx_stream) < 3 + plen:
                break
            pl = bytes(self.rx_stream[3:3 + plen])
            del self.rx_stream[:3 + plen]
            self._on_bmsg(mtype, pl)

    def _on_bmsg(self, mtype: int, pl: bytes):
        if mtype == BMSG_PAGE_INFO and len(pl) >= 7:
            self.view_mode = 1 if pl[0] == 1 else 0
            tlen = pl[6]
            title = pl[7:7 + tlen].decode("ascii", "replace") if len(pl) >= 7 + tlen else "Web2"
            self._send_raw(f"T{self.view_mode}{title[:24]}\n".encode("ascii", "replace"))
        elif mtype == BMSG_FORM_PROMPT:
            val = pl.decode("ascii", "replace")[:32]
            self._send_raw(f"F{val}\n".encode("ascii", "replace"))
        elif mtype == BMSG_ERR and len(pl) >= 2:
            err = pl[1:].decode("ascii", "replace")[:24]
            self._send_raw(f"T{self.view_mode}Err: {err}\n".encode("ascii", "replace"))
        elif mtype == BMSG_FRAME_SLICE and len(pl) >= 4:
            fb_mode, fl, off = struct.unpack_from("<BBH", pl, 0)
            chunk = pl[4:]
            is_delta = (fl & 1) != 0
            is_final = (fl & 2) != 0
            target = self.vp_m1 if fb_mode == 1 else self.vp_m0
            if not is_delta:
                if off + len(chunk) <= len(target):
                    target[off:off + len(chunk)] = chunk
            else:
                # Exact web2_encoder.diff_viewport_delta block entries:
                # Mode 0 (6B): [row_u8, bx_u8, fg, bg, pat_hi, pat_lo]
                # Mode 1 (8B): [row_u8, bx_u8, fg, bg, r0, r1, r2, r3]
                if fb_mode == 0:
                    for pos in range(0, len(chunk) - 5, 6):
                        r, bx, fg, bg, hi, lo = chunk[pos:pos + 6]
                        if r < 32 and bx < 48:
                            base = r * 192
                            target[base + bx * 2] = fg
                            target[base + bx * 2 + 1] = bg
                            target[base + 96 + bx] = hi
                            target[base + 144 + bx] = lo
                else:
                    for pos in range(0, len(chunk) - 7, 8):
                        r, bx, fg, bg, r0, r1, r2, r3 = chunk[pos:pos + 8]
                        if r < 32 and bx < 28:
                            base = r * 168
                            target[base + bx * 2] = fg
                            target[base + bx * 2 + 1] = bg
                            target[base + 56 + bx] = r0
                            target[base + 84 + bx] = r1
                            target[base + 112 + bx] = r2
                            target[base + 140 + bx] = r3
            if is_final:
                rows = decode_web2_ccc_to_unos_80x44(bytes(target), fb_mode)
                pkt = bytearray()
                for y, row in enumerate(rows):
                    pkt += b"\xFE\xCC" + bytes([y]) + row
                self._send_raw(bytes(pkt))

    def handle_cmd(self, line: str):
        cmd = line.strip()
        if not cmd:
            return
        if cmd[0] == "H":
            self._send_bmsg(BMSG_NAV, bytes([self.view_mode]) + b"https://uzenet.us")
        elif cmd[0] == "N" and len(cmd) > 2:
            url = cmd[2:].strip()
            self._send_bmsg(BMSG_NAV, bytes([self.view_mode]) + url.encode("utf-8", "ignore"))
        elif cmd[0] == "C":
            parts = cmd.split()
            if len(parts) >= 3 and parts[1].isdigit() and parts[2].isdigit():
                vx = max(0, min(223, int(parts[1])))
                vy = max(0, min(127, int(parts[2])))
                self._send_bmsg(BMSG_CLICK, bytes([vx, vy, 0]))
        elif cmd[0] == "S":
            parts = cmd.split()
            if len(parts) >= 2:
                try:
                    dy = max(-600, min(600, int(parts[1])))
                    self._send_bmsg(BMSG_SCROLL, struct.pack("<h", dy))
                except ValueError:
                    pass
        elif cmd[0] == "A":
            parts = cmd.split()
            if len(parts) >= 2 and parts[1].isdigit():
                self._send_bmsg(BMSG_ACTION, bytes([int(parts[1]) & 0xFF]))
        elif cmd[0] == "T" and len(cmd) > 2:
            txt = cmd[2:].strip()
            self._send_bmsg(BMSG_TYPE_TEXT, bytes([1]) + txt.encode("utf-8", "ignore"))

    def close(self):
        self.stop_ev.set()
        self.connected = False
        if self.sock is not None:
            try:
                self.sock.close()
            except OSError:
                pass
            self.sock = None


# =========================================================================
# 2. Persistent Calendar Day-Planner Session ('calendar')
# =========================================================================
class CalendarSession:
    """Stores per-day event notes in H:/.unos_cal.json for CLOCK.UAP."""

    def __init__(self, send_raw_fn, get_user_fn, netfs):
        self._send_raw = send_raw_fn
        self._get_user = get_user_fn
        self._netfs = netfs
        self.events: dict[str, str] = {}
        self._load()

    def _path(self) -> pathlib.Path | None:
        u = self._get_user()
        if not u or self._netfs is None:
            return None
        try:
            return self._netfs.user_root(u) / ".unos_cal.json"
        except Exception:
            return None

    def _load(self):
        p = self._path()
        if p and p.is_file():
            try:
                d = json.loads(p.read_text(encoding="utf-8", errors="ignore"))
                if isinstance(d, dict):
                    self.events = {str(k): str(v)[:40] for k, v in d.items()}
            except Exception:
                pass

    def _save(self):
        p = self._path()
        if p:
            try:
                p.write_text(json.dumps(self.events), encoding="utf-8")
            except Exception:
                pass

    def _month_mask(self, year: int, month: int) -> int:
        pfx = f"{year:04d}-{month:02d}-"
        mask = 0
        for k, v in self.events.items():
            if k.startswith(pfx) and v.strip():
                try:
                    d = int(k[8:10])
                    if 1 <= d <= 31:
                        mask |= (1 << (d - 1))
                except ValueError:
                    pass
        return mask

    def handle_cmd(self, line: str):
        cmd = line.strip()
        if not cmd:
            return
        if cmd[0] == "M":
            parts = cmd.split()
            if len(parts) >= 3 and parts[1].isdigit() and parts[2].isdigit():
                self._load()
                mask = self._month_mask(int(parts[1]), int(parts[2]))
                self._send_raw(f"M{mask:08X}\n".encode("ascii"))
        elif cmd[0] == "G" and len(cmd) >= 12:
            key = cmd[2:12]
            note = self.events.get(key, "")
            self._send_raw(f"E{note[:24]}\n".encode("ascii", "replace"))
        elif cmd[0] == "S" and len(cmd) >= 12:
            key = cmd[2:12]
            note = cmd[13:].strip()[:36] if len(cmd) > 13 else ""
            if note:
                self.events[key] = note
            else:
                self.events.pop(key, None)
            self._save()
            try:
                y, m = int(key[0:4]), int(key[5:7])
                mask = self._month_mask(y, m)
            except ValueError:
                mask = 0
            self._send_raw(f"M{mask:08X}\nE{note[:24]}\n".encode("ascii", "replace"))
