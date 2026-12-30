#!/usr/bin/env python3
"""Remote inspection, screenshot, debug log, and input-injection CLI for Bootloader 6 (:6060).

Works over LAN with any ESP8266 running BL6 Build #39+ when LAN Push (:6060) is enabled.
Zero third-party dependencies (uses Python stdlib only, including crisp PNG encoding).
"""
from __future__ import annotations

import argparse
import http.client
import json
import os
import re
import socket
import struct
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
import zlib
from pathlib import Path

CUR_ORD = (0, 1, 2, 3, 4, 5, 17, 6, 12, 7, 13, 8, 14, 9, 15, 10, 16, 11)
CUR_INV = [0] * 18
for _i, _p in enumerate(CUR_ORD):
    CUR_INV[_p] = _i


def rgb332_to_rgb888(c: int) -> tuple[int, int, int]:
    r = ((c & 0x07) * 255) // 7
    g = (((c >> 3) & 0x07) * 255) // 7
    b = (((c >> 6) & 0x03) * 255) // 3
    return r, g, b


def load_default_font() -> bytearray:
    """Extract the exact 1024-byte 6x8 BL6 default font from custom-firmware/src/un_boot6_host.c."""
    src_path = Path(__file__).resolve().parent.parent / "src" / "un_boot6_host.c"
    text = src_path.read_text(encoding="utf-8", errors="replace")
    m = re.search(r"k_bl6_font_128\s*\[\s*7u?\s*\*\s*128u?\s*\]\s*=\s*\{(.*?)\};", text, re.S)
    if not m:
        raise RuntimeError(f"Could not parse k_bl6_font_128 from {src_path}")
    vals = [int(x, 0) for x in re.findall(r"0x[0-9A-Fa-f]+|\d+", m.group(1))]
    if len(vals) < 7 * 128:
        raise RuntimeError(f"Short k_bl6_font_128 ({len(vals)} bytes)")
    font = bytearray(1024)
    font[: 7 * 128] = bytes(vals[: 7 * 128])
    m2 = re.search(r"k_box6x8\[\]\s*=\s*\{(.*?)\};", text, re.S)
    if m2:
        sym_map = {
            "BL6_GLYPH_BOX_H": 95, "BL6_GLYPH_BOX_V": 96,
            "BL6_GLYPH_BOX_TL": 97, "BL6_GLYPH_BOX_TR": 98,
            "BL6_GLYPH_BOX_BL": 99, "BL6_GLYPH_BOX_BR": 100,
            "BL6_GLYPH_BOX_LT": 101, "BL6_GLYPH_BOX_RT": 102,
            "BL6_GLYPH_BOX_TT": 103, "BL6_GLYPH_BOX_BT": 104,
            "BL6_GLYPH_BOX_X": 105, "BL6_GLYPH_BOX_DH": 106,
            "BL6_GLYPH_ARROW_R": 107, "BL6_GLYPH_ARROW_L": 108,
            "BL6_GLYPH_ARROW_U": 109, "BL6_GLYPH_ARROW_D": 110,
            "BL6_GLYPH_PROG_MATCH": 111, "BL6_GLYPH_BLOCK_FULL": 111,
            "BL6_GLYPH_PROG_FILL": 112, "BL6_GLYPH_PROG_EMPTY": 113,
            "BL6_GLYPH_PROG_HALF": 114, "BL6_GLYPH_BLOCK_UP": 115,
            "BL6_GLYPH_BLOCK_DN": 116,
        }
        for sym, rows_s in re.findall(r"\{\s*(BL6_GLYPH_\w+)\s*,\s*\{([^}]+)\}\s*\}", m2.group(1)):
            g = sym_map.get(sym)
            if g is not None:
                rb = [int(x, 0) for x in re.findall(r"0x[0-9A-Fa-f]+|\d+", rows_s)]
                for r in range(min(8, len(rb))):
                    font[r * 128 + g] = rb[r] & 0xFF
    return font


def write_png(path: Path, width: int, height: int, rgb_bytes: bytes) -> None:
    def chunk(tag: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    raw = bytearray()
    stride = width * 3
    for y in range(height):
        raw.append(0)
        raw.extend(rgb_bytes[y * stride : (y + 1) * stride])
    png = bytearray(b"\x89PNG\r\n\x1a\n")
    png.extend(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)))
    png.extend(chunk(b"IDAT", zlib.compress(bytes(raw), 6)))
    png.extend(chunk(b"IEND", b""))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(png)


def render_scr_to_png(blob: bytes, out_path: Path, scale: int = 2) -> dict:
    if len(blob) < 16 or blob[:4] != b"BL6S":
        raise RuntimeError(f"Invalid /scr header ({len(blob)} bytes)")
    cols, rows, font_custom, view_mode = blob[4], blob[5], blob[6], blob[7]
    mx, my = struct.unpack_from("<hh", blob, 8)
    sel, roms, net, phase = blob[12], blob[13], blob[14], blob[15]
    off = 16
    vram_len = cols * rows
    vram = blob[off : off + vram_len]; off += vram_len
    pal_fg = blob[off : off + 16]; off += 16
    pal_bg = blob[off : off + 16]; off += 16
    lines = rows * 8
    linecol = blob[off : off + lines]; off += lines
    ui_ctrl = blob[off : off + 16]; off += 16
    icon_buf = blob[off : off + 256]; off += 256
    cur_buf = blob[off : off + 180]; off += 180
    font = blob[off : off + 1024] if (font_custom and len(blob) >= off + 1024) else load_default_font()

    w, h = cols * 6, lines
    fb = bytearray(w * h)
    hl_line = ui_ctrl[2]
    hl_color = ui_ctrl[3]
    icon_y = ui_ctrl[0]
    cur_col = ui_ctrl[1] - 1 if ui_ctrl[1] > 0 else 0
    cur_y = ui_ctrl[7]

    for y in range(h):
        lc = hl_color if (hl_line < 192 and hl_line <= y < hl_line + 8) else linecol[y]
        bg = pal_bg[lc & 0x0F]
        fg = pal_fg[(lc >> 4) & 0x0F]
        trow = y >> 3
        in_row = y & 7
        base = y * w
        for c in range(cols):
            g = vram[trow * cols + c] & 0x7F
            bits = font[in_row * 128 + g]
            px = base + c * 6
            for p in range(6):
                fb[px + p] = fg if (bits & (0x80 >> p)) else bg

    if icon_y < h:
        for r in range(16):
            yy = icon_y + r
            if yy < h:
                fb[yy * w + 6 : yy * w + 22] = icon_buf[r * 16 : (r + 1) * 16]

    if cur_y < h:
        x0 = cur_col * 6
        for r in range(10):
            yy = cur_y + r
            if yy >= h:
                break
            row_raw = cur_buf[r * 18 : (r + 1) * 18]
            for px in range(18):
                xx = x0 + px
                if xx < w:
                    fb[yy * w + xx] = row_raw[CUR_INV[px]]

    sw, sh = w * scale, h * scale
    rgb = bytearray(sw * sh * 3)
    pal_lut = [rgb332_to_rgb888(i) for i in range(256)]
    for y in range(h):
        row_rgb = bytearray(sw * 3)
        for x in range(w):
            r8, g8, b8 = pal_lut[fb[y * w + x]]
            for sx in range(scale):
                di = (x * scale + sx) * 3
                row_rgb[di] = r8
                row_rgb[di + 1] = g8
                row_rgb[di + 2] = b8
        for sy in range(scale):
            start = (y * scale + sy) * sw * 3
            rgb[start : start + sw * 3] = row_rgb

    write_png(out_path, sw, sh, bytes(rgb))
    return {
        "cols": cols, "rows": rows, "view": view_mode, "phase": phase,
        "sel": sel, "roms": roms, "net": net, "mouse": [mx, my],
        "hl_line": hl_line, "cur_y": cur_y, "icon_y": icon_y, "png": str(out_path),
    }


BTN_BITS = {
    "B": 1 << 0, "Y": 1 << 1, "SELECT": 1 << 2, "SEL": 1 << 2,
    "START": 1 << 3, "ST": 1 << 3,
    "UP": 1 << 4, "U": 1 << 4, "DOWN": 1 << 5, "DN": 1 << 5, "D": 1 << 5,
    "LEFT": 1 << 6, "L": 1 << 6, "RIGHT": 1 << 7, "R": 1 << 7,
    "A": 1 << 8, "X": 1 << 9,
    "SL": 1 << 10, "L1": 1 << 10, "SR": 1 << 11, "R1": 1 << 11,
}

GLYPH_MAP = {
    95: "-", 96: "|", 97: "+", 98: "+", 99: "+", 100: "+",
    101: "+", 102: "+", 103: "+", 104: "+", 105: "+", 106: "=",
    107: ">", 108: "<", 109: "^", 110: "v",
    111: "#", 112: "#", 113: ".", 114: "=", 115: "^", 116: "v",
    117: "*", 118: "v", 119: "*", 120: " ", 121: "x",
    122: "/", 123: "S", 124: "W", 125: "W", 126: "W", 127: "M",
}


def decode_scr_to_txt(blob: bytes) -> str:
    if len(blob) >= 8 and blob[:4] == b"BL6A":
        cols, rows = blob[4], blob[5]
        vram = blob[8 : 8 + cols * rows]
        out = []
        for r in range(rows):
            row = vram[r * cols : (r + 1) * cols]
            out.append("".join(chr(b) if 32 <= b < 127 else " " for b in row).rstrip())
        out.append(f"--- app mode {cols}x{rows} ---")
        return "\n".join(out) + "\n"
    if len(blob) < 16 or blob[:4] != b"BL6S":
        raise RuntimeError(f"Invalid /scr header ({len(blob)} bytes)")
    cols, rows, view_mode = blob[4], blob[5], blob[7]
    mx, my = struct.unpack_from("<hh", blob, 8)
    sel, roms, net, phase = blob[12], blob[13], blob[14], blob[15]
    vram = blob[16 : 16 + cols * rows]
    ui_ctrl_off = 16 + cols * rows + 32 + rows * 8
    ui_ctrl = blob[ui_ctrl_off : ui_ctrl_off + 16]
    hl_row = (ui_ctrl[2] // 8) if ui_ctrl[2] < rows * 8 else -1
    out = []
    for r in range(rows):
        mark = ">" if r == hl_row else " "
        chars = []
        for c in range(cols):
            g = vram[r * cols + c] & 0x7F
            chars.append(chr(g + 32) if g < 95 else GLYPH_MAP.get(g, "#"))
        out.append(mark + "".join(chars))
    out.append(f"--- v={view_mode} ph={phase} sel={sel} roms={roms} net={net} m=({mx},{my}) cy={ui_ctrl[7]} ---")
    return "\n".join(out) + "\n"


def lz4_compress_block(src: bytes) -> bytes:
    """Zero-dependency raw LZ4 block encoder compatible with coproc_lz4_decompress_block()."""
    n = len(src)
    if n == 0:
        return b""
    out = bytearray()
    ht: dict[bytes, int] = {}
    ip = 0
    anchor = 0
    match_end = n - 5
    limit = n - 12
    while ip <= limit:
        k = src[ip : ip + 4]
        ref = ht.get(k)
        ht[k] = ip
        if ref is not None and (ip - ref) <= 0xFFFF and src[ref : ref + 4] == k:
            ml = 4
            while (ip + ml) < match_end and src[ref + ml] == src[ip + ml]:
                ml += 1
            lit_len = ip - anchor
            tok_lit = 15 if lit_len >= 15 else lit_len
            tok_ml = 15 if (ml - 4) >= 15 else (ml - 4)
            out.append((tok_lit << 4) | tok_ml)
            if lit_len >= 15:
                rem = lit_len - 15
                while rem >= 255:
                    out.append(255)
                    rem -= 255
                out.append(rem)
            out.extend(src[anchor:ip])
            off = ip - ref
            out.append(off & 0xFF)
            out.append((off >> 8) & 0xFF)
            if (ml - 4) >= 15:
                rem = (ml - 4) - 15
                while rem >= 255:
                    out.append(255)
                    rem -= 255
                out.append(rem)
            ip += ml
            anchor = ip
        else:
            ip += 1
    lit_len = n - anchor
    tok_lit = 15 if lit_len >= 15 else lit_len
    out.append(tok_lit << 4)
    if lit_len >= 15:
        rem = lit_len - 15
        while rem >= 255:
            out.append(255)
            rem -= 255
        out.append(rem)
    out.extend(src[anchor:n])
    return bytes(out)


def encode_bl6_lz4_stream(data: bytes) -> bytes:
    """Frame data into 512-byte (or final tail) [uint16_le flen][raw LZ4 block] chunks for Z:1."""
    out = bytearray()
    for off in range(0, len(data), 512):
        blk = lz4_compress_block(data[off : off + 512])
        if len(blk) == 0 or len(blk) > 544:
            raise RuntimeError(f"LZ4 block frame out of range ({len(blk)} B at offset {off})")
        out.extend(struct.pack("<H", len(blk)))
        out.extend(blk)
    return bytes(out)


def http_req_status(host: str, port: int, path: str, method: str = "GET",
                    data: bytes | None = None, headers: dict[str, str] | None = None,
                    timeout: float = 5.0) -> tuple[int, bytes]:
    url = f"http://{host}:{port}{path}"
    hdrs = {"Connection": "close"}
    if headers:
        hdrs.update(headers)
    req = urllib.request.Request(url, data=data, headers=hdrs, method=method)
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            return resp.status, resp.read()
    except urllib.error.HTTPError as e:
        body = e.read().decode("utf-8", errors="replace").strip()
        raise RuntimeError(f"HTTP {e.code} {e.reason}: {body}") from None


def http_req(host: str, port: int, path: str, method: str = "GET",
             data: bytes | None = None, headers: dict[str, str] | None = None,
             timeout: float = 5.0) -> bytes:
    _, body = http_req_status(host, port, path, method=method, data=data, headers=headers, timeout=timeout)
    return body


def fetch_scr(host: str, port: int, timeout: float = 8.0) -> bytes:
    """Fetch /scr; in App Debug mode retries on 202 Accepted while AVR uploads its screen."""
    deadline = time.monotonic() + timeout
    while True:
        code, body = http_req_status(host, port, "/scr", timeout=min(5.0, max(1.0, deadline - time.monotonic())))
        if code != 202:
            return body
        if time.monotonic() >= deadline:
            raise RuntimeError("Timed out waiting for AVR screen upload (HTTP 202 pending)")
        time.sleep(0.35)


def load_boot_image_4k(path: Path) -> bytes:
    """Load a 4,096-byte ATmega644 boot-section image (0xF000..0xFFFF) from .bin or Intel .hex."""
    raw = path.read_bytes()
    if path.suffix.lower() != ".hex" and len(raw) == 4096:
        img = raw
    else:
        buf = bytearray([0xFF] * 4096)
        upper = 0
        for line in raw.decode("ascii").splitlines():
            line = line.strip()
            if not line or not line.startswith(":"):
                continue
            b = bytes.fromhex(line[1:])
            cnt, addr, rtype = b[0], (b[1] << 8) | b[2], b[3]
            if rtype == 0x00:
                for i in range(cnt):
                    a = upper + addr + i
                    if 0xF000 <= a < 0x10000:
                        buf[a - 0xF000] = b[4 + i]
            elif rtype == 0x02:
                upper = ((b[4] << 8) | b[5]) << 4
            elif rtype == 0x04:
                upper = ((b[4] << 8) | b[5]) << 16
            elif rtype == 0x01:
                break
        img = bytes(buf)
    if len(img) != 4096 or img[2:6] != bytes.fromhex("b0 07 10 ad"):
        raise RuntimeError(f"Invalid 4 KiB BL5/BL6 image in {path}")
    return img


def main() -> int:
    ap = argparse.ArgumentParser(description="BL6 LAN remote control, screenshot, log, and test CLI")
    ap.add_argument("--host", default=os.environ.get("BL6_HOST", "192.168.0.11"))
    ap.add_argument("--port", type=int, default=int(os.environ.get("BL6_PORT", "6060")))
    sub = ap.add_subparsers(dest="cmd", required=True)

    sub.add_parser("status", help="Fetch extended BL6 status JSON (/s)")
    sub.add_parser("txt", help="Print live 38x23 ASCII screen (/txt)")
    p_log = sub.add_parser("log", help="Fetch live BL6 circular debug log (/log)")
    p_log.add_argument("--clear", action="store_true")

    p_shot = sub.add_parser("shot", help="Capture pixel-exact PNG screenshot (/scr)")
    p_shot.add_argument("out", help="Output PNG path")
    p_shot.add_argument("--scale", type=int, default=2)

    p_press = sub.add_parser("press", help="Inject SNES joypad button(s) (/in)")
    p_press.add_argument("buttons", help="e.g. UP, DOWN, A, B, X, Y, START, SELECT, L1, R1")
    p_press.add_argument("--hold", type=int, default=2, help="Frames to hold (1..60)")
    p_press.add_argument("--wait", type=float, default=0.12, help="Seconds to wait after press")

    p_key = sub.add_parser("key", help="Inject a keyboard ASCII byte (/in?k=<hex>)")
    p_key.add_argument("char", help="Single ASCII character, ESC, ENTER, BS, or hex byte (e.g. 0x0D)")
    p_key.add_argument("--wait", type=float, default=0.12)

    p_dbg = sub.add_parser("dbg", help="Query or toggle sticky :6060 App Debug mode (/dbg)")
    p_dbg.add_argument("state", nargs="?", choices=["on", "off", "status"], default="status")
    p_dbg.add_argument("--cols", type=int, default=0)
    p_dbg.add_argument("--rows", type=int, default=0)

    p_mouse = sub.add_parser("mouse", help="Move mouse cursor and optionally click (/in)")
    p_mouse.add_argument("x", type=int)
    p_mouse.add_argument("y", type=int)
    p_mouse.add_argument("--click", choices=["L", "R", ""], default="")
    p_mouse.add_argument("--hold", type=int, default=2)
    p_mouse.add_argument("--wait", type=float, default=0.12)

    p_push = sub.add_parser("push", help="Push .UZE or file over LAN (/p or /sd)")
    p_push.add_argument("file")
    p_push.add_argument("--sd", default="", help="8.3 destination filename on SD root")
    p_push.add_argument("--no-boot", action="store_true")
    p_push.add_argument("--lz4", action="store_true", help="Force Z:1 chunked LZ4 compression")
    p_push.add_argument("--no-lz4", action="store_true", help="Disable automatic Z:1 chunked LZ4 compression")
    p_push.add_argument("--timeout", type=float, default=0.0, help="Transfer timeout in seconds (0=auto)")

    p_wait = sub.add_parser("wait-ready", help="Poll /s until BL6 responds")
    p_wait.add_argument("--timeout", type=float, default=30.0)

    p_buf = sub.add_parser("buf", help="Query or set runtime lwIP TCP_WND, OTA timeout & UART TXFIFO/pace (/buf)")
    p_buf.add_argument("profile", nargs="?", default="", help="default|heap|fast or exact window bytes (1440..8640)")
    p_buf.add_argument("--ota-ms", type=int, default=0, help="AT+USEROTA read timeout in ms (5000..60000)")
    p_buf.add_argument("--txf", type=int, default=-1, help="BL6 blank_prog UART_TXFIFO_CNT cap (0..8)")
    p_buf.add_argument("--txp", type=int, default=-1, help="BL6 blank_prog inter-byte pace in us (0..30)")

    p_bl = sub.add_parser("bl-update", help="Hands-free AVR bootloader OTA via SPI RAM BJMB (/bl)")
    p_bl.add_argument("image", help="4 KiB raw .bin or Intel .hex (e.g. thin-fit.hex)")
    p_bl.add_argument("--bootjacker", default="", help="Optional BJTOV5.UZE to push via /p immediately after staging")
    p_bl.add_argument("--boot-sd", action="store_true", help="Auto-boot BJTOV5.UZE from SD after staging")
    p_bl.add_argument("--wait-reboot", type=float, default=25.0, help="Seconds to wait for reboot into new BL6")

    p_fw = sub.add_parser("fw-update", help="Direct ESP8266 firmware OTA over :6060 (POST /fw, zero AT+USEROTA)")
    p_fw.add_argument("image", help="ESP8266 esp-at.bin firmware image")
    p_fw.add_argument("--wait-reboot", type=float, default=35.0, help="Seconds to wait for BL6 after ESP reboot")

    args = ap.parse_args()

    if args.cmd == "status":
        raw = http_req(args.host, args.port, "/s")
        print(json.dumps(json.loads(raw.decode("utf-8")), indent=2))
        return 0
    if args.cmd == "txt":
        blob = fetch_scr(args.host, args.port, timeout=10.0)
        sys.stdout.write(decode_scr_to_txt(blob))
        return 0
    if args.cmd == "log":
        path = "/log?clr=1" if args.clear else "/log"
        sys.stdout.write(http_req(args.host, args.port, path).decode("utf-8", errors="replace"))
        return 0
    if args.cmd == "shot":
        blob = fetch_scr(args.host, args.port, timeout=10.0)
        if blob[:4] == b"BL6A":
            txt = decode_scr_to_txt(blob)
            Path(args.out).write_text(txt, encoding="utf-8")
            print(json.dumps({"ok": 1, "mode": "app", "cols": blob[4], "rows": blob[5], "out": args.out}))
            return 0
        info = render_scr_to_png(blob, Path(args.out), scale=args.scale)
        print(json.dumps(info))
        return 0
    if args.cmd == "key":
        s = args.char
        kmap = {"ENTER": 13, "CR": 13, "ESC": 27, "BS": 8, "TAB": 9, "SPACE": 32}
        if s.upper() in kmap:
            kb = kmap[s.upper()]
        elif len(s) == 1:
            kb = ord(s)
        else:
            kb = int(s, 0) & 0xFF
        raw = http_req(args.host, args.port, f"/in?k={kb:02X}")
        if args.wait > 0:
            time.sleep(args.wait)
        print(raw.decode("utf-8").strip())
        return 0
    if args.cmd == "dbg":
        params = {}
        if args.state in ("on", "off"):
            params["on"] = 1 if args.state == "on" else 0
        if args.cols > 0:
            params["c"] = args.cols
        if args.rows > 0:
            params["r"] = args.rows
        path = "/dbg?" + urllib.parse.urlencode(params) if params else "/dbg"
        raw = http_req(args.host, args.port, path)
        print(json.dumps(json.loads(raw.decode("utf-8")), indent=2))
        return 0
    if args.cmd == "press":
        mask = 0
        for tok in re.split(r"[,+]", args.buttons.strip().upper()):
            if tok:
                if tok in BTN_BITS:
                    mask |= BTN_BITS[tok]
                else:
                    mask |= int(tok, 16)
        q = urllib.parse.urlencode({"m": f"{mask:X}", "n": args.hold})
        raw = http_req(args.host, args.port, f"/in?{q}")
        if args.wait > 0:
            time.sleep(args.wait)
        print(raw.decode("utf-8").strip())
        return 0
    if args.cmd == "mouse":
        params: dict[str, object] = {"x": args.x, "y": args.y, "n": args.hold}
        if args.click:
            params["c"] = args.click
        q = urllib.parse.urlencode(params)
        raw = http_req(args.host, args.port, f"/in?{q}")
        if args.wait > 0:
            time.sleep(args.wait)
        print(raw.decode("utf-8").strip())
        return 0
    if args.cmd == "push":
        data = Path(args.file).read_bytes()
        raw_len = len(data)
        crc = f"{zlib.crc32(data) & 0xFFFFFFFF:08X}"
        if args.sd:
            ep = "/sd" if args.no_boot else "/p"
            q = urllib.parse.urlencode({"f": args.sd, "boot": "0" if args.no_boot else "1"})
            path = f"{ep}?{q}"
        else:
            path = "/p"
        use_lz4 = args.lz4 or (not args.no_lz4 and (bool(args.sd) or raw_len >= 65536))
        payload = data
        hdrs: dict[str, str] = {
            "Content-Type": "application/octet-stream",
            "C": crc,
            "Connection": "close",
        }
        if use_lz4 and raw_len > 0:
            lz4_data = encode_bl6_lz4_stream(data)
            if args.lz4 or len(lz4_data) < raw_len:
                payload = lz4_data
                hdrs["Z"] = "1"
                hdrs["U"] = str(raw_len)
        timeout = args.timeout if args.timeout > 0 else (900.0 if args.sd else 120.0)
        total = len(payload)
        show_prog = total > 131072 or bool(args.sd)
        if show_prog:
            mode = f"LZ4 {total:,}/{raw_len:,} B ({100.0 * total / max(1, raw_len):.1f}%)" if "Z" in hdrs else f"raw {total:,} B"
            print(f"Pushing {args.file} -> {path} ({mode}, CRC {crc})", file=sys.stderr, flush=True)
        t0 = time.monotonic()
        conn = http.client.HTTPConnection(args.host, args.port, timeout=timeout)
        try:
            conn.connect()
            sock = conn.sock
            if sock is not None:
                try:
                    sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                except OSError:
                    pass
            conn.putrequest("POST", path)
            conn.putheader("Content-Length", str(total))
            for k, v in hdrs.items():
                conn.putheader(k, v)
            conn.endheaders()
            sent = 0
            next_log = 262144
            send_err: Exception | None = None
            while sent < total:
                part = payload[sent : sent + 4096]
                try:
                    conn.send(part)
                except OSError as e:
                    send_err = e
                    break
                sent += len(part)
                if show_prog and (sent >= next_log or sent == total):
                    dt = max(0.001, time.monotonic() - t0)
                    print(
                        f"  sent {sent:,}/{total:,} B ({100.0 * sent / total:.1f}%) "
                        f"wire {sent / 1024 / dt:.1f} KiB/s",
                        file=sys.stderr,
                        flush=True,
                    )
                    next_log += 262144
            try:
                resp = conn.getresponse()
                body = resp.read().decode("utf-8", errors="replace").strip()
            except Exception:
                if send_err is not None:
                    raise send_err
                raise
            dt = max(0.001, time.monotonic() - t0)
            if show_prog:
                print(
                    f"HTTP {resp.status} {resp.reason} in {dt:.1f}s "
                    f"(eff {raw_len / 1024 / dt:.1f} KiB/s)",
                    file=sys.stderr,
                    flush=True,
                )
            if resp.status != 200:
                raise RuntimeError(f"HTTP {resp.status} {resp.reason}: {body}")
            print(body)
            return 0
        finally:
            conn.close()
    if args.cmd == "wait-ready":
        deadline = time.monotonic() + args.timeout
        while time.monotonic() < deadline:
            try:
                raw = http_req(args.host, args.port, "/s", timeout=2.0)
                print(raw.decode("utf-8").strip())
                return 0
            except Exception:
                time.sleep(0.5)
        print("TIMEOUT waiting for BL6 :6060/s", file=sys.stderr)
        return 1
    if args.cmd == "buf":
        params: dict[str, object] = {}
        prof = args.profile.strip().lower()
        pmap = {"default": 0, "def": 0, "heap": 1, "heap_saver": 1, "fast": 2, "fast_dl": 2}
        if prof:
            if prof in pmap:
                params["p"] = pmap[prof]
            else:
                params["p"] = 3
                params["w"] = int(prof)
        if args.ota_ms > 0:
            params["t"] = args.ota_ms
        if args.txf >= 0:
            params["f"] = args.txf
        if args.txp >= 0:
            params["g"] = args.txp
        path = "/buf?" + urllib.parse.urlencode(params) if params else "/buf"
        raw = http_req(args.host, args.port, path)
        print(json.dumps(json.loads(raw.decode("utf-8")), indent=2))
        return 0
    if args.cmd == "bl-update":
        img = load_boot_image_4k(Path(args.image))
        crc = f"{zlib.crc32(img) & 0xFFFFFFFF:08X}"
        path = "/bl?boot=1" if args.boot_sd else "/bl"
        raw = http_req(
            args.host, args.port, path, method="POST", data=img,
            headers={"Content-Type": "application/octet-stream", "C": crc}, timeout=30.0,
        )
        print("STAGE:", raw.decode("utf-8").strip())
        if args.bootjacker:
            bj_data = Path(args.bootjacker).read_bytes()
            bj_crc = f"{zlib.crc32(bj_data) & 0xFFFFFFFF:08X}"
            raw2 = http_req(
                args.host, args.port, "/p", method="POST", data=bj_data,
                headers={"Content-Type": "application/octet-stream", "C": bj_crc}, timeout=60.0,
            )
            print("LAUNCH BJ:", raw2.decode("utf-8").strip())
        if args.bootjacker or args.boot_sd:
            time.sleep(2.5)
            deadline = time.monotonic() + args.wait_reboot
            while time.monotonic() < deadline:
                try:
                    st = json.loads(http_req(args.host, args.port, "/s", timeout=2.0).decode("utf-8"))
                    print("REBOOTED:", json.dumps(st))
                    return 0 if st.get("bj") == 1 else 2
                except Exception:
                    time.sleep(0.5)
            print("TIMEOUT waiting for BootJacker reboot into new BL6", file=sys.stderr)
            return 1
        return 0
    if args.cmd == "fw-update":
        data = Path(args.image).read_bytes()
        if len(data) < 4096 or data[0] != 0xE9:
            raise RuntimeError(f"Invalid ESP8266 image {args.image} ({len(data)} B, magic=0x{data[0]:02X})")
        crc = f"{zlib.crc32(data) & 0xFFFFFFFF:08X}"
        t0 = time.monotonic()
        with socket.create_connection((args.host, args.port), timeout=10.0) as s:
            try:
                s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            except OSError:
                pass
            s.settimeout(30.0)
            req = (
                f"POST /fw HTTP/1.1\r\n"
                f"Host: {args.host}:{args.port}\r\n"
                f"Content-Length: {len(data)}\r\n"
                f"C: {crc}\r\n"
                f"Expect: 100-continue\r\n"
                f"Connection: close\r\n\r\n"
            ).encode("ascii")
            s.sendall(req)
            print(f"Erasing ESP8266 OTA partition ({len(data)} B, CRC {crc})...", flush=True)
            pre = b""
            while b"\r\n\r\n" not in pre:
                chunk = s.recv(512)
                if not chunk:
                    raise RuntimeError(f"EOF waiting for 100 Continue ({pre!r})")
                pre += chunk
            hdr_part, rest = pre.split(b"\r\n\r\n", 1)
            status_line = hdr_part.split(b"\r\n", 1)[0].decode("ascii", "replace")
            if "100" not in status_line:
                body_err = (rest + s.recv(512)).decode("utf-8", "replace").strip()
                raise RuntimeError(f"POST /fw rejected ({status_line}): {body_err}")
            print(f"Erase done in {time.monotonic() - t0:.1f}s — streaming firmware...", flush=True)
            sent = 0
            next_mark = 131072
            tcp_info_opt = getattr(socket, "TCP_INFO", None)
            while sent < len(data):
                if tcp_info_opt is not None:
                    tw = time.monotonic()
                    while (time.monotonic() - tw) < 10.0:
                        try:
                            raw_ti = s.getsockopt(socket.IPPROTO_TCP, tcp_info_opt, 104)
                            if struct.unpack_from("<I", raw_ti, 24)[0] < 2:
                                break
                        except OSError:
                            break
                        time.sleep(0.005)
                piece = data[sent : sent + 1024]
                s.sendall(piece)
                sent += len(piece)
                if sent >= next_mark:
                    print(f"  {sent}/{len(data)} B ({time.monotonic() - t0:.1f}s)", flush=True)
                    next_mark += 131072
                time.sleep(0.008)
            resp = rest
            while True:
                try:
                    c = s.recv(1024)
                except socket.timeout:
                    break
                if not c:
                    break
                resp += c
        hdr_body = resp.split(b"\r\n\r\n", 1)
        body = (hdr_body[1] if len(hdr_body) > 1 else resp).decode("utf-8", "replace").strip()
        print(f"UPLOAD ({time.monotonic() - t0:.2f}s):", body, flush=True)
        j = json.loads(body)
        if not j.get("ok"):
            return 2
        if args.wait_reboot > 0:
            time.sleep(2.5)
            deadline = time.monotonic() + args.wait_reboot
            while time.monotonic() < deadline:
                try:
                    st = json.loads(http_req(args.host, args.port, "/s", timeout=2.0).decode("utf-8"))
                    print("REBOOTED:", json.dumps(st))
                    return 0
                except Exception:
                    time.sleep(0.5)
            print("TIMEOUT waiting for BL6 after ESP8266 reboot", file=sys.stderr)
            return 1
        return 0
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
