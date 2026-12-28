#!/usr/bin/env python3
"""
UzenetOS (UNOS) Build 19 Server Backends:
  1. RetroVmSession    — Unified Retro Computer Suite ("retrovm"):
       [0] Mac Plus (umac-headless + umac_fastboot.so ~0.9s boot + persistent H:/MAC/ disk + warm RAM pool!)
       [1] FreeDOS 8086 PC (8086tiny PTY + persistent H:/DOS/C_DRIVE.IMG)
       [2] Apple IIe (interactive AppleSoft BASIC + HGR/HPLOT/GR graphics + Wozmon + H:/APPLE2/)
       [3] Commodore 64 (interactive BASIC V2 + PETSCII/VIC-II Hi-Res + H:/C64/)
  2. YouTubeSession    — Windowed YouTube Player ("youtube"):
       yt-dlp search + live 128x64 Bayer-dithered 1bpp delta-strip streaming + pause/seek!
  3. HomeAssistSession — Home Assistant & MQTT Smart Home Dashboard ("homeassist"):
       Live Home Assistant REST API (/api/states, /api/services) + H:/HOMEASSIST.JSON + Demo House!
"""
from __future__ import annotations

import json
import math
import mmap
import os
import pathlib
import random
import re
import shutil
import socket
import struct
import subprocess
import threading
import time
import urllib.error
import urllib.request

# ---------------------------------------------------------------------------
# Compact 3x5 bitmap font for 128x64 1bpp console/text rendering (32 cols x 10 rows!)
# ---------------------------------------------------------------------------
_FONT3X5 = {
    " ": (0, 0, 0, 0, 0),
    "!": (2, 2, 2, 0, 2), '"': (5, 5, 0, 0, 0), "#": (5, 7, 5, 7, 5),
    "$": (3, 6, 3, 6, 7), "%": (5, 1, 2, 4, 5), "&": (2, 5, 2, 5, 3),
    "'": (2, 2, 0, 0, 0), "(": (1, 2, 2, 2, 1), ")": (4, 2, 2, 2, 4),
    "*": (0, 5, 2, 5, 0), "+": (0, 2, 7, 2, 0), ",": (0, 0, 0, 2, 4),
    "-": (0, 0, 7, 0, 0), ".": (0, 0, 0, 0, 2), "/": (1, 1, 2, 4, 4),
    "0": (7, 5, 5, 5, 7), "1": (2, 6, 2, 2, 7), "2": (7, 1, 7, 4, 7),
    "3": (7, 1, 7, 1, 7), "4": (5, 5, 7, 1, 1), "5": (7, 4, 7, 1, 7),
    "6": (7, 4, 7, 5, 7), "7": (7, 1, 2, 2, 2), "8": (7, 5, 7, 5, 7),
    "9": (7, 5, 7, 1, 7), ":": (0, 2, 0, 2, 0), ";": (0, 2, 0, 2, 4),
    "<": (1, 2, 4, 2, 1), "=": (0, 7, 0, 7, 0), ">": (4, 2, 1, 2, 4),
    "?": (7, 1, 3, 0, 2), "@": (7, 5, 7, 4, 7),
    "A": (2, 5, 7, 5, 5), "B": (6, 5, 6, 5, 6), "C": (7, 4, 4, 4, 7),
    "D": (6, 5, 5, 5, 6), "E": (7, 4, 6, 4, 7), "F": (7, 4, 6, 4, 4),
    "G": (7, 4, 5, 5, 7), "H": (5, 5, 7, 5, 5), "I": (7, 2, 2, 2, 7),
    "J": (1, 1, 1, 5, 7), "K": (5, 5, 6, 5, 5), "L": (4, 4, 4, 4, 7),
    "M": (5, 7, 5, 5, 5), "N": (5, 7, 7, 5, 5), "O": (7, 5, 5, 5, 7),
    "P": (7, 5, 7, 4, 4), "Q": (7, 5, 5, 7, 3), "R": (6, 5, 6, 5, 5),
    "S": (7, 4, 7, 1, 7), "T": (7, 2, 2, 2, 2), "U": (5, 5, 5, 5, 7),
    "V": (5, 5, 5, 5, 2), "W": (5, 5, 5, 7, 5), "X": (5, 5, 2, 5, 5),
    "Y": (5, 5, 2, 2, 2), "Z": (7, 1, 2, 4, 7),
    "[": (3, 2, 2, 2, 3), "\\": (4, 4, 2, 1, 1), "]": (6, 2, 2, 2, 6),
    "^": (2, 5, 0, 0, 0), "_": (0, 0, 0, 0, 7),
}


def _fb_set_px(fb: bytearray, x: int, y: int, ink: int = 1):
    if 0 <= x < 128 and 0 <= y < 64:
        idx = (y << 4) + (x >> 3)
        bit = 0x80 >> (x & 7)
        if ink:
            fb[idx] |= bit
        else:
            fb[idx] &= (~bit) & 0xFF


def _fb_draw_char(fb: bytearray, x0: int, y0: int, ch: str, ink: int = 1):
    g = _FONT3X5.get(ch.upper(), _FONT3X5[" "])
    for r in range(5):
        bits = g[r]
        if bits:
            if bits & 4:
                _fb_set_px(fb, x0, y0 + r, ink)
            if bits & 2:
                _fb_set_px(fb, x0 + 1, y0 + r, ink)
            if bits & 1:
                _fb_set_px(fb, x0 + 2, y0 + r, ink)


def _fb_draw_text(fb: bytearray, x0: int, y0: int, text: str, ink: int = 1, max_chars: int = 32):
    x = x0
    for ch in text[:max_chars]:
        _fb_draw_char(fb, x, y0, ch, ink)
        x += 4


def _fb_line(fb: bytearray, x0: int, y0: int, x1: int, y1: int, ink: int = 1):
    dx = abs(x1 - x0)
    dy = -abs(y1 - y0)
    sx = 1 if x0 < x1 else -1
    sy = 1 if y0 < y1 else -1
    err = dx + dy
    while True:
        _fb_set_px(fb, x0, y0, ink)
        if x0 == x1 and y0 == y1:
            break
        e2 = 2 * err
        if e2 >= dy:
            err += dy
            x0 += sx
        if e2 <= dx:
            err += dx
            y0 += sy


# ===========================================================================
# 1. Warm Mac Plus Pool (fast-boot umac_fastboot.so + persistent H:/MAC/ disk + live RAM resume!)
# ===========================================================================
class _WarmMacSlot:
    def __init__(self, key: str, proc, fb_path: str, fb_file, fb_mm, disk_name: str, writable: bool):
        self.key = key
        self.proc = proc
        self.fb_path = fb_path
        self.fb_file = fb_file
        self.fb_mm = fb_mm
        self.disk_name = disk_name
        self.writable = writable
        self.last_used = time.monotonic()

    def alive(self) -> bool:
        return self.proc is not None and self.proc.poll() is None

    def close(self):
        if self.proc is not None:
            try:
                if self.proc.stdin:
                    self.proc.stdin.write(b"Q\n")
                    self.proc.stdin.flush()
            except Exception:
                pass
            try:
                self.proc.terminate()
                self.proc.wait(timeout=1.0)
            except Exception:
                try:
                    self.proc.kill()
                except Exception:
                    pass
            self.proc = None
        if self.fb_mm is not None:
            try:
                self.fb_mm.close()
            except Exception:
                pass
            self.fb_mm = None
        if self.fb_file is not None:
            try:
                self.fb_file.close()
            except Exception:
                pass
            self.fb_file = None
        if self.fb_path:
            try:
                os.unlink(self.fb_path)
            except OSError:
                pass
            self.fb_path = ""


_MAC_POOL_LOCK = threading.Lock()
_MAC_POOL: dict[str, _WarmMacSlot] = {}
_MAC_POOL_MAX = 4
_MAC_POOL_TTL = 1800.0  # Keep user's Mac Plus RAM alive for 30 minutes across window closes!


def _mac_pool_gc():
    now = time.monotonic()
    dead = [k for k, v in _MAC_POOL.items() if not v.alive() or (now - v.last_used) > _MAC_POOL_TTL]
    for k in dead:
        _MAC_POOL.pop(k).close()
    while len(_MAC_POOL) > _MAC_POOL_MAX:
        oldest = min(_MAC_POOL.items(), key=lambda kv: kv[1].last_used)[0]
        _MAC_POOL.pop(oldest).close()


def _ensure_user_mac_disk(shared_disk: pathlib.Path, user: str | None, netfs) -> tuple[pathlib.Path, bool]:
    """Clone shared System 6.0.8 disk into H:/MAC/ for logged-in users so all files & saves persist!"""
    if not user or netfs is None:
        return shared_disk, False
    try:
        udir = netfs.user_root(user) / "MAC"
        udir.mkdir(parents=True, exist_ok=True)
        # If user already uploaded their own disk into H:/MAC/, prefer it
        dst = udir / shared_disk.name
        if dst.is_file() and dst.stat().st_size >= 409600:
            return dst, True
        # Ensure at least 512 MiB free before cloning a 40 MB image
        st = shutil.disk_usage(str(udir))
        if st.free > 512 * 1024 * 1024:
            try:
                subprocess.run(["cp", "--reflink=auto", str(shared_disk), str(dst)],
                               check=True, timeout=15)
            except Exception:
                shutil.copyfile(str(shared_disk), str(dst))
            return dst, True
    except Exception:
        pass
    return shared_disk, False


# ===========================================================================
# 2. Interactive Apple IIe & Commodore 64 Micro-Emulators (zero missing ROMs!)
# ===========================================================================
_A2E_DEMOS: list[tuple[str, list[str]]] = [
    ("SPIRAL", [
        "10 HGR",
        "20 FOR A=0 TO 360 STEP 8",
        "30 R=A/12",
        "40 X=64+COS(A/18)*R:Y=32+SIN(A/18)*R/1.4",
        "50 HPLOT 64,32 TO X,Y",
        "60 NEXT A",
    ]),
    ("STARS", [
        "10 HGR",
        "20 FOR I=1 TO 80",
        "30 X=RND(1)*126:Y=RND(1)*62",
        "40 HPLOT X,Y",
        "50 NEXT I",
    ]),
    ("WAVE", [
        "10 HGR",
        "20 FOR X=0 TO 127 STEP 2",
        "30 Y=32+SIN(X/9)*22",
        "40 HPLOT X,Y",
        "50 NEXT X",
    ]),
    ("HELLO", [
        "10 HOME",
        '20 PRINT "APPLE //E ON UNOS!"',
        "30 FOR I=1 TO 5",
        '40 PRINT "LINE ";I;" READY"',
        "50 NEXT I",
    ]),
]

_C64_DEMOS: list[tuple[str, list[str]]] = [
    ("10PRINT", [
        "10 HIRES",
        "20 FOR Y=0 TO 56 STEP 8",
        "30 FOR X=0 TO 120 STEP 8",
        "40 IF RND(1)>0.5 THEN LINE X,Y TO X+7,Y+7",
        "50 IF RND(1)<=0.5 THEN LINE X+7,Y TO X,Y+7",
        "60 NEXT X",
        "70 NEXT Y",
    ]),
    ("MANDEL", [
        "10 HIRES",
        "20 FOR Y=0 TO 63 STEP 2",
        "30 FOR X=0 TO 127 STEP 2",
        "40 A=(X-86)/34:B=(Y-32)/24",
        "50 U=A:V=B:C=0",
        "60 IF U*U+V*V<4 AND C<8 THEN T=U*U-V*V+A:V=2*U*V+B:U=T:C=C+1:GOTO 60",
        "70 IF C>=7 THEN PLOT X,Y",
        "80 NEXT X",
        "90 NEXT Y",
    ]),
    ("SINE", [
        "10 HIRES",
        "20 FOR X=0 TO 127 STEP 2",
        "30 Y=32+SIN(X/8)*20+COS(X/19)*8",
        "40 PLOT X,Y:PLOT X,Y+1",
        "50 NEXT X",
    ]),
    ("BASIC", [
        '10 PRINT "C64 BASIC V2 ON UNOS!"',
        "20 FOR I=1 TO 5",
        '30 PRINT "COUNT = ";I*I',
        "40 NEXT I",
    ]),
]


class _RetroBasicMachine:
    """Compact Apple IIe / Commodore 64 interactive BASIC + Hi-Res graphics VM with H:/ persistence."""

    def __init__(self, flavor: str, get_user_fn, netfs):
        self.flavor = flavor  # "a2e" or "c64"
        self._get_user = get_user_fn
        self.netfs = netfs
        self.lines: list[str] = []
        self.cur = ""
        self.prog: dict[int, str] = {}
        self.gfx_mode = False
        self.gfx_fb = bytearray(1024)
        self.demo_idx = 0
        self.vars: dict[str, float] = {}
        self.reset()

    def _save_dir(self) -> pathlib.Path | None:
        user = self._get_user()
        if not user or self.netfs is None:
            return None
        d = self.netfs.user_root(user) / ("APPLE2" if self.flavor == "a2e" else "C64")
        d.mkdir(parents=True, exist_ok=True)
        return d

    def reset(self):
        self.gfx_mode = False
        self.gfx_fb = bytearray(1024)
        self.cur = ""
        self.prog = {}
        self.vars = {}
        if self.flavor == "a2e":
            self.lines = [
                "APPLE //E  64K  APPLESOFT",
                "TYPE BASIC, 'CATALOG', OR",
                "CLICK [DSK] TO RUN DEMOS!",
                "",
            ]
        else:
            self.lines = [
                "*** COMMODORE 64 BASIC V2 ***",
                "64K RAM  38911 BASIC BYTES",
                "READY. (CLICK [DSK] DEMOS!)",
                "",
            ]

    def _out(self, s: str):
        for chunk in [s[i:i + 30] for i in range(0, max(1, len(s)), 30)]:
            self.lines.append(chunk)
        if len(self.lines) > 10:
            self.lines = self.lines[-10:]

    def _eval_num(self, expr: str) -> float:
        e = expr.strip()
        if not e:
            return 0.0
        env = {
            "SIN": math.sin, "COS": math.cos, "ABS": abs, "INT": int,
            "SQR": lambda v: math.sqrt(max(0.0, float(v))),
            "RND": lambda _x=1: random.random(),
            "PEEK": lambda _a=0: 0,
            "AND": None, "OR": None,
        }
        e2 = re.sub(r"\bAND\b", " and ", e, flags=re.I)
        e2 = re.sub(r"\bOR\b", " or ", e2, flags=re.I)
        e2 = e2.replace("<>", "!=").replace("=", "==")
        # Undo <= >= != == corruption
        e2 = e2.replace("<==", "<=").replace(">==", ">=").replace("!==", "!=").replace("====", "==")
        loc = {k: v for k, v in self.vars.items()}
        try:
            return float(eval(e2, {"__builtins__": {}}, {**env, **loc}))
        except Exception:
            return 0.0

    def _exec_stmt(self, stmt: str) -> tuple[str, int]:
        s = stmt.strip()
        if not s:
            return ("", 0)
        up = s.upper()
        if up in ("HOME", "CLS"):
            self.gfx_mode = False
            self.lines = []
            return ("", 0)
        if up in ("TEXT",):
            self.gfx_mode = False
            return ("", 0)
        if up in ("HGR", "GR", "HIRES"):
            self.gfx_mode = True
            self.gfx_fb = bytearray(1024)
            return ("", 0)
        if up.startswith("PRINT") or up.startswith("?"):
            rest = s[5:].strip() if up.startswith("PRINT") else s[1:].strip()
            parts = [p.strip() for p in rest.split(";") if p.strip()]
            out_s = ""
            for p in parts:
                if len(p) >= 2 and p[0] == '"' and p[-1] == '"':
                    out_s += p[1:-1]
                else:
                    v = self._eval_num(p)
                    out_s += str(int(v)) if v == int(v) else f"{v:.2f}"
            self._out(out_s)
            return ("", 0)
        if up.startswith("HPLOT ") or up.startswith("PLOT ") or up.startswith("LINE "):
            self.gfx_mode = True
            body = s.split(None, 1)[1]
            if " TO " in body.upper():
                p1, p2 = re.split(r"\s+TO\s+", body, maxsplit=1, flags=re.I)
                a = p1.split(",")
                b = p2.split(",")
                if len(a) == 2 and len(b) == 2:
                    _fb_line(self.gfx_fb, int(self._eval_num(a[0])), int(self._eval_num(a[1])),
                             int(self._eval_num(b[0])), int(self._eval_num(b[1])), 1)
            else:
                a = body.split(",")
                if len(a) == 2:
                    _fb_set_px(self.gfx_fb, int(self._eval_num(a[0])), int(self._eval_num(a[1])), 1)
            return ("", 0)
        if up.startswith("GOTO "):
            return ("GOTO", int(self._eval_num(s[5:])))
        if up.startswith("IF "):
            m = re.match(r"IF\s+(.+?)\s+THEN\s+(.+)$", s, flags=re.I)
            if m and self._eval_num(m.group(1)):
                act = m.group(2).strip()
                if act.isdigit():
                    return ("GOTO", int(act))
                for sub in act.split(":"):
                    st, arg = self._exec_stmt(sub)
                    if st:
                        return (st, arg)
            return ("", 0)
        if up.startswith("POKE "):
            return ("", 0)
        if "=" in s:
            lhs, rhs = s.split("=", 1)
            nm = lhs.strip().upper()
            if nm.startswith("LET "):
                nm = nm[4:].strip()
            if nm and nm[0].isalpha():
                self.vars[nm] = self._eval_num(rhs)
        return ("", 0)

    def _run_program(self):
        if not self.prog:
            self._out("NO PROGRAM IN RAM")
            return
        nums = sorted(self.prog.keys())
        idx_map = {n: i for i, n in enumerate(nums)}
        pc = 0
        for_stack: list[tuple[str, float, float, int]] = []
        steps = 0
        while 0 <= pc < len(nums) and steps < 6000:
            steps += 1
            ln = self.prog[nums[pc]].strip()
            up = ln.upper()
            if up.startswith("FOR "):
                m = re.match(r"FOR\s+([A-Z]\w*)\s*=\s*(.+?)\s+TO\s+(.+?)(?:\s+STEP\s+(.+))?$", ln, flags=re.I)
                if m:
                    vn = m.group(1).upper()
                    v0 = self._eval_num(m.group(2))
                    v1 = self._eval_num(m.group(3))
                    st = self._eval_num(m.group(4)) if m.group(4) else 1.0
                    self.vars[vn] = v0
                    for_stack.append((vn, v1, st, pc + 1))
                pc += 1
                continue
            if up.startswith("NEXT"):
                if for_stack:
                    vn, v1, st, ret_pc = for_stack[-1]
                    nv = self.vars.get(vn, 0.0) + st
                    self.vars[vn] = nv
                    if (st >= 0 and nv <= v1 + 1e-6) or (st < 0 and nv >= v1 - 1e-6):
                        pc = ret_pc
                        continue
                    for_stack.pop()
                pc += 1
                continue
            jumped = False
            for sub in ln.split(":"):
                st_op, arg = self._exec_stmt(sub)
                if st_op == "GOTO" and arg in idx_map:
                    pc = idx_map[arg]
                    jumped = True
                    break
            if not jumped:
                pc += 1
        if not self.gfx_mode:
            self._out("READY." if self.flavor == "c64" else "]")

    def cycle_demo(self) -> str:
        demos = _A2E_DEMOS if self.flavor == "a2e" else _C64_DEMOS
        nm, code = demos[self.demo_idx % len(demos)]
        self.demo_idx = (self.demo_idx + 1) % len(demos)
        self.prog = {}
        for ln in code:
            n_s, rest = ln.split(None, 1)
            self.prog[int(n_s)] = rest
        self.gfx_mode = False
        self._out(f"LOADED {nm} -> RUN")
        self._run_program()
        return nm

    def on_key(self, code: int):
        if code == 27:  # ESC exits graphics back to prompt
            self.gfx_mode = False
            return
        if code in (8, 127):
            self.cur = self.cur[:-1]
            return
        if code in (10, 13):
            line = self.cur.strip()
            self.cur = ""
            prompt = "]" if self.flavor == "a2e" else ""
            if line:
                self._out(prompt + line)
                self._handle_line(line)
            return
        if 32 <= code <= 126 and len(self.cur) < 28:
            self.cur += chr(code).upper()

    def _handle_line(self, line: str):
        m = re.match(r"^(\d+)\s*(.*)$", line)
        if m:
            num = int(m.group(1))
            rest = m.group(2).strip()
            if rest:
                self.prog[num] = rest
            else:
                self.prog.pop(num, None)
            return
        up = line.upper().strip()
        if up == "RUN":
            self._run_program()
        elif up == "LIST":
            self.gfx_mode = False
            for k in sorted(self.prog.keys())[:8]:
                self._out(f"{k} {self.prog[k]}")
        elif up == "NEW":
            self.prog = {}
            self.gfx_mode = False
            self._out("READY." if self.flavor == "c64" else "OK")
        elif up in ("CATALOG", "DIR", 'LOAD "$",8'):
            self.gfx_mode = False
            demos = _A2E_DEMOS if self.flavor == "a2e" else _C64_DEMOS
            self._out("DEMOS: " + " ".join(n for n, _ in demos))
            sd = self._save_dir()
            if sd is not None:
                files = [f.stem for f in sorted(sd.glob("*.bas"))[:6]]
                if files:
                    self._out("H:/ " + " ".join(files))
        elif up.startswith("SAVE "):
            nm = re.sub(r"[^A-Z0-9_]", "", up[5:].replace('"', '').split(",")[0])[:8]
            sd = self._save_dir()
            if sd is not None and nm:
                txt = "\n".join(f"{k} {self.prog[k]}" for k in sorted(self.prog.keys()))
                (sd / f"{nm}.bas").write_text(txt + "\n", encoding="ascii", errors="ignore")
                self._out(f"SAVED {nm}.BAS TO H:/")
            else:
                self._out("LOGIN FOR H:/ SAVE")
        elif up.startswith("LOAD "):
            nm = re.sub(r"[^A-Z0-9_]", "", up[5:].replace('"', '').split(",")[0])[:8]
            demos = _A2E_DEMOS if self.flavor == "a2e" else _C64_DEMOS
            for dn, code in demos:
                if dn == nm:
                    self.prog = {int(ln.split(None, 1)[0]): ln.split(None, 1)[1] for ln in code}
                    self._out(f"LOADED {dn} (TYPE RUN)")
                    return
            sd = self._save_dir()
            if sd is not None and (sd / f"{nm}.bas").is_file():
                self.prog = {}
                for ln in (sd / f"{nm}.bas").read_text(encoding="ascii", errors="ignore").splitlines():
                    mm = re.match(r"^(\d+)\s+(.+)$", ln.strip())
                    if mm:
                        self.prog[int(mm.group(1))] = mm.group(2)
                self._out(f"LOADED H:/{nm}.BAS")
            else:
                self._out("FILE NOT FOUND")
        elif up == "CALL -151" and self.flavor == "a2e":
            self._out("*WOZMON: FF69 A9 00 8D 00 C0")
        else:
            for sub in line.split(":"):
                self._exec_stmt(sub)

    def render_128x64(self) -> bytes:
        if self.gfx_mode:
            return bytes(self.gfx_fb)
        # C64 renders dark background (inverted look in UNOS 1bpp: 1=dark, 0=white)
        fb = bytearray(1024)
        if self.flavor == "c64":
            for i in range(1024):
                fb[i] = 0xFF
            ink = 0
        else:
            ink = 1
        visible = self.lines[-8:]
        y = 2
        for ln in visible:
            _fb_draw_text(fb, 2, y, ln, ink, 31)
            y += 6
        prompt = ("]" if self.flavor == "a2e" else ">") + self.cur + "_"
        _fb_draw_text(fb, 2, 56, prompt, ink, 31)
        return bytes(fb)


# ===========================================================================
# 3. Unified RetroVmSession ("retrovm"): Mac Plus + FreeDOS + Apple IIe + C64
# ===========================================================================
class RetroVmSession:
    """Unified Retro Computer Hub (Mac Plus / FreeDOS / Apple IIe / Commodore 64)."""

    OUT_W = 128
    OUT_H = 64
    OUT_STRIDE = 16
    STRIP_ROWS = 4
    NUM_STRIPS = 16

    def __init__(self, get_user_fn, script_dir: pathlib.Path, netfs_ref=None):
        self._get_user = get_user_fn
        self.script_dir = script_dir
        self.netfs = netfs_ref
        self.lock = threading.Lock()
        self.mach = 0  # 0=Mac+, 1=FreeDOS, 2=Apple IIe, 3=C64
        self.mode = 0  # 0=Fit, 1=1:1 Zoom
        self.vx = 0
        self.vy = 0
        self.prev_strips: list[bytes | None] = [None] * self.NUM_STRIPS
        self.rr_idx = 0
        self.status = "Mac+ Booting..."
        self.mac_slot: _WarmMacSlot | None = None
        self.mac_disks: list[pathlib.Path] = []
        self.mac_disk_idx = 0
        self.dos_proc = None
        self.dos_fd = None
        self.dos_lines: list[str] = ["FreeDOS 8086tiny booting..."]
        self.dos_cur = ""
        self.a2e = _RetroBasicMachine("a2e", get_user_fn, netfs_ref)
        self.c64 = _RetroBasicMachine("c64", get_user_fn, netfs_ref)
        self._attach_mac(force_cold=False)

    def _pool_key(self) -> str:
        u = self._get_user()
        return f"u:{u}" if u else "guest"

    def _find_mac_media(self) -> tuple[pathlib.Path | None, list[pathlib.Path]]:
        rom = None
        disks: list[pathlib.Path] = []
        seen: set[str] = set()
        dirs: list[pathlib.Path] = []
        user = self._get_user()
        if user and self.netfs is not None:
            for sub in (self.netfs.user_root(user) / "MAC", self.netfs.user_root(user)):
                if sub.is_dir():
                    dirs.append(sub)
        for cand in (self.script_dir / "mac", pathlib.Path("/opt/uzenet/unos-radio/mac")):
            if cand.is_dir() and cand not in dirs:
                dirs.append(cand)
        for d in dirs:
            try:
                for fp in sorted(d.iterdir()):
                    if not fp.is_file():
                        continue
                    low = fp.name.lower()
                    if rom is None and (low in ("vmac.rom", "macplus.rom", "mac.rom") or low.endswith(".rom")):
                        if fp.stat().st_size >= 131072:
                            rom = fp
                    elif low.endswith((".dsk", ".img", ".hfv", ".hdv", ".hda")):
                        if fp.name not in seen:
                            seen.add(fp.name)
                            disks.append(fp)
            except OSError:
                pass
        return rom, disks

    def _attach_mac(self, force_cold: bool = False):
        key = self._pool_key()
        with _MAC_POOL_LOCK:
            _mac_pool_gc()
            if force_cold and key in _MAC_POOL:
                _MAC_POOL.pop(key).close()
            if key in _MAC_POOL and _MAC_POOL[key].alive():
                slot = _MAC_POOL[key]
                slot.last_used = time.monotonic()
                self.mac_slot = slot
                rw = " RW" if slot.writable else ""
                self.status = f"Mac+ {slot.disk_name}{rw}"[:20]
                return

        bin_p = None
        for cand in (self.script_dir / "umac-headless", pathlib.Path("/opt/uzenet/unos-radio/umac-headless")):
            if cand.is_file() and os.access(cand, os.X_OK):
                bin_p = cand
                break
        if bin_p is None:
            self.status = "umac-headless miss"
            return
        rom_p, self.mac_disks = self._find_mac_media()
        if rom_p is None:
            self.status = "Need vMac.ROM 128K"
            return
        if self.mac_disk_idx >= len(self.mac_disks):
            self.mac_disk_idx = 0

        fb_dir = "/dev/shm" if os.path.isdir("/dev/shm") else "/tmp"
        fb_path = os.path.join(fb_dir, f"unos-mac-{os.getpid()}-{int(time.time()*1000)}.fb")
        cmd = [str(bin_p), "-r", str(rom_p), "-f", fb_path]
        disk_nm = "No Disk"
        writable = False
        if self.mac_disks:
            dp = self.mac_disks[self.mac_disk_idx]
            dp, writable = _ensure_user_mac_disk(dp, self._get_user(), self.netfs)
            cmd.extend(["-d", str(dp)])
            if writable:
                cmd.append("-w")
            disk_nm = dp.stem[:11]

        env = os.environ.copy()
        fb_so = self.script_dir / "umac_fastboot.so"
        if not fb_so.is_file():
            fb_so = pathlib.Path("/opt/uzenet/unos-radio/umac_fastboot.so")
        if fb_so.is_file():
            env["LD_PRELOAD"] = str(fb_so)
            env["UMAC_FASTBOOT_FB"] = fb_path
        try:
            proc = subprocess.Popen(
                cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env
            )
            line = proc.stdout.readline().decode("ascii", "ignore").strip()
            if not line.startswith("READY"):
                proc.kill()
                self.status = "Bad Mac Plus ROM"
                return
            fb_file = open(fb_path, "rb")
            fb_mm = mmap.mmap(fb_file.fileno(), 512 * 342 // 8, access=mmap.ACCESS_READ)
            slot = _WarmMacSlot(key, proc, fb_path, fb_file, fb_mm, disk_nm, writable)
            with _MAC_POOL_LOCK:
                _MAC_POOL[key] = slot
                _mac_pool_gc()
            self.mac_slot = slot
            rw = " RW" if writable else ""
            self.status = f"Mac+ {disk_nm}{rw}"[:20]
        except Exception as exc:
            self.status = f"Err:{str(exc)[:15]}"

    def _start_dos(self, force_cold: bool = False):
        if self.dos_proc is not None and self.dos_proc.poll() is None and not force_cold:
            self.status = "FreeDOS 8086tiny"
            return
        self._stop_dos()
        dos_dir = self.script_dir / "dos"
        if not dos_dir.is_dir():
            dos_dir = pathlib.Path("/opt/uzenet/unos-radio/dos")
        bin_p = dos_dir / "8086tiny"
        bios_p = dos_dir / "bios"
        fd_p = dos_dir / "fd.img"
        if not (bin_p.is_file() and bios_p.is_file() and fd_p.is_file()):
            self.dos_lines = ["FreeDOS 8086tiny not installed"]
            self.status = "FreeDOS missing"
            return
        cmd = [str(bin_p), str(bios_p), str(fd_p)]
        user = self._get_user()
        if user and self.netfs is not None:
            hd = self.netfs.user_root(user) / "DOS" / "C_DRIVE.IMG"
            if hd.is_file():
                cmd.append(str(hd))
        try:
            import fcntl
            import pty
            mfd, sfd = pty.openpty()
            fl = fcntl.fcntl(mfd, fcntl.F_GETFL)
            fcntl.fcntl(mfd, fcntl.F_SETFL, fl | os.O_NONBLOCK)
            self.dos_proc = subprocess.Popen(
                cmd, stdin=sfd, stdout=sfd, stderr=sfd, close_fds=True, cwd=str(dos_dir)
            )
            os.close(sfd)
            self.dos_fd = mfd
            self.dos_lines = ["FreeDOS 8086 PC (8086tiny)", "Booting fd.img..."]
            self.dos_cur = ""
            self.status = "FreeDOS 8086 PC"
        except Exception as exc:
            self.status = f"DOS:{str(exc)[:15]}"

    def _stop_dos(self):
        if self.dos_proc is not None:
            try:
                self.dos_proc.terminate()
                self.dos_proc.wait(timeout=0.5)
            except Exception:
                try:
                    self.dos_proc.kill()
                except Exception:
                    pass
            self.dos_proc = None
        if self.dos_fd is not None:
            try:
                os.close(self.dos_fd)
            except OSError:
                pass
            self.dos_fd = None

    def _pump_dos(self):
        if self.dos_fd is None:
            return
        try:
            raw = os.read(self.dos_fd, 1024)
        except OSError:
            return
        if not raw:
            return
        txt = re.sub(rb"\x1b\[[0-9;?]*[A-Za-z]", b"", raw).decode("ascii", "ignore")
        for ch in txt:
            if ch == "\r":
                continue
            if ch == "\n":
                self.dos_lines.append(self.dos_cur)
                self.dos_cur = ""
                if len(self.dos_lines) > 12:
                    self.dos_lines = self.dos_lines[-12:]
            elif ch in ("\b", "\x7f"):
                self.dos_cur = self.dos_cur[:-1]
            elif 32 <= ord(ch) <= 126:
                self.dos_cur += ch
                if len(self.dos_cur) >= 31:
                    self.dos_lines.append(self.dos_cur)
                    self.dos_cur = ""

    def _send_mac(self, cmd: str):
        if self.mac_slot and self.mac_slot.alive() and self.mac_slot.proc.stdin:
            try:
                self.mac_slot.last_used = time.monotonic()
                self.mac_slot.proc.stdin.write((cmd + "\n").encode("ascii"))
                self.mac_slot.proc.stdin.flush()
            except Exception:
                pass

    def close(self):
        with self.lock:
            # Keep Mac Plus warm-parked in _MAC_POOL for instant RAM resume!
            if self.mac_slot is not None:
                self.mac_slot.last_used = time.monotonic()
                self.mac_slot = None
            self._stop_dos()

    def _render_mac(self) -> bytes:
        slot = self.mac_slot
        if slot is None or not slot.alive() or slot.fb_mm is None:
            fb = bytearray(1024)
            _fb_draw_text(fb, 6, 20, self.status, 1, 30)
            _fb_draw_text(fb, 6, 32, "CLICK [RST] TO RETRY", 1, 30)
            return bytes(fb)
        slot.last_used = time.monotonic()
        src = slot.fb_mm[:21888]
        out = bytearray(1024)
        if self.mode == 1:
            vx = max(0, min(512 - 128, self.vx))
            vy = max(0, min(342 - 64, self.vy))
            bx0 = vx >> 3
            sh = vx & 7
            if sh == 0:
                for y in range(64):
                    so = (vy + y) * 64 + bx0
                    out[y * 16:y * 16 + 16] = src[so:so + 16]
            else:
                rsh = 8 - sh
                for y in range(64):
                    so = (vy + y) * 64 + bx0
                    do = y * 16
                    for bx in range(16):
                        b0 = src[so + bx]
                        b1 = src[so + bx + 1] if (bx0 + bx + 1) < 64 else 0
                        out[do + bx] = ((b0 << sh) & 0xFF) | (b1 >> rsh)
            return bytes(out)
        for y in range(64):
            sy0 = (y * 342) // 64
            sy1 = min(341, sy0 + 2)
            r0 = sy0 * 64
            r1 = sy1 * 64
            do = y * 16
            for bx in range(16):
                acc = 0
                base_x = bx << 3
                for bit in range(8):
                    sx = (base_x + bit) << 2
                    sb = sx >> 3
                    sm = 0x80 >> (sx & 7)
                    sm2 = 0x80 >> ((sx + 2) & 7)
                    cnt = (
                        (1 if (src[r0 + sb] & sm) else 0)
                        + (1 if (src[r0 + sb] & sm2) else 0)
                        + (1 if (src[r1 + sb] & sm) else 0)
                        + (1 if (src[r1 + sb] & sm2) else 0)
                    )
                    if cnt >= 2:
                        acc |= (0x80 >> bit)
                out[do + bx] = acc
        return bytes(out)

    def _render_dos(self) -> bytes:
        self._pump_dos()
        fb = bytearray(b"\xFF" * 1024)
        vis = (self.dos_lines + [self.dos_cur + "_"])[-9:]
        y = 4
        for ln in vis:
            _fb_draw_text(fb, 2, y, ln, 0, 31)
            y += 6
        return bytes(fb)

    def _render_active(self) -> bytes:
        if self.mach == 0:
            return self._render_mac()
        if self.mach == 1:
            return self._render_dos()
        if self.mach == 2:
            return self.a2e.render_128x64()
        return self.c64.render_128x64()

    def _next_packet(self) -> bytes:
        fb = self._render_active()
        dirty: list[int] = []
        for s in range(self.NUM_STRIPS):
            idx = (self.rr_idx + s) % self.NUM_STRIPS
            off = idx * 64
            if self.prev_strips[idx] != fb[off:off + 64]:
                dirty.append(idx)
        if dirty:
            pick = dirty[0]
            chunk = fb[pick * 64:pick * 64 + 64]
            self.prev_strips[pick] = chunk
            self.rr_idx = (pick + 1) % self.NUM_STRIPS
            flags = (1 if len(dirty) > 1 else 0) | ((self.mach & 3) << 2)
            return struct.pack("<BBBBBB", 2, pick, self.mode, (self.vx >> 2) & 0xFF, (self.vy >> 2) & 0xFF, flags) + chunk
        return (
            struct.pack("<BBBBBBB", 1, self.mach, self.mode, self.mac_disk_idx & 0xFF,
                        len(self.mac_disks) & 0xFF, (self.vx >> 2) & 0xFF, (self.vy >> 2) & 0xFF)
            + self.status.encode("ascii", "ignore")[:20].ljust(20, b"\x00")
        )

    def handle_cmd(self, line: str) -> bytes:
        with self.lock:
            parts = line.strip().split()
            if not parts:
                return self._next_packet()
            op = parts[0].upper()
            if op == "S" and len(parts) >= 2:  # Switch machine: S 0..3
                m = max(0, min(3, int(parts[1])))
                self.mach = m
                self.prev_strips = [None] * self.NUM_STRIPS
                if m == 0:
                    self._attach_mac(force_cold=False)
                elif m == 1:
                    self._start_dos(force_cold=False)
                elif m == 2:
                    self.status = "Apple //e 64K"
                else:
                    self.status = "Commodore 64"
            elif op == "Z":
                self.mode = 0 if self.mode else 1
                self.prev_strips = [None] * self.NUM_STRIPS
            elif op == "P" and len(parts) >= 3:
                self.vx = max(0, min(384, self.vx + int(parts[1])))
                self.vy = max(0, min(278, self.vy + int(parts[2])))
                self.prev_strips = [None] * self.NUM_STRIPS
            elif op == "D":
                if self.mach == 0 and len(self.mac_disks) > 1:
                    self.mac_disk_idx = (self.mac_disk_idx + 1) % len(self.mac_disks)
                    self._attach_mac(force_cold=True)
                    self.prev_strips = [None] * self.NUM_STRIPS
                elif self.mach == 2:
                    nm = self.a2e.cycle_demo()
                    self.status = f"A2e: {nm}"[:20]
                    self.prev_strips = [None] * self.NUM_STRIPS
                elif self.mach == 3:
                    nm = self.c64.cycle_demo()
                    self.status = f"C64: {nm}"[:20]
                    self.prev_strips = [None] * self.NUM_STRIPS
            elif op == "R":
                self.prev_strips = [None] * self.NUM_STRIPS
                if self.mach == 0:
                    self._attach_mac(force_cold=True)
                elif self.mach == 1:
                    self._start_dos(force_cold=True)
                elif self.mach == 2:
                    self.a2e.reset()
                else:
                    self.c64.reset()
            elif op in ("C", "G", "B", "M") and self.mach == 0 and len(parts) >= 3:
                x, y = int(parts[1]), int(parts[2])
                if op == "C":
                    self._send_mac(f"C {x} {y}")
                elif op == "G":
                    self._send_mac(f"D {x} {y}")
                elif op == "B":
                    b = int(parts[3]) if len(parts) >= 4 else 0
                    self._send_mac(f"M {x} {y} {b}")
                else:
                    self._send_mac(f"M {x} {y} 0")
            elif op == "K" and len(parts) >= 2:
                k = int(parts[1])
                if self.mach == 0:
                    self._send_mac(f"K {k}")
                elif self.mach == 1 and self.dos_fd is not None:
                    try:
                        os.write(self.dos_fd, bytes([13 if k == 10 else (k & 0x7F)]))
                    except OSError:
                        pass
                elif self.mach == 2:
                    self.a2e.on_key(k)
                else:
                    self.c64.on_key(k)
            elif op == "I":
                # List mountable disk images for current machine (type 3)
                imgs: list[pathlib.Path] = []
                if self.mach == 0:
                    _, imgs = self._find_mac_media()
                    self.mac_disks = imgs
                else:
                    exts = (".img", ".ima") if self.mach == 1 else ((".dsk", ".bas") if self.mach == 2 else (".d64", ".prg", ".bas"))
                    roots = []
                    u = self._get_user()
                    if u and self.netfs is not None:
                        roots.append(self.netfs.user_root(u))
                    if self.netfs is not None:
                        roots.append(self.netfs.shared_dir)
                    for rt in roots:
                        if rt.is_dir():
                            for fp in sorted(rt.rglob("*")):
                                if fp.is_file() and fp.suffix.lower() in exts and len(imgs) < 5:
                                    imgs.append(fp)
                self._listed_imgs = imgs[:5]
                cur = self.mac_disk_idx if self.mach == 0 else 0
                body = bytearray(struct.pack("<BBB", 3, len(self._listed_imgs), cur & 0xFF))
                for fp in self._listed_imgs:
                    body += fp.name.encode("ascii", "ignore")[:13].ljust(14, b"\x00")
                return bytes(body)
            elif op == "M" and len(parts) >= 2 and parts[1].isdigit():
                idx = int(parts[1])
                imgs = getattr(self, "_listed_imgs", self.mac_disks)
                if self.mach == 0 and 0 <= idx < len(self.mac_disks):
                    self.mac_disk_idx = idx
                    self._attach_mac(force_cold=True)
                    self.prev_strips = [None] * self.NUM_STRIPS
                    self.status = f"Mounted {self.mac_disks[idx].name[:11]}"
                elif self.mach in (2, 3) and 0 <= idx < len(imgs):
                    fp = imgs[idx]
                    m_obj = self.a2e if self.mach == 2 else self.c64
                    try:
                        txt = fp.read_text(encoding="ascii", errors="ignore")
                        m_obj.reset()
                        for ln in txt.splitlines()[:40]:
                            for ch in ln + "\r":
                                m_obj.on_key(ord(ch))
                        self.status = f"Loaded {fp.name[:12]}"
                    except Exception:
                        self.status = f"Mounted {fp.name[:11]}"
                    self.prev_strips = [None] * self.NUM_STRIPS
            elif op == "N" and len(parts) >= 2:
                # Save/Restore VM snapshot (N S / N L)
                act = parts[1].upper()
                u = self._get_user()
                snap_p = (self.netfs.user_root(u) / f"RETRO_SNAP_{self.mach}.json") if (u and self.netfs is not None) else None
                if not hasattr(self, "_mem_snaps"):
                    self._mem_snaps = {}
                if act == "S":
                    st = {"mach": self.mach, "disk_idx": self.mac_disk_idx}
                    if self.mach in (2, 3):
                        m_obj = self.a2e if self.mach == 2 else self.c64
                        st["prog"] = getattr(m_obj, "prog", {})
                    self._mem_snaps[self.mach] = st
                    if snap_p is not None:
                        try:
                            snap_p.write_text(json.dumps(st), encoding="utf-8")
                        except Exception:
                            pass
                    self.status = "Snapshot Saved!"
                elif act == "L":
                    st = None
                    if snap_p is not None and snap_p.is_file():
                        try:
                            st = json.loads(snap_p.read_text(encoding="utf-8"))
                        except Exception:
                            pass
                    if st is None:
                        st = self._mem_snaps.get(self.mach)
                    if st is not None:
                        if self.mach == 0:
                            self.mac_disk_idx = int(st.get("disk_idx", 0))
                            self._attach_mac(force_cold=False)
                        elif self.mach in (2, 3):
                            m_obj = self.a2e if self.mach == 2 else self.c64
                            if isinstance(st.get("prog"), dict):
                                m_obj.prog = {int(k): v for k, v in st["prog"].items()}
                                m_obj._out("SNAPSHOT RESTORED")
                        self.prev_strips = [None] * self.NUM_STRIPS
                        self.status = "Snapshot Restored!"
                    else:
                        self.status = "No snapshot found"
            elif op == "W":  # Force full redraw
                self.prev_strips = [None] * self.NUM_STRIPS
            return self._next_packet()


# ===========================================================================
# 4. Windowed YouTube Player Session ("youtube"): yt-dlp + ffmpeg 128x64 Bayer 1bpp!
# ===========================================================================
_BAYER4 = (
    (15, 143, 47, 175),
    (207, 79, 239, 111),
    (63, 191, 31, 159),
    (255, 127, 223, 95),
)

_YT_FEATURED = [
    ("ia:bad-apple-resources",  "3:39", "Bad Apple!! Shadow Art"),
    ("ia:macintosh-1984-intro", "4:12", "Macintosh 1984 Intro"),
    ("ia:steamboat-willie_1928","7:42", "Steamboat Willie 1928"),
    ("ia:BigBuckBunny_328",     "9:56", "Big Buck Bunny Open"),
    ("ia:Popeye_forPresident",  "6:10", "Popeye for President"),
]


def _gray_to_bayer_1bpp(gray: bytes) -> bytes:
    """Convert 128x64 (8,192 B) grayscale frame to crisp 4x4 Bayer-dithered 1bpp (1,024 B)."""
    out = bytearray(1024)
    for y in range(64):
        brow = _BAYER4[y & 3]
        ro = y * 128
        do = y * 16
        for bx in range(16):
            acc = 0
            x0 = bx << 3
            if gray[ro + x0]     < brow[0]: acc |= 0x80
            if gray[ro + x0 + 1] < brow[1]: acc |= 0x40
            if gray[ro + x0 + 2] < brow[2]: acc |= 0x20
            if gray[ro + x0 + 3] < brow[3]: acc |= 0x10
            if gray[ro + x0 + 4] < brow[0]: acc |= 0x08
            if gray[ro + x0 + 5] < brow[1]: acc |= 0x04
            if gray[ro + x0 + 6] < brow[2]: acc |= 0x02
            if gray[ro + x0 + 7] < brow[3]: acc |= 0x01
            out[do + bx] = acc
    return bytes(out)


def _resolve_ia_mp4(ident: str) -> str | None:
    """Resolve an Internet Archive item identifier to its best lightweight MP4 download URL."""
    import urllib.parse
    url = f"https://archive.org/metadata/{urllib.parse.quote(ident)}"
    req = urllib.request.Request(url, headers={"User-Agent": "UNOS-Video/1.0"})
    data = json.loads(urllib.request.urlopen(req, timeout=10).read().decode("utf-8", "ignore"))
    files = data.get("files") or []
    mp4s = [f for f in files if str(f.get("name", "")).lower().endswith(".mp4")]
    if not mp4s:
        return None
    # Prefer smallest reasonable MP4 (>= 200 KB) for fast server decoding at 128x64
    mp4s.sort(key=lambda f: (0 if int(f.get("size") or 0) >= 200_000 else 1, int(f.get("size") or 10**12)))
    nm = mp4s[0]["name"]
    return f"https://archive.org/download/{urllib.parse.quote(ident)}/{urllib.parse.quote(nm)}"


class YouTubeSession:
    """Windowed YouTube (+ Internet Archive / Direct MP4) 128x64 Bayer-Dithered Video Streamer."""

    NUM_STRIPS = 16

    def __init__(self, get_user_fn=None, script_dir: pathlib.Path | None = None, netfs_ref=None):
        self._get_user = get_user_fn or (lambda: None)
        self.script_dir = script_dir or pathlib.Path("/opt/uzenet/unos-radio")
        self.netfs = netfs_ref
        self.lock = threading.Lock()
        self.results: list[tuple[str, str, str]] = list(_YT_FEATURED)
        self.status = "Search or pick video"
        self.title = ""
        self.vid_id = ""
        self.playing = False
        self.paused = False
        self.seek_s = 0
        self.frame_fb = bytearray(1024)
        self.prev_strips: list[bytes | None] = [None] * self.NUM_STRIPS
        self.rr_idx = 0
        self.ff_proc = None
        self.reader_thr: threading.Thread | None = None
        self.stop_ev = threading.Event()
        self.searching = False
        self.frames_rx = 0

    def _find_cookies(self) -> pathlib.Path | None:
        user = self._get_user()
        if user and self.netfs is not None:
            for nm in ("YT_COOKIES.TXT", "yt_cookies.txt"):
                p = self.netfs.user_root(user) / nm
                if p.is_file() and p.stat().st_size > 20:
                    return p
        for cand in (self.script_dir / "yt_cookies.txt", pathlib.Path("/opt/uzenet/unos-radio/yt_cookies.txt")):
            if cand.is_file() and cand.stat().st_size > 20:
                return cand
        return None

    def _stop_stream(self):
        self.stop_ev.set()
        self.playing = False
        if self.ff_proc is not None:
            try:
                self.ff_proc.terminate()
                self.ff_proc.wait(timeout=0.5)
            except Exception:
                try:
                    self.ff_proc.kill()
                except Exception:
                    pass
            self.ff_proc = None

    def close(self):
        with self.lock:
            self._stop_stream()

    def _start_search(self, query: str):
        self.searching = True
        self.status = f"Searching: {query[:10]}"
        cookies = self._find_cookies()

        def worker():
            import urllib.parse
            try:
                found: list[tuple[str, str, str]] = []
                if cookies is not None:
                    cmd = [
                        "yt-dlp", "--cookies", str(cookies), "--flat-playlist", "--no-warnings",
                        "--print", "%(id)s\t%(duration_string)s\t%(title)s",
                        f"ytsearch5:{query}",
                    ]
                    out = subprocess.check_output(cmd, stderr=subprocess.DEVNULL, timeout=15).decode("utf-8", "ignore")
                    for ln in out.splitlines():
                        ps = ln.split("\t", 2)
                        if len(ps) == 3 and ps[0]:
                            dur = ps[1] if ps[1] and ps[1] != "NA" else "YT"
                            tit = re.sub(r"[^\x20-\x7E]", "", ps[2])[:22]
                            found.append((ps[0].strip(), dur[:5], tit or ps[0]))
                else:
                    # Public Internet Archive MPEG4 video search (zero bot-gating on cloud IPs!)
                    q_enc = urllib.parse.quote(f"mediatype:movies AND format:MPEG4 AND ({query})")
                    url = (
                        f"https://archive.org/advancedsearch.php?q={q_enc}"
                        "&sort[]=downloads+desc&fl[]=identifier&fl[]=title&rows=5&output=json"
                    )
                    req = urllib.request.Request(url, headers={"User-Agent": "UNOS-Video/1.0"})
                    docs = json.loads(urllib.request.urlopen(req, timeout=12).read().decode("utf-8", "ignore"))["response"]["docs"]
                    for d in docs[:5]:
                        ident = str(d.get("identifier") or "").strip()
                        tit = re.sub(r"[^\x20-\x7E]", "", str(d.get("title") or ident))[:22]
                        if ident:
                            found.append((f"ia:{ident}", "MP4", tit or ident[:22]))
                with self.lock:
                    if found:
                        self.results = found
                        src = "YT" if cookies is not None else "Archive"
                        self.status = f"{src}: {len(found)} videos"[:20]
                    else:
                        self.status = "No videos found"
            except Exception:
                with self.lock:
                    self.status = "Search err (retry)"
            finally:
                with self.lock:
                    self.searching = False

        threading.Thread(target=worker, daemon=True).start()

    def _start_video(self, vid_id: str, title: str, seek_s: int = 0):
        self._stop_stream()
        self.stop_ev = threading.Event()
        self.vid_id = vid_id
        self.title = title[:20]
        self.seek_s = max(0, seek_s)
        self.paused = False
        self.playing = True
        self.frames_rx = 0
        self.prev_strips = [None] * self.NUM_STRIPS
        fb = bytearray(1024)
        _fb_draw_text(fb, 8, 22, "LOADING VIDEO...", 1, 28)
        _fb_draw_text(fb, 8, 34, self.title, 1, 28)
        self.frame_fb = fb
        self.status = f"Load: {self.title[:14]}"
        ev = self.stop_ev
        cookies = self._find_cookies()

        def stream_worker():
            try:
                direct = None
                if vid_id.startswith("ia:"):
                    direct = _resolve_ia_mp4(vid_id[3:])
                    if not direct:
                        raise RuntimeError("No MP4 in item")
                elif vid_id.lower().endswith((".mp4", ".webm", ".mkv", ".m3u8")) and vid_id.startswith("http"):
                    direct = vid_id
                else:
                    url = f"https://www.youtube.com/watch?v={vid_id}" if len(vid_id) == 11 else vid_id
                    ydl = ["yt-dlp", "-g", "-f", "worst[ext=mp4]/18/worst", "--no-warnings"]
                    if cookies is not None:
                        ydl += ["--cookies", str(cookies)]
                    ydl.append(url)
                    res = subprocess.run(ydl, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=18)
                    if res.returncode != 0:
                        err = res.stderr.decode("utf-8", "ignore")
                        if "Sign in" in err or "bot" in err:
                            raise RuntimeError("YT needs cookies.txt")
                        raise RuntimeError("yt-dlp failed")
                    lines = [ln.strip() for ln in res.stdout.decode("utf-8", "ignore").splitlines() if ln.strip()]
                    if not lines:
                        raise RuntimeError("No stream URL")
                    direct = lines[0]
                if ev.is_set():
                    return
                ff_cmd = ["ffmpeg", "-nostdin", "-loglevel", "error"]
                if seek_s > 0:
                    ff_cmd += ["-ss", str(seek_s)]
                ff_cmd += [
                    "-re", "-i", direct, "-t", "600",
                    "-vf", "fps=6,scale=128:64:force_original_aspect_ratio=decrease,pad=128:64:(ow-iw)/2:(oh-ih)/2,eq=contrast=1.25,format=gray",
                    "-f", "rawvideo", "-pix_fmt", "gray", "pipe:1",
                ]
                proc = subprocess.Popen(ff_cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
                with self.lock:
                    if ev.is_set():
                        proc.kill()
                        return
                    self.ff_proc = proc
                    self.status = f"Play {self.seek_s}s {self.title[:10]}"[:20]
                while not ev.is_set():
                    raw = proc.stdout.read(8192)
                    if len(raw) < 8192:
                        break
                    while self.paused and not ev.is_set():
                        time.sleep(0.1)
                    b1 = _gray_to_bayer_1bpp(raw)
                    with self.lock:
                        self.frame_fb = bytearray(b1)
                        self.frames_rx += 1
                        cur_s = self.seek_s + (self.frames_rx // 6)
                        self.status = f"{cur_s // 60}:{cur_s % 60:02d} {self.title[:14]}"[:20]
                with self.lock:
                    if not ev.is_set():
                        self.status = "Ended (click Back)"
                        self.playing = False
            except Exception as exc:
                with self.lock:
                    if not ev.is_set():
                        self.status = str(exc)[:20]
                        self.playing = False

        self.reader_thr = threading.Thread(target=stream_worker, daemon=True)
        self.reader_thr.start()

    def _list_pkt(self) -> bytes:
        cnt = min(5, len(self.results))
        hdr = struct.pack("<BB", 3, cnt) + self.status.encode("ascii", "ignore")[:20].ljust(20, b"\x00")
        body = bytearray()
        for _vid, dur, tit in self.results[:cnt]:
            body += dur.encode("ascii", "ignore")[:6].ljust(6, b"\x00")
            body += tit.encode("ascii", "ignore")[:22].ljust(22, b"\x00")
        return hdr + bytes(body)

    def _next_frame_pkt(self) -> bytes:
        fb = bytes(self.frame_fb)
        dirty: list[int] = []
        for s in range(self.NUM_STRIPS):
            idx = (self.rr_idx + s) % self.NUM_STRIPS
            if self.prev_strips[idx] != fb[idx * 64:idx * 64 + 64]:
                dirty.append(idx)
        if dirty:
            pick = dirty[0]
            chunk = fb[pick * 64:pick * 64 + 64]
            self.prev_strips[pick] = chunk
            self.rr_idx = (pick + 1) % self.NUM_STRIPS
            fl = (1 if len(dirty) > 1 else 0) | (2 if self.playing else 0) | (4 if self.paused else 0)
            return struct.pack("<BBBB", 2, pick, fl, 0) + chunk
        fl = (2 if self.playing else 0) | (4 if self.paused else 0)
        return struct.pack("<BB", 1, fl) + self.status.encode("ascii", "ignore")[:20].ljust(20, b"\x00")

    def handle_cmd(self, line: str) -> bytes:
        with self.lock:
            s = line.strip()
            if not s:
                return self._next_frame_pkt() if self.playing else self._list_pkt()
            op = s[0].upper()
            arg = s[1:].strip()
            if op == "L":
                return self._list_pkt()
            if op == "S" and arg:
                self._stop_stream()
                self._start_search(arg)
                return self._list_pkt()
            if op == "P":
                if arg.isdigit():
                    idx = int(arg)
                    if 0 <= idx < len(self.results):
                        vid, _d, tit = self.results[idx]
                        self._start_video(vid, tit, 0)
                elif len(arg) >= 6:
                    self._start_video(arg, arg, 0)
                return self._next_frame_pkt()
            if op == "T":
                self.paused = not self.paused
                return self._next_frame_pkt()
            if op == "B" and self.vid_id:
                cur_s = max(0, self.seek_s + (self.frames_rx // 6) - 15)
                self._start_video(self.vid_id, self.title, cur_s)
                return self._next_frame_pkt()
            if op == "N" and self.vid_id:
                cur_s = self.seek_s + (self.frames_rx // 6) + 15
                self._start_video(self.vid_id, self.title, cur_s)
                return self._next_frame_pkt()
            if op == "X":
                self._stop_stream()
                self.status = "Select or search YT"
                return self._list_pkt()
            return self._next_frame_pkt() if self.playing else self._list_pkt()


# ===========================================================================
# 5. Home Assistant / MQTT Smart Home Dashboard ("homeassist")
# ===========================================================================
class HomeAssistSession:
    """Controls real Home Assistant entities via REST API (+ H:/HOMEASSIST.JSON + Demo House)."""

    def __init__(self, get_user_fn, netfs_ref=None):
        self._get_user = get_user_fn
        self.netfs = netfs_ref
        self.lock = threading.Lock()
        self.ha_url = ""
        self.ha_token = ""
        self.demo_mode = True
        self.status = "Demo House (Cfg HA)"
        self.temp_set = 72
        self.demo_items = [
            {"id": "light.living", "name": "Living Light", "state": "on", "kind": 1},
            {"id": "light.desk", "name": "Uzebox Desk", "state": "on", "kind": 1},
            {"id": "switch.porch", "name": "Porch Switch", "state": "off", "kind": 1},
            {"id": "fan.office", "name": "Office Fan", "state": "off", "kind": 1},
            {"id": "climate.main", "name": "Thermostat", "state": "72F", "kind": 2},
            {"id": "lock.front", "name": "Front Lock", "state": "locked", "kind": 1},
            {"id": "sensor.power", "name": "House Power", "state": "412W", "kind": 0},
        ]
        self.live_items: list[dict] = []
        self._load_cfg()

    def _cfg_path(self) -> pathlib.Path | None:
        user = self._get_user()
        if not user or self.netfs is None:
            return None
        return self.netfs.user_root(user) / "HOMEASSIST.JSON"

    def _load_cfg(self):
        cp = self._cfg_path()
        if cp is not None and cp.is_file():
            try:
                cfg = json.loads(cp.read_text(encoding="utf-8", errors="ignore"))
                u = str(cfg.get("url", "")).strip().rstrip("/")
                t = str(cfg.get("token", "")).strip()
                if u and t:
                    self.ha_url = u
                    self.ha_token = t
                    self.demo_mode = False
                    self._refresh_live()
            except Exception:
                pass

    def _save_cfg(self):
        cp = self._cfg_path()
        if cp is None:
            return
        try:
            cp.parent.mkdir(parents=True, exist_ok=True)
            cp.write_text(json.dumps({"url": self.ha_url, "token": self.ha_token}, indent=2), encoding="utf-8")
        except Exception:
            pass

    def _ha_req(self, path: str, body: dict | None = None):
        url = self.ha_url.rstrip("/") + path
        data = json.dumps(body).encode("utf-8") if body is not None else None
        req = urllib.request.Request(
            url, data=data,
            headers={
                "Authorization": f"Bearer {self.ha_token}",
                "Content-Type": "application/json",
            },
            method="POST" if data is not None else "GET",
        )
        with urllib.request.urlopen(req, timeout=5) as resp:
            return json.loads(resp.read().decode("utf-8", "ignore"))

    def _refresh_live(self):
        if not self.ha_url or not self.ha_token:
            self.demo_mode = True
            self.status = "Demo (set H:/HOMEASSIST)"
            return
        try:
            states = self._ha_req("/api/states")
            want_doms = ("light", "switch", "fan", "climate", "lock", "scene", "sensor")
            items: list[dict] = []
            for st in states:
                eid = str(st.get("entity_id", ""))
                dom = eid.split(".", 1)[0]
                if dom not in want_doms:
                    continue
                attrs = st.get("attributes") or {}
                nm = str(attrs.get("friendly_name") or eid.split(".", 1)[-1])[:14]
                val = str(st.get("state", "?"))[:8]
                if dom == "climate" and attrs.get("temperature") is not None:
                    val = f"{attrs['temperature']}"[:8]
                kind = 2 if dom == "climate" else (0 if dom == "sensor" else 1)
                items.append({"id": eid, "name": nm, "state": val, "kind": kind})
                if len(items) >= 7:
                    break
            self.live_items = items
            self.status = f"HA Live ({len(items)} ents)"[:20]
        except Exception as exc:
            self.status = f"HA err:{str(exc)[:13]}"

    def _list_pkt(self) -> bytes:
        items = self.demo_items if self.demo_mode else self.live_items
        cnt = min(7, len(items))
        hdr = struct.pack("<BBB", 1, cnt, 1 if self.demo_mode else 0) + self.status.encode("ascii", "ignore")[:20].ljust(20, b"\x00")
        body = bytearray()
        for it in items[:cnt]:
            st = str(it["state"]).lower()
            is_on = 1 if st in ("on", "unlocked", "heat", "cool", "home") else 0
            body += struct.pack("<BB", int(it["kind"]), is_on)
            body += str(it["name"]).encode("ascii", "ignore")[:14].ljust(14, b"\x00")
            body += str(it["state"]).encode("ascii", "ignore")[:8].ljust(8, b"\x00")
        return hdr + bytes(body)

    def handle_cmd(self, line: str) -> bytes:
        with self.lock:
            s = line.strip()
            if not s or s[0].upper() == "L":
                return self._list_pkt()
            op = s[0].upper()
            arg = s[1:].strip()
            if op == "R":
                if not self.demo_mode:
                    self._refresh_live()
                else:
                    self._load_cfg()
            elif op == "M":
                if self.ha_url and self.ha_token:
                    self.demo_mode = not self.demo_mode
                    if not self.demo_mode:
                        self._refresh_live()
                    else:
                        self.status = "Demo House Mode"
                else:
                    self.status = "Put H:/HOMEASSIST.JSON"
            elif op == "C" and "|" in arg:
                u, t = arg.split("|", 1)
                self.ha_url = u.strip().rstrip("/")
                self.ha_token = t.strip()
                self._save_cfg()
                self.demo_mode = False
                self._refresh_live()
            elif op in ("T", "U", "D") and arg.isdigit():
                idx = int(arg)
                items = self.demo_items if self.demo_mode else self.live_items
                if 0 <= idx < len(items):
                    it = items[idx]
                    if self.demo_mode:
                        if it["kind"] == 2:
                            self.temp_set += (1 if op in ("U", "T") else -1)
                            it["state"] = f"{self.temp_set}F"
                        elif it["id"].startswith("lock."):
                            it["state"] = "unlocked" if it["state"] == "locked" else "locked"
                        elif it["kind"] == 1:
                            it["state"] = "off" if it["state"] == "on" else "on"
                        self.status = f"{it['name'][:11]}: {it['state']}"[:20]
                    else:
                        dom = it["id"].split(".", 1)[0]
                        try:
                            if dom == "lock":
                                svc = "unlock" if it["state"] == "locked" else "lock"
                                self._ha_req(f"/api/services/lock/{svc}", {"entity_id": it["id"]})
                            elif dom == "scene":
                                self._ha_req("/api/services/scene/turn_on", {"entity_id": it["id"]})
                            elif dom == "climate":
                                cur_t = float(re.sub(r"[^0-9.]", "", str(it["state"])) or "70")
                                nt = cur_t + (1.0 if op in ("U", "T") else -1.0)
                                self._ha_req("/api/services/climate/set_temperature",
                                             {"entity_id": it["id"], "temperature": nt})
                            elif dom in ("light", "switch", "fan"):
                                self._ha_req(f"/api/services/{dom}/toggle", {"entity_id": it["id"]})
                            self._refresh_live()
                        except Exception as exc:
                            self.status = f"Act err:{str(exc)[:12]}"
            return self._list_pkt()


# ===========================================================================
# 6. Graphical File Manager & Cloud Disk Utility Backend ("filemgr")
# ===========================================================================
class FileMgrSession:
    """Provides H:/ (personal cloud) & S:/ (shared) browsing, preview, transfer & quota for FILES.UAP & DISKUTIL.UAP."""

    def __init__(self, get_user_fn, netfs_ref):
        self._get_user = get_user_fn
        self.netfs = netfs_ref
        self.lock = threading.Lock()
        self.drive = "H"
        self.subdir = ""

    def _ftype(self, p: pathlib.Path) -> int:
        if p.is_dir():
            return 0  # FS_TYPE_DIR
        nm = p.name.upper()
        if nm.endswith(".UZE"):
            return 3
        if nm.endswith(".UAP"):
            return 4
        if nm.endswith((".BMP", ".PNG", ".JPG")):
            return 5
        return 2  # FS_TYPE_TXT

    def _quota_info(self) -> tuple[bool, int, int, int, str]:
        user = self._get_user()
        if not user or self.netfs is None:
            return False, 0, 0, 0, "guest"
        root = self.netfs.user_root(user)
        used_b, fcnt = self.netfs.dir_usage(root)
        q_kb = int(getattr(self.netfs, "USER_QUOTA_BYTES", 2 * 1024 * 1024)) // 1024
        return True, (used_b + 1023) // 1024, max(1, q_kb), fcnt, str(user)[:13]

    def _msg_pkt(self, ok: bool, msg: str) -> bytes:
        return struct.pack("<BB", 3, 1 if ok else 0) + msg.encode("ascii", "ignore")[:20].ljust(20, b"\x00")

    def _list_pkt(self, drive: str, page: int, subdir: str | None = None) -> bytes:
        if subdir is not None:
            self.subdir = subdir.strip("/")
        self.drive = "H" if drive.upper() == "H" else "S"
        logged, used_kb, q_kb, _fcnt, _u = self._quota_info()
        if self.netfs is None:
            return struct.pack("<BBBc18sHH", 1, 0, 1, self.drive.encode(), b"NetFS offline", 0, 0)
        try:
            drv, _base, tgt, rel = self.netfs.resolve_path(self._get_user(), self.drive, self.subdir, ".")
            self.drive = drv
            self.subdir = rel
            entries: list[tuple[str, int, int]] = []
            if rel:
                entries.append(("..", 0, 0))
            if tgt.is_dir():
                children = sorted(tgt.iterdir(), key=lambda x: (0 if x.is_dir() else 1, x.name.upper()))
                for c in children:
                    try:
                        sz = 0 if c.is_dir() else min(0xFFFFFFFF, c.stat().st_size)
                    except OSError:
                        sz = 0
                    entries.append((c.name[:12], self._ftype(c), sz))
            per_pg = 10
            start = max(0, page) * per_pg
            chunk = entries[start:start + per_pg]
            disp = f"{drv}:/{rel}"[:17]
            hdr = struct.pack(
                "<BBBc18sHH",
                1, len(chunk), 0, drv.encode("ascii"),
                disp.encode("ascii", "ignore")[:18].ljust(18, b"\x00"),
                min(65535, used_kb), min(65535, q_kb),
            )
            body = bytearray()
            for nm, ft, sz in chunk:
                body += nm.encode("ascii", "ignore")[:12].ljust(13, b"\x00")
                body += struct.pack("<BI", ft, sz)
            return hdr + bytes(body)
        except Exception as exc:
            err = str(exc)[:17]
            return struct.pack(
                "<BBBc18sHH", 1, 0, 1, self.drive.encode("ascii"),
                err.encode("ascii", "ignore")[:18].ljust(18, b"\x00"),
                min(65535, used_kb), min(65535, q_kb),
            )

    def handle_cmd(self, line: str) -> bytes:
        import base64
        with self.lock:
            s = line.strip()
            if not s:
                return self._list_pkt(self.drive, 0)
            parts = s.split(None, 3)
            op = parts[0].upper()
            if op == "Q":
                logged, used_kb, q_kb, fcnt, uname = self._quota_info()
                return struct.pack(
                    "<BBIIH14s", 4, 1 if logged else 0, used_kb, q_kb, min(65535, fcnt),
                    uname.encode("ascii", "ignore")[:13].ljust(14, b"\x00"),
                )
            if op == "L":
                drv = parts[1] if len(parts) >= 2 else self.drive
                pg = int(parts[2]) if len(parts) >= 3 and parts[2].isdigit() else 0
                sub = parts[3] if len(parts) >= 4 else None
                return self._list_pkt(drv, pg, sub)
            if op == "CD" and len(parts) >= 2:
                arg = s[3:].strip()
                try:
                    drv, _b, tgt, rel = self.netfs.resolve_path(self._get_user(), self.drive, self.subdir, arg)
                    if tgt.is_dir():
                        return self._list_pkt(drv, 0, rel)
                except Exception:
                    pass
                return self._list_pkt(self.drive, 0)
            if op == "G" and len(parts) >= 3:
                # G <off> <name>
                off = int(parts[1]) if parts[1].isdigit() else 0
                nm = s.split(None, 2)[2].strip()
                try:
                    _d, _b, tgt, _r = self.netfs.resolve_path(self._get_user(), self.drive, self.subdir, nm)
                    raw = tgt.read_bytes()
                    tot = min(65535, len(raw))
                    ch = raw[off:off + 96]
                    return struct.pack("<BBH", 2, len(ch), tot) + ch
                except Exception:
                    return struct.pack("<BBH", 2, 0, 0)
            if op == "P" and len(parts) >= 4:
                # P <off> <name> <b64data>
                try:
                    off = int(parts[1])
                    nm = parts[2]
                    data = base64.b64decode(parts[3].encode("ascii"), validate=False)
                    drv, _b, tgt, rel = self.netfs.resolve_path(self._get_user(), "H", self.subdir if self.drive == "H" else "", nm)
                    self.netfs.write_bytes(self._get_user(), drv, tgt, data, append=(off > 0))
                    return self._msg_pkt(True, f"Up H:/{rel}"[:20])
                except Exception as exc:
                    return self._msg_pkt(False, str(exc)[:20])
            if op == "M" and len(parts) >= 2:
                try:
                    nm = s[2:].strip()
                    drv, _b, tgt, rel = self.netfs.resolve_path(self._get_user(), "H", self.subdir if self.drive == "H" else "", nm)
                    self.netfs.check_write_allowed(self._get_user(), drv)
                    tgt.mkdir(parents=True, exist_ok=True)
                    return self._msg_pkt(True, f"MkDir {rel}"[:20])
                except Exception as exc:
                    return self._msg_pkt(False, str(exc)[:20])
            if op == "D" and len(parts) >= 2:
                try:
                    nm = s[2:].strip()
                    drv, base, tgt, _rel = self.netfs.resolve_path(self._get_user(), "H", self.subdir if self.drive == "H" else "", nm)
                    self.netfs.check_write_allowed(self._get_user(), drv)
                    if tgt == base:
                        return self._msg_pkt(False, "Cannot delete root")
                    if tgt.is_dir():
                        tgt.rmdir()
                    elif tgt.is_file():
                        tgt.unlink()
                    return self._msg_pkt(True, f"Deleted {nm[:11]}")
                except Exception as exc:
                    return self._msg_pkt(False, str(exc)[:20])
            if op == "R" and "|" in s:
                try:
                    old_n, new_n = s[2:].strip().split("|", 1)
                    drv1, _b1, t1, _r1 = self.netfs.resolve_path(self._get_user(), "H", self.subdir if self.drive == "H" else "", old_n.strip())
                    drv2, _b2, t2, _r2 = self.netfs.resolve_path(self._get_user(), "H", self.subdir if self.drive == "H" else "", new_n.strip())
                    self.netfs.check_write_allowed(self._get_user(), drv1)
                    self.netfs.check_write_allowed(self._get_user(), drv2)
                    t1.rename(t2)
                    return self._msg_pkt(True, f"Renamed->{new_n[:10]}")
                except Exception as exc:
                    return self._msg_pkt(False, str(exc)[:20])
            if op == "Z" and len(parts) >= 2:
                # Z <name> -> auto-toggle: if .ZIP, unzip safely; else zip file/dir on H:/
                import zipfile
                try:
                    nm = s[2:].strip()
                    drv, base, tgt, rel = self.netfs.resolve_path(self._get_user(), "H", self.subdir if self.drive == "H" else "", nm)
                    self.netfs.check_write_allowed(self._get_user(), drv)
                    if not tgt.exists():
                        return self._msg_pkt(False, "Not found")
                    if tgt.is_file() and tgt.suffix.lower() == ".zip":
                        dest_dir = tgt.parent
                        ext = 0
                        with zipfile.ZipFile(tgt, "r") as zf:
                            for info in zf.infolist()[:64]:
                                if info.is_dir() or info.file_size > 262144:
                                    continue
                                clean = pathlib.Path(info.filename).name
                                if not clean or clean in (".", ".."):
                                    continue
                                out_p = (dest_dir / clean).resolve()
                                if base.resolve() not in out_p.parents:
                                    continue
                                self.netfs.write_bytes(self._get_user(), drv, out_p, zf.read(info.filename), append=False)
                                ext += 1
                        return self._msg_pkt(True, f"Unzipped {ext} files")
                    zname = (tgt.stem[:8] or "PACK") + ".ZIP"
                    zpath = tgt.parent / zname
                    cnt = 0
                    with zipfile.ZipFile(zpath, "w", compression=zipfile.ZIP_DEFLATED) as zf:
                        if tgt.is_dir():
                            for fp in sorted(tgt.rglob("*")):
                                if fp.is_file() and cnt < 64:
                                    zf.write(fp, arcname=str(fp.relative_to(tgt)))
                                    cnt += 1
                        else:
                            zf.write(tgt, arcname=tgt.name)
                            cnt = 1
                    return self._msg_pkt(True, f"Zip {zname[:10]} ({cnt})")
                except Exception as exc:
                    return self._msg_pkt(False, str(exc)[:20])
            if op == "U" and len(parts) >= 2:
                # U <zipname> -> unzip archive on H:/ safely into current folder
                import zipfile
                try:
                    nm = s[2:].strip()
                    drv, base, tgt, rel = self.netfs.resolve_path(self._get_user(), "H", self.subdir if self.drive == "H" else "", nm)
                    self.netfs.check_write_allowed(self._get_user(), drv)
                    if not tgt.is_file():
                        return self._msg_pkt(False, "No zip file")
                    dest_dir = tgt.parent
                    ext = 0
                    with zipfile.ZipFile(tgt, "r") as zf:
                        for info in zf.infolist()[:64]:
                            if info.is_dir() or info.file_size > 262144:
                                continue
                            clean = pathlib.Path(info.filename).name
                            if not clean or clean in (".", ".."):
                                continue
                            out_p = (dest_dir / clean).resolve()
                            if base.resolve() not in out_p.parents:
                                continue
                            data = zf.read(info.filename)
                            self.netfs.write_bytes(self._get_user(), drv, out_p, data, append=False)
                            ext += 1
                    return self._msg_pkt(True, f"Unzipped {ext} files")
                except Exception as exc:
                    return self._msg_pkt(False, str(exc)[:20])
            return self._list_pkt(self.drive, 0)


# =====================================================================
# Build 21: Network Menu & Live Session Control ("netmenu")
# =====================================================================
class NetMenuSession:
    """UNOS Build 21 Network Menu backend (NETMENU.UAP).
    Commands:
      S               -> status packet (type 1): online users, logged_in, user, H:/ quota, server host
      P               -> ping / latency probe (type 2): server epoch + uptime
      L <user>|<pass> -> authenticate UzeNet account (unlocks H:/ RW across all UNOS apps)
      O               -> logout back to Guest (read-only H:/)
    """

    def __init__(self, get_user_fn, set_user_fn, netfs, online_count_fn):
        self._get_user = get_user_fn
        self._set_user = set_user_fn
        self.netfs = netfs
        self._online_count = online_count_fn
        self._boot_ts = time.time()
        self.lock = threading.Lock()

    def _status_pkt(self) -> bytes:
        u = self._get_user()
        logged = 1 if (u and isinstance(u, str)) else 0
        try:
            import unos_services as _usvc_n
            uname = _usvc_n.display_user_label(u)
            storage_u = _usvc_n.resolve_unos_storage_user(u)
        except Exception:
            uname = u if logged else "Guest"
            storage_u = u if logged else None
        try:
            online = int(self._online_count())
        except Exception:
            online = 1
        used_kb, q_kb = 0, 0
        if storage_u and self.netfs is not None:
            try:
                base = self.netfs.user_root(storage_u)
                used_b, _fcnt = self.netfs.dir_usage(base)
                used_kb = (used_b + 1023) // 1024
                q_kb = max(1, int(getattr(self.netfs, "USER_QUOTA_BYTES", 512 * 1024)) // 1024)
            except Exception:
                pass
        # [0]=1 (status), [1]=logged, [2..3]=online(LE16), [4..5]=used_kb(LE16), [6..7]=q_kb(LE16),
        # [8..21]=uname(14B)
        return struct.pack(
            "<BBHHH14s",
            1, logged, min(65535, online), min(65535, used_kb), min(65535, q_kb),
            uname.encode("ascii", "ignore")[:13].ljust(14, b"\x00"),
        )

    @staticmethod
    def _msg_pkt(ok: bool, msg: str) -> bytes:
        return struct.pack("<BB22s", 2, 1 if ok else 0, msg.encode("ascii", "ignore")[:21].ljust(22, b"\x00"))

    def handle_cmd(self, line: str) -> bytes:
        with self.lock:
            s = line.strip()
            if not s or s.upper() == "S":
                return self._status_pkt()
            op = s[0].upper()
            if op == "P":
                return struct.pack("<BB", 3, 1)
            if op == "O":
                if self._set_user is not None:
                    self._set_user(None)
                return self._msg_pkt(True, "Logged out -> Guest")
            if op == "L" and "|" in s:
                creds = s[1:].strip()
                user, pw = creds.split("|", 1)
                user = user.strip()
                pw = pw.strip()
                is_gp = user.upper().startswith("GP-") or (len(user) >= 8 and user.upper().startswith("GP") and not pw)
                if not user or (not pw and not is_gp):
                    return self._msg_pkt(False, "Enter user & pass")
                try:
                    auth = getattr(self.netfs, "auth", None) if self.netfs else None
                    authed = auth.authenticate(user, pw) if auth is not None else None
                except Exception as exc:
                    return self._msg_pkt(False, f"Auth err: {str(exc)[:11]}")
                if authed and isinstance(authed, str):
                    if self._set_user is not None:
                        self._set_user(authed)
                    return self._msg_pkt(True, f"Welcome {authed[:12]}!")
                return self._msg_pkt(False, "Invalid login")
            return self._status_pkt()


# =====================================================================
# Build 22: Markdown & PDF Document Viewer ("docs")
# =====================================================================
_BUILTIN_DOCS = [
    ("UNOS_MANUAL.md", (
        "# UNOS Build 22 Manual\n"
        "Welcome to UzenetOS!\n"
        "Running at 1.79 Mbps UART\n"
        "with PA7 VBlank flow-pause.\n\n"
        "## Desktop Shortcuts\n"
        "- Right-click desktop: Theme\n"
        "  Wall, Notes, Tile, Props\n"
        "- Right-click taskbar: Tile\n"
        "  Cascade, Min All, Monitor\n"
        "- Ctrl+Space: Spotlight\n\n"
        "## Build 22 Apps\n"
        "- SPRITE: 8x8/16x16 C export\n"
        "- TRACKER: 4-ch APU synth\n"
        "- ZIP: 160MHz PKZIP + H:/\n"
        "- DOCS: Markdown & PDF\n"
        "- NOTES: H:/ Notes+Contacts\n"
        "- RETROVM: Disks & Snaps\n"
    )),
    ("UZEBOX_DEV.md", (
        "# Uzebox Dev Quick Ref\n"
        "MCU: ATmega644 @ 28.63 MHz\n"
        "RAM: 4 KB + 128 KB SPI RAM\n"
        "Coproc: ESP8266 @ 80 MHz\n\n"
        "## Color5 4+4 Palette\n"
        "288x216 @ 5 clks/px exact.\n"
        "4 workspace + 4 taskbar cols\n"
        "from 24 curated themes.\n\n"
        "## Sprite Export Workflow\n"
        "1. Draw in Sprite Lab\n"
        "2. Click ExpC -> U:/SPRITE.H\n"
        "3. Open in Uzebox IDE!\n"
    )),
]


class DocsSession:
    """Markdown & PDF paginated reader for DOCS.UAP."""

    def __init__(self, get_user_fn, netfs_ref):
        self._get_user = get_user_fn
        self.netfs = netfs_ref
        self.lock = threading.Lock()
        self.docs: list[tuple[str, pathlib.Path | None, str | None]] = []

    def _scan(self):
        out: list[tuple[str, pathlib.Path | None, str | None]] = [
            (nm, None, txt) for nm, txt in _BUILTIN_DOCS
        ]
        if self.netfs is not None:
            roots = []
            u = self._get_user()
            if u:
                pr = self.netfs.user_root(u) / "PRINT"
                if pr.is_dir():
                    roots.append(("P", pr))
                roots.append(("H", self.netfs.user_root(u)))
            roots.append(("S", self.netfs.shared_dir))
            for drv, rt in roots:
                if rt.is_dir():
                    for fp in sorted(rt.iterdir()):
                        if fp.is_file() and fp.suffix.lower() in (".md", ".pdf", ".txt") and len(out) < 8:
                            out.append((f"{drv}:{fp.name[:11]}", fp, None))
        self.docs = out[:8]

    @staticmethod
    def _extract_pdf(path: pathlib.Path) -> str:
        try:
            res = subprocess.run(["pdftotext", "-layout", str(path), "-"], capture_output=True, text=True, timeout=3)
            if res.returncode == 0 and res.stdout.strip():
                return res.stdout
        except Exception:
            pass
        raw = path.read_bytes()[:65536]
        parts = re.findall(rb"\(([^()]{3,80})\)", raw)
        if parts:
            return "\n".join(p.decode("latin1", "ignore") for p in parts[:120])
        return "# PDF Document\n(Binary PDF stream; upload text PDF or .MD)"

    def _render_lines(self, title: str, text: str) -> list[tuple[int, str]]:
        import textwrap
        out: list[tuple[int, str]] = []
        for raw in text.splitlines():
            s = raw.rstrip()
            if not s:
                out.append((0, ""))
                continue
            col = 0
            if s.startswith("#"):
                col = 3
                s = s.lstrip("#").strip()
            elif s.startswith(("-", "*")):
                col = 0
            elif s.startswith("```") or s.startswith("    "):
                col = 2
                s = s.strip("`").strip()
            for w in textwrap.wrap(s, width=29) or [""]:
                out.append((col, w[:30]))
        return out or [(0, "(Empty document)")]

    def handle_cmd(self, line: str) -> bytes:
        with self.lock:
            s = line.strip()
            parts = s.split()
            op = parts[0].upper() if parts else "L"
            if op == "L" or not self.docs:
                self._scan()
                if op == "L":
                    body = bytearray(struct.pack("<BB", 1, len(self.docs)))
                    for nm, _, _ in self.docs:
                        body += nm.encode("ascii", "ignore")[:13].ljust(14, b"\x00")
                    return bytes(body)
            if op == "R" and len(parts) >= 3:
                idx = max(0, min(len(self.docs) - 1, int(parts[1]) if parts[1].isdigit() else 0))
                pg = max(0, int(parts[2]) if parts[2].isdigit() else 0)
                nm, fp, builtin = self.docs[idx]
                if builtin is not None:
                    txt = builtin
                elif fp is not None and fp.suffix.lower() == ".pdf":
                    txt = self._extract_pdf(fp)
                elif fp is not None:
                    txt = fp.read_text(encoding="utf-8", errors="ignore")[:16384]
                else:
                    txt = ""
                all_lines = self._render_lines(nm, txt)
                per = 10
                pages = max(1, (len(all_lines) + per - 1) // per)
                pg = min(pg, pages - 1)
                chunk = all_lines[pg * per:(pg + 1) * per]
                hdr = struct.pack("<BBBB20s", 2, pg, pages, len(chunk),
                                  nm.encode("ascii", "ignore")[:19].ljust(20, b"\x00"))
                body = bytearray(hdr)
                for col, ln in chunk:
                    body += struct.pack("<B32s", col & 3, ln.encode("ascii", "ignore")[:31].ljust(32, b"\x00"))
                return bytes(body)
            return struct.pack("<BB", 1, 0)


# =====================================================================
# Build 22: Personal Notes & Contacts Suite ("notes")
# =====================================================================
class NotesSession:
    """Synced H:/NOTES.JSON personal notes & contacts backend for NOTES.UAP."""

    def __init__(self, get_user_fn, netfs_ref):
        self._get_user = get_user_fn
        self.netfs = netfs_ref
        self.lock = threading.Lock()
        self.mem = {
            "notes": ["Welcome to UNOS Notes!", "Build 22: Sprite+Tracker"],
            "contacts": ["UzeNet Hub:hub@uzenet", "Echo Test:Ext 100"],
        }

    def _path(self) -> pathlib.Path | None:
        u = self._get_user()
        if u and self.netfs is not None:
            return self.netfs.user_root(u) / "NOTES.JSON"
        return None

    def _load(self) -> tuple[dict, bool]:
        p = self._path()
        if p is not None:
            if p.is_file():
                try:
                    d = json.loads(p.read_text(encoding="utf-8"))
                    if isinstance(d, dict):
                        return {"notes": list(d.get("notes", [])), "contacts": list(d.get("contacts", []))}, True
                except Exception:
                    pass
            return {"notes": list(self.mem["notes"]), "contacts": list(self.mem["contacts"])}, True
        return self.mem, False

    def _save(self, data: dict):
        p = self._path()
        if p is not None:
            try:
                p.write_text(json.dumps(data, indent=1), encoding="utf-8")
            except Exception:
                pass
        else:
            self.mem = data

    def _pkt(self, kind: str, data: dict, synced: bool, msg: str = "") -> bytes:
        lst = data["contacts" if kind == "C" else "notes"][:8]
        st = msg or ("H:/ Synced" if synced else "Guest (login to sync)")
        hdr = struct.pack("<BB22s", 1, len(lst), st.encode("ascii", "ignore")[:21].ljust(22, b"\x00"))
        body = bytearray(hdr)
        for it in lst:
            body += str(it).encode("ascii", "ignore")[:24].ljust(25, b"\x00")
        return bytes(body)

    def handle_cmd(self, line: str) -> bytes:
        with self.lock:
            s = line.strip()
            parts = s.split(None, 2)
            op = parts[0].upper() if parts else "L"
            kind = parts[1].upper() if len(parts) >= 2 else "N"
            key = "contacts" if kind == "C" else "notes"
            data, synced = self._load()
            if op == "A" and len(parts) >= 3:
                txt = parts[2].strip()[:24]
                if txt:
                    data[key].insert(0, txt)
                    data[key] = data[key][:16]
                    self._save(data)
                return self._pkt(kind, data, synced, "Saved!" if synced else "Saved (session)")
            if op == "D" and len(parts) >= 3 and parts[2].isdigit():
                idx = int(parts[2])
                if 0 <= idx < len(data[key]):
                    data[key].pop(idx)
                    self._save(data)
                return self._pkt(kind, data, synced, "Deleted")
            return self._pkt(kind, data, synced)


# =====================================================================
# Build 23: Global File & Text Search ("find")
# =====================================================================
class FindSession:
    """Recursive filename + case-insensitive text grep across H:/ and S:/."""

    def __init__(self, get_user_fn, netfs_ref):
        self._get_user = get_user_fn
        self.netfs = netfs_ref
        self.lock = threading.Lock()

    def handle_cmd(self, line: str) -> bytes:
        with self.lock:
            s = line.strip()
            parts = s.split(None, 1)
            if len(parts) < 2 or not parts[1].strip():
                return struct.pack("<BB", 1, 0)
            q = parts[1].strip().lower()
            hits: list[tuple[str, str, str]] = []
            if self.netfs is not None:
                roots = []
                u = self._get_user()
                if u:
                    roots.append(("H", self.netfs.user_root(u)))
                roots.append(("S", self.netfs.shared_dir))
                for drv, rt in roots:
                    if not rt.is_dir():
                        continue
                    for fp in sorted(rt.rglob("*")):
                        if len(hits) >= 10:
                            break
                        if not fp.is_file():
                            continue
                        if q in fp.name.lower():
                            hits.append((drv, fp.name[:12], "(file)"))
                            continue
                        try:
                            if fp.stat().st_size <= 65536:
                                txt = fp.read_text(encoding="utf-8", errors="ignore")
                                for ln_no, ltxt in enumerate(txt.splitlines(), 1):
                                    if q in ltxt.lower():
                                        hits.append((drv, fp.name[:12], f"L{ln_no}:{ltxt.strip()[:9]}"))
                                        break
                        except OSError:
                            pass
            body = bytearray(struct.pack("<BB", 1, len(hits)))
            for drv, nm, tag in hits:
                body += drv.encode("ascii")[:1]
                body += nm.encode("ascii", "ignore")[:12].ljust(13, b"\x00")
                body += tag.encode("ascii", "ignore")[:12].ljust(13, b"\x00")
            return bytes(body)


# =====================================================================
# Build 23: Virtual Print-to-PDF Spooler ("print")
# =====================================================================
def _build_pdf_14(title: str, text: str) -> bytes:
    """Build a genuine, standards-compliant Adobe PDF 1.4 document with Courier text."""
    import textwrap
    lines = [f"UNOS Print-to-PDF: {title}", "-" * 54, ""]
    for raw in text.splitlines():
        lines.extend(textwrap.wrap(raw, width=68) or [""])
    lines = lines[:55]

    def esc(s: str) -> str:
        return s.replace("\\", "\\\\").replace("(", "\\(").replace(")", "\\)")

    stream_ops = ["BT", "/F1 10 Tf", "48 742 Td", "13 TL"]
    for i, ln in enumerate(lines):
        if i == 0:
            stream_ops.append(f"({esc(ln)}) Tj")
        else:
            stream_ops.append(f"T* ({esc(ln)}) Tj")
    stream_ops.append("ET")
    stream_b = ("\n".join(stream_ops) + "\n").encode("latin1", "ignore")

    objs = [
        b"1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n",
        b"2 0 obj\n<< /Type /Pages /Kids [3 0 R] /Count 1 >>\nendobj\n",
        b"3 0 obj\n<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] "
        b"/Resources << /Font << /F1 4 0 R >> >> /Contents 5 0 R >>\nendobj\n",
        b"4 0 obj\n<< /Type /Font /Subtype /Type1 /BaseFont /Courier >>\nendobj\n",
        f"5 0 obj\n<< /Length {len(stream_b)} >>\nstream\n".encode("ascii") + stream_b + b"endstream\nendobj\n",
    ]
    out = bytearray(b"%PDF-1.4\n")
    offs = [0]
    for ob in objs:
        offs.append(len(out))
        out += ob
    xref_off = len(out)
    out += f"xref\n0 {len(objs) + 1}\n0000000000 65535 f \n".encode("ascii")
    for o in offs[1:]:
        out += f"{o:010d} 00000 n \n".encode("ascii")
    out += (
        f"trailer\n<< /Size {len(objs) + 1} /Root 1 0 R >>\n"
        f"startxref\n{xref_off}\n%%EOF\n"
    ).encode("ascii")
    return bytes(out)


def _build_ps_level2(title: str, text: str) -> bytes:
    """Build a genuine PostScript Level 2 document (Courier 10pt) for JetDirect 9100."""
    import textwrap
    lines = [f"UNOS Print: {title}", "-" * 54, ""]
    for raw in text.splitlines():
        lines.extend(textwrap.wrap(raw, width=68) or [""])
    lines = lines[:58]
    def esc(s: str) -> str:
        return s.replace("\\", "\\\\").replace("(", "\\(").replace(")", "\\)")
    ops = [
        "%!PS-Adobe-3.0",
        "%%Creator: UzenetOS (UNOS)",
        "/Courier findfont 10 scalefont setfont",
        "/y 742 def /nl { /y y 13 sub def 48 y moveto } def 48 y moveto",
    ]
    for ln in lines:
        ops.append(f"({esc(ln)}) show nl")
    ops += ["showpage", "%%EOF", ""]
    return "\n".join(ops).encode("latin1", "ignore")


def _build_ipp_print_job(uri: str, title: str, doc_bytes: bytes, mime: str = "application/pdf") -> bytes:
    """Build an RFC 8011 IPP/1.1 Print-Job (0x0002) request payload."""
    def attr(tag: int, name: str, val: str) -> bytes:
        nb = name.encode("ascii", "ignore")
        vb = val.encode("ascii", "ignore")
        return struct.pack(">BH", tag, len(nb)) + nb + struct.pack(">H", len(vb)) + vb
    out = bytearray(struct.pack(">BBHI", 1, 1, 0x0002, 1))
    out.append(0x01)  # operation-attributes-tag
    out += attr(0x47, "attributes-charset", "utf-8")
    out += attr(0x48, "attributes-natural-language", "en")
    out += attr(0x45, "printer-uri", uri)
    out += attr(0x42, "requesting-user-name", "unos")
    out += attr(0x42, "job-name", title[:32])
    out += attr(0x49, "document-format", mime)
    out.append(0x03)  # end-of-attributes-tag
    out += doc_bytes
    return bytes(out)


def _is_safe_cloud_target(host: str) -> bool:
    """Prevent SSRF to server loopback/link-local services while allowing real printers."""
    import ipaddress
    h = host.strip().lower()
    if not h or h in ("localhost", "ip6-localhost"):
        return False
    try:
        ip = ipaddress.ip_address(h)
        return not (ip.is_loopback or ip.is_link_local or ip.is_multicast or ip.is_unspecified)
    except ValueError:
        return True


class _PrintBridgeHub:
    """Real-time WebSocket print spooler bridging UNOS PRINT.UAP <-> https://uzenet.us/print/ & unos_print_bridge.py."""

    def __init__(self):
        self.lock = threading.Lock()
        self.subs: list[tuple[str, object, object]] = []  # (channel, conn, send_fn)
        self.history: dict[str, list[dict]] = {}

    def subscribe(self, channel: str, conn, send_fn) -> list[dict]:
        ch = channel.strip().lower()
        with self.lock:
            self.subs.append((ch, conn, send_fn))
            return list(self.history.get(ch, []))[-5:]

    def unsubscribe(self, conn):
        with self.lock:
            self.subs = [s for s in self.subs if s[1] is not conn]

    def publish(self, channel: str, job: dict) -> int:
        ch = channel.strip().lower()
        payload = json.dumps(job).encode("utf-8")
        dead = []
        sent = 0
        with self.lock:
            hist = self.history.setdefault(ch, [])
            hist.append(job)
            if len(hist) > 8:
                del hist[:-8]
            targets = [s for s in self.subs if s[0] == ch]
        for _c, conn, send_fn in targets:
            try:
                send_fn(conn, 0x01, payload)
                sent += 1
            except Exception:
                dead.append(conn)
        if dead:
            with self.lock:
                self.subs = [s for s in self.subs if s[1] not in dead]
        return sent


PRINT_HUB = _PrintBridgeHub()


def handle_print_ws_client(conn, recv_fn, send_fn, stop_ev, cookie_hdr: str, verify_cookie_fn):
    """WebSocket client handler for /print/ws (browser Print Bridge & unos_print_bridge.py)."""
    auto_user = None
    try:
        auto_user = verify_cookie_fn(cookie_hdr) if (cookie_hdr and verify_cookie_fn) else None
    except Exception:
        auto_user = None
    channel = f"u:{auto_user.lower()}" if auto_user else ""
    try:
        conn.settimeout(1.0)
        while not stop_ev.is_set():
            try:
                op, data = recv_fn(conn)
            except socket.timeout:
                continue
            if op is None or op == 0x08:
                break
            if op == 0x09:
                send_fn(conn, 0x0A, data)
                continue
            if op == 0x01:
                try:
                    msg = json.loads(data.decode("utf-8", "ignore"))
                except Exception:
                    continue
                if msg.get("op") == "sub":
                    PRINT_HUB.unsubscribe(conn)
                    code = re.sub(r"[^0-9]", "", str(msg.get("code", "")))[:6]
                    req_u = re.sub(r"[^A-Za-z0-9_-]", "", str(msg.get("user", "")))[:24]
                    if code:
                        channel = f"c:{code}"
                    elif auto_user:
                        channel = f"u:{auto_user.lower()}"
                    elif req_u:
                        channel = f"u:{req_u.lower()}"
                    else:
                        channel = "c:1234"
                    hist = PRINT_HUB.subscribe(channel, conn, send_fn)
                    send_fn(conn, 0x01, json.dumps({"type": "paired", "channel": channel}).encode("utf-8"))
                    for h in hist:
                        h2 = dict(h)
                        h2["history"] = True
                        send_fn(conn, 0x01, json.dumps(h2).encode("utf-8"))
    except Exception:
        pass
    finally:
        PRINT_HUB.unsubscribe(conn)


class PrintSession:
    """UNOS Build 24 Network & PDF Print Backend ("print"):
      - B <name>            : begin print job
      - D <chunk>           : append text chunk ('~' -> newline)
      - E                   : render PDF 1.4 -> save H:/PRINT/ + broadcast live to /print/ws!
      - N <host:port> <fmt> : direct cloud JetDirect 9100 (RAW/PCL/PS/PDF) or IPP/1.1 631!
      - C                   : return 4-digit Guest pairing code & channel tag
      - L                   : list H:/PRINT/*.PDF queue
    """

    def __init__(self, get_user_fn, netfs_ref):
        self._get_user = get_user_fn
        self.netfs = netfs_ref
        self.lock = threading.Lock()
        self.job_name = "DOC"
        self.job_chunks: list[str] = []
        self.pair_code = f"{random.randint(1000, 9999)}"

    def _print_dir(self) -> pathlib.Path | None:
        u = self._get_user()
        if u and self.netfs is not None:
            d = self.netfs.user_root(u) / "PRINT"
            d.mkdir(parents=True, exist_ok=True)
            return d
        return None

    def _channel(self) -> tuple[str, str]:
        u = self._get_user()
        if u:
            return f"u:{u.lower()}", f"User:{u[:10]}"
        return f"c:{self.pair_code}", f"Code:{self.pair_code}"

    def _direct_net_print(self, target: str, fmt: str, title: str, text: str) -> tuple[bool, str]:
        import urllib.request
        fmt = fmt.upper()
        host, _, pstr = target.strip().partition(":")
        if not _is_safe_cloud_target(host):
            return False, "Blocked host"
        port = int(pstr) if pstr.isdigit() else (631 if fmt == "IPP" else 9100)
        if fmt == "IPP":
            pdf_b = _build_pdf_14(title, text)
            uri = f"ipp://{host}:{port}/ipp/print"
            ipp = _build_ipp_print_job(uri, title, pdf_b, "application/pdf")
            req = urllib.request.Request(
                f"http://{host}:{port}/ipp/print",
                data=ipp,
                headers={"Content-Type": "application/ipp", "User-Agent": "UNOS/24"},
                method="POST",
            )
            with urllib.request.urlopen(req, timeout=6) as resp:
                return (200 <= resp.status < 300), f"IPP OK ({resp.status})"
        if fmt == "PDF":
            payload = _build_pdf_14(title, text)
        elif fmt == "PS":
            payload = _build_ps_level2(title, text)
        elif fmt == "PCL":
            payload = b"\x1bE" + text.replace("\n", "\r\n").encode("ascii", "ignore") + b"\r\n\f\x1bE"
        else:
            payload = text.replace("\n", "\r\n").encode("ascii", "ignore") + b"\r\n\f"
        with socket.create_connection((host, port), timeout=5) as s:
            s.sendall(payload)
        return True, f"Sent {fmt} {len(payload)}B!"

    def handle_cmd(self, line: str) -> bytes | None:
        import base64
        with self.lock:
            s = line.strip()
            parts = s.split(None, 2)
            op = parts[0].upper() if parts else "L"
            if op == "B":
                nm = (s[2:] if len(s) > 2 else "DOC").strip()
                stem = re.sub(r"[^A-Za-z0-9_-]", "", nm.split(".")[0])[:8].upper() or "DOC"
                self.job_name = stem
                self.job_chunks = []
                return None
            if op == "D":
                if len(s) > 2:
                    self.job_chunks.append(s[2:].replace("~", "\n"))
                return None
            if op == "C":
                _ch, lbl = self._channel()
                return struct.pack("<BB20s", 3, 1, lbl.encode("ascii", "ignore")[:19].ljust(20, b"\x00"))
            if op == "E":
                text = "".join(self.job_chunks) or "(Blank page)"
                pdf_b = _build_pdf_14(self.job_name, text)
                ps_s = _build_ps_level2(self.job_name, text).decode("latin1", "ignore")
                out_nm = f"{self.job_name}.PDF"
                pd = self._print_dir()
                if pd is not None:
                    (pd / out_nm).write_bytes(pdf_b)
                ch, lbl = self._channel()
                job = {
                    "type": "job",
                    "title": self.job_name,
                    "text": text,
                    "pdf_b64": base64.b64encode(pdf_b).decode("ascii"),
                    "ps": ps_s,
                    "ts": time.strftime("%H:%M:%S"),
                }
                n_sub = PRINT_HUB.publish(ch, job)
                if ch.startswith("u:"):
                    PRINT_HUB.publish(f"c:{self.pair_code}", job)
                msg = (f"WebPrt->{n_sub} +PDF" if n_sub else f"PDF+Web {lbl}")[:20]
                return struct.pack("<BB20s", 2, 1, msg.encode("ascii", "ignore").ljust(20, b"\x00"))
            if op == "N" and len(parts) >= 2:
                tgt = parts[1].strip()
                fmt = parts[2].strip().upper() if len(parts) >= 3 else "RAW"
                text = "".join(self.job_chunks) or "(Blank page)"
                try:
                    ok, msg = self._direct_net_print(tgt, fmt, self.job_name, text)
                except Exception as exc:
                    ok, msg = False, f"Err:{str(exc)[:15]}"
                return struct.pack("<BB20s", 2, 1 if ok else 0, msg.encode("ascii", "ignore")[:19].ljust(20, b"\x00"))
            # L: list H:/PRINT/*.PDF
            pd = self._print_dir()
            files = sorted(pd.glob("*.PDF"))[:10] if pd is not None else []
            body = bytearray(struct.pack("<BB", 1, len(files)))
            for fp in files:
                body += fp.name.encode("ascii", "ignore")[:13].ljust(14, b"\x00")
            return bytes(body)


# =====================================================================
# Build 23: Roaming Cloud Profile & Lock PIN ("profile")
# =====================================================================
class ProfileSession:
    """Syncs UNOS Theme, Wallpaper, SFX, Saver, Locale, TZ, Lock PIN & 6 Desktop Pins to H:/PROFILE.JSON."""

    def __init__(self, get_user_fn, netfs_ref):
        self._get_user = get_user_fn
        self.netfs = netfs_ref
        self.lock = threading.Lock()
        self._pending_pins: list[str] = []

    def _path(self) -> pathlib.Path | None:
        u = self._get_user()
        if u and self.netfs is not None:
            return self.netfs.user_root(u) / "PROFILE.JSON"
        return None

    def handle_cmd(self, line: str) -> bytes | None:
        with self.lock:
            s = line.strip()
            parts = s.split()
            op = parts[0].upper() if parts else "G"
            if op == "P":
                raw = s[2:].strip() if len(s) > 2 else ""
                self._pending_pins = [x.strip()[:8] for x in raw.split("|")][:6]
                return None
            if op == "S" and len(parts) >= 8:
                p = self._path()
                if p is None:
                    return struct.pack("<BB20s", 2, 0, b"Login to Sync H:/".ljust(20, b"\x00"))
                prof = {
                    "theme": int(parts[1]) % 24,
                    "wall": int(parts[2]) % 6,
                    "sfx": int(parts[3]) & 1,
                    "saver": int(parts[4]) & 3,
                    "locale": int(parts[5]) & 15,
                    "tz": max(-12, min(127, int(parts[6]))),
                    "pin": re.sub(r"[^0-9]", "", parts[7])[:4].ljust(4, "0"),
                    "pins": self._pending_pins or ["FILES", "EDIT", "PAINT", "NETMENU", "RETROVM", "STORE"],
                }
                p.write_text(json.dumps(prof, indent=1), encoding="utf-8")
                return struct.pack("<BB20s", 2, 1, b"Profile Synced H:/!".ljust(20, b"\x00"))
            # G: restore profile
            p = self._path()
            if p is None or not p.is_file():
                return struct.pack("<BB20s", 2, 0, b"No H:/PROFILE yet".ljust(20, b"\x00"))
            try:
                prof = json.loads(p.read_text(encoding="utf-8"))
            except Exception:
                return struct.pack("<BB20s", 2, 0, b"Bad PROFILE.JSON".ljust(20, b"\x00"))
            u = str(self._get_user() or "Guest")
            pin = str(prof.get("pin", "1234"))[:4].ljust(4, "0")
            tz_b = int(prof.get("tz", 127)) & 0xFF
            hdr = struct.pack(
                "<BBBBBBB4s14s",
                1, int(prof.get("theme", 0)) & 0xFF, int(prof.get("wall", 0)) & 0xFF,
                int(prof.get("sfx", 1)) & 1, int(prof.get("saver", 2)) & 3,
                int(prof.get("locale", 0)) & 15, tz_b,
                pin.encode("ascii", "ignore")[:4],
                u.encode("ascii", "ignore")[:13].ljust(14, b"\x00"),
            )
            pins = list(prof.get("pins", []))[:6]
            while len(pins) < 6:
                pins.append("")
            body = bytearray(hdr)
            for pn in pins:
                body += str(pn).encode("ascii", "ignore")[:7].ljust(8, b"\x00")
            return bytes(body)


# =====================================================================
# Build 23: apt-style .UAP Package Store ("pkgstore")
# =====================================================================
class PkgStoreSession:
    """Serves installable .UAP binaries from /opt/uzenet/unos-radio/uap_repo/ & S:/ for APPMGR.UAP."""

    def __init__(self, script_dir: pathlib.Path, netfs_ref):
        self.repo_dir = script_dir / "uap_repo"
        self.netfs = netfs_ref
        self.lock = threading.Lock()
        self.pkgs: dict[str, pathlib.Path] = {}

    def _scan(self):
        out: dict[str, pathlib.Path] = {}
        dirs = [self.repo_dir]
        if self.netfs is not None:
            dirs.append(self.netfs.shared_dir)
        for d in dirs:
            if d.is_dir():
                for fp in sorted(d.glob("*.UAP")):
                    if fp.is_file() and fp.stat().st_size <= 4096 and fp.name.upper() not in out:
                        out[fp.name.upper()] = fp
        self.pkgs = out

    def handle_cmd(self, line: str) -> bytes:
        with self.lock:
            s = line.strip()
            parts = s.split()
            op = parts[0].upper() if parts else "L"
            if op == "L" or not self.pkgs:
                self._scan()
                if op == "L":
                    items = list(self.pkgs.items())[:10]
                    body = bytearray(struct.pack("<BB", 1, len(items)))
                    for nm, fp in items:
                        body += nm.encode("ascii", "ignore")[:12].ljust(13, b"\x00")
                        body += struct.pack("<H", min(65535, fp.stat().st_size))
                    return bytes(body)
            if op == "G" and len(parts) >= 3:
                off = int(parts[1]) if parts[1].isdigit() else 0
                nm = parts[2].upper()
                fp = self.pkgs.get(nm)
                if fp is None or not fp.is_file():
                    return struct.pack("<BBH", 2, 0, 0)
                raw = fp.read_bytes()
                ch = raw[off:off + 96]
                return struct.pack("<BBH", 2, len(ch), min(65535, len(raw))) + ch
            return struct.pack("<BB", 1, 0)
