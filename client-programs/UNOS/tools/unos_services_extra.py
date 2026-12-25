#!/usr/bin/env python3
"""UNOS Build 7 Extended Server Services (pure Python stdlib, imported by unos_radio_server.py).

Provides:
  1. Instant 288x216 PNG Screenshot Encoder & H:/SHOTS/ Saver (Stream 3 'C'/'c')
  2. Live Weather, 5-Day Forecast, NWS Alerts & 64x40 4-Color Radar (Stream 4 'weather')
  3. Retro Teletext / Ceefax 80-Col Viewer P100-P600 (Stream 4 'tui:teletext')
  4. UzeMail Offline SQLite Inbox & Taskbar Unread Badge (Stream 4 'tui:mail')
  5. Chiptune / MOD Background Jukebox Synth & Controller (Stream 4 'jukebox' + Stream 1 APU)
  6. Z-Machine / Interactive Fiction Engine (3 full adventures + .z3/.z5 loader, 'tui:zmachine')
  7. Curated Public Telnet BBS Directory & Live ANSI/VT100 Dialer (Stream 4 'tui:bbs')
"""
from __future__ import annotations

import collections
import datetime
import html
import json
import math
import os
import pathlib
import random
import re
import select
import shutil
import socket
import sqlite3
import struct
import subprocess
import threading
import time
import urllib.parse
import urllib.request
import xml.etree.ElementTree as ET
import zlib


# =========================================================================
# Shared Helpers (TUI80 framing, HTTP fetch w/ TTL cache, pure-Python PNG)
# =========================================================================
_HTTP_CACHE: dict[str, tuple[float, bytes]] = {}
_HTTP_LOCK = threading.Lock()


def _http_get(url: str, ttl: float = 300.0, timeout: float = 4.5, ua: str = "UNOS-Hub/7.0 (https://uzenet.us)") -> bytes | None:
    now = time.monotonic()
    with _HTTP_LOCK:
        hit = _HTTP_CACHE.get(url)
        if hit and (now - hit[0]) < ttl:
            return hit[1]
    try:
        req = urllib.request.Request(url, headers={"User-Agent": ua, "Accept": "*/*"})
        with urllib.request.urlopen(req, timeout=timeout) as r:
            data = r.read(524288)
        with _HTTP_LOCK:
            if len(_HTTP_CACHE) > 256:
                _HTTP_CACHE.clear()
            _HTTP_CACHE[url] = (now, data)
        return data
    except Exception:
        return None


def _http_json(url: str, ttl: float = 300.0, timeout: float = 4.5, ua: str = "UNOS-Hub/7.0 (https://uzenet.us)") -> dict | list | None:
    raw = _http_get(url, ttl=ttl, timeout=timeout, ua=ua)
    if not raw:
        return None
    try:
        return json.loads(raw.decode("utf-8", "ignore"))
    except Exception:
        return None


def _wrap_text(text: str, width: int = 76) -> list[str]:
    out: list[str] = []
    for para in text.splitlines():
        words = para.split()
        if not words:
            out.append("")
            continue
        cur = ""
        for w in words:
            if not cur:
                cur = w[:width]
            elif len(cur) + 1 + len(w) <= width:
                cur += " " + w
            else:
                out.append(cur)
                cur = w[:width]
        if cur:
            out.append(cur)
    return out


_KEY_UP = (0x1A, 0x01, 0x81)
_KEY_DOWN = (0x1C, 0x02, 0x82)
_KEY_LEFT = (0x1D, 0x03, 0x83)
_KEY_RIGHT = (0x1E, 0x04, 0x84)


class Tui80Base:
    """Common 80x23 binary-framed TUI80 helper matching apps/tui80_client.h."""

    def __init__(self, send_raw_fn, get_user_fn, on_quit_fn, bg: int = 0x00, fg: int = 0xFF):
        self._send_raw = send_raw_fn
        self._get_user = get_user_fn
        self._on_quit = on_quit_fn
        self.bg = bg
        self.fg = fg
        self.prev = [""] * 23
        self.in_buf = bytearray()
        self.closed = False

    def _user(self) -> str | None:
        return self._get_user()

    def _uname(self) -> str:
        return (self._get_user() or "Guest")[:12]

    def _emit_screen(self, rows: list[str], full: bool = False, cur: tuple[int, int] = (255, 0)):
        if self.closed:
            return
        pkt = bytearray()
        if full:
            pkt += bytes([2, self.bg & 0xFF, self.fg & 0xFF, 1])
            self.prev = [""] * 23
        for r in range(23):
            s = (rows[r] if r < len(rows) else "").encode("ascii", "replace")[:80].decode("ascii")
            s_pad = s.ljust(80)
            if full or s_pad != self.prev[r]:
                self.prev[r] = s_pad
                trimmed = s.rstrip()
                # If clearing previously non-empty cells on incremental update, send padded spaces
                out_s = trimmed if full else s_pad.rstrip()
                if not full and len(out_s) < 80:
                    out_s = s_pad
                b = out_s.encode("ascii", "replace")[:80]
                pkt += bytes([3, r, len(b)]) + b
        pkt += bytes([4, cur[0] & 0xFF, cur[1] & 0xFF])
        self._send_raw(bytes(pkt))

    def _quit(self):
        if self.closed:
            return
        self.closed = True
        self._send_raw(bytes([6]))
        if self._on_quit:
            self._on_quit()

    def handle_input(self, data: bytes):
        self.in_buf.extend(data)
        while self.in_buf and not self.closed:
            op = self.in_buf[0]
            if op == ord("K"):
                if len(self.in_buf) < 2:
                    break
                k = self.in_buf[1]
                del self.in_buf[:2]
                self.on_key(k)
            elif op == ord("P"):
                if len(self.in_buf) < 2:
                    break
                p = self.in_buf[1]
                del self.in_buf[:2]
                self.on_pad(p)
            elif op == ord("M"):
                if len(self.in_buf) < 3:
                    break
                r, c = self.in_buf[1], self.in_buf[2]
                del self.in_buf[:3]
                self.on_click(r, c)
            else:
                del self.in_buf[:1]

    def on_key(self, k: int):
        pass

    def on_pad(self, p: int):
        if p & 1:
            self.on_key(0x1A)  # Up
        elif p & 2:
            self.on_key(0x1C)  # Down
        elif p & 4:
            self.on_key(0x1D)  # Left
        elif p & 8:
            self.on_key(0x1E)  # Right

    def on_click(self, r: int, c: int):
        pass


# =========================================================================
# 1. Instant 288x216 RGB PNG Screenshot Encoder & H:/SHOTS/ Saver
# =========================================================================
def _png_chunk(tag: bytes, payload: bytes) -> bytes:
    crc = zlib.crc32(tag + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + tag + payload + struct.pack(">I", crc)


def _rgb332_to_rgb888(c: int) -> tuple[int, int, int]:
    r = ((c & 0x07) * 255) // 7
    g = (((c >> 3) & 0x07) * 255) // 7
    b = (((c >> 6) & 0x03) * 255) // 3
    return r, g, b


def encode_unos_png(ws_pal4: bytes, tb_pal4: bytes, fb_2bpp: bytes, width: int = 288, height: int = 216) -> bytes:
    """Convert UNOS 288x216 2bpp (72 B/row) framebuffer + 4+4 RGB332 palettes into a valid RGB PNG."""
    ws = [_rgb332_to_rgb888(ws_pal4[i]) for i in range(4)]
    tb = [_rgb332_to_rgb888(tb_pal4[i]) for i in range(4)]
    stride = width // 4
    raw_rows = bytearray()
    for y in range(height):
        raw_rows.append(0)  # PNG filter type 0 (None)
        pal = ws if y < 200 else tb
        base = y * stride
        for bx in range(stride):
            b = fb_2bpp[base + bx] if (base + bx) < len(fb_2bpp) else 0
            r0, g0, b0 = pal[(b >> 6) & 3]
            r1, g1, b1 = pal[(b >> 4) & 3]
            r2, g2, b2 = pal[(b >> 2) & 3]
            r3, g3, b3 = pal[b & 3]
            raw_rows.extend((r0, g0, b0, r1, g1, b1, r2, g2, b2, r3, g3, b3))
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    idat = zlib.compress(bytes(raw_rows), level=6)
    return b"\x89PNG\r\n\x1a\n" + _png_chunk(b"IHDR", ihdr) + _png_chunk(b"IDAT", idat) + _png_chunk(b"IEND", b"")


def save_unos_screenshot(user: str | None, netfs, ws_pal4: bytes, tb_pal4: bytes, fb_2bpp: bytes) -> tuple[bool, str]:
    """Encode screenshot PNG and save to H:/SHOTS/ (or S:/SHOTS/ for guest)."""
    png = encode_unos_png(ws_pal4, tb_pal4, fb_2bpp)
    ts = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%d_%H%M%S")
    fname = f"SHOT_{ts}.png"
    if netfs is None:
        return False, "NetFS unavailable for screenshot"
    try:
        if user:
            drv, _b, ddir, _r = netfs.resolve_path(user, "H", "", "SHOTS")
            ddir.mkdir(parents=True, exist_ok=True)
            drv, _b, tgt, _r = netfs.resolve_path(user, "H", "SHOTS", fname)
            netfs.write_bytes(user, drv, tgt, png, append=False)
            return True, f"Saved H:/SHOTS/{fname} ({len(png)}B)"
        else:
            # Guest: store latest preview in shared dir if writable, else notify
            gdir = netfs.shared_dir / "SHOTS"
            gdir.mkdir(parents=True, exist_ok=True)
            (gdir / "GUEST_SHOT.png").write_bytes(png)
            return True, f"Saved S:/SHOTS/GUEST_SHOT.png ({len(png)}B; login for H:/)"
    except Exception as exc:
        return False, f"Shot err: {str(exc)[:40]}"


# =========================================================================
# 2. Pure-Python PNG Decoder (for RainViewer Radar Tiles) + WeatherSession
# =========================================================================
def _paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    return b if pb <= pc else c


def _decode_png_rgba(data: bytes) -> tuple[int, int, bytearray] | None:
    """Minimal pure-Python stdlib PNG decoder returning (w, h, rgba_bytes) for 8-bit PNGs."""
    if len(data) < 33 or data[:8] != b"\x89PNG\r\n\x1a\n":
        return None
    pos = 8
    w = h = bd = ct = 0
    plte = b""
    trns = b""
    idat = bytearray()
    while pos + 8 <= len(data):
        ln = struct.unpack_from(">I", data, pos)[0]
        tag = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + ln]
        pos += 12 + ln
        if tag == b"IHDR" and len(chunk) >= 13:
            w, h, bd, ct, _cm, _fm, il = struct.unpack(">IIBBBBB", chunk[:13])
            if bd != 8 or il != 0 or w > 1024 or h > 1024:
                return None
        elif tag == b"PLTE":
            plte = chunk
        elif tag == b"tRNS":
            trns = chunk
        elif tag == b"IDAT":
            idat.extend(chunk)
        elif tag == b"IEND":
            break
    if not w or not h or not idat:
        return None
    bpp_map = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}
    bpp = bpp_map.get(ct)
    if not bpp:
        return None
    try:
        raw = zlib.decompress(bytes(idat))
    except Exception:
        return None
    stride = w * bpp
    if len(raw) < h * (stride + 1):
        return None
    prev = bytearray(stride)
    out = bytearray(w * h * 4)
    idx = 0
    for y in range(h):
        ft = raw[idx]
        idx += 1
        cur = bytearray(raw[idx:idx + stride])
        idx += stride
        if ft == 1:
            for i in range(bpp, stride):
                cur[i] = (cur[i] + cur[i - bpp]) & 0xFF
        elif ft == 2:
            for i in range(stride):
                cur[i] = (cur[i] + prev[i]) & 0xFF
        elif ft == 3:
            for i in range(stride):
                a = cur[i - bpp] if i >= bpp else 0
                cur[i] = (cur[i] + ((a + prev[i]) >> 1)) & 0xFF
        elif ft == 4:
            for i in range(stride):
                a = cur[i - bpp] if i >= bpp else 0
                b = prev[i]
                c = prev[i - bpp] if i >= bpp else 0
                cur[i] = (cur[i] + _paeth(a, b, c)) & 0xFF
        prev = cur
        o = y * w * 4
        if ct == 6:
            out[o:o + w * 4] = cur
        elif ct == 2:
            for x in range(w):
                out[o + x * 4:o + x * 4 + 4] = bytes((cur[x * 3], cur[x * 3 + 1], cur[x * 3 + 2], 255))
        elif ct == 3:
            for x in range(w):
                pi = cur[x]
                r = plte[pi * 3] if pi * 3 + 2 < len(plte) else 0
                g = plte[pi * 3 + 1] if pi * 3 + 2 < len(plte) else 0
                b = plte[pi * 3 + 2] if pi * 3 + 2 < len(plte) else 0
                a = trns[pi] if pi < len(trns) else 255
                out[o + x * 4:o + x * 4 + 4] = bytes((r, g, b, a))
        elif ct == 0:
            for x in range(w):
                v = cur[x]
                out[o + x * 4:o + x * 4 + 4] = bytes((v, v, v, 255))
        elif ct == 4:
            for x in range(w):
                v, a = cur[x * 2], cur[x * 2 + 1]
                out[o + x * 4:o + x * 4 + 4] = bytes((v, v, v, a))
    return w, h, out


_WMO_MAP: dict[int, tuple[int, str]] = {
    0: (0, "Clear Sky"),
    1: (0, "Mostly Clear"),
    2: (1, "Partly Cloudy"),
    3: (2, "Overcast"),
    45: (2, "Fog"),
    48: (2, "Rime Fog"),
    51: (3, "Light Drizzle"),
    53: (3, "Drizzle"),
    55: (3, "Dense Drizzle"),
    61: (3, "Light Rain"),
    63: (3, "Rain"),
    65: (3, "Heavy Rain"),
    66: (3, "Freezing Rain"),
    67: (3, "Heavy Frz Rain"),
    71: (4, "Light Snow"),
    73: (4, "Snow"),
    75: (4, "Heavy Snow"),
    77: (4, "Snow Grains"),
    80: (3, "Rain Showers"),
    81: (3, "Mod Showers"),
    82: (3, "Violent Rain"),
    85: (4, "Snow Showers"),
    86: (4, "Heavy Snow Shwr"),
    95: (5, "Thunderstorm"),
    96: (5, "T-Storm Hail"),
    99: (5, "Severe Storm"),
}

_UK_PC_RE = re.compile(r"^[A-Z]{1,2}\d[A-Z\d]?\s*\d[A-Z]{2}$", re.I)
_US_ZIP_RE = re.compile(r"^\d{5}$")


def geocode_location(query: str) -> dict | None:
    """Resolve US ZIP, UK postcode, or city name -> {lat, lon, label, country}."""
    q = query.strip()
    if not q:
        return None
    # 1. US 5-digit ZIP
    if _US_ZIP_RE.match(q):
        d = _http_json(f"https://api.zippopotam.us/us/{q}", ttl=86400.0)
        if isinstance(d, dict) and d.get("places"):
            p = d["places"][0]
            city = p.get("place name", q)
            st = p.get("state abbreviation", "")
            return {
                "lat": float(p["latitude"]),
                "lon": float(p["longitude"]),
                "label": f"{city}, {st} {q}"[:25],
                "country": "US",
                "query": q,
            }
    # 2. UK Postcode
    if _UK_PC_RE.match(q):
        pc_clean = re.sub(r"\s+", "", q).upper()
        d = _http_json(f"https://api.postcodes.io/postcodes/{urllib.parse.quote(pc_clean)}", ttl=86400.0)
        if isinstance(d, dict) and d.get("status") == 200 and d.get("result"):
            r = d["result"]
            lbl = r.get("admin_district") or r.get("parish") or r.get("region") or pc_clean
            return {
                "lat": float(r["latitude"]),
                "lon": float(r["longitude"]),
                "label": f"{lbl}, UK"[:25],
                "country": "GB",
                "query": q.upper(),
            }
    # 3. Open-Meteo Geocoding API (cities, UK outward codes, global)
    url = "https://geocoding-api.open-meteo.com/v1/search?count=1&language=en&format=json&name=" + urllib.parse.quote(q)
    d = _http_json(url, ttl=86400.0)
    if isinstance(d, dict) and d.get("results"):
        r = d["results"][0]
        cc = str(r.get("country_code") or "")
        adm = str(r.get("admin1") or "")
        nm = str(r.get("name") or q)
        if cc == "US" and adm:
            lbl = f"{nm}, {adm[:2].upper()}"
        elif cc:
            lbl = f"{nm}, {cc}"
        else:
            lbl = nm
        return {
            "lat": float(r["latitude"]),
            "lon": float(r["longitude"]),
            "label": lbl[:25],
            "country": cc,
            "query": q,
        }
    return None


def fetch_weather_bundle(lat: float, lon: float, unit_c: bool = False, country: str = "") -> dict | None:
    tu = "celsius" if unit_c else "fahrenheit"
    wu = "kmh" if unit_c else "mph"
    url = (
        f"https://api.open-meteo.com/v1/forecast?latitude={lat:.4f}&longitude={lon:.4f}"
        f"&current=temperature_2m,relative_humidity_2m,apparent_temperature,weather_code,wind_speed_10m,precipitation,surface_pressure"
        f"&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max"
        f"&temperature_unit={tu}&wind_speed_unit={wu}&timezone=auto&forecast_days=5"
    )
    d = _http_json(url, ttl=600.0)
    if not isinstance(d, dict) or "current" not in d:
        return None
    cur = d["current"]
    wmo = int(cur.get("weather_code", 0) or 0)
    icon_id, cond = _WMO_MAP.get(wmo, (2, "Cloudy"))
    temp = int(round(float(cur.get("temperature_2m", 0.0))))
    feels = int(round(float(cur.get("apparent_temperature", temp))))
    hum = int(round(float(cur.get("relative_humidity_2m", 0.0))))
    wind = int(round(float(cur.get("wind_speed_10m", 0.0))))
    pres = int(round(float(cur.get("surface_pressure", 1013.0))))
    u_ch = "C" if unit_c else "F"
    w_ch = "kph" if unit_c else "mph"
    daily = d.get("daily") or {}
    times = daily.get("time") or []
    t_hi = daily.get("temperature_2m_max") or []
    t_lo = daily.get("temperature_2m_min") or []
    w_codes = daily.get("weather_code") or []
    p_probs = daily.get("precipitation_probability_max") or []
    f_rows = []
    for i in range(min(5, len(times))):
        try:
            dt = datetime.date.fromisoformat(times[i])
            dow = dt.strftime("%a")
        except Exception:
            dow = f"D+{i}"
        lo = int(round(float(t_lo[i]))) if i < len(t_lo) else temp
        hi = int(round(float(t_hi[i]))) if i < len(t_hi) else temp
        _, dc = _WMO_MAP.get(int(w_codes[i] or 0) if i < len(w_codes) else 0, (2, "Cloudy"))
        pp = int(p_probs[i] or 0) if i < len(p_probs) else 0
        f_rows.append(f"{dow} {lo:3d}/{hi:3d}{u_ch} {pp:2d}% {dc[:10]}")
    hi0 = int(round(float(t_hi[0]))) if t_hi else temp
    lo0 = int(round(float(t_lo[0]))) if t_lo else temp
    pp0 = int(p_probs[0] or 0) if p_probs else 0
    alert = ""
    if country == "US":
        ad = _http_json(
            f"https://api.weather.gov/alerts/active?point={lat:.4f},{lon:.4f}",
            ttl=600.0,
            timeout=2.5,
            ua="(uzenet.us, admin@uzenet.us)",
        )
        if isinstance(ad, dict) and ad.get("features"):
            ev = (ad["features"][0].get("properties") or {}).get("event") or ""
            if ev:
                alert = f"! {ev[:24]}"
    return {
        "icon_id": icon_id,
        "temp": temp,
        "temp_str": f"{temp}{u_ch}",
        "cond": cond,
        "det1": f"Hum:{hum}% Feel:{feels}{u_ch} Wnd:{wind}{w_ch}"[:27],
        "det2": f"Hi:{hi0} Lo:{lo0} Pop:{pp0}% {pres}hPa"[:27],
        "alert": alert,
        "forecast": f_rows,
    }


def _render_radar_64x40(lat: float, lon: float) -> list[bytes]:
    """Fetch RainViewer live precipitation tile centered on (lat, lon) -> 40 rows x 16 bytes (64x40 2bpp).
    Palette mapping matching WEATHER.UAP: 1=Clear (white), 2=Light (gray), 3=Moderate (accent), 0=Heavy (black).
    """
    RW, RH = 64, 40
    grid = [[1 for _ in range(RW)] for _ in range(RH)]
    loaded = False
    try:
        meta = _http_json("https://api.rainviewer.com/public/weather-maps.json", ttl=300.0, timeout=3.0)
        past = ((meta or {}).get("radar") or {}).get("past") or []
        if past:
            path = past[-1]["path"]
            zoom = 6
            n = 2 ** zoom
            fx = (lon + 180.0) / 360.0 * n
            lat_r = math.radians(max(-85.0, min(85.0, lat)))
            fy = (1.0 - math.log(math.tan(lat_r) + 1.0 / math.cos(lat_r)) / math.pi) / 2.0 * n
            tx, ty = int(fx), int(fy)
            px_c = int((fx - tx) * 256)
            py_c = int((fy - ty) * 256)
            tile_url = f"https://tilecache.rainviewer.com{path}/256/{zoom}/{tx}/{ty}/2/1_1.png"
            png_raw = _http_get(tile_url, ttl=300.0, timeout=3.5)
            dec = _decode_png_rgba(png_raw) if png_raw else None
            if dec is not None:
                tw, th, rgba = dec
                loaded = True
                for gy in range(RH):
                    sy = max(0, min(th - 1, py_c + (gy - RH // 2) * 3))
                    for gx in range(RW):
                        sx = max(0, min(tw - 1, px_c + (gx - RW // 2) * 2))
                        off = (sy * tw + sx) * 4
                        r, g, b, a = rgba[off], rgba[off + 1], rgba[off + 2], rgba[off + 3]
                        if a < 32:
                            grid[gy][gx] = 1
                        elif r > 180 and g < 120:
                            grid[gy][gx] = 0  # heavy red/magenta
                        elif r > 140 or g > 170:
                            grid[gy][gx] = 3  # moderate yellow/green
                        else:
                            grid[gy][gx] = 2  # light rain/blue
    except Exception:
        loaded = False

    # Draw subtle concentric range ring (~100 km) & compass dots so radar always looks crisp
    cx, cy = RW // 2, RH // 2
    for ang in range(0, 360, 12):
        rad = math.radians(ang)
        rx = int(round(cx + 15.0 * math.cos(rad)))
        ry = int(round(cy + 14.0 * math.sin(rad)))
        if 0 <= rx < RW and 0 <= ry < RH and grid[ry][rx] == 1:
            grid[ry][rx] = 2
    if not loaded:
        # Mark outer ticks if offline
        for gx in (cx - 24, cx + 24):
            if 0 <= gx < RW:
                grid[cy][gx] = 2

    rows: list[bytes] = []
    for y in range(RH):
        row = bytearray(RW // 4)
        for bx in range(RW // 4):
            c0 = grid[y][bx * 4] & 3
            c1 = grid[y][bx * 4 + 1] & 3
            c2 = grid[y][bx * 4 + 2] & 3
            c3 = grid[y][bx * 4 + 3] & 3
            row[bx] = (c0 << 6) | (c1 << 4) | (c2 << 2) | c3
        rows.append(bytes(row))
    return rows


def _wx_prefs_path(user: str | None, netfs) -> pathlib.Path | None:
    if not user or netfs is None:
        return None
    try:
        return netfs.user_root(user) / ".unos_wx.json"
    except Exception:
        return None


def get_user_saved_wx_temp(user: str | None, netfs) -> int | None:
    """Quick cached temperature lookup for taskbar Stream 2 'W' badge on login."""
    p = _wx_prefs_path(user, netfs)
    if p is None or not p.is_file():
        return None
    try:
        cfg = json.loads(p.read_text(encoding="utf-8", errors="ignore"))
        lat, lon = float(cfg["lat"]), float(cfg["lon"])
        unit_c = bool(cfg.get("unit_c", False))
        wx = fetch_weather_bundle(lat, lon, unit_c=unit_c, country=str(cfg.get("country", "")))
        if wx is not None:
            return max(-99, min(125, int(wx["temp"])))
    except Exception:
        pass
    return None


class WeatherSession:
    """Handles Stream 4 'weather' target for WEATHER.UAP."""

    DEFAULT_LOC = {"lat": 41.8781, "lon": -87.6298, "label": "Chicago, IL 60601", "country": "US", "query": "60601"}

    def __init__(self, send_raw_fn, get_user_fn, netfs):
        self._send_raw = send_raw_fn
        self._get_user = get_user_fn
        self._netfs = netfs
        self.loc = dict(self.DEFAULT_LOC)
        self.unit_c = False
        self._load_saved()

    def _load_saved(self):
        p = _wx_prefs_path(self._get_user(), self._netfs)
        if p and p.is_file():
            try:
                cfg = json.loads(p.read_text(encoding="utf-8", errors="ignore"))
                if "lat" in cfg and "lon" in cfg:
                    self.loc = cfg
                    self.unit_c = bool(cfg.get("unit_c", False))
            except Exception:
                pass

    def _save_pref(self):
        p = _wx_prefs_path(self._get_user(), self._netfs)
        if p:
            try:
                data = dict(self.loc)
                data["unit_c"] = self.unit_c
                p.write_text(json.dumps(data), encoding="utf-8")
            except Exception:
                pass

    def _send_weather(self):
        wx = fetch_weather_bundle(self.loc["lat"], self.loc["lon"], unit_c=self.unit_c, country=self.loc.get("country", ""))
        if not wx:
            self._send_raw(f"L{self.loc['label']}\nN2 0 --|Offline\nDWeather API timeout\nWCheck network\nA\n".encode("ascii", "replace"))
            return
        lines = [
            f"L{self.loc['label']}",
            f"N{wx['icon_id']} {wx['temp']} {wx['temp_str']}|{wx['cond']}",
            f"D{wx['det1']}",
            f"W{wx['det2']}",
            f"A{wx['alert']}",
        ]
        for i, fr in enumerate(wx["forecast"][:5]):
            lines.append(f"F{i}{fr}")
        self._send_raw(("\n".join(lines) + "\n").encode("ascii", "replace"))

    def handle_cmd(self, line: str):
        cmd = line.strip()
        if not cmd:
            return
        if cmd[0] == "R":
            def _do_radar():
                rows = _render_radar_64x40(self.loc["lat"], self.loc["lon"])
                buf = bytearray()
                for y, row in enumerate(rows):
                    buf += b"\xFE\xCA" + bytes([y]) + row
                self._send_raw(bytes(buf))
            threading.Thread(target=_do_radar, daemon=True).start()
            return
        if cmd[0] == "G":
            parts = cmd.split()
            if len(parts) >= 2:
                self.unit_c = (parts[1].upper() == "C")
            self._load_saved()
            threading.Thread(target=self._send_weather, daemon=True).start()
            return
        if cmd[0] == "Q":
            parts = cmd.split(" ", 2)
            if len(parts) >= 3:
                self.unit_c = (parts[1].upper() == "C")
                q = parts[2].strip()
                def _do_q():
                    geo = geocode_location(q)
                    if geo:
                        self.loc = geo
                        self._save_pref()
                        self._send_weather()
                    else:
                        self._send_raw(f"LNot found: {q[:14]}\nN2 0 --|Bad ZIP/City\nDTry 90210 or SW1A 1AA\nWOr London / Tokyo\nA\n".encode("ascii", "replace"))
                threading.Thread(target=_do_q, daemon=True).start()


# =========================================================================
# 3. Retro Teletext / Ceefax 80-Column Viewer (P100-P600)
# =========================================================================
def _fetch_rss_headlines(url: str, limit: int = 8) -> list[tuple[str, str]]:
    raw = _http_get(url, ttl=300.0, timeout=4.0)
    if not raw:
        return []
    out: list[tuple[str, str]] = []
    try:
        root = ET.fromstring(raw)
        for item in root.findall(".//item")[:limit]:
            t = html.unescape((item.findtext("title") or "").strip())
            d = html.unescape(re.sub(r"<[^>]+>", "", (item.findtext("description") or "").strip()))
            if t:
                out.append((t, d))
    except Exception:
        pass
    return out


_TELETEXT_FACTS = [
    ("BBC Ceefax launched in 1974", "World's first teletext service, running 38 years until Oct 2012!"),
    ("Uzebox ATmega644 at 28.636 MHz", "Overclocked 8x NTSC colorburst for cycle-exact software video."),
    ("UNOS 4+4 Split-Palette Mode", "288x216 at 5 clocks/pixel: 4 workspace colors + 4 taskbar colors."),
    ("Teletext Page 100", "Across UK & Europe, P100 is always the main index; P300 is Sport."),
    ("ESP8266 Coprocessor Link", "Streams audio, live radar, 80-col TUI, and NetFS over 14.3 MHz SPI."),
    ("ISO-102 UK Keyboard", "Adds key 0x61 (\\|) and maps Shift+2 to \" and Shift+' to @."),
]


class Teletext80Session(Tui80Base):
    """BBC Ceefax / UzeText 80-column Teletext Viewer (P100-P600)."""

    VALID_PAGES = [100, 101, 102, 103, 300, 301, 400, 401, 500, 501, 600]

    def __init__(self, send_raw_fn, get_user_fn, on_quit_fn, netfs=None, live_fn=None, scores_fn=None):
        super().__init__(send_raw_fn, get_user_fn, on_quit_fn, bg=0x00, fg=0x3F)
        self._netfs = netfs
        self._live_fn = live_fn
        self._scores_fn = scores_fn
        self.page = 100
        self.digits = ""
        self.news: list[tuple[str, str]] = []
        self.sport: list[tuple[str, str]] = []
        self.wx_summary: list[str] = ["Loading UK & US weather..."]
        self.loaded = False

    def start(self):
        self.render(full=True)
        threading.Thread(target=self._refresh_feeds, daemon=True).start()

    def _refresh_feeds(self):
        n = _fetch_rss_headlines("https://feeds.bbci.co.uk/news/rss.xml", 8)
        if not n:
            n = _fetch_rss_headlines("https://hnrss.org/frontpage", 8)
        self.news = n or [("UzeText News Service", "RSS feed temporarily offline; try again soon.")]
        s = _fetch_rss_headlines("https://feeds.bbci.co.uk/sport/rss.xml", 8)
        if not s:
            s = _fetch_rss_headlines("https://www.espn.com/espn/rss/news", 8)
        self.sport = s or [("UzeText Sport", "Live sports feed temporarily offline.")]
        wx_lines = []
        cities = [("London, UK", 51.5074, -0.1278, True), ("New York, US", 40.7128, -74.0060, False),
                  ("Chicago, US", 41.8781, -87.6298, False), ("Tokyo, JP", 35.6762, 139.6503, True)]
        for nm, la, lo, uc in cities:
            b = fetch_weather_bundle(la, lo, unit_c=uc)
            if b:
                wx_lines.append(f"  {nm:<15} {b['temp_str']:>5}  {b['cond']:<16} {b['det1'][:26]}")
        p = _wx_prefs_path(self._user(), self._netfs)
        if p and p.is_file():
            try:
                cfg = json.loads(p.read_text(encoding="utf-8", errors="ignore"))
                b = fetch_weather_bundle(float(cfg["lat"]), float(cfg["lon"]), unit_c=bool(cfg.get("unit_c", False)))
                if b:
                    wx_lines.insert(0, f"* {cfg.get('label', 'Saved')[:15]:<15} {b['temp_str']:>5}  {b['cond']:<16} {b['det1'][:26]}")
            except Exception:
                pass
        self.wx_summary = wx_lines or ["  Weather data unavailable."]
        self.loaded = True
        self.render(full=False)

    def _goto(self, p: int):
        if p in self.VALID_PAGES:
            self.page = p
        else:
            # Snap to nearest valid page in that hundred
            cand = [x for x in self.VALID_PAGES if x // 100 == p // 100]
            self.page = cand[0] if cand else 100
        self.digits = ""
        self.render(full=False)

    def render(self, full: bool = False):
        now_s = datetime.datetime.now(datetime.timezone.utc).strftime("%a %d %b %H:%M UTC")
        pg_disp = (self.digits + "---")[:3] if self.digits else f"{self.page:03d}"
        rows = [""] * 23
        rows[0] = f" P{pg_disp}  UZETEXT TELETEXT  {self.page:03d}  {now_s:>36} "
        rows[1] = "=" * 80
        if self.page == 100:
            rows[2] = "  #####  #####  #####  #####  #####  #   #  #####     WELCOME TO UZETEXT!"
            rows[3] = "  #   #     #   #        #    #       # #     #       80-Column Ceefax Mode"
            rows[4] = "  #   #   ###   ####     #    ####     #      #       for UzenetOS (UNOS)"
            rows[5] = "  #   #  #      #        #    #       # #     #"
            rows[6] = "  #####  #####  #####    #    #####  #   #    #"
            rows[8] = "  MAIN INDEX (Type 3-digit page number, or click / press FastText key):"
            rows[10] = "    P101  World & Tech News Headlines          P400  UK/US & Local Weather"
            rows[11] = "    P102  In-Depth News Stories                P401  5-Day Weather Outlook"
            rows[12] = "    P103  Hacker News / Tech Digest            P500  UzeNet Live Players"
            rows[13] = "    P300  Sports Headlines & Scores            P501  UzeNet High Scores"
            rows[14] = "    P301  More Sport Stories                   P600  Retro & Uzebox Facts"
            rows[16] = "  TOP HEADLINE:"
            if self.news:
                rows[17] = "    " + self.news[0][0][:74]
                rows[18] = "    " + self.news[0][1][:74]
            else:
                rows[17] = "    Fetching live BBC / Hacker News headlines..."
        elif self.page in (101, 102, 103):
            rows[2] = f"  NEWS  (Page {self.page})  -- Live BBC / Tech Headlines"
            rows[3] = "-" * 80
            start = (self.page - 101) * 3
            r = 4
            for idx, (t, d) in enumerate(self.news[start:start + 3], start + 1):
                if r >= 20:
                    break
                rows[r] = f"  [{idx}] {t[:72]}"
                r += 1
                for wl in _wrap_text(d, 72)[:2]:
                    if r < 20:
                        rows[r] = "      " + wl
                        r += 1
                r += 1
        elif self.page in (300, 301):
            rows[2] = f"  SPORT (Page {self.page})  -- Live Sports Headlines"
            rows[3] = "-" * 80
            start = (self.page - 300) * 4
            r = 4
            for idx, (t, d) in enumerate(self.sport[start:start + 4], start + 1):
                if r >= 20:
                    break
                rows[r] = f"  [{idx}] {t[:72]}"
                r += 1
                if d and r < 20:
                    rows[r] = "      " + d[:72]
                    r += 1
                r += 1
        elif self.page in (400, 401):
            rows[2] = f"  WEATHER (Page {self.page})  -- UK, US & Personal Saved Location"
            rows[3] = "-" * 80
            for i, ln in enumerate(self.wx_summary[:12]):
                rows[5 + i] = ln[:78]
            rows[18] = "  Tip: Open Start -> Internet -> Weather for 5-Day Forecast & Live Radar!"
        elif self.page in (500, 501):
            if self.page == 500:
                rows[2] = "  UZENET LIVE (P500)  -- Online Players & Active Game Rooms"
                rows[3] = "-" * 80
                if self._live_fn:
                    total, plist = self._live_fn()
                    rows[4] = f"  Players currently online: {total}"
                    for i, (u, rid, badge) in enumerate(plist[:12]):
                        rows[6 + i] = f"    {u[:16]:<16}  ROM: {rid[:10]:<10}  [{badge}]"
                    if not plist:
                        rows[6] = "    No players currently in game rooms."
                else:
                    rows[5] = "  Live room bridge not connected."
            else:
                rows[2] = "  UZENET LEADERBOARDS (P501)  -- Official High Scores"
                rows[3] = "-" * 80
                sc = self._scores_fn() if self._scores_fn else []
                for i, ln in enumerate(sc[:14]):
                    rows[5 + i] = "  " + ln[:76]
                if not sc:
                    rows[6] = "  No scores recorded yet."
        elif self.page == 600:
            rows[2] = "  RETRO TELETEXT FACTS & UZEBOX TRIVIA (P600)"
            rows[3] = "-" * 80
            r = 4
            for title, body in _TELETEXT_FACTS:
                if r + 1 >= 20:
                    break
                rows[r] = f"  * {title}"
                rows[r + 1] = f"    {body}"
                r += 3

        rows[21] = "-" * 80
        rows[22] = " [R]News101  [G]Sport300  [Y]Weather400  [B]UzeNet500  [I]100  [+/-]Pg  [Q]Quit"
        self._emit_screen(rows, full=full)

    def on_key(self, k: int):
        if k in (27, ord("q"), ord("Q")):
            self._quit()
            return
        if ord("0") <= k <= ord("9"):
            self.digits += chr(k)
            if len(self.digits) >= 3:
                self._goto(int(self.digits))
            else:
                self.render(full=False)
            return
        self.digits = ""
        ch = chr(k).upper() if 32 <= k <= 126 else ""
        if ch == "I":
            self._goto(100)
        elif ch == "R":
            self._goto(101)
        elif ch == "G":
            self._goto(300)
        elif ch == "Y":
            self._goto(400)
        elif ch == "B":
            self._goto(500)
        elif ch in ("+", "=") or k in _KEY_RIGHT:
            idx = (self.VALID_PAGES.index(self.page) + 1) % len(self.VALID_PAGES)
            self._goto(self.VALID_PAGES[idx])
        elif ch in ("-", "_") or k in _KEY_LEFT:
            idx = (self.VALID_PAGES.index(self.page) - 1) % len(self.VALID_PAGES)
            self._goto(self.VALID_PAGES[idx])

    def on_click(self, r: int, c: int):
        if r == 22:
            if c < 13:
                self._goto(101)
            elif c < 26:
                self._goto(300)
            elif c < 41:
                self._goto(400)
            elif c < 55:
                self._goto(500)
            elif c < 63:
                self._goto(100)
            elif c >= 71:
                self._quit()
        elif self.page == 100 and 10 <= r <= 14:
            left = [101, 102, 103, 300, 301]
            right = [400, 401, 500, 501, 600]
            self._goto(left[r - 10] if c < 42 else right[r - 10])


# =========================================================================
# 4. UzeMail Offline SQLite Inbox & Taskbar Unread Badge
# =========================================================================
class UzeMailStore:
    def __init__(self, db_path: pathlib.Path):
        self.db_path = db_path
        self.lock = threading.Lock()
        self.on_mail_sent_cb = None  # optional callback(recipient_lower, unread_cnt)
        self._init_db()

    def _init_db(self):
        self.db_path.parent.mkdir(parents=True, exist_ok=True)
        with self.lock:
            con = sqlite3.connect(str(self.db_path), timeout=5.0)
            try:
                con.execute("""
                    CREATE TABLE IF NOT EXISTS mail (
                        id INTEGER PRIMARY KEY AUTOINCREMENT,
                        sender TEXT NOT NULL,
                        recipient TEXT NOT NULL,
                        subject TEXT NOT NULL,
                        body TEXT NOT NULL,
                        created_at TEXT NOT NULL,
                        is_read INTEGER NOT NULL DEFAULT 0,
                        deleted_rcpt INTEGER NOT NULL DEFAULT 0,
                        deleted_sndr INTEGER NOT NULL DEFAULT 0
                    )
                """)
                con.execute("CREATE INDEX IF NOT EXISTS idx_mail_rcpt ON mail(recipient, deleted_rcpt)")
                con.commit()
            finally:
                con.close()

    def ensure_welcome(self, user: str):
        u = user.strip().lower()
        if not u:
            return
        with self.lock:
            con = sqlite3.connect(str(self.db_path), timeout=5.0)
            try:
                cnt = con.execute("SELECT COUNT(*) FROM mail WHERE recipient=?", (u,)).fetchone()[0]
                if cnt == 0:
                    now_s = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d %H:%M")
                    con.execute(
                        "INSERT INTO mail(sender, recipient, subject, body, created_at, is_read) VALUES (?,?,?,?,?,0)",
                        (
                            "sysop",
                            u,
                            "Welcome to UzeMail on UNOS Build 7!",
                            f"Hi {user},\n\nWelcome to UzeMail! You can send offline messages to any registered UzeNet user right from UNOS.\n\nWhen new mail arrives, your taskbar displays an M<n> unread badge — click it to jump straight here.\n\nKeys: [Up/Dn] Select  [Enter] Read  [C] Compose  [R] Reply  [D] Delete  [S] Sent\n\n-- UzeNet SysOp",
                            now_s,
                        ),
                    )
                    con.commit()
            finally:
                con.close()

    def unread_count(self, user: str | None) -> int:
        if not user:
            return 0
        u = user.strip().lower()
        self.ensure_welcome(user)
        with self.lock:
            con = sqlite3.connect(str(self.db_path), timeout=5.0)
            try:
                return int(con.execute(
                    "SELECT COUNT(*) FROM mail WHERE recipient=? AND is_read=0 AND deleted_rcpt=0", (u,)
                ).fetchone()[0])
            finally:
                con.close()

    def list_inbox(self, user: str) -> list[dict]:
        u = user.strip().lower()
        self.ensure_welcome(user)
        with self.lock:
            con = sqlite3.connect(str(self.db_path), timeout=5.0)
            try:
                rows = con.execute(
                    "SELECT id, sender, recipient, subject, body, created_at, is_read FROM mail "
                    "WHERE recipient=? AND deleted_rcpt=0 ORDER BY id DESC LIMIT 30",
                    (u,),
                ).fetchall()
                return [{"id": r[0], "sender": r[1], "recipient": r[2], "subject": r[3], "body": r[4], "ts": r[5], "read": bool(r[6])} for r in rows]
            finally:
                con.close()

    def list_sent(self, user: str) -> list[dict]:
        u = user.strip().lower()
        with self.lock:
            con = sqlite3.connect(str(self.db_path), timeout=5.0)
            try:
                rows = con.execute(
                    "SELECT id, sender, recipient, subject, body, created_at, is_read FROM mail "
                    "WHERE sender=? AND deleted_sndr=0 ORDER BY id DESC LIMIT 30",
                    (u,),
                ).fetchall()
                return [{"id": r[0], "sender": r[1], "recipient": r[2], "subject": r[3], "body": r[4], "ts": r[5], "read": True} for r in rows]
            finally:
                con.close()

    def mark_read(self, mid: int, user: str):
        u = user.strip().lower()
        with self.lock:
            con = sqlite3.connect(str(self.db_path), timeout=5.0)
            try:
                con.execute("UPDATE mail SET is_read=1 WHERE id=? AND recipient=?", (mid, u))
                con.commit()
            finally:
                con.close()

    def delete_msg(self, mid: int, user: str, sent_folder: bool):
        u = user.strip().lower()
        col = "deleted_sndr" if sent_folder else "deleted_rcpt"
        who = "sender" if sent_folder else "recipient"
        with self.lock:
            con = sqlite3.connect(str(self.db_path), timeout=5.0)
            try:
                con.execute(f"UPDATE mail SET {col}=1 WHERE id=? AND {who}=?", (mid, u))
                con.commit()
            finally:
                con.close()

    def send_mail(self, sender: str, recipient: str, subject: str, body: str) -> int:
        s = sender.strip().lower()
        r = recipient.strip().lower()
        now_s = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d %H:%M")
        with self.lock:
            con = sqlite3.connect(str(self.db_path), timeout=5.0)
            try:
                cur = con.execute(
                    "INSERT INTO mail(sender, recipient, subject, body, created_at, is_read) VALUES (?,?,?,?,?,0)",
                    (s, r, subject[:48] or "(no subject)", body[:600], now_s),
                )
                con.commit()
                mid = int(cur.lastrowid)
                unread = int(con.execute(
                    "SELECT COUNT(*) FROM mail WHERE recipient=? AND is_read=0 AND deleted_rcpt=0", (r,)
                ).fetchone()[0])
            finally:
                con.close()
        if self.on_mail_sent_cb:
            try:
                self.on_mail_sent_cb(r, unread)
            except Exception:
                pass
        return mid


class UzeMail80Session(Tui80Base):
    """80-Column UzeMail Offline Inbox Client."""

    def __init__(self, send_raw_fn, get_user_fn, on_quit_fn, store: UzeMailStore, push_unread_fn=None):
        super().__init__(send_raw_fn, get_user_fn, on_quit_fn, bg=0x40, fg=0xFF)
        self.store = store
        self._push_unread = push_unread_fn
        self.folder = 0       # 0=Inbox, 1=Sent
        self.view = 0         # 0=List, 1=Read, 2=Compose
        self.sel = 0
        self.msgs: list[dict] = []
        self.cur_msg: dict | None = None
        self.comp_field = 0   # 0=To, 1=Subject, 2=Body
        self.comp_to = ""
        self.comp_subj = ""
        self.comp_body = ""
        self.status = "Keys: [Enter]Read [C]Compose [S]Sent/Inbox [D]Del [Q]Quit"

    def _active_user(self) -> str:
        return self._user() or "guest"

    def _reload(self):
        u = self._active_user()
        self.msgs = self.store.list_sent(u) if self.folder == 1 else self.store.list_inbox(u)
        if self.sel >= len(self.msgs):
            self.sel = max(0, len(self.msgs) - 1)
        if self._push_unread and self._user():
            self._push_unread(self.store.unread_count(self._user()))

    def start(self):
        self._reload()
        self.render(full=True)

    def render(self, full: bool = False):
        u = self._uname()
        unread = self.store.unread_count(self._active_user())
        rows = [""] * 23
        fld = "INBOX" if self.folder == 0 else "SENT"
        rows[0] = f" UZEMAIL 1.0  User: {u:<12}  Folder: {fld:<6}  Unread: {unread:<3}  {'[GUEST RO]' if not self._user() else '[ONLINE]':>12} "
        rows[1] = "=" * 80

        if self.view == 0:
            rows[2] = "  ST  FROM/TO        SUBJECT                                  DATE"
            rows[3] = "-" * 80
            if not self.msgs:
                rows[5] = "  (No messages in this folder)"
            else:
                top = max(0, self.sel - 14)
                for i in range(15):
                    idx = top + i
                    if idx >= len(self.msgs):
                        break
                    m = self.msgs[idx]
                    mark = ">" if idx == self.sel else " "
                    st = "  " if m["read"] else "* "
                    who = (m["recipient"] if self.folder == 1 else m["sender"])[:13]
                    rows[4 + i] = f"{mark} {st} {who:<14} {m['subject'][:40]:<40} {m['ts'][:16]}"
            rows[21] = "-" * 80
            rows[22] = f" {self.status[:78]}"
            self._emit_screen(rows, full=full)
        elif self.view == 1 and self.cur_msg:
            m = self.cur_msg
            rows[2] = f"  From: {m['sender']}    To: {m['recipient']}    Date: {m['ts']}"
            rows[3] = f"  Subj: {m['subject'][:68]}"
            rows[4] = "-" * 80
            for i, wl in enumerate(_wrap_text(m["body"], 76)[:15]):
                rows[5 + i] = "  " + wl
            rows[21] = "-" * 80
            rows[22] = " [B/Esc] Back to List   [R] Reply   [D] Delete   [Q] Quit"
            self._emit_screen(rows, full=full)
        elif self.view == 2:
            rows[2] = "  COMPOSE NEW MESSAGE  (Tab/Enter: Next Field | Ctrl+S or F5/Enter on Body: Send)"
            rows[3] = "-" * 80
            p0 = ">" if self.comp_field == 0 else " "
            p1 = ">" if self.comp_field == 1 else " "
            p2 = ">" if self.comp_field == 2 else " "
            rows[5] = f" {p0} To (username): {self.comp_to}_" if self.comp_field == 0 else f" {p0} To (username): {self.comp_to}"
            rows[7] = f" {p1} Subject      : {self.comp_subj}_" if self.comp_field == 1 else f" {p1} Subject      : {self.comp_subj}"
            rows[9] = f" {p2} Message Body :"
            blines = _wrap_text(self.comp_body + ("_" if self.comp_field == 2 else ""), 72)
            for i, bl in enumerate(blines[:8]):
                rows[10 + i] = "     " + bl
            rows[20] = "   [Press Enter on Body to SEND | Esc to Cancel]"
            rows[21] = "-" * 80
            rows[22] = f" {self.status[:78]}"
            self._emit_screen(rows, full=full)

    def on_key(self, k: int):
        if self.view == 2:
            if k == 27:
                self.view = 0
                self.status = "Compose cancelled."
                self.render(full=False)
                return
            if k == 9:  # Tab
                self.comp_field = (self.comp_field + 1) % 3
                self.render(full=False)
                return
            if k in (10, 13):
                if self.comp_field < 2:
                    self.comp_field += 1
                    self.render(full=False)
                else:
                    if not self.comp_to.strip():
                        self.status = "Enter a recipient username first!"
                        self.comp_field = 0
                    elif not self.comp_body.strip():
                        self.status = "Message body cannot be empty."
                    else:
                        self.store.send_mail(self._active_user(), self.comp_to.strip(), self.comp_subj.strip(), self.comp_body.strip())
                        self.view = 0
                        self.status = f"Sent mail to {self.comp_to.strip()}!"
                        self._reload()
                    self.render(full=False)
                return
            if k in (8, 127):
                if self.comp_field == 0:
                    self.comp_to = self.comp_to[:-1]
                elif self.comp_field == 1:
                    self.comp_subj = self.comp_subj[:-1]
                else:
                    self.comp_body = self.comp_body[:-1]
                self.render(full=False)
                return
            if 32 <= k <= 126:
                ch = chr(k)
                if self.comp_field == 0 and len(self.comp_to) < 20:
                    self.comp_to += ch
                elif self.comp_field == 1 and len(self.comp_subj) < 46:
                    self.comp_subj += ch
                elif self.comp_field == 2 and len(self.comp_body) < 420:
                    self.comp_body += ch
                self.render(full=False)
            return

        if self.view == 1:
            if k in (27, ord("b"), ord("B"), 8):
                self.view = 0
                self.render(full=False)
            elif k in (ord("r"), ord("R")):
                try:
                    import unos_services as _usvc_m
                    can_mail = bool(self._user()) or _usvc_m.user_has_unos_perm(None, "chat.use")
                except Exception:
                    can_mail = bool(self._user())
                if not can_mail:
                    self.status = "Guests cannot send mail — log in first!"
                    self.view = 0
                elif self.cur_msg:
                    self.comp_to = self.cur_msg["sender"]
                    sb = self.cur_msg["subject"]
                    self.comp_subj = sb if sb.lower().startswith("re:") else f"Re: {sb}"[:46]
                    self.comp_body = ""
                    self.comp_field = 2
                    self.view = 2
                self.render(full=False)
            elif k in (ord("d"), ord("D")) and self.cur_msg:
                self.store.delete_msg(self.cur_msg["id"], self._active_user(), self.folder == 1)
                self.view = 0
                self._reload()
                self.status = "Message deleted."
                self.render(full=False)
            elif k in (ord("q"), ord("Q")):
                self._quit()
            return

        # List view
        if k in (27, ord("q"), ord("Q")):
            self._quit()
        elif k in _KEY_UP and self.sel > 0:
            self.sel -= 1
            self.render(full=False)
        elif k in _KEY_DOWN and self.sel + 1 < len(self.msgs):
            self.sel += 1
            self.render(full=False)
        elif k in (10, 13) and self.msgs:
            self.cur_msg = self.msgs[self.sel]
            if self.folder == 0 and not self.cur_msg["read"]:
                self.store.mark_read(self.cur_msg["id"], self._active_user())
                self.cur_msg["read"] = True
                if self._push_unread and self._user():
                    self._push_unread(self.store.unread_count(self._user()))
            self.view = 1
            self.render(full=False)
        elif k in (ord("s"), ord("S")):
            self.folder = 1 - self.folder
            self.sel = 0
            self._reload()
            self.render(full=False)
        elif k in (ord("c"), ord("C")):
            try:
                import unos_services as _usvc_m
                can_mail = bool(self._user()) or _usvc_m.user_has_unos_perm(None, "chat.use")
            except Exception:
                can_mail = bool(self._user())
            if not can_mail:
                self.status = "Guest mode is read-only. Log in via Cmd Shell to send mail!"
            else:
                self.comp_to = ""
                self.comp_subj = ""
                self.comp_body = ""
                self.comp_field = 0
                self.view = 2
            self.render(full=False)
        elif k in (ord("d"), ord("D")) and self.msgs:
            self.store.delete_msg(self.msgs[self.sel]["id"], self._active_user(), self.folder == 1)
            self._reload()
            self.status = "Message deleted."
            self.render(full=False)

    def on_click(self, r: int, c: int):
        if self.view == 0 and 4 <= r <= 18:
            top = max(0, self.sel - 14)
            idx = top + (r - 4)
            if idx < len(self.msgs):
                self.sel = idx
                self.on_key(13)


# =========================================================================
# 5. Chiptune / MOD Background Jukebox Synth & Stream 4 Controller
# =========================================================================
_NOTE_HZ = [0.0] + [440.0 * (2.0 ** ((m - 69) / 12.0)) for m in range(1, 96)]

# 10 distinct chiptune compositions: (title, bpm, lead_midi, bass_midi, arp_chords, duty)
JUKEBOX_TRACKS = [
    ("01 Space Debris MOD", 132,
     [69, 0, 72, 76, 74, 72, 69, 0, 67, 0, 71, 74, 72, 71, 69, 64],
     [45, 45, 57, 45, 41, 41, 53, 41, 43, 43, 55, 43, 45, 45, 52, 40],
     [(57, 60, 64), (53, 57, 60), (55, 59, 62), (57, 60, 64)], 0.25),
    ("02 Uzebox Overdrive", 148,
     [76, 76, 79, 76, 81, 0, 79, 76, 74, 74, 76, 74, 72, 71, 69, 0],
     [40, 52, 40, 52, 45, 57, 45, 57, 43, 55, 43, 55, 48, 47, 45, 43],
     [(64, 67, 71), (60, 64, 69), (62, 67, 71), (60, 64, 67)], 0.50),
    ("03 Amiga Dreamscape", 118,
     [72, 76, 79, 84, 83, 79, 76, 0, 74, 77, 81, 86, 84, 81, 79, 76],
     [48, 0, 48, 55, 45, 0, 45, 52, 41, 0, 41, 48, 43, 0, 43, 50],
     [(60, 64, 67), (57, 60, 64), (53, 57, 60), (55, 59, 62)], 0.25),
    ("04 Cyber Hwy 1988", 138,
     [64, 67, 71, 76, 74, 71, 67, 64, 62, 66, 69, 74, 72, 69, 66, 64],
     [40, 40, 40, 47, 43, 43, 43, 50, 38, 38, 38, 45, 40, 40, 47, 43],
     [(52, 55, 59), (55, 59, 62), (50, 54, 57), (52, 55, 59)], 0.125),
    ("05 C64 SID Arpeggio", 142,
     [74, 77, 81, 77, 86, 84, 81, 77, 72, 76, 79, 76, 84, 81, 79, 76],
     [38, 50, 38, 50, 46, 58, 46, 58, 48, 60, 48, 60, 45, 57, 45, 57],
     [(62, 65, 69), (58, 62, 65), (60, 64, 67), (57, 61, 64)], 0.25),
    ("06 Midnight Teletext", 112,
     [67, 71, 74, 0, 72, 71, 69, 67, 64, 67, 71, 0, 69, 67, 66, 0],
     [43, 43, 50, 43, 48, 48, 55, 48, 40, 40, 47, 40, 45, 45, 50, 38],
     [(55, 59, 62), (60, 64, 67), (52, 55, 59), (57, 60, 62)], 0.50),
    ("07 Starlight Castle", 126,
     [69, 72, 76, 81, 79, 76, 74, 72, 71, 74, 77, 79, 76, 74, 72, 71],
     [45, 52, 57, 52, 41, 48, 53, 48, 43, 50, 55, 50, 40, 47, 52, 47],
     [(57, 60, 64), (53, 57, 60), (55, 59, 62), (52, 56, 59)], 0.25),
    ("08 Pixel Tavern Jig", 156,
     [74, 76, 78, 81, 78, 76, 74, 71, 72, 74, 76, 79, 78, 74, 71, 74],
     [50, 45, 50, 45, 47, 43, 47, 43, 48, 43, 48, 43, 50, 45, 50, 45],
     [(62, 66, 69), (59, 62, 67), (60, 64, 67), (62, 66, 69)], 0.50),
    ("09 Neon Sunset 1991", 122,
     [77, 76, 72, 0, 74, 72, 69, 0, 76, 74, 71, 72, 74, 0, 72, 0],
     [41, 41, 53, 41, 45, 45, 57, 45, 43, 43, 55, 43, 48, 48, 55, 43],
     [(53, 57, 60), (57, 60, 64), (55, 59, 62), (60, 64, 67)], 0.25),
    ("10 Final Boss Rush", 164,
     [64, 65, 67, 64, 71, 70, 69, 67, 64, 67, 71, 76, 75, 74, 71, 69],
     [40, 40, 41, 41, 43, 43, 44, 44, 40, 40, 47, 47, 46, 45, 43, 41],
     [(52, 55, 59), (53, 56, 60), (52, 55, 59), (51, 54, 58)], 0.125),
]


class JukeboxSynth:
    """Real-time 4-voice chiptune synthesizer (Pulse lead + Tri bass + Fast Arp + LFSR Drums)."""

    def __init__(self):
        self.track_idx: int | None = None
        self.sample_idx = 0
        self.ph_lead = 0.0
        self.ph_bass = 0.0
        self.ph_arp = 0.0
        self.lfsr = 0xACE1

    def label(self) -> str:
        if self.track_idx is None:
            return "Jukebox"
        return JUKEBOX_TRACKS[self.track_idx % len(JUKEBOX_TRACKS)][0]

    def set_track(self, idx: int):
        self.track_idx = idx % len(JUKEBOX_TRACKS)
        self.sample_idx = 0

    def next_pcm(self, n: int, rate_hz: int) -> list[int]:
        trk = JUKEBOX_TRACKS[(self.track_idx or 0) % len(JUKEBOX_TRACKS)]
        _, bpm, lead_seq, bass_seq, chords, duty = trk
        steps_per_sec = (bpm / 60.0) * 4.0
        inv_sr = 1.0 / float(rate_hz)
        out = []
        for _ in range(n):
            t = self.sample_idx * inv_sr
            self.sample_idx += 1
            sf = t * steps_per_sec
            step = int(sf) & 15
            frac = sf - int(sf)
            bar_chord = chords[(step >> 2) & 3]
            arp_note = bar_chord[int(t * 24.0) % 3]
            f_lead = _NOTE_HZ[lead_seq[step]]
            f_bass = _NOTE_HZ[bass_seq[step]]
            f_arp = _NOTE_HZ[arp_note]

            if f_lead > 0.0:
                self.ph_lead = (self.ph_lead + f_lead * inv_sr) % 1.0
                env_l = min(1.0, frac * 22.0) * math.exp(-frac * 2.8)
                w_lead = (1.0 if self.ph_lead < duty else -1.0) * env_l
            else:
                w_lead = 0.0

            if f_bass > 0.0:
                self.ph_bass = (self.ph_bass + f_bass * inv_sr) % 1.0
                env_b = min(1.0, frac * 25.0) * math.exp(-frac * 2.0)
                w_bass = (4.0 * abs(self.ph_bass - 0.5) - 1.0) * env_b
            else:
                w_bass = 0.0

            self.ph_arp = (self.ph_arp + f_arp * inv_sr) % 1.0
            w_arp = (1.0 if self.ph_arp < 0.25 else -1.0) * 0.55

            # Simple 8-bit hi-hat / snare on steps 2, 4, 6, 10, 12, 14
            w_drum = 0.0
            if (step & 1) == 0 and frac < 0.22:
                bit = ((self.lfsr >> 0) ^ (self.lfsr >> 2) ^ (self.lfsr >> 3) ^ (self.lfsr >> 5)) & 1
                self.lfsr = (self.lfsr >> 1) | (bit << 15)
                amp = 0.35 if (step in (4, 12)) else 0.14
                w_drum = (1.0 if (self.lfsr & 1) else -1.0) * amp * (1.0 - frac / 0.22)

            s = int(round(128.0 + 92.0 * (0.38 * w_lead + 0.34 * w_bass + 0.16 * w_arp + w_drum)))
            out.append(0 if s < 0 else (255 if s > 255 else s))
        return out


class JukeboxSession:
    """Stream 4 'jukebox' controller wired to the parent session's RadioProgramSource."""

    def __init__(self, send_raw_fn, radio_src):
        self._send_raw = send_raw_fn
        self._radio_src = radio_src

    def handle_cmd(self, line: str):
        cmd = line.strip()
        if not cmd:
            return
        if cmd[0] == "L":
            lines = [f"T{i}{trk[0][:21]}" for i, trk in enumerate(JUKEBOX_TRACKS[:10])]
            cur = getattr(self._radio_src, "jukebox_track", None)
            now_lbl = JUKEBOX_TRACKS[cur % len(JUKEBOX_TRACKS)][0] if cur is not None else "Pick a track -> Play!"
            lines.append(f"N{now_lbl[:24]}")
            self._send_raw(("\n".join(lines) + "\n").encode("ascii", "replace"))
        elif cmd[0] == "P":
            parts = cmd.split()
            idx = int(parts[1]) % len(JUKEBOX_TRACKS) if len(parts) >= 2 and parts[1].isdigit() else 0
            if self._radio_src is not None:
                self._radio_src.set_jukebox_track(idx)
            self._send_raw(f"NPlaying: {JUKEBOX_TRACKS[idx][0][:16]}\n".encode("ascii", "replace"))


# =========================================================================
# 6. Z-Machine / Interactive Fiction Engine (3 Built-in Stories + .z3/.z5)
# =========================================================================
_IF_STORIES = {
    "cavern": {
        "title": "Colossal UzeCavern",
        "subtitle": "Classic subterranean treasure hunt (8 rooms)",
        "start": "forest",
        "win_item": "crown",
        "win_room": "forest",
        "rooms": {
            "forest": {"name": "Misty Forest Clearing", "desc": "Tall pines surround a weathered stone wellhouse. A mossy staircase descends SOUTH into a dark cavern. An ancient brass LANTERN sits by the well.", "exits": {"s": "hall", "d": "hall"}, "items": ["lantern"]},
            "hall": {"name": "Hall of Echoes", "desc": "Your footsteps echo off limestone arches. Passages lead NORTH up to daylight, EAST toward a glowing chasm, and WEST to a damp workshop.", "exits": {"n": "forest", "u": "forest", "e": "chasm", "w": "workshop"}, "items": []},
            "workshop": {"name": "Dwarven Workshop", "desc": "Rusty pickaxes lean against stone benches. A tarnished SILVER KEY glints inside a wooden crate. Exit is EAST.", "exits": {"e": "hall"}, "items": ["key"]},
            "chasm": {"name": "Crystal Chasm", "desc": "A shimmering chasm splits the cave floor. A sturdy rope bridge crosses EAST, while a narrow tunnel drops SOUTH. A coil of ROPE lies near the anchor.", "exits": {"w": "hall", "e": "vault_door", "s": "grotto"}, "items": ["rope"]},
            "grotto": {"name": "Phosphor Grotto", "desc": "Glowing mushrooms cast teal light across an underground pool. Half-buried in the silt is an emerald GEM. North leads back to the chasm.", "exits": {"n": "chasm"}, "items": ["gem"]},
            "vault_door": {"name": "Iron Vault Gate", "desc": "A heavy iron gate bars the passage NORTH. There is a silver keyhole in the center. The rope bridge returns WEST.", "exits": {"w": "chasm", "n": "vault"}, "locked": {"n": "key"}, "items": []},
            "vault": {"name": "Sunken Treasury", "desc": "Columns of carved marble surround a stone pedestal. Resting upon velvet is the legendary CROWN of Uzebox! Return SOUTH to the gate.", "exits": {"s": "vault_door"}, "items": ["crown"]},
        },
        "hint": "Take the lantern and key (west), unlock the Iron Vault Gate (east), grab the crown, and return to the Misty Forest Clearing!",
    },
    "starship": {
        "title": "Starship Antigravity",
        "subtitle": "Sci-fi emergency reactor reboot (7 rooms)",
        "start": "bridge",
        "win_item": "core",
        "win_room": "engineering",
        "rooms": {
            "bridge": {"name": "Command Bridge", "desc": "Red alert beacons pulse over silent consoles. Main power is offline! The corridor leads SOUTH. A yellow KEYCARD rests beside the captain's chair.", "exits": {"s": "corridor"}, "items": ["keycard"]},
            "corridor": {"name": "Central Spine Corridor", "desc": "Zero-G handrails line the bulkheads. Bridge is NORTH, Medbay WEST, Cargo Bay EAST, and Engineering SOUTH.", "exits": {"n": "bridge", "w": "medbay", "e": "cargo", "s": "engineering"}, "items": []},
            "medbay": {"name": "Auto-Medbay", "desc": "Diagnostic pods hum quietly on battery backup. A magnetic WRENCH sits on the supply tray. Exit EAST.", "exits": {"e": "corridor"}, "items": ["wrench"]},
            "cargo": {"name": "Cargo Airlock", "desc": "Secured supply crates wait behind a laser-sealed locker to the NORTH. A cracked visor lies on the deck. Corridor is WEST.", "exits": {"w": "corridor", "n": "locker"}, "locked": {"n": "keycard"}, "items": []},
            "locker": {"name": "Shielded Core Locker", "desc": "Coolant mist curls around a charged fusion CORE ready for installation! Exit SOUTH.", "exits": {"s": "cargo"}, "items": ["core"]},
            "engineering": {"name": "Main Reactor Deck", "desc": "The dark warp core housing awaits a fresh fusion CORE to restore engines. Corridor is NORTH.", "exits": {"n": "corridor"}, "items": []},
        },
        "hint": "Grab the keycard on the Bridge, open the Cargo Bay locker (east -> north) for the fusion core, and bring it to Engineering (south)!",
    },
    "manor": {
        "title": "Manor of 1984",
        "subtitle": "Retro computing mystery mansion (7 rooms)",
        "start": "foyer",
        "win_item": "floppy",
        "win_room": "study",
        "rooms": {
            "foyer": {"name": "Grand Oak Foyer", "desc": "Rain taps on leaded windows. A grandfather clock ticks softly. Doors lead NORTH to the library, EAST to the parlor, and UP to the attic.", "exits": {"n": "library", "e": "parlor", "u": "attic"}, "items": []},
            "parlor": {"name": "Victorian Parlor", "desc": "A cold fireplace smells of cedar. On the mantle sits a brass CODEBOOK with a 4-digit dial code. Foyer is WEST.", "exits": {"w": "foyer"}, "items": ["codebook"]},
            "library": {"name": "Dusty Library", "desc": "Floor-to-ceiling manuals on 6502, Z80, and AVR assembly. A heavy mahogany door EAST leads to the locked Study. Foyer is SOUTH.", "exits": {"s": "foyer", "e": "study"}, "locked": {"e": "codebook"}, "items": []},
            "attic": {"name": "Creaking Attic", "desc": "Beneath a canvas tarp sits a pristine 1984 workstation beside a labeled 5.25-inch FLOPPY disk! Stairs lead DOWN.", "exits": {"d": "foyer"}, "items": ["floppy"]},
            "study": {"name": "Inventor's Study", "desc": "A glowing CRT terminal blinks 'INSERT MASTER DISK'. Bring the FLOPPY here to recover the lost prototype source! Library is WEST.", "exits": {"w": "library"}, "items": []},
        },
        "hint": "Get the codebook in the Parlor (east), grab the floppy in the Attic (up), unlock the Study via the Library (north -> east)!",
    },
}


class ZFiction80Session(Tui80Base):
    """80-Column Z-Machine / Interactive Fiction Player."""

    def __init__(self, send_raw_fn, get_user_fn, on_quit_fn, netfs=None):
        super().__init__(send_raw_fn, get_user_fn, on_quit_fn, bg=0x00, fg=0xFF)
        self._netfs = netfs
        self.mode = "menu"  # "menu" | "play" | "dfrotz"
        self.stories: list[tuple[str, str, pathlib.Path | None]] = []
        self.sel = 0
        self.story_id = "cavern"
        self.room = "forest"
        self.inv: list[str] = []
        self.unlocked: set[str] = set()
        self.taken: set[str] = set()
        self.turns = 0
        self.won = False
        self.log: collections.deque[str] = collections.deque(maxlen=40)
        self.cmd_in = ""
        self.dfrotz_proc: subprocess.Popen | None = None
        self._scan_stories()

    def _scan_stories(self):
        self.stories = [
            ("cavern", "Colossal UzeCavern (Built-in Adventure)", None),
            ("starship", "Starship Antigravity (Built-in Sci-Fi)", None),
            ("manor", "Manor of 1984 (Built-in Mystery)", None),
        ]
        if self._netfs is not None:
            dirs = [self._netfs.shared_dir / "FICTION"]
            u = self._user()
            if u:
                dirs.insert(0, self._netfs.user_root(u) / "FICTION")
            for d in dirs:
                if d.is_dir():
                    for f in sorted(d.iterdir()):
                        if f.is_file() and f.suffix.lower() in (".z3", ".z4", ".z5", ".z8"):
                            self.stories.append(("zfile:" + f.name, f"{f.name} (Z-Machine {f.suffix.upper()})", f))

    def start(self):
        self.render(full=True)

    def close(self):
        if self.dfrotz_proc is not None:
            try:
                self.dfrotz_proc.terminate()
            except Exception:
                pass
            self.dfrotz_proc = None

    def _start_story(self, idx: int):
        sid, title, fpath = self.stories[idx % len(self.stories)]
        if fpath is not None:
            dfrotz = shutil.which("dfrotz")
            if dfrotz:
                self.mode = "dfrotz"
                self.log.clear()
                self.log.append(f"Launching {fpath.name} via dfrotz...")
                self.dfrotz_proc = subprocess.Popen(
                    [dfrotz, "-m", "-w", "76", str(fpath)],
                    stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                )
                def _rd():
                    while self.dfrotz_proc and self.dfrotz_proc.stdout and not self.closed:
                        ln = self.dfrotz_proc.stdout.readline()
                        if not ln:
                            break
                        txt = ln.decode("ascii", "replace").rstrip()
                        for wl in _wrap_text(txt, 76) or [""]:
                            self.log.append(wl)
                        self.render(full=False)
                threading.Thread(target=_rd, daemon=True).start()
                self.render(full=True)
                return
            # No dfrotz installed — show Z-Machine header inspection cleanly
            raw = fpath.read_bytes()[:64]
            ver = raw[0] if raw else 0
            rel = struct.unpack_from(">H", raw, 2)[0] if len(raw) >= 4 else 0
            self.mode = "play"
            self.story_id = "cavern"
            self.log.clear()
            self.log.append(f"Detected Z-Machine v{ver} release {rel}: {fpath.name} ({fpath.stat().st_size}B)")
            self.log.append("Install 'dfrotz' on server to run external .z3/.z5 binaries.")
            self.log.append("Type 'menu' to return to built-in playable adventures.")
            self.render(full=True)
            return

        self.mode = "play"
        self.story_id = sid
        st = _IF_STORIES[sid]
        self.room = st["start"]
        self.inv = []
        self.unlocked = set()
        self.taken = set()
        self.turns = 0
        self.won = False
        self.log.clear()
        self.log.append(f"=== {st['title']} ===")
        self.log.append("Commands: n/s/e/w/u/d, look, take <item>, inv, hint, save, restore, menu")
        self._describe_room()
        self.render(full=True)

    def _room_items(self, rkey: str) -> list[str]:
        st = _IF_STORIES[self.story_id]
        return [it for it in st["rooms"][rkey]["items"] if it not in self.taken]

    def _describe_room(self):
        st = _IF_STORIES[self.story_id]
        rm = st["rooms"][self.room]
        self.log.append("")
        self.log.append(f"[{rm['name']}]")
        for wl in _wrap_text(rm["desc"], 76):
            self.log.append(wl)
        its = self._room_items(self.room)
        if its:
            self.log.append("You see here: " + ", ".join(its))
        ex = ", ".join(sorted(rm["exits"].keys()))
        self.log.append(f"Exits: {ex}")

    def _save_path(self) -> pathlib.Path | None:
        u = self._user()
        if not u or self._netfs is None:
            return None
        return self._netfs.user_root(u) / f".zsave_{self.story_id}.json"

    def _exec_cmd(self, raw_cmd: str):
        cmd = raw_cmd.strip()
        if not cmd:
            return
        if self.mode == "dfrotz" and self.dfrotz_proc and self.dfrotz_proc.stdin:
            if cmd.lower() == "menu":
                self.close()
                self.mode = "menu"
                self.render(full=True)
                return
            self.log.append(f"> {cmd}")
            try:
                self.dfrotz_proc.stdin.write((cmd + "\n").encode("ascii", "ignore"))
                self.dfrotz_proc.stdin.flush()
            except Exception:
                pass
            self.render(full=False)
            return

        self.log.append(f"> {cmd}")
        low = cmd.lower()
        parts = low.split()
        verb = parts[0]
        arg = parts[1] if len(parts) > 1 else ""
        dir_alias = {"north": "n", "south": "s", "east": "e", "west": "w", "up": "u", "down": "d"}
        verb = dir_alias.get(verb, verb)

        if verb in ("quit", "q"):
            self._quit()
            return
        if verb == "menu":
            self.mode = "menu"
            self.render(full=True)
            return
        st = _IF_STORIES[self.story_id]
        rm = st["rooms"][self.room]
        if verb in ("l", "look"):
            self._describe_room()
        elif verb in ("i", "inv", "inventory"):
            self.log.append("Carrying: " + (", ".join(self.inv) if self.inv else "(nothing)"))
        elif verb == "hint":
            for wl in _wrap_text("HINT: " + st["hint"], 76):
                self.log.append(wl)
        elif verb == "save":
            p = self._save_path()
            if p is None:
                self.log.append("Log in for H:/ cloud saves (guests stay in RAM).")
            else:
                p.write_text(json.dumps({"room": self.room, "inv": self.inv, "unlocked": list(self.unlocked), "taken": list(self.taken), "turns": self.turns}), encoding="utf-8")
                self.log.append(f"Saved progress to H:/{p.name}!")
        elif verb == "restore":
            p = self._save_path()
            if p and p.is_file():
                d = json.loads(p.read_text(encoding="utf-8"))
                self.room = d["room"]
                self.inv = list(d["inv"])
                self.unlocked = set(d["unlocked"])
                self.taken = set(d["taken"])
                self.turns = int(d.get("turns", 0))
                self.log.append("Cloud save restored!")
                self._describe_room()
            else:
                self.log.append("No saved game found.")
        elif verb in ("n", "s", "e", "w", "u", "d"):
            if verb not in rm["exits"]:
                self.log.append("You can't go that way.")
            else:
                locked = (rm.get("locked") or {}).get(verb)
                lk_key = f"{self.room}:{verb}"
                if locked and lk_key not in self.unlocked:
                    if locked in self.inv:
                        self.unlocked.add(lk_key)
                        self.log.append(f"You use the {locked} to unlock the way!")
                        self.room = rm["exits"][verb]
                        self.turns += 1
                        self._describe_room()
                    else:
                        self.log.append(f"The way is locked! You need the {locked}.")
                else:
                    self.room = rm["exits"][verb]
                    self.turns += 1
                    self._describe_room()
        elif verb in ("take", "get", "grab"):
            its = self._room_items(self.room)
            if not arg and len(its) == 1:
                arg = its[0]
            if arg in its:
                self.taken.add(arg)
                self.inv.append(arg)
                self.turns += 1
                self.log.append(f"Taken: {arg}.")
            else:
                self.log.append("You don't see that here.")
        elif verb in ("drop", "use", "open"):
            if verb == "drop" and arg in self.inv:
                self.inv.remove(arg)
                self.taken.discard(arg)
                self.log.append(f"Dropped {arg}.")
            elif verb in ("use", "open"):
                self.log.append("Just walk toward a locked door while carrying the right item!")
            else:
                self.log.append("You aren't carrying that.")
        else:
            self.log.append("Try: n/s/e/w/u/d, look, take <item>, inv, hint, save, restore, menu")

        if not self.won and self.room == st["win_room"] and st["win_item"] in self.inv:
            self.won = True
            self.log.append("")
            self.log.append(f"*** CONGRATULATIONS! You completed {st['title']} in {self.turns} turns! ***")
            self.log.append("Type 'menu' to play another adventure!")
        self.render(full=False)

    def render(self, full: bool = False):
        rows = [""] * 23
        if self.mode == "menu":
            rows[0] = f" Z-FICTION INTERACTIVE FICTION PLAYER   User: {self._uname():<12}   [Enter] Play "
            rows[1] = "=" * 80
            rows[3] = "  Select an Interactive Fiction Adventure (or upload .z3/.z5 to H:/FICTION/):"
            for i, (_sid, title, _fp) in enumerate(self.stories[:12]):
                mark = ">>" if i == self.sel else "  "
                rows[5 + i] = f"  {mark} [{i + 1}] {title[:70]}"
            rows[19] = "  Tip: Built-in adventures save progress to H:/.zsave_*.json!"
            rows[21] = "-" * 80
            rows[22] = " [Up/Dn] Select   [Enter] Start Adventure   [Q/Esc] Quit"
            self._emit_screen(rows, full=full)
            return

        st = _IF_STORIES.get(self.story_id, _IF_STORIES["cavern"])
        rm_name = st["rooms"][self.room]["name"] if self.mode == "play" else "Z-Machine"
        rows[0] = f" {st['title']:<26}  Loc: {rm_name[:26]:<26}  Turns:{self.turns:<4} "
        rows[1] = "=" * 80
        vis = list(self.log)[-18:]
        for i, ln in enumerate(vis):
            rows[2 + i] = " " + ln[:78]
        rows[20] = "-" * 80
        rows[21] = f" > {self.cmd_in}_"
        rows[22] = " Type command & Enter (n/s/e/w, look, take, inv, hint, save, menu) | Esc Quit"
        self._emit_screen(rows, full=full, cur=(21, min(79, 3 + len(self.cmd_in))))

    def on_key(self, k: int):
        if self.mode == "menu":
            if k in (27, ord("q"), ord("Q")):
                self._quit()
            elif k in _KEY_UP and self.sel > 0:
                self.sel -= 1
                self.render(full=False)
            elif k in _KEY_DOWN and self.sel + 1 < len(self.stories):
                self.sel += 1
                self.render(full=False)
            elif k in (10, 13):
                self._start_story(self.sel)
            elif ord("1") <= k <= ord("9") and (k - ord("1")) < len(self.stories):
                self._start_story(k - ord("1"))
            return
        if k == 27:
            self.close()
            self._quit()
        elif k in (10, 13):
            c = self.cmd_in
            self.cmd_in = ""
            self._exec_cmd(c)
        elif k in (8, 127):
            self.cmd_in = self.cmd_in[:-1]
            self.render(full=False)
        elif 32 <= k <= 126 and len(self.cmd_in) < 72:
            self.cmd_in += chr(k)
            self.render(full=False)

    def on_click(self, r: int, c: int):
        if self.mode == "menu" and 5 <= r < 5 + len(self.stories):
            self._start_story(r - 5)


# =========================================================================
# 7. Curated Public Retro Telnet BBS Directory & Live ANSI/VT100 Dialer
# =========================================================================
BBS_DIRECTORY = [
    ("Particles BBS (C64)",     "particlesbbs.dyndns.org", 6400, "Classic C64 / Retro BBS"),
    ("Level 29 BBS",            "bbs.fozztexx.com",        23,   "Multi-platform retro BBS"),
    ("Synchronet Vert",         "vert.synchro.net",        23,   "Flagship Synchronet BBS"),
    ("BlackFlag BBS",           "blackflag.acid.org",      23,   "ACiD ANSI Art & Doors"),
    ("ABSinthe BBS (Amiga)",    "absinthebbs.net",         1940, "Amiga 1200 CNet BBS"),
    ("Telehack Retro Net",      "telehack.com",            23,   "ARPANET & retro simulation"),
    ("RetroCampus BBS",         "bbs.retrocampus.com",     23,   "Italian/EN retrocomputing"),
    ("SDF Public UNIX",         "tty.sdf.org",             23,   "Public Access UNIX since 1987"),
    ("Star Wars ASCII",         "towel.blinkenlights.nl",  23,   "Telnet ASCIImation Cinema"),
    ("Custom host:port...",     "",                        23,   "Type any Telnet host:port"),
]

_ANSI_ESC_RE = re.compile(r"\x1b\[[0-9;?]*[A-Za-z]|\x1b[@-Z\\-_]|\x1b\([A-B0-2]")


class BbsDialer80Session(Tui80Base):
    """Curated Public Retro Telnet BBS Directory + Live 80x20 ANSI/VT100 Terminal."""

    def __init__(self, send_raw_fn, get_user_fn, on_quit_fn):
        super().__init__(send_raw_fn, get_user_fn, on_quit_fn, bg=0x00, fg=0x38)
        self.mode = "book"  # "book" | "custom" | "conn"
        self.sel = 0
        self.custom_in = ""
        self.sock: socket.socket | None = None
        self.stop_ev = threading.Event()
        self.conn_title = ""
        self.lines: collections.deque[str] = collections.deque(maxlen=120)
        self.cur_line = ""
        self.status = "Select a retro BBS and press [Enter] or Click to dial!"

    def start(self):
        self.render(full=True)

    def close(self):
        self.stop_ev.set()
        if self.sock is not None:
            try:
                self.sock.close()
            except OSError:
                pass
            self.sock = None

    def _dial(self, title: str, host: str, port: int):
        self.close()
        self.stop_ev.clear()
        self.mode = "conn"
        self.conn_title = f"{title} ({host}:{port})"
        self.lines.clear()
        self.cur_line = ""
        self.lines.append(f"ATDT {host}:{port} ...")
        self.render(full=True)

        def _worker():
            try:
                sk = socket.create_connection((host, port), timeout=5.0)
                sk.settimeout(0.25)
                self.sock = sk
                self.lines.append("CONNECT 57600 / TELNET-80")
                self.render(full=False)
                while not self.stop_ev.is_set() and not self.closed:
                    try:
                        raw = sk.recv(512)
                        if not raw:
                            break
                        self._feed_telnet(raw)
                    except socket.timeout:
                        continue
                    except OSError:
                        break
            except Exception as exc:
                self.lines.append(f"NO CARRIER ({str(exc)[:48]})")
            finally:
                if self.sock is not None:
                    try:
                        self.sock.close()
                    except OSError:
                        pass
                    self.sock = None
                self.lines.append("--- Disconnected (Press Esc for Phonebook) ---")
                self.render(full=False)

        threading.Thread(target=_worker, daemon=True).start()

    def _feed_telnet(self, raw: bytes):
        # Strip Telnet IAC sequences and reply WONT/DONT cleanly
        clean = bytearray()
        i = 0
        n = len(raw)
        while i < n:
            b = raw[i]
            if b == 255 and i + 1 < n:  # IAC
                cmd = raw[i + 1]
                if cmd in (251, 252, 253, 254) and i + 2 < n:
                    opt = raw[i + 2]
                    rep = 254 if cmd in (251, 252) else 252
                    if self.sock:
                        try:
                            self.sock.sendall(bytes([255, rep, opt]))
                        except OSError:
                            pass
                    i += 3
                    continue
                i += 2
                continue
            clean.append(b)
            i += 1
        txt = _ANSI_ESC_RE.sub("", clean.decode("cp437", "replace"))
        for ch in txt:
            if ch == "\r":
                continue
            if ch == "\n":
                self.lines.append(self.cur_line[:79])
                self.cur_line = ""
            elif ch == "\x08":
                self.cur_line = self.cur_line[:-1]
            elif ch == "\x0c":
                self.lines.clear()
                self.cur_line = ""
            elif 32 <= ord(ch) <= 126:
                self.cur_line += ch
                if len(self.cur_line) >= 79:
                    self.lines.append(self.cur_line)
                    self.cur_line = ""
        self.render(full=False)

    def render(self, full: bool = False):
        rows = [""] * 23
        if self.mode == "book":
            rows[0] = " UZENET RETRO BBS DIRECTORY & TELNET DIALER   (80-Col Live ANSI/VT100)       "
            rows[1] = "=" * 80
            rows[2] = "     BBS NAME                  HOST:PORT                      DESCRIPTION"
            rows[3] = "-" * 80
            for i, (nm, host, port, desc) in enumerate(BBS_DIRECTORY):
                mark = ">>" if i == self.sel else "  "
                hp = f"{host}:{port}" if host else "(enter custom)"
                rows[4 + i] = f" {mark}  {nm:<24}  {hp:<29}  {desc[:20]}"
            rows[16] = "  Controls: [Up/Dn] Select   [Enter/Click] Dial   [C] Custom   [Q/Esc] Quit"
            rows[17] = "  While online: Press [Esc] or [Ctrl+]] to hang up and return here."
            rows[21] = "-" * 80
            rows[22] = f" {self.status[:78]}"
            self._emit_screen(rows, full=full)
            return
        if self.mode == "custom":
            rows[0] = " DIAL CUSTOM TELNET BBS (host:port)                                          "
            rows[1] = "=" * 80
            rows[5] = f"  Host[:Port] > {self.custom_in}_"
            rows[7] = "  Examples: telehack.com   or   bbs.fozztexx.com:23"
            rows[21] = "-" * 80
            rows[22] = " [Enter] Dial   [Esc] Cancel"
            self._emit_screen(rows, full=full, cur=(5, min(79, 16 + len(self.custom_in))))
            return

        rows[0] = f" ONLINE: {self.conn_title[:56]:<56}  [Esc] Hangup "
        rows[1] = "-" * 80
        vis = list(self.lines)[-19:]
        for i, ln in enumerate(vis):
            rows[2 + i] = ln[:80]
        rows[21] = self.cur_line[:80]
        rows[22] = " [Esc / Ctrl+]] Disconnect & Return to BBS Phonebook"
        self._emit_screen(rows, full=full, cur=(21, min(79, len(self.cur_line))))

    def on_key(self, k: int):
        if self.mode == "book":
            if k in (27, ord("q"), ord("Q")):
                self._quit()
            elif k in _KEY_UP and self.sel > 0:
                self.sel -= 1
                self.render(full=False)
            elif k in _KEY_DOWN and self.sel + 1 < len(BBS_DIRECTORY):
                self.sel += 1
                self.render(full=False)
            elif k in (ord("c"), ord("C")):
                self.mode = "custom"
                self.custom_in = ""
                self.render(full=True)
            elif k in (10, 13):
                nm, host, port, _d = BBS_DIRECTORY[self.sel]
                if not host:
                    self.mode = "custom"
                    self.custom_in = ""
                    self.render(full=True)
                else:
                    self._dial(nm, host, port)
            return

        if self.mode == "custom":
            if k == 27:
                self.mode = "book"
                self.render(full=True)
            elif k in (10, 13):
                tgt = self.custom_in.strip()
                if tgt:
                    if ":" in tgt and tgt.rsplit(":", 1)[1].isdigit():
                        h, p = tgt.rsplit(":", 1)[0], int(tgt.rsplit(":", 1)[1])
                    else:
                        h, p = tgt, 23
                    self._dial(h, h, p)
                else:
                    self.mode = "book"
                    self.render(full=True)
            elif k in (8, 127):
                self.custom_in = self.custom_in[:-1]
                self.render(full=False)
            elif 32 <= k <= 126 and len(self.custom_in) < 56:
                self.custom_in += chr(k)
                self.render(full=False)
            return

        # Connected mode
        if k in (27, 0x13):  # Esc or F6
            self.close()
            self.mode = "book"
            self.status = "Hung up. Select another BBS or press Q to quit."
            self.render(full=True)
            return
        if self.sock is not None:
            try:
                if k in (10, 13):
                    self.sock.sendall(b"\r\n")
                elif k in _KEY_UP:
                    self.sock.sendall(b"\x1b[A")
                elif k in _KEY_DOWN:
                    self.sock.sendall(b"\x1b[B")
                elif k in _KEY_LEFT:
                    self.sock.sendall(b"\x1b[D")
                elif k in _KEY_RIGHT:
                    self.sock.sendall(b"\x1b[C")
                elif 1 <= k <= 127:
                    self.sock.sendall(bytes([k]))
            except OSError:
                pass

    def on_click(self, r: int, c: int):
        if self.mode == "book" and 4 <= r < 4 + len(BBS_DIRECTORY):
            self.sel = r - 4
            self.on_key(13)
