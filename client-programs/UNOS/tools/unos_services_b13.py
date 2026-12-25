#!/usr/bin/env python3
"""UNOS Build 13 Services:
  1. VncClientSession (Stream 4 "vnc"):
     - Pure-Python stdlib RFB 3.3 / 3.8 VNC client proxy (NoAuth + VNCAuth DES)
     - Supports Raw, CopyRect, Hextile, and DesktopSize encodings
     - Renders live 1bpp Sharp (128x64) or 4-color 2bpp (80x44) with Fit & 1:1 Zoom/Pan
     - Enforces strict SSRF IP guard + per-user 'unos.vnc' permission in accounts.db
     - Bookmarks saved to H:/.unos_vnc.json (host:port only, never plaintext passwords)
  2. Live UNOS Remote Assistance Hub (Stream 4 "assist" + Stream 3 + Browser WS /assist/ws):
     - 6-digit one-time Invite Codes for sharing a live 288x216 UNOS desktop
     - View-Only vs. Allow Control toggle enforced on BOTH server and ATmega644 kernel
     - Helpers can join from another UNOS (VNC.UAP) OR any web browser (/assist/)
     - Real-time bidirectional chat + pixel-perfect mouse & keyboard control
"""
from __future__ import annotations

import ipaddress
import json
import os
import pathlib
import secrets
import select
import socket
import sqlite3
import struct
import threading
import time
import urllib.parse

# =========================================================================
# Pure-Python Standard DES (for RFB Security Type 2 — VNC Authentication)
# =========================================================================
_DES_IP = (
    58, 50, 42, 34, 26, 18, 10, 2, 60, 52, 44, 36, 28, 20, 12, 4,
    62, 54, 46, 38, 30, 22, 14, 6, 64, 56, 48, 40, 32, 24, 16, 8,
    57, 49, 41, 33, 25, 17, 9, 1, 59, 51, 43, 35, 27, 19, 11, 3,
    61, 53, 45, 37, 29, 21, 13, 5, 63, 55, 47, 39, 31, 23, 15, 7,
)
_DES_FP = (
    40, 8, 48, 16, 56, 24, 64, 32, 39, 7, 47, 15, 55, 23, 63, 31,
    38, 6, 46, 14, 54, 22, 62, 30, 37, 5, 45, 13, 53, 21, 61, 29,
    36, 4, 44, 12, 52, 20, 60, 28, 35, 3, 43, 11, 51, 19, 59, 27,
    34, 2, 42, 10, 50, 18, 58, 26, 33, 1, 41, 9, 49, 17, 57, 25,
)
_DES_E = (
    32, 1, 2, 3, 4, 5, 4, 5, 6, 7, 8, 9,
    8, 9, 10, 11, 12, 13, 12, 13, 14, 15, 16, 17,
    16, 17, 18, 19, 20, 21, 20, 21, 22, 23, 24, 25,
    24, 25, 26, 27, 28, 29, 28, 29, 30, 31, 32, 1,
)
_DES_P = (
    16, 7, 20, 21, 29, 12, 28, 17, 1, 15, 23, 26, 5, 18, 31, 10,
    2, 8, 24, 14, 32, 27, 3, 9, 19, 13, 30, 6, 22, 11, 4, 25,
)
_DES_PC1 = (
    57, 49, 41, 33, 25, 17, 9, 1, 58, 50, 42, 34, 26, 18,
    10, 2, 59, 51, 43, 35, 27, 19, 11, 3, 60, 52, 44, 36,
    63, 55, 47, 39, 31, 23, 15, 7, 62, 54, 46, 38, 30, 22,
    14, 6, 61, 53, 45, 37, 29, 21, 13, 5, 28, 20, 12, 4,
)
_DES_PC2 = (
    14, 17, 11, 24, 1, 5, 3, 28, 15, 6, 21, 10,
    23, 19, 12, 4, 26, 8, 16, 7, 27, 20, 13, 2,
    41, 52, 31, 37, 47, 55, 30, 40, 51, 45, 33, 48,
    44, 49, 39, 56, 34, 53, 46, 42, 50, 36, 29, 32,
)
_DES_SHIFTS = (1, 1, 2, 2, 2, 2, 2, 2, 1, 2, 2, 2, 2, 2, 2, 1)
_DES_SBOX = (
    (14, 4, 13, 1, 2, 15, 11, 8, 3, 10, 6, 12, 5, 9, 0, 7,
     0, 15, 7, 4, 14, 2, 13, 1, 10, 6, 12, 11, 9, 5, 3, 8,
     4, 1, 14, 8, 13, 6, 2, 11, 15, 12, 9, 7, 3, 10, 5, 0,
     15, 12, 8, 2, 4, 9, 1, 7, 5, 11, 3, 14, 10, 0, 6, 13),
    (15, 1, 8, 14, 6, 11, 3, 4, 9, 7, 2, 13, 12, 0, 5, 10,
     3, 13, 4, 7, 15, 2, 8, 14, 12, 0, 1, 10, 6, 9, 11, 5,
     0, 14, 7, 11, 10, 4, 13, 1, 5, 8, 12, 6, 9, 3, 2, 15,
     13, 8, 10, 1, 3, 15, 4, 2, 11, 6, 7, 12, 0, 5, 14, 9),
    (10, 0, 9, 14, 6, 3, 15, 5, 1, 13, 12, 7, 11, 4, 2, 8,
     13, 7, 0, 9, 3, 4, 6, 10, 2, 8, 5, 14, 12, 11, 15, 1,
     13, 6, 4, 9, 8, 15, 3, 0, 11, 1, 2, 12, 5, 10, 14, 7,
     1, 10, 13, 0, 6, 9, 8, 7, 4, 15, 14, 3, 11, 5, 2, 12),
    (7, 13, 14, 3, 0, 6, 9, 10, 1, 2, 8, 5, 11, 12, 4, 15,
     13, 8, 11, 5, 6, 15, 0, 3, 4, 7, 2, 12, 1, 10, 14, 9,
     10, 6, 9, 0, 12, 11, 7, 13, 15, 1, 3, 14, 5, 2, 8, 4,
     3, 15, 0, 6, 10, 1, 13, 8, 9, 4, 5, 11, 12, 7, 2, 14),
    (2, 12, 4, 1, 7, 10, 11, 6, 8, 5, 3, 15, 13, 0, 14, 9,
     14, 11, 2, 12, 4, 7, 13, 1, 5, 0, 15, 10, 3, 9, 8, 6,
     4, 2, 1, 11, 10, 13, 7, 8, 15, 9, 12, 5, 6, 3, 0, 14,
     11, 8, 12, 7, 1, 14, 2, 13, 6, 15, 0, 9, 10, 4, 5, 3),
    (12, 1, 10, 15, 9, 2, 6, 8, 0, 13, 3, 4, 14, 7, 5, 11,
     10, 15, 4, 2, 7, 12, 9, 5, 6, 1, 13, 14, 0, 11, 3, 8,
     9, 14, 15, 5, 2, 8, 12, 3, 7, 0, 4, 10, 1, 13, 11, 6,
     4, 3, 2, 12, 9, 5, 15, 10, 11, 14, 1, 7, 6, 0, 8, 13),
    (4, 11, 2, 14, 15, 0, 8, 13, 3, 12, 9, 7, 5, 10, 6, 1,
     13, 0, 11, 7, 4, 9, 1, 10, 14, 3, 5, 12, 2, 15, 8, 6,
     1, 4, 11, 13, 12, 3, 7, 14, 10, 15, 6, 8, 0, 5, 9, 2,
     6, 11, 13, 8, 1, 4, 10, 7, 9, 5, 0, 15, 14, 2, 3, 12),
    (13, 2, 8, 4, 6, 15, 11, 1, 10, 9, 3, 14, 5, 0, 12, 7,
     1, 15, 13, 8, 10, 3, 7, 4, 12, 5, 6, 11, 0, 14, 9, 2,
     7, 11, 4, 1, 9, 12, 14, 2, 0, 6, 10, 13, 15, 3, 5, 8,
     2, 1, 14, 7, 4, 10, 8, 13, 15, 12, 9, 0, 3, 5, 6, 11),
)


def _des_perm(val: int, table: tuple[int, ...], in_bits: int) -> int:
    out = 0
    for p in table:
        out = (out << 1) | ((val >> (in_bits - p)) & 1)
    return out


def _des_subkeys(key8: bytes) -> list[int]:
    k64 = int.from_bytes(key8, "big")
    k56 = _des_perm(k64, _DES_PC1, 64)
    c = (k56 >> 28) & 0x0FFFFFFF
    d = k56 & 0x0FFFFFFF
    subs: list[int] = []
    for sh in _DES_SHIFTS:
        c = ((c << sh) | (c >> (28 - sh))) & 0x0FFFFFFF
        d = ((d << sh) | (d >> (28 - sh))) & 0x0FFFFFFF
        subs.append(_des_perm((c << 28) | d, _DES_PC2, 56))
    return subs


def _des_encrypt_block(blk8: bytes, subs: list[int]) -> bytes:
    x = _des_perm(int.from_bytes(blk8, "big"), _DES_IP, 64)
    l = (x >> 32) & 0xFFFFFFFF
    r = x & 0xFFFFFFFF
    for k in subs:
        er = _des_perm(r, _DES_E, 32) ^ k
        s_out = 0
        for i in range(8):
            chunk = (er >> (42 - 6 * i)) & 0x3F
            row = ((chunk & 0x20) >> 4) | (chunk & 1)
            col = (chunk >> 1) & 0x0F
            s_out = (s_out << 4) | _DES_SBOX[i][row * 16 + col]
        f = _des_perm(s_out, _DES_P, 32)
        l, r = r, l ^ f
    pre = (r << 32) | l
    return _des_perm(pre, _DES_FP, 64).to_bytes(8, "big")


def vnc_des_response(password: str, challenge16: bytes) -> bytes:
    """Compute standard RFB VNCAuth 16-byte response (bit-reversed DES key)."""
    raw = password.encode("latin1", "ignore")[:8].ljust(8, b"\x00")
    rev = bytes(int(f"{b:08b}"[::-1], 2) for b in raw)
    subs = _des_subkeys(rev)
    return _des_encrypt_block(challenge16[:8], subs) + _des_encrypt_block(challenge16[8:16], subs)


# =========================================================================
# Permission & Strict SSRF Validation
# =========================================================================
def user_has_vnc_perm(user: str | None, netfs=None) -> bool:
    """Check whether signed-in user has 'unos.vnc' permission in accounts.db."""
    if not user:
        return False
    db_path = None
    if netfs is not None and getattr(netfs, "auth", None) is not None:
        db_path = getattr(netfs.auth, "accounts_db", None)
    if not db_path:
        db_path = os.environ.get("UZENET_ACCOUNTS_DB", "/var/lib/uzenet/accounts.db")
    p = pathlib.Path(db_path)
    if not p.is_file():
        return False
    try:
        con = sqlite3.connect(str(p), timeout=2.0)
        try:
            row = con.execute("SELECT id FROM users WHERE LOWER(username)=LOWER(?)", (user,)).fetchone()
            if not row:
                return False
            uid = row[0]
            r2 = con.execute(
                "SELECT 1 FROM user_permissions WHERE user_id=? AND permission IN ('unos.vnc', 'admin.access')",
                (uid,),
            ).fetchone()
            return bool(r2)
        finally:
            con.close()
    except Exception:
        return False


def _is_forbidden_ip(ip_str: str) -> bool:
    try:
        ip = ipaddress.ip_address(ip_str)
    except ValueError:
        return True
    if isinstance(ip, ipaddress.IPv6Address) and ip.ipv4_mapped:
        ip = ip.ipv4_mapped
    if (ip.is_private or ip.is_loopback or ip.is_link_local or
            ip.is_multicast or ip.is_reserved or ip.is_unspecified):
        return True
    # Block CGNAT 100.64.0.0/10
    if isinstance(ip, ipaddress.IPv4Address) and ip in ipaddress.ip_network("100.64.0.0/10"):
        return True
    return False


def parse_and_validate_vnc_target(raw: str) -> tuple[str, int, str | None]:
    """Parse 'host[:port|:display]' and enforce strict SSRF protection."""
    s = raw.strip()
    if not s:
        return "", 0, "Empty host"
    if "://" in s:
        s = s.split("://", 1)[1]
    s = s.split("/", 1)[0].strip()
    host = s
    port = 5900
    if s.startswith("["):
        if "]" not in s:
            return "", 0, "Bad IPv6 host"
        host, rest = s[1:].split("]", 1)
        if rest.startswith(":"):
            pstr = rest[1:]
            if not pstr.isdigit():
                return "", 0, "Bad port"
            pv = int(pstr)
            port = (5900 + pv) if pv < 100 else pv
    elif ":" in s:
        host, pstr = s.rsplit(":", 1)
        if not pstr.isdigit():
            return "", 0, "Bad port"
        pv = int(pstr)
        port = (5900 + pv) if pv < 100 else pv
    host = host.strip()
    if not host or port < 1 or port > 65535:
        return "", 0, "Bad host:port"

    allow_env = os.environ.get("UNOS_VNC_ALLOWLIST", "")
    allowed = {x.strip().lower() for x in allow_env.split(",") if x.strip()}
    if host.lower() in allowed:
        return host, port, None

    try:
        infos = socket.getaddrinfo(host, port, type=socket.SOCK_STREAM)
    except OSError:
        return "", 0, "DNS lookup failed"
    if not infos:
        return "", 0, "Host unresolved"
    for _fam, _ty, _pr, _cn, sa in infos:
        if _is_forbidden_ip(sa[0]):
            return "", 0, "Private/LAN IP blocked"
    return host, port, None


# =========================================================================
# Shared Bayer 4x4 Quantizer (1bpp 128x64 and 2bpp 80x44)
# =========================================================================
_BAYER4 = (
    (16, 144, 48, 176),
    (208, 80, 240, 112),
    (64, 192, 32, 160),
    (255, 128, 224, 96),
)

# Uzebox RGB332 -> grayscale luma (0..255) for converting UNOS 2bpp palette to luma
def rgb332_to_luma(c: int) -> int:
    r = ((c >> 0) & 7) * 36
    g = ((c >> 3) & 7) * 36
    b = ((c >> 6) & 3) * 85
    return (r * 77 + g * 150 + b * 29) >> 8


def quantize_luma_to_1bpp(luma: bytes | bytearray, sw: int, sh: int,
                          zoom: bool, vx: int, vy: int) -> bytes:
    """Downscale or 1:1 crop luma[sh*sw] -> 128x48 1bpp (768 B, MSB=left)."""
    out = bytearray(768)
    if sw <= 0 or sh <= 0:
        return bytes(out)
    for dy in range(48):
        sy = (vy + dy) if zoom else (dy * sh) // 48
        if sy < 0:
            sy = 0
        elif sy >= sh:
            sy = sh - 1
        srow = sy * sw
        brow = _BAYER4[dy & 3]
        drow = dy * 16
        for bx in range(16):
            byte_v = 0
            x0 = bx * 8
            for bit in range(8):
                dx = x0 + bit
                sx = (vx + dx) if zoom else (dx * sw) // 128
                if sx < 0:
                    sx = 0
                elif sx >= sw:
                    sx = sw - 1
                if luma[srow + sx] >= brow[dx & 3]:
                    byte_v |= (0x80 >> bit)
            out[drow + bx] = byte_v
    return bytes(out)


def quantize_luma_to_2bpp(luma: bytes | bytearray, sw: int, sh: int,
                          zoom: bool, vx: int, vy: int) -> bytes:
    """Downscale or 1:1 crop luma[sh*sw] -> 80x38 2bpp (760 B, 4 px/byte MSB-first)."""
    out = bytearray(760)
    if sw <= 0 or sh <= 0:
        return bytes(out)
    for dy in range(38):
        sy = (vy + dy) if zoom else (dy * sh) // 38
        if sy < 0:
            sy = 0
        elif sy >= sh:
            sy = sh - 1
        srow = sy * sw
        brow = _BAYER4[dy & 3]
        drow = dy * 20
        for bx in range(20):
            byte_v = 0
            x0 = bx * 4
            for sub in range(4):
                dx = x0 + sub
                sx = (vx + dx) if zoom else (dx * sw) // 80
                if sx < 0:
                    sx = 0
                elif sx >= sw:
                    sx = sw - 1
                v = luma[srow + sx] + ((brow[dx & 3] - 128) >> 2)
                if v < 64:
                    c = 0
                elif v < 128:
                    c = 2
                elif v < 192:
                    c = 3
                else:
                    c = 1
                byte_v = (byte_v << 2) | c
            out[drow + bx] = byte_v
    return bytes(out)


def unos_fb_to_luma(fb: bytes | bytearray, ws_pal4: bytes, tb_pal4: bytes) -> bytearray:
    """Convert 288x216 UNOS 2bpp framebuffer -> 288x216 grayscale luma."""
    ws_l = [rgb332_to_luma(ws_pal4[i]) for i in range(4)]
    tb_l = [rgb332_to_luma(tb_pal4[i]) for i in range(4)]
    out = bytearray(288 * 216)
    for y in range(216):
        pal = tb_l if y >= 200 else ws_l
        sbase = y * 72
        dbase = y * 288
        for bx in range(72):
            b = fb[sbase + bx]
            di = dbase + bx * 4
            out[di] = pal[(b >> 6) & 3]
            out[di + 1] = pal[(b >> 4) & 3]
            out[di + 2] = pal[(b >> 2) & 3]
            out[di + 3] = pal[b & 3]
    return out


# =========================================================================
# Pure-Python RFB 3.3 / 3.8 Client
# =========================================================================
def _recv_exact(sock: socket.socket, n: int) -> bytes:
    buf = bytearray()
    while len(buf) < n:
        chunk = sock.recv(n - len(buf))
        if not chunk:
            raise EOFError("VNC connection closed")
        buf.extend(chunk)
    return bytes(buf)


class _RfbClient:
    """Minimal, reliable RFB 3.3/3.8 client supporting Raw, CopyRect, Hextile, DesktopSize."""

    def __init__(self, host: str, port: int, password: str = ""):
        self.host = host
        self.port = port
        self.password = password
        self.sock: socket.socket | None = None
        self.w = 0
        self.h = 0
        self.name = ""
        self.luma = bytearray()
        self.lock = threading.Lock()
        self.stop_ev = threading.Event()
        self.connected = False
        self.err = ""
        self.frame_seq = 0
        self._thread: threading.Thread | None = None

    def connect(self):
        sk = socket.create_connection((self.host, self.port), timeout=8.0)
        sk.settimeout(10.0)
        self.sock = sk

        ver = _recv_exact(sk, 12)
        if not ver.startswith(b"RFB "):
            raise ValueError("Not a VNC server")
        minor = int(ver[8:11].decode("ascii", "ignore") or "3")
        use_38 = minor >= 8
        sk.sendall(b"RFB 003.008\n" if use_38 else b"RFB 003.003\n")

        if use_38:
            ntypes = _recv_exact(sk, 1)[0]
            if ntypes == 0:
                rlen = struct.unpack(">I", _recv_exact(sk, 4))[0]
                reason = _recv_exact(sk, min(rlen, 256)).decode("utf-8", "ignore")
                raise RuntimeError(reason or "VNC rejected")
            types = list(_recv_exact(sk, ntypes))
            if 1 in types and not self.password:
                sec = 1
            elif 2 in types and self.password:
                sec = 2
            elif 1 in types:
                sec = 1
            elif 2 in types:
                sec = 2
            else:
                raise RuntimeError(f"Unsupported VNC auth {types[:4]}")
            sk.sendall(bytes([sec]))
        else:
            sec = struct.unpack(">I", _recv_exact(sk, 4))[0]
            if sec == 0:
                rlen = struct.unpack(">I", _recv_exact(sk, 4))[0]
                reason = _recv_exact(sk, min(rlen, 256)).decode("utf-8", "ignore")
                raise RuntimeError(reason or "VNC rejected")
            if sec not in (1, 2):
                raise RuntimeError(f"Unsupported RFB3.3 auth {sec}")

        if sec == 2:
            chal = _recv_exact(sk, 16)
            sk.sendall(vnc_des_response(self.password, chal))

        if use_38 or sec == 2:
            res = struct.unpack(">I", _recv_exact(sk, 4))[0]
            if res != 0:
                msg = "VNC auth failed"
                if use_38:
                    try:
                        rlen = struct.unpack(">I", _recv_exact(sk, 4))[0]
                        msg = _recv_exact(sk, min(rlen, 256)).decode("utf-8", "ignore") or msg
                    except Exception:
                        pass
                raise RuntimeError(msg)

        # ClientInit (shared = 1)
        sk.sendall(b"\x01")
        sinit = _recv_exact(sk, 24)
        self.w, self.h = struct.unpack(">HH", sinit[:4])
        nlen = struct.unpack(">I", sinit[20:24])[0]
        self.name = _recv_exact(sk, min(nlen, 512)).decode("utf-8", "ignore")[:40]
        if nlen > 512:
            _recv_exact(sk, nlen - 512)
        self.w = max(1, min(self.w, 2560))
        self.h = max(1, min(self.h, 1600))
        self.luma = bytearray(self.w * self.h)

        # Request clean 32-bit little-endian RGBX pixel format
        pf = struct.pack(">BBBBHHHBBBxxx", 32, 24, 0, 1, 255, 255, 255, 0, 8, 16)
        sk.sendall(b"\x00\x00\x00\x00" + pf)

        # SetEncodings: Hextile(5), CopyRect(1), Raw(0), DesktopSize(-223)
        encs = (5, 1, 0, -223)
        sk.sendall(struct.pack(">BBH" + "i" * len(encs), 2, 0, len(encs), *encs))

        # Initial full framebuffer request
        sk.sendall(struct.pack(">BBHHHH", 3, 0, 0, 0, self.w, self.h))
        sk.settimeout(2.0)
        self.connected = True
        self._thread = threading.Thread(target=self._rx_loop, daemon=True)
        self._thread.start()

    def _fill_rect_luma(self, x: int, y: int, w: int, h: int, lum: int):
        sw, sh = self.w, self.h
        x0 = max(0, min(sw, x))
        y0 = max(0, min(sh, y))
        x1 = max(x0, min(sw, x + w))
        y1 = max(y0, min(sh, y + h))
        rw = x1 - x0
        if rw <= 0:
            return
        row_bytes = bytes([lum]) * rw
        for yy in range(y0, y1):
            base = yy * sw + x0
            self.luma[base:base + rw] = row_bytes

    def _read_hextile(self, sk: socket.socket, rx: int, ry: int, rw: int, rh: int):
        bg = 0
        fg = 255
        for ty in range(ry, ry + rh, 16):
            th = min(16, ry + rh - ty)
            for tx in range(rx, rx + rw, 16):
                tw = min(16, rx + rw - tx)
                sub = _recv_exact(sk, 1)[0]
                if sub & 1:  # Raw
                    raw = _recv_exact(sk, tw * th * 4)
                    with self.lock:
                        sw, sh = self.w, self.h
                        for dy in range(th):
                            yy = ty + dy
                            if yy >= sh:
                                break
                            db = yy * sw + tx
                            sb = dy * tw * 4
                            for dx in range(tw):
                                if tx + dx < sw:
                                    off = sb + dx * 4
                                    self.luma[db + dx] = (raw[off] * 77 + raw[off + 1] * 150 + raw[off + 2] * 29) >> 8
                    continue
                if sub & 2:  # BackgroundSpecified
                    px = _recv_exact(sk, 4)
                    bg = (px[0] * 77 + px[1] * 150 + px[2] * 29) >> 8
                with self.lock:
                    self._fill_rect_luma(tx, ty, tw, th, bg)
                if sub & 4:  # ForegroundSpecified
                    px = _recv_exact(sk, 4)
                    fg = (px[0] * 77 + px[1] * 150 + px[2] * 29) >> 8
                if sub & 8:  # AnySubrects
                    nsub = _recv_exact(sk, 1)[0]
                    colored = bool(sub & 16)
                    for _ in range(nsub):
                        if colored:
                            px = _recv_exact(sk, 4)
                            c = (px[0] * 77 + px[1] * 150 + px[2] * 29) >> 8
                        else:
                            c = fg
                        xy, wh = _recv_exact(sk, 2)
                        sx = tx + ((xy >> 4) & 0x0F)
                        sy = ty + (xy & 0x0F)
                        sw2 = ((wh >> 4) & 0x0F) + 1
                        sh2 = (wh & 0x0F) + 1
                        with self.lock:
                            self._fill_rect_luma(sx, sy, sw2, sh2, c)

    def _rx_loop(self):
        sk = self.sock
        if not sk:
            return
        try:
            while not self.stop_ev.is_set():
                try:
                    hdr = _recv_exact(sk, 1)
                except socket.timeout:
                    if self.connected and not self.stop_ev.is_set():
                        try:
                            sk.sendall(struct.pack(">BBHHHH", 3, 1, 0, 0, self.w, self.h))
                        except OSError:
                            break
                    continue
                mtype = hdr[0]
                if mtype == 0:  # FramebufferUpdate
                    _pad, nrects = struct.unpack(">BH", _recv_exact(sk, 3))
                    for _ in range(nrects):
                        rx, ry, rw, rh, enc = struct.unpack(">HHHHi", _recv_exact(sk, 12))
                        if enc == 0:  # Raw
                            raw = _recv_exact(sk, rw * rh * 4)
                            with self.lock:
                                sw, sh = self.w, self.h
                                for dy in range(rh):
                                    yy = ry + dy
                                    if yy >= sh:
                                        break
                                    db = yy * sw + rx
                                    sb = dy * rw * 4
                                    for dx in range(rw):
                                        if rx + dx < sw:
                                            off = sb + dx * 4
                                            self.luma[db + dx] = (raw[off] * 77 + raw[off + 1] * 150 + raw[off + 2] * 29) >> 8
                        elif enc == 1:  # CopyRect
                            sx, sy = struct.unpack(">HH", _recv_exact(sk, 4))
                            with self.lock:
                                sw, sh = self.w, self.h
                                tmp = [bytes(self.luma[(sy + dy) * sw + sx:(sy + dy) * sw + sx + rw])
                                       for dy in range(rh) if sy + dy < sh]
                                for dy, row in enumerate(tmp):
                                    yy = ry + dy
                                    if yy < sh:
                                        cw = min(len(row), sw - rx)
                                        if cw > 0:
                                            self.luma[yy * sw + rx:yy * sw + rx + cw] = row[:cw]
                        elif enc == 5:  # Hextile
                            self._read_hextile(sk, rx, ry, rw, rh)
                        elif enc == -223:  # DesktopSize
                            with self.lock:
                                self.w = max(1, min(rw, 2560))
                                self.h = max(1, min(rh, 1600))
                                self.luma = bytearray(self.w * self.h)
                        else:
                            raise RuntimeError(f"Unsupported VNC enc {enc}")
                    self.frame_seq += 1
                    sk.sendall(struct.pack(">BBHHHH", 3, 1, 0, 0, self.w, self.h))
                elif mtype == 1:  # SetColourMapEntries
                    _p, _fc, n = struct.unpack(">BHH", _recv_exact(sk, 5))
                    _recv_exact(sk, n * 6)
                elif mtype == 2:  # Bell
                    pass
                elif mtype == 3:  # ServerCutText
                    _p = _recv_exact(sk, 3)
                    tlen = struct.unpack(">I", _recv_exact(sk, 4))[0]
                    _recv_exact(sk, min(tlen, 65536))
                else:
                    break
        except Exception as e:
            if not self.stop_ev.is_set():
                self.err = str(e)[:40]
        finally:
            self.connected = False

    def send_pointer(self, btn_mask: int, x: int, y: int):
        sk = self.sock
        if not sk or not self.connected:
            return
        x = max(0, min(self.w - 1, x))
        y = max(0, min(self.h - 1, y))
        try:
            sk.sendall(struct.pack(">BBHH", 5, btn_mask & 0xFF, x, y))
        except OSError:
            self.connected = False

    def send_key(self, keysym: int, down: bool = True):
        sk = self.sock
        if not sk or not self.connected:
            return
        try:
            sk.sendall(struct.pack(">BBxxI", 4, 1 if down else 0, keysym & 0xFFFFFFFF))
        except OSError:
            self.connected = False

    def tap_key(self, keysym: int):
        self.send_key(keysym, True)
        self.send_key(keysym, False)

    def send_cad(self):
        for ks in (0xFFE3, 0xFFE9, 0xFFFF):  # Ctrl_L, Alt_L, Delete
            self.send_key(ks, True)
        for ks in (0xFFFF, 0xFFE9, 0xFFE3):
            self.send_key(ks, False)

    def snapshot_luma(self) -> tuple[bytes, int, int]:
        with self.lock:
            return bytes(self.luma), self.w, self.h

    def close(self):
        self.stop_ev.set()
        self.connected = False
        if self.sock:
            try:
                self.sock.close()
            except OSError:
                pass
            self.sock = None


def _unos_key_to_x11(k: int) -> int:
    if k in (10, 13):
        return 0xFF0D
    if k == 8:
        return 0xFF08
    if k == 9:
        return 0xFF09
    if k == 27:
        return 0xFF1B
    if k == 127:
        return 0xFFFF
    if k == 0x80:
        return 0xFF52  # Up
    if k == 0x81:
        return 0xFF54  # Down
    if k == 0x82:
        return 0xFF51  # Left
    if k == 0x83:
        return 0xFF53  # Right
    if k == 0x84:
        return 0xFF50  # Home
    if k == 0x85:
        return 0xFF57  # End
    if k == 0x86:
        return 0xFF55  # PgUp
    if k == 0x87:
        return 0xFF56  # PgDn
    if 0x90 <= k <= 0x9B:
        return 0xFFBE + (k - 0x90)  # F1..F12
    if 32 <= k <= 126:
        return k
    return 0


# =========================================================================
# Live UNOS Remote Assistance Hub (Host UNOS <-> UNOS & Browser Helpers)
# =========================================================================
class AssistRoom:
    def __init__(self, code: str, s3_ref, host_user: str):
        self.code = code
        self.s3_ref = s3_ref
        self.host_user = host_user or "guest"
        self.allow_control = False
        self.ws_pal4 = bytes([0x96, 0xFF, 0x6D, 0x00])
        self.tb_pal4 = bytes([0x96, 0xFF, 0x6D, 0x00])
        self.fb = bytearray(216 * 72)
        self.dirty_seq = 0
        self.created = time.monotonic()
        self.last_rx = time.monotonic()
        self.closed = False
        self.lock = threading.Lock()
        self.chat: list[tuple[str, str]] = []
        # Browser WS helpers: list of (send_json_fn, send_bin_fn, name)
        self.ws_helpers: list[dict] = []
        # UNOS VNC.UAP helpers: set of session objects
        self.unos_helpers: set = set()
        # Pending dirty rows batch for browser WS push
        self._ws_dirty: dict[int, bytes] = {}
        self._ws_last_push = 0.0

    def helper_count(self) -> int:
        with self.lock:
            return len(self.ws_helpers) + len(self.unos_helpers)

    def broadcast_json(self, obj: dict):
        with self.lock:
            helpers = list(self.ws_helpers)
        for h in helpers:
            try:
                h["send_json"](obj)
            except Exception:
                pass

    def flush_ws_rows(self, force: bool = False):
        now = time.monotonic()
        with self.lock:
            if not self._ws_dirty or not self.ws_helpers:
                return
            if not force and len(self._ws_dirty) < 12 and (now - self._ws_last_push) < 0.04:
                return
            items = sorted(self._ws_dirty.items())
            self._ws_dirty.clear()
            self._ws_last_push = now
            helpers = list(self.ws_helpers)
        pkt = bytearray([0x02])
        for y, row in items:
            pkt.append(y)
            pkt.extend(row)
        payload = bytes(pkt)
        for h in helpers:
            try:
                h["send_bin"](payload)
            except Exception:
                pass

    def post_chat(self, sender: str, msg: str):
        msg = "".join(ch for ch in msg if 32 <= ord(ch) <= 126).strip()[:48]
        if not msg:
            return
        with self.lock:
            self.chat.append((sender[:12], msg))
            if len(self.chat) > 12:
                self.chat = self.chat[-12:]
        self.broadcast_json({"t": "chat", "from": sender[:12], "msg": msg})

    def inject_mouse(self, x: int, y: int, btns: int) -> bool:
        if self.closed or not self.allow_control:
            return False
        x = max(0, min(287, int(x)))
        y = max(0, min(215, int(y)))
        b = (int(btns) & 3) | ((x >> 1) & 0x80)
        pkt = bytes([ord("I"), 1, x & 0xFF, y & 0xFF, b])
        try:
            self.s3_ref.emit(pkt)
            return True
        except Exception:
            return False

    def inject_key(self, key: int, mods: int = 0) -> bool:
        if self.closed or not self.allow_control:
            return False
        pkt = bytes([ord("I"), 2, int(key) & 0xFF, int(mods) & 0xFF])
        try:
            self.s3_ref.emit(pkt)
            return True
        except Exception:
            return False


class AssistHub:
    def __init__(self):
        self.lock = threading.Lock()
        self.rooms: dict[str, AssistRoom] = {}
        self.by_s3: dict[int, AssistRoom] = {}

    def create_or_get(self, s3_ref, host_user: str) -> AssistRoom:
        sid = id(s3_ref)
        with self.lock:
            existing = self.by_s3.get(sid)
            if existing and not existing.closed:
                return existing
            for _ in range(32):
                code = f"{secrets.randbelow(900000) + 100000:06d}"
                if code not in self.rooms:
                    break
            room = AssistRoom(code, s3_ref, host_user or "guest")
            self.rooms[code] = room
            self.by_s3[sid] = room
            return room

    def get_by_code(self, code: str) -> AssistRoom | None:
        digits = "".join(ch for ch in str(code) if ch.isdigit())
        if len(digits) != 6:
            return None
        with self.lock:
            r = self.rooms.get(digits)
            return r if (r and not r.closed) else None

    def get_by_s3(self, s3_ref) -> AssistRoom | None:
        with self.lock:
            r = self.by_s3.get(id(s3_ref))
            return r if (r and not r.closed) else None

    def on_host_hdr(self, s3_ref, mode: int, ws_pal4: bytes, tb_pal4: bytes):
        room = self.create_or_get(s3_ref, getattr(s3_ref, "user", None) or "guest")
        changed = False
        with room.lock:
            new_ctrl = (mode == 2)
            if room.allow_control != new_ctrl or room.ws_pal4 != ws_pal4 or room.tb_pal4 != tb_pal4:
                changed = True
            room.allow_control = new_ctrl
            room.ws_pal4 = bytes(ws_pal4[:4])
            room.tb_pal4 = bytes(tb_pal4[:4])
            room.last_rx = time.monotonic()
        if changed:
            room.broadcast_json({
                "t": "state",
                "ctrl": room.allow_control,
                "ws": list(room.ws_pal4),
                "tb": list(room.tb_pal4),
            })

    def on_host_row(self, s3_ref, y: int, row72: bytes):
        if y < 0 or y >= 216 or len(row72) < 72:
            return
        room = self.get_by_s3(s3_ref)
        if not room:
            return
        off = y * 72
        row = bytes(row72[:72])
        with room.lock:
            room.last_rx = time.monotonic()
            if room.fb[off:off + 72] != row:
                room.fb[off:off + 72] = row
                room.dirty_seq += 1
                room._ws_dirty[y] = row
        room.flush_ws_rows(force=(y >= 212))

    def close_for_s3(self, s3_ref, reason: str = "Host ended session"):
        sid = id(s3_ref)
        with self.lock:
            room = self.by_s3.pop(sid, None)
            if room:
                self.rooms.pop(room.code, None)
        if room:
            room.closed = True
            room.broadcast_json({"t": "closed", "reason": reason})


ASSIST_HUB = AssistHub()


# =========================================================================
# Stream 4 Unified Session: "vnc" (External VNC + UNOS Share + UNOS Assist)
# =========================================================================
class VncAssistSession:
    """Stream 4 backend for VNC.UAP (Tabs: VNC Client, Share Desktop, Join Assist)."""

    def __init__(self, emit_fn, user_fn, netfs=None, s3_ref=None):
        self.emit = emit_fn
        self.user_fn = user_fn
        self.netfs = netfs
        self.s3_ref = s3_ref
        self.closed = False
        self.rx_buf = bytearray()

        # Modes: "idle", "vnc", "host", "assist"
        self.mode = "idle"
        self.rmode = 0          # 0 = 1bpp Sharp (128x64), 1 = 2bpp 4-color (80x44)
        self.zoom = False
        self.vx = 0
        self.vy = 0
        self.prev_fb: bytes | None = None
        self.last_seq = -1

        # External VNC client
        self.vnc: _RfbClient | None = None
        # Remote Assist (hosting or viewing another UNOS)
        self.host_room: AssistRoom | None = None
        self.join_room: AssistRoom | None = None
        self.chat_sent = 0
        self.status_msg = "Ready (VNC / Assist)"
        self._last_btns = 0

    def _send_pkt(self, payload: bytes):
        if self.closed:
            return
        hdr = bytes([0xAA, len(payload) & 0xFF, (len(payload) >> 8) & 0xFF])
        raw = hdr + payload
        for off in range(0, len(raw), 44):
            self.emit(raw[off:off + 44])

    def _send_status(self, text: str | None = None):
        if text is not None:
            self.status_msg = text[:34]
        flags = (1 if self.zoom else 0) | ((self.rmode & 1) << 1)
        st_code = {"idle": 0, "vnc": 1, "host": 2, "assist": 3}.get(self.mode, 0)
        extra = 0
        if self.mode == "host" and self.host_room and not self.host_room.closed:
            extra = (1 if self.host_room.allow_control else 0) | ((min(15, self.host_room.helper_count())) << 1)
        elif self.mode == "assist" and self.join_room and not self.join_room.closed:
            extra = 1 if self.join_room.allow_control else 0
        msg_b = self.status_msg.encode("ascii", "ignore")[:34]
        self._send_pkt(bytes([0x01, st_code, flags, extra]) + msg_b)

    def _send_text(self, tag: int, text: str):
        tb = text.encode("ascii", "ignore")[:38]
        self._send_pkt(bytes([0x04, tag & 0xFF]) + tb)

    def _bm_path(self) -> pathlib.Path | None:
        u = self.user_fn() if self.user_fn else None
        if not u or self.netfs is None:
            return None
        try:
            return self.netfs.user_root(u) / ".unos_vnc.json"
        except Exception:
            return None

    def _load_bookmarks(self) -> list[str]:
        p = self._bm_path()
        if not p or not p.is_file():
            return []
        try:
            d = json.loads(p.read_text("utf-8", "ignore"))
            if isinstance(d, list):
                return [str(x)[:32] for x in d[:4]]
        except Exception:
            pass
        return []

    def _save_bookmark(self, target: str):
        p = self._bm_path()
        if not p:
            return
        bms = [x for x in self._load_bookmarks() if x != target]
        bms.insert(0, target[:32])
        try:
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(json.dumps(bms[:4]), "utf-8")
        except Exception:
            pass

    def _emit_bookmarks(self):
        bms = self._load_bookmarks()
        self._send_text(1, "|".join(bms) if bms else "")

    def _disconnect_active(self, keep_host: bool = False):
        if self.vnc:
            self.vnc.close()
            self.vnc = None
        if self.join_room:
            with self.join_room.lock:
                self.join_room.unos_helpers.discard(self)
            self.join_room = None
        if not keep_host and self.host_room:
            ASSIST_HUB.close_for_s3(self.s3_ref, "Host stopped sharing")
            self.host_room = None
        self.prev_fb = None
        self.last_seq = -1
        if not keep_host:
            self.mode = "idle"

    def _send_frame_delta(self, luma: bytes | bytearray, sw: int, sh: int, force_all: bool = False):
        if self.rmode == 0:
            cur = quantize_luma_to_1bpp(luma, sw, sh, self.zoom, self.vx, self.vy)
            rows, stride, op = 48, 16, 0x02
        else:
            cur = quantize_luma_to_2bpp(luma, sw, sh, self.zoom, self.vx, self.vy)
            rows, stride, op = 38, 20, 0x03
        prev = None if force_all else self.prev_fb
        if prev is not None and len(prev) != len(cur):
            prev = None
        dirty = []
        for y in range(rows):
            off = y * stride
            row = cur[off:off + stride]
            if prev is None or prev[off:off + stride] != row:
                dirty.append((y, row))
        self.prev_fb = cur
        if not dirty:
            self._send_status()
            return
        # Cap burst to keep UMX1 responsive; client polls on next tick for remaining rows
        max_rows = 24 if self.rmode == 0 else 18
        if len(dirty) > max_rows:
            # Mark unsent rows as un-synced in prev_fb so next poll sends them
            pf = bytearray(cur)
            for y, _ in dirty[max_rows:]:
                off = y * stride
                pf[off] ^= 0xFF
            self.prev_fb = bytes(pf)
            dirty = dirty[:max_rows]
        # Pack chunks of up to 4 rows per 0xAA frame (<= 85B)
        for i in range(0, len(dirty), 4):
            grp = dirty[i:i + 4]
            buf = bytearray([op, len(grp)])
            for y, row in grp:
                buf.append(y)
                buf.extend(row)
            self._send_pkt(bytes(buf))
        self._send_status()

    def _map_xy(self, dx: int, dy: int, sw: int, sh: int) -> tuple[int, int]:
        vw, vh = (128, 48) if self.rmode == 0 else (80, 38)
        if self.zoom:
            return max(0, min(sw - 1, self.vx + dx)), max(0, min(sh - 1, self.vy + dy))
        return max(0, min(sw - 1, (dx * sw) // vw)), max(0, min(sh - 1, (dy * sh) // vh))

    def _clamp_pan(self, sw: int, sh: int):
        vw, vh = (128, 48) if self.rmode == 0 else (80, 38)
        self.vx = max(0, min(max(0, sw - vw), self.vx))
        self.vy = max(0, min(max(0, sh - vh), self.vy))

    def on_open(self):
        # If this UNOS is already actively hosting Remote Assist in background, attach to it!
        if self.s3_ref:
            r = ASSIST_HUB.get_by_s3(self.s3_ref)
            if r and not r.closed:
                self.host_room = r
                self.mode = "host"
                self.status_msg = f"Code {r.code[:3]}-{r.code[3:]} ({r.helper_count()} hlpr)"
        self._emit_bookmarks()
        self._send_status()

    def on_data(self, data: bytes):
        self.rx_buf.extend(data)
        while b"\n" in self.rx_buf:
            idx = self.rx_buf.index(b"\n")
            line = bytes(self.rx_buf[:idx]).decode("latin1", "ignore").strip()
            del self.rx_buf[:idx + 1]
            if line:
                self._handle_cmd(line)

    def _handle_cmd(self, line: str):
        parts = line.split(" ")
        cmd = parts[0].upper()

        if cmd == "PING" or cmd == "POLL":
            self._poll()
        elif cmd == "BMLIST":
            self._emit_bookmarks()
            self._send_status()
        elif cmd == "VNC":
            # VNC host[:port] [password]
            target = parts[1].strip() if len(parts) > 1 else ""
            pw = " ".join(parts[2:]) if len(parts) > 2 else ""
            usr = self.user_fn() if self.user_fn else None
            if not user_has_vnc_perm(usr, self.netfs):
                self._send_status("Need unos.vnc admin perm")
                return
            host, port, err = parse_and_validate_vnc_target(target)
            if err:
                self._send_status(f"Err: {err}")
                return
            self._disconnect_active(keep_host=True)
            cli = _RfbClient(host, port, pw)
            try:
                cli.connect()
            except Exception as e:
                cli.close()
                self._send_status(f"VNC: {str(e)[:26]}")
                return
            self.vnc = cli
            self.mode = "vnc"
            self.zoom = False
            self.vx = self.vy = 0
            self.prev_fb = None
            self.last_seq = -1
            self._save_bookmark(f"{host}:{port}")
            self._emit_bookmarks()
            self.status_msg = f"VNC {cli.w}x{cli.h} {cli.name[:14]}"
            luma, sw, sh = cli.snapshot_luma()
            self._send_frame_delta(luma, sw, sh, force_all=True)

        elif cmd == "HOST":
            # Start or inspect Remote Assist hosting room for this UNOS
            if not self.s3_ref:
                self._send_status("Stream 3 unavailable")
                return
            self._disconnect_active(keep_host=True)
            usr = (self.user_fn() if self.user_fn else None) or "guest"
            room = ASSIST_HUB.create_or_get(self.s3_ref, usr)
            self.host_room = room
            self.mode = "host"
            self.chat_sent = 0
            self._send_text(2, room.code)
            self._send_status(f"Code {room.code[:3]}-{room.code[3:]} ({room.helper_count()} hlpr)")

        elif cmd == "STOPHOST":
            ASSIST_HUB.close_for_s3(self.s3_ref, "Host stopped sharing")
            self.host_room = None
            if self.mode == "host":
                self.mode = "idle"
            self._send_text(2, "")
            self._send_status("Sharing stopped")

        elif cmd == "JOIN":
            code = parts[1].strip() if len(parts) > 1 else ""
            room = ASSIST_HUB.get_by_code(code)
            if not room:
                self._send_status("Code not found")
                return
            if room.s3_ref is self.s3_ref:
                self._send_status("Cannot join own desktop")
                return
            self._disconnect_active(keep_host=True)
            self.join_room = room
            with room.lock:
                room.unos_helpers.add(self)
            self.mode = "assist"
            self.zoom = False
            self.vx = self.vy = 0
            self.prev_fb = None
            self.last_seq = -1
            self.chat_sent = 0
            ctrl = "CTRL" if room.allow_control else "VIEW"
            self.status_msg = f"Assist {room.host_user[:10]} [{ctrl}]"
            with room.lock:
                luma = unos_fb_to_luma(room.fb, room.ws_pal4, room.tb_pal4)
            self._send_frame_delta(luma, 288, 216, force_all=True)

        elif cmd == "DISC":
            self._disconnect_active(keep_host=True)
            self.mode = "host" if (self.host_room and not self.host_room.closed) else "idle"
            self._send_status("Disconnected")

        elif cmd == "RMODE":
            self.rmode = (self.rmode + 1) & 1
            self.prev_fb = None
            self._poll(force=True)

        elif cmd == "ZOOM":
            self.zoom = not self.zoom
            self.prev_fb = None
            if self.mode == "vnc" and self.vnc:
                self._clamp_pan(self.vnc.w, self.vnc.h)
            elif self.mode == "assist":
                self._clamp_pan(288, 216)
            self._poll(force=True)

        elif cmd == "PAN" and len(parts) >= 3:
            try:
                dx, dy = int(parts[1]), int(parts[2])
                self.vx += dx
                self.vy += dy
                if self.mode == "vnc" and self.vnc:
                    self._clamp_pan(self.vnc.w, self.vnc.h)
                elif self.mode == "assist":
                    self._clamp_pan(288, 216)
                self.prev_fb = None
                self._poll(force=True)
            except ValueError:
                pass

        elif cmd == "CLICK" and len(parts) >= 4:
            try:
                mx, my, btn = int(parts[1]), int(parts[2]), int(parts[3])
            except ValueError:
                return
            if self.mode == "vnc" and self.vnc and self.vnc.connected:
                rx, ry = self._map_xy(mx, my, self.vnc.w, self.vnc.h)
                # btn: 1=L-click, 2=R-click, 4=L-drag-move, 8=wheel-up, 16=wheel-dn
                if btn == 1:
                    self.vnc.send_pointer(1, rx, ry)
                    self.vnc.send_pointer(0, rx, ry)
                elif btn == 2:
                    self.vnc.send_pointer(4, rx, ry)
                    self.vnc.send_pointer(0, rx, ry)
                elif btn == 4:
                    self.vnc.send_pointer(1, rx, ry)
                elif btn == 8:
                    self.vnc.send_pointer(8, rx, ry)
                    self.vnc.send_pointer(0, rx, ry)
                elif btn == 16:
                    self.vnc.send_pointer(16, rx, ry)
                    self.vnc.send_pointer(0, rx, ry)
            elif self.mode == "assist" and self.join_room and not self.join_room.closed:
                rx, ry = self._map_xy(mx, my, 288, 216)
                if btn == 1:
                    self.join_room.inject_mouse(rx, ry, 1)
                    time.sleep(0.03)
                    self.join_room.inject_mouse(rx, ry, 0)
                elif btn == 2:
                    self.join_room.inject_mouse(rx, ry, 2)
                    time.sleep(0.03)
                    self.join_room.inject_mouse(rx, ry, 0)
                elif btn == 4:
                    self.join_room.inject_mouse(rx, ry, 1)
            self._poll()

        elif cmd == "KEY" and len(parts) >= 2:
            try:
                kv = int(parts[1])
                mods = int(parts[2]) if len(parts) >= 3 else 0
            except ValueError:
                return
            if self.mode == "vnc" and self.vnc and self.vnc.connected:
                ks = _unos_key_to_x11(kv)
                if ks:
                    self.vnc.tap_key(ks)
            elif self.mode == "assist" and self.join_room and not self.join_room.closed:
                self.join_room.inject_key(kv, mods)
            self._poll()

        elif cmd == "CAD":
            if self.mode == "vnc" and self.vnc and self.vnc.connected:
                self.vnc.send_cad()
            self._poll()

        elif cmd == "WINKEY":
            if self.mode == "vnc" and self.vnc and self.vnc.connected:
                self.vnc.tap_key(0xFFEB)  # Super_L
            self._poll()

        elif cmd == "CHAT":
            msg = line[5:].strip() if len(line) > 5 else ""
            usr = (self.user_fn() if self.user_fn else None) or "guest"
            room = self.host_room if self.mode == "host" else self.join_room
            if room and not room.closed and msg:
                room.post_chat(usr, msg)
            self._poll()

    def _poll(self, force: bool = False):
        if self.mode == "vnc":
            if not self.vnc or not self.vnc.connected:
                err = self.vnc.err if self.vnc else "Closed"
                self._disconnect_active(keep_host=True)
                self._send_status(f"VNC ended: {err[:20]}")
                return
            if force or self.vnc.frame_seq != self.last_seq or self.prev_fb is None:
                self.last_seq = self.vnc.frame_seq
                luma, sw, sh = self.vnc.snapshot_luma()
                self._send_frame_delta(luma, sw, sh, force_all=force)
            else:
                self._send_status()

        elif self.mode == "assist":
            r = self.join_room
            if not r or r.closed:
                self._disconnect_active(keep_host=True)
                self._send_status("Host ended session")
                return
            ctrl = "CTRL" if r.allow_control else "VIEW"
            self.status_msg = f"Assist {r.host_user[:10]} [{ctrl}]"
            with r.lock:
                seq = r.dirty_seq
                chat_snap = list(r.chat)
                luma = unos_fb_to_luma(r.fb, r.ws_pal4, r.tb_pal4) if (force or seq != self.last_seq or self.prev_fb is None) else None
            if len(chat_snap) > self.chat_sent:
                snd, m = chat_snap[-1]
                self.chat_sent = len(chat_snap)
                self._send_text(3, f"{snd}: {m}")
            if luma is not None:
                self.last_seq = seq
                self._send_frame_delta(luma, 288, 216, force_all=force)
            else:
                self._send_status()

        elif self.mode == "host":
            r = self.host_room
            if not r or r.closed:
                self.host_room = None
                self.mode = "idle"
                self._send_text(2, "")
                self._send_status("Sharing stopped")
                return
            with r.lock:
                chat_snap = list(r.chat)
            if len(chat_snap) > self.chat_sent:
                snd, m = chat_snap[-1]
                self.chat_sent = len(chat_snap)
                self._send_text(3, f"{snd}: {m}")
            self._send_text(2, r.code)
            ctrl = "CTRL" if r.allow_control else "VIEW"
            self._send_status(f"Code {r.code[:3]}-{r.code[3:]} {ctrl} ({r.helper_count()}h)")
        else:
            self._send_status()

    def close(self):
        self.closed = True
        # IMPORTANT: Do NOT close host_room when VNC.UAP closes!
        # The host can close/minimize VNC.UAP and keep sharing their desktop in the background
        # until they click Stop, press Shift+Esc, or disconnect UNOS!
        self._disconnect_active(keep_host=True)


# =========================================================================
# Web Browser Helper WebSocket Handler (/assist/ws on WsRadioServer :8446)
# =========================================================================
def handle_assist_ws_client(conn: socket.socket, ws_recv_frame, ws_send_frame, stop_ev: threading.Event):
    """Serve a web browser Remote Assistance helper on /assist/ws."""
    send_lock = threading.Lock()
    joined_room: AssistRoom | None = None
    helper_rec: dict | None = None
    helper_name = "WebHelper"

    def send_json(obj: dict):
        data = json.dumps(obj, separators=(",", ":")).encode("utf-8")
        with send_lock:
            ws_send_frame(conn, 0x01, data)

    def send_bin(data: bytes):
        with send_lock:
            ws_send_frame(conn, 0x02, data)

    try:
        send_json({"t": "hello", "ver": 1})
        while not stop_ev.is_set():
            rdy, _, _ = select.select([conn], [], [], 0.25)
            if not rdy:
                continue
            conn.settimeout(2.0)
            fr = ws_recv_frame(conn)
            if fr is None:
                break
            op, msg = fr
            if op == 0x08:
                break
            if op == 0x09:
                with send_lock:
                    ws_send_frame(conn, 0x0A, msg)
                continue
            if op != 0x01:
                continue
            try:
                req = json.loads(msg.decode("utf-8", "ignore"))
            except Exception:
                continue
            t = req.get("t", "")
            if t == "join":
                code = str(req.get("code", ""))
                helper_name = str(req.get("name", "WebHelper")).strip()[:12] or "WebHelper"
                room = ASSIST_HUB.get_by_code(code)
                if not room:
                    send_json({"t": "err", "msg": "Invalid or expired 6-digit code."})
                    continue
                if joined_room and helper_rec:
                    with joined_room.lock:
                        if helper_rec in joined_room.ws_helpers:
                            joined_room.ws_helpers.remove(helper_rec)
                joined_room = room
                helper_rec = {"send_json": send_json, "send_bin": send_bin, "name": helper_name}
                with room.lock:
                    room.ws_helpers.append(helper_rec)
                    fb_snap = bytes(room.fb)
                    ws_p = bytes(room.ws_pal4)
                    tb_p = bytes(room.tb_pal4)
                    ctrl = room.allow_control
                    chat_hist = list(room.chat)
                    h_user = room.host_user
                send_json({
                    "t": "joined",
                    "code": room.code,
                    "host": h_user,
                    "ctrl": ctrl,
                    "ws": list(ws_p),
                    "tb": list(tb_p),
                    "chat": [{"from": s, "msg": m} for s, m in chat_hist],
                })
                send_bin(bytes([0x01]) + ws_p + tb_p + fb_snap)
                room.post_chat("System", f"{helper_name} joined via web")
            elif t == "mouse" and joined_room and not joined_room.closed:
                joined_room.inject_mouse(req.get("x", 0), req.get("y", 0), req.get("b", 0))
            elif t == "key" and joined_room and not joined_room.closed:
                joined_room.inject_key(req.get("k", 0), req.get("m", 0))
            elif t == "chat" and joined_room and not joined_room.closed:
                joined_room.post_chat(helper_name, str(req.get("msg", "")))
            elif t == "leave":
                break
    except Exception:
        pass
    finally:
        if joined_room and helper_rec:
            with joined_room.lock:
                if helper_rec in joined_room.ws_helpers:
                    joined_room.ws_helpers.remove(helper_rec)
            if not joined_room.closed:
                joined_room.post_chat("System", f"{helper_name} left")
