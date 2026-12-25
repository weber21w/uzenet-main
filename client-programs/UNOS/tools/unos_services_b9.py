#!/usr/bin/env python3
"""UNOS Build 9 Server Services (pure Python stdlib, imported by unos_radio_server.py).

Provides:
  1. TickerSession   — Live Stock & Crypto Quotes + 1D/5D/1M 32-Point Sparkline Charts ('ticker')
  2. UzeIde80Session — Real Uzebox ATmega644 C Game Studio with 4 playable templates,
                       sandboxed avr-gcc + Mode 1 SDK + packrom compiler -> real .UZE ROMs
                       saved to H:/UZEBOX/ & instant download URL ('tui:uzeide')
"""
from __future__ import annotations

import json
import os
import pathlib
import re
import shutil
import subprocess
import tempfile
import threading
import time
import urllib.parse

try:
    import resource
except ImportError:
    resource = None

import unos_services_extra as _usvc2


# =========================================================================
# 1. Live Stock & Crypto Ticker Session ('ticker')
# =========================================================================
def _fmt_price(v: float) -> str:
    if v >= 10000.0:
        return f"${v:,.0f}"
    if v >= 100.0:
        return f"${v:.1f}"
    if v >= 1.0:
        return f"${v:.2f}"
    return f"${v:.4f}"


def fetch_quote_and_series(sym: str, rng: str = "5d", iv: str = "1h") -> dict | None:
    """Fetch live quote + historical close series from Yahoo Finance (with Coinbase fallback)."""
    s = re.sub(r"[^A-Z0-9.\-^=]", "", sym.upper())[:12]
    if not s:
        return None
    url = f"https://query1.finance.yahoo.com/v8/finance/chart/{urllib.parse.quote(s)}?range={rng}&interval={iv}"
    d = _usvc2._http_json(url, ttl=60.0, timeout=4.5, ua="Mozilla/5.0 (UNOS-Ticker/9.0)")
    if isinstance(d, dict):
        res = ((d.get("chart") or {}).get("result") or [])
        if res:
            r0 = res[0]
            meta = r0.get("meta") or {}
            price = meta.get("regularMarketPrice")
            prev = meta.get("chartPreviousClose") or meta.get("previousClose")
            closes_raw = ((((r0.get("indicators") or {}).get("quote") or [{}])[0]).get("close") or [])
            closes = [float(x) for x in closes_raw if x is not None]
            if price is None and closes:
                price = closes[-1]
            if price is not None:
                price = float(price)
                if prev is None or float(prev) <= 0:
                    prev = closes[0] if closes else price
                prev = float(prev)
                chg_pct = ((price - prev) / prev * 100.0) if prev > 0 else 0.0
                hi = max(closes) if closes else price
                lo = min(closes) if closes else price
                return {
                    "sym": s,
                    "price": price,
                    "chg_pct": chg_pct,
                    "hi": hi,
                    "lo": lo,
                    "closes": closes or [price, price],
                }
    # Crypto fallback via Coinbase spot
    if "-USD" in s or s in ("BTC", "ETH", "SOL", "DOGE", "LTC"):
        pair = s if "-" in s else f"{s}-USD"
        cb = _usvc2._http_json(f"https://api.coinbase.com/v2/prices/{urllib.parse.quote(pair)}/spot", ttl=60.0, timeout=3.5)
        if isinstance(cb, dict) and (cb.get("data") or {}).get("amount"):
            p = float(cb["data"]["amount"])
            return {"sym": s, "price": p, "chg_pct": 0.0, "hi": p, "lo": p, "closes": [p, p]}
    return None


class TickerSession:
    """Handles Stream 4 'ticker' live quotes, watchlist persistence & 32-pt sparkline charts."""

    DEFAULT_SYMS = ["BTC-USD", "ETH-USD", "SPY", "AAPL", "NVDA", "MSFT"]

    def __init__(self, send_raw_fn, get_user_fn, netfs):
        self._send_raw = send_raw_fn
        self._get_user = get_user_fn
        self._netfs = netfs
        self.syms = list(self.DEFAULT_SYMS)
        self._load_saved()

    def _pref_path(self) -> pathlib.Path | None:
        u = self._get_user()
        if not u or self._netfs is None:
            return None
        try:
            return self._netfs.user_root(u) / ".unos_ticker.json"
        except Exception:
            return None

    def _load_saved(self):
        p = self._pref_path()
        if p and p.is_file():
            try:
                d = json.loads(p.read_text(encoding="utf-8", errors="ignore"))
                if isinstance(d, list) and d:
                    self.syms = [str(x).upper()[:10] for x in d[:6]]
            except Exception:
                pass

    def _save_pref(self):
        p = self._pref_path()
        if p:
            try:
                p.write_text(json.dumps(self.syms[:6]), encoding="utf-8")
            except Exception:
                pass

    def _send_watchlist(self):
        lines = [f"N{len(self.syms)}"]
        for i, s in enumerate(self.syms[:6]):
            q = fetch_quote_and_series(s, "5d", "1h")
            if q:
                sign = "+" if q["chg_pct"] >= 0 else ""
                p_str = _fmt_price(q["price"])
                c_str = f"{sign}{q['chg_pct']:.1f}%"
                row = f"{s[:7]:<7} {p_str:>9} {c_str:>6}"
            else:
                row = f"{s[:7]:<7}      N/A    --"
            lines.append(f"Q{i}{s[:9]}|{row[:27]}")
        self._send_raw(("\n".join(lines) + "\n").encode("ascii", "replace"))

    def _send_chart(self, r_code: str, sym: str):
        rmap = {"1": ("1d", "15m", "1D"), "5": ("5d", "1h", "5D"), "M": ("1mo", "1d", "1M")}
        rng, iv, rlbl = rmap.get(r_code.upper(), ("5d", "1h", "5D"))
        q = fetch_quote_and_series(sym, rng, iv)
        if not q:
            self._send_raw(f"H{sym[:10]}: No data\nBCheck symbol\nS\n".encode("ascii", "replace"))
            return
        sign = "+" if q["chg_pct"] >= 0 else ""
        hdr = f"{q['sym'][:7]} {_fmt_price(q['price'])} {sign}{q['chg_pct']:.1f}% {rlbl}"
        sub = f"Hi:{_fmt_price(q['hi'])} Lo:{_fmt_price(q['lo'])}"
        cls = q["closes"]
        # Resample to 32 points normalized 0..40
        n = len(cls)
        if n < 2:
            pts = [20] * 32
        else:
            lo, hi = min(cls), max(cls)
            span = (hi - lo) if (hi - lo) > 1e-9 else 1.0
            pts = []
            for k in range(32):
                idx = min(n - 1, int(round(k * (n - 1) / 31.0)))
                v = int(round(((cls[idx] - lo) / span) * 38.0)) + 1
                pts.append(max(0, min(40, v)))
        enc = "".join(chr(35 + v) for v in pts)
        self._send_raw(f"H{hdr[:27]}\nB{sub[:27]}\nS{enc}\n".encode("ascii", "replace"))

    def handle_cmd(self, line: str):
        cmd = line.strip()
        if not cmd:
            return
        if cmd[0] == "L":
            self._load_saved()
            threading.Thread(target=self._send_watchlist, daemon=True).start()
        elif cmd[0] == "A" and len(cmd) > 2:
            s = re.sub(r"[^A-Z0-9.\-^=]", "", cmd[2:].strip().upper())[:10]
            if s:
                if s not in self.syms:
                    if len(self.syms) >= 6:
                        self.syms[-1] = s
                    else:
                        self.syms.append(s)
                    self._save_pref()
                threading.Thread(target=self._send_watchlist, daemon=True).start()
        elif cmd[0] == "X" and len(cmd) > 2:
            s = cmd[2:].strip().upper()
            if s in self.syms and len(self.syms) > 1:
                self.syms.remove(s)
                self._save_pref()
            threading.Thread(target=self._send_watchlist, daemon=True).start()
        elif cmd[0] == "C":
            parts = cmd.split()
            if len(parts) >= 3:
                threading.Thread(target=self._send_chart, args=(parts[1], parts[2]), daemon=True).start()


# =========================================================================
# 2. Uzebox ATmega644 Game Studio ('tui:uzeide' — real avr-gcc + packrom!)
# =========================================================================
_UZE_TEMPLATES: list[tuple[str, str, str]] = [
    (
        "HELLO.C",
        "Hello Uzebox Mode 1 (Joypad + Moving Cursor + Print)",
        """#include <avr/pgmspace.h>
#include <uzebox.h>
#include "sdk_font6x8.inc"

int main(void) {
    int x = 19, y = 13;
    unsigned int btn;
    SetFontTable(font);
    ClearVram();
    Print(6, 2, PSTR("BUILT INSIDE UNOS GAME STUDIO!"));
    Print(7, 4, PSTR("Use D-Pad to move the @ hero"));
    while (1) {
        WaitVsync(1);
        PrintChar(x, y, ' ');
        btn = ReadJoypad(0);
        if ((btn & BTN_LEFT)  && x > 1)  x--;
        if ((btn & BTN_RIGHT) && x < 38) x++;
        if ((btn & BTN_UP)    && y > 6)  y--;
        if ((btn & BTN_DOWN)  && y < 26) y++;
        PrintChar(x, y, '@');
        Print(12, 27, PSTR("POS: "));
        PrintInt(19, 27, x, 0);
        PrintChar(20, 27, ',');
        PrintInt(23, 27, y, 0);
    }
}
""",
    ),
    (
        "DODGE.C",
        "Star Dodger Arcade (Complete Playable Uzebox Game!)",
        """#include <avr/pgmspace.h>
#include <uzebox.h>
#include "sdk_font6x8.inc"

int main(void) {
    int px = 19, rx[6], ry[6], i, tick = 0, score = 0, hi = 0;
    unsigned char dead = 0;
    unsigned int seed = 0xACE1, btn;
    SetFontTable(font);
    ClearVram();
    for (i = 0; i < 6; i++) { rx[i] = 3 + i * 6; ry[i] = 4 + (i * 3) % 14; }
    while (1) {
        WaitVsync(1);
        btn = ReadJoypad(0);
        if (dead) {
            Print(13, 12, PSTR("GAME OVER!"));
            Print(8, 14, PSTR("PRESS START TO RETRY"));
            if (btn & BTN_START) {
                ClearVram(); px = 19; score = 0; dead = 0;
                for (i = 0; i < 6; i++) ry[i] = 3 + (i * 2);
            }
            continue;
        }
        PrintChar(px, 24, ' ');
        if ((btn & BTN_LEFT)  && px > 2)  px--;
        if ((btn & BTN_RIGHT) && px < 37) px++;
        PrintChar(px, 24, '^');
        if (++tick >= 4) {
            tick = 0; score++;
            if (score > hi) hi = score;
            for (i = 0; i < 6; i++) {
                PrintChar(rx[i], ry[i], ' ');
                if (++ry[i] > 25) {
                    seed = (seed >> 1) ^ (-(seed & 1u) & 0xB400u);
                    rx[i] = 2 + (seed % 36);
                    ry[i] = 3;
                }
                PrintChar(rx[i], ry[i], '*');
                if (rx[i] == px && ry[i] == 24) dead = 1;
            }
        }
        Print(2, 1, PSTR("DODGE STARS  SC:"));
        PrintInt(22, 1, score, 0);
        Print(26, 1, PSTR("HI:"));
        PrintInt(34, 1, hi, 0);
    }
}
""",
    ),
    (
        "SNAKE.C",
        "Uzebox 644 Snake (Full Playable Classic on Mode 1)",
        """#include <avr/pgmspace.h>
#include <uzebox.h>
#include "sdk_font6x8.inc"

int main(void) {
    unsigned char sx[64], sy[64], len = 5, i, fx = 24, fy = 14, dead = 0;
    signed char dx = 1, dy = 0;
    unsigned int btn, seed = 0xBEEF;
    int tick = 0;
    SetFontTable(font);
    ClearVram();
    for (i = 0; i < len; i++) { sx[i] = 15 - i; sy[i] = 14; }
    while (1) {
        WaitVsync(1);
        btn = ReadJoypad(0);
        if (dead) {
            Print(12, 13, PSTR("SNAKE CRASHED!"));
            Print(9, 15, PSTR("PRESS START AGAIN"));
            if (btn & BTN_START) {
                ClearVram(); len = 5; dx = 1; dy = 0; dead = 0;
                for (i = 0; i < len; i++) { sx[i] = 15 - i; sy[i] = 14; }
            }
            continue;
        }
        if ((btn & BTN_UP) && dy == 0) { dx = 0; dy = -1; }
        else if ((btn & BTN_DOWN) && dy == 0) { dx = 0; dy = 1; }
        else if ((btn & BTN_LEFT) && dx == 0) { dx = -1; dy = 0; }
        else if ((btn & BTN_RIGHT) && dx == 0) { dx = 1; dy = 0; }
        if (++tick < 6) continue;
        tick = 0;
        PrintChar(sx[len - 1], sy[len - 1], ' ');
        for (i = len - 1; i > 0; i--) { sx[i] = sx[i - 1]; sy[i] = sy[i - 1]; }
        sx[0] += dx; sy[0] += dy;
        if (sx[0] < 1 || sx[0] > 38 || sy[0] < 3 || sy[0] > 26) dead = 1;
        for (i = 1; i < len; i++) if (sx[i] == sx[0] && sy[i] == sy[0]) dead = 1;
        if (sx[0] == fx && sy[0] == fy) {
            if (len < 62) len++;
            seed = (seed >> 1) ^ (-(seed & 1u) & 0xB400u);
            fx = 2 + (seed % 35); fy = 4 + ((seed >> 4) % 21);
        }
        PrintChar(fx, fy, '@');
        PrintChar(sx[0], sy[0], 'O');
        Print(2, 1, PSTR("UZEBOX SNAKE  LEN:"));
        PrintInt(23, 1, len, 0);
    }
}
""",
    ),
    (
        "SYNTH.C",
        "Uzebox 4-Channel Sound & Joypad Lab (TriggerNote)",
        """#include <avr/pgmspace.h>
#include <uzebox.h>
#include "sdk_font6x8.inc"
#include "sdk_patches.inc"

int main(void) {
    unsigned char note = 60, patch = 0;
    unsigned int prev = 0, btn, diff;
    SetFontTable(font);
    InitMusicPlayer(patches);
    ClearVram();
    Print(6, 3, PSTR("UZEBOX 4-CH SYNTH LAB (UNOS)"));
    Print(6, 6, PSTR("UP/DN: Note   L/R: Patch"));
    Print(6, 8, PSTR("A/B: Play Note on Ch 0/1"));
    while (1) {
        WaitVsync(1);
        btn = ReadJoypad(0);
        diff = btn & ~prev;
        prev = btn;
        if ((diff & BTN_UP)    && note < 95) note++;
        if ((diff & BTN_DOWN)  && note > 24) note--;
        if ((diff & BTN_RIGHT) && patch < 5) patch++;
        if ((diff & BTN_LEFT)  && patch > 0) patch--;
        if (diff & BTN_A) TriggerNote(0, patch, note, 200);
        if (diff & BTN_B) TriggerNote(1, patch, note + 7, 180);
        Print(8, 12, PSTR("NOTE:      PATCH:    "));
        PrintInt(16, 12, note, 0);
        PrintInt(28, 12, patch, 0);
    }
}
""",
    ),
]


def _set_build_limits():
    if resource is not None:
        try:
            resource.setrlimit(resource.RLIMIT_CPU, (8, 8))
            resource.setrlimit(resource.RLIMIT_FSIZE, (4 * 1024 * 1024, 4 * 1024 * 1024))
        except Exception:
            pass


def compile_uzebox_c(
    code: str,
    title: str,
    author: str,
    sdk_dir: pathlib.Path,
    extra_inc_dir: pathlib.Path | None = None,
    mode: int | None = None,
) -> tuple[bool, bytes, dict]:
    """Compile a Uzebox Mode 1 or Mode 3 C source file with real avr-gcc + packrom_bin."""
    for m in re.finditer(r'#\s*include\s*[<"]([^>"]+)[>"]', code):
        inc = m.group(1).strip()
        if inc.startswith("/") or ".." in inc or "\\" in inc:
            return False, b"", {"errors": [f"Security: disallowed #include '{inc}'"]}
    if mode is None:
        m_md = re.search(r"//\s*@mode\s+([13])", code, re.I)
        mode = int(m_md.group(1)) if m_md else 1
    lib_name = "libuze_m3.a" if mode == 3 else "libuze_m1.a"
    if not (sdk_dir / lib_name).is_file() or not (sdk_dir / "packrom_bin").is_file():
        return False, b"", {"errors": [f"Server Uzebox Mode {mode} SDK not installed"]}

    k_dir = sdk_dir / "kernel"
    with tempfile.TemporaryDirectory(prefix="unos_uze_") as td:
        tdir = pathlib.Path(td)
        src_p = tdir / "game.c"
        obj_p = tdir / "game.o"
        elf_p = tdir / "game.elf"
        hex_p = tdir / "game.hex"
        uze_p = tdir / "game.uze"
        prop_p = tdir / "gameinfo.properties"
        src_p.write_text(code, encoding="utf-8")
        safe_title = re.sub(r"[^A-Za-z0-9 _\-]", "", title)[:30] or "UNOS Game"
        safe_author = re.sub(r"[^A-Za-z0-9 _\-]", "", author)[:30] or "UNOS Dev"
        prop_p.write_text(f"name={safe_title}\nauthor={safe_author}\nyear=2026\n", encoding="utf-8")

        if mode == 3:
            flags = [
                "-mmcu=atmega644", "-Os", "-std=gnu99", "-DF_CPU=28636360UL",
                "-DVIDEO_MODE=3", "-DINTRO_LOGO=0", "-DSOUND_MIXER=1",
                "-DSOUND_CHANNEL_4_ENABLE=1", '-DMIXER_WAVES="data/sounds.inc"',
                "-DRAM_TILES_COUNT=24", "-DMAX_SPRITES=16", "-DSCROLLING=0",
                "-DVRAM_TILES_V=28", "-DFIRST_RENDER_LINE=20", f"-I{k_dir}",
            ]
        else:
            flags = [
                "-mmcu=atmega644", "-Os", "-std=gnu99", "-DF_CPU=28636360UL",
                "-DVIDEO_MODE=1", "-DINTRO_LOGO=0", "-DSOUND_MIXER=1",
                "-DSOUND_CHANNEL_4_ENABLE=1", '-DMIXER_WAVES="data/sounds.inc"',
                "-DFONT_TILE_WIDTH=6", "-DFONT_TILE_HEIGHT=8", f"-I{k_dir}",
            ]
        if extra_inc_dir is not None and extra_inc_dir.is_dir():
            flags.append(f"-I{extra_inc_dir}")
        r1 = subprocess.run(
            ["avr-gcc", *flags, "-Wall", "-c", str(src_p), "-o", str(obj_p)],
            capture_output=True, text=True, timeout=8, preexec_fn=_set_build_limits,
        )
        if r1.returncode != 0:
            errs = [ln.replace(str(src_p), "game.c") for ln in (r1.stderr or r1.stdout).splitlines() if ln.strip()]
            return False, b"", {"errors": errs[:6]}

        r2 = subprocess.run(
            ["avr-gcc", "-mmcu=atmega644", "-Wl,--gc-sections", str(obj_p), str(sdk_dir / lib_name), "-o", str(elf_p)],
            capture_output=True, text=True, timeout=8, preexec_fn=_set_build_limits,
        )
        if r2.returncode != 0:
            errs = [ln for ln in (r2.stderr or r2.stdout).splitlines() if ln.strip()]
            return False, b"", {"errors": errs[:6]}

        # 3. Measure Flash & RAM
        sz = subprocess.run(["avr-size", "--format=berkeley", str(elf_p)], capture_output=True, text=True, timeout=4)
        flash_b = ram_b = 0
        for ln in sz.stdout.splitlines()[1:]:
            parts = ln.split()
            if len(parts) >= 3 and parts[0].isdigit():
                flash_b = int(parts[0]) + int(parts[1])
                ram_b = int(parts[1]) + int(parts[2])
        if flash_b > 61440:
            return False, b"", {"errors": [f"ROM exceeds 61,440 B limit ({flash_b} B)"]}

        # 4. objcopy -> .hex -> packrom -> .uze
        subprocess.run(["avr-objcopy", "-O", "ihex", "-R", ".eeprom", str(elf_p), str(hex_p)], check=True, timeout=5)
        r4 = subprocess.run(
            [str(sdk_dir / "packrom_bin"), str(hex_p), str(uze_p), str(prop_p)],
            capture_output=True, text=True, timeout=5,
        )
        if r4.returncode != 0 or not uze_p.is_file():
            return False, b"", {"errors": ["packrom failed: " + (r4.stderr or r4.stdout)[:60]]}
        m_crc = re.search(r"CRC32:\s*(0x[0-9a-fA-F]+)", r4.stdout)
        crc = m_crc.group(1) if m_crc else ""
        return True, uze_p.read_bytes(), {"flash": flash_b, "ram": ram_b, "crc": crc, "size": uze_p.stat().st_size}


class UzeIde80Session(_usvc2.Tui80Base):
    """80-Column Uzebox ATmega644 C Game Studio inside UNOS."""

    ED_ROWS = 16

    def __init__(self, send_raw_fn, get_user_fn, on_quit_fn, netfs=None, script_dir: pathlib.Path | None = None):
        super().__init__(send_raw_fn, get_user_fn, on_quit_fn, bg=0x40, fg=0xFF)
        self._netfs = netfs
        self._script_dir = script_dir or pathlib.Path(__file__).resolve().parent
        self.mode = "edit"  # "edit" | "templates" | "open"
        self.fname = _UZE_TEMPLATES[0][0]
        self.lines: list[str] = _UZE_TEMPLATES[0][2].splitlines()
        self.cy = 0
        self.cx = 0
        self.top = 0
        self.tpl_sel = 0
        self.open_files: list[pathlib.Path] = []
        self.open_sel = 0
        self.console: list[str] = [
            "Welcome to Uzebox Game Studio! Real avr-gcc ATmega644 + Mode 1 SDK.",
            "Press [F1] for playable game templates (Dodge, Snake, Synth, Hello).",
            "Press [F5] anytime to compile to a real .UZE ROM!",
        ]
        self.building = False

    def _find_sdk(self) -> pathlib.Path:
        for cand in (self._script_dir / "uzebox-sdk", pathlib.Path("/opt/uzenet/unos-radio/uzebox-sdk")):
            if (cand / "libuze_m1.a").is_file():
                return cand
        return self._script_dir / "uzebox-sdk"

    def start(self):
        self.render(full=True)

    def _clamp_cursor(self):
        if not self.lines:
            self.lines = [""]
        self.cy = max(0, min(len(self.lines) - 1, self.cy))
        self.cx = max(0, min(len(self.lines[self.cy]), self.cx))
        if self.cy < self.top:
            self.top = self.cy
        elif self.cy >= self.top + self.ED_ROWS:
            self.top = self.cy - self.ED_ROWS + 1

    def _save_source(self) -> str:
        u = self._user()
        if not u or self._netfs is None:
            return "Guest mode: sign in to save .C to H:/UZEBOX/ (F5 build still works!)"
        d = self._netfs.user_root(u) / "UZEBOX"
        d.mkdir(parents=True, exist_ok=True)
        fn = re.sub(r"[^A-Za-z0-9_.\-]", "", self.fname.upper())[:12] or "GAME.C"
        if not fn.endswith(".C"):
            fn = fn[:10] + ".C"
        (d / fn).write_text("\n".join(self.lines) + "\n", encoding="utf-8")
        return f"Saved H:/UZEBOX/{fn} ({len(self.lines)} lines)"

    def _trigger_build(self):
        if self.building:
            return
        self.building = True
        self.console = [f"Compiling {self.fname} with avr-gcc -mmcu=atmega644 (Mode 1 SDK)...", "Linking libuze_m1.a + packrom..."]
        self.render(full=False)
        code = "\n".join(self.lines) + "\n"
        stem = pathlib.Path(self.fname).stem.upper()[:8] or "MYGAME"
        user = self._user()

        def _worker():
            try:
                t0 = time.monotonic()
                extra_inc = (self._netfs.user_root(user) / "UZEBOX") if (user and self._netfs is not None) else None
                ok, uze_bytes, info = compile_uzebox_c(code, stem, user or "UNOS Guest", self._find_sdk(), extra_inc_dir=extra_inc)
                ms = int((time.monotonic() - t0) * 1000)
                if not ok:
                    self.console = ["BUILD FAILED:"] + [e[:78] for e in info.get("errors", ["Unknown error"])[:3]]
                else:
                    out_lines = [
                        f"BUILD OK in {ms}ms! Flash: {info['flash']}B/61440B  RAM: {info['ram']}B  CRC:{info['crc']}"
                    ]
                    # Save to H:/UZEBOX/ (registered) or S:/UZEBOX/ (guest)
                    if user and self._netfs is not None:
                        udir = self._netfs.user_root(user) / "UZEBOX"
                        udir.mkdir(parents=True, exist_ok=True)
                        (udir / f"{stem}.UZE").write_bytes(uze_bytes)
                        (udir / f"{stem}.C").write_text(code, encoding="utf-8")
                        out_lines.append(f"Saved: H:/UZEBOX/{stem}.UZE ({info['size']}B) — download via H:/ Files!")
                    elif self._netfs is not None:
                        sdir = self._netfs.shared_dir / "UZEBOX"
                        sdir.mkdir(parents=True, exist_ok=True)
                        (sdir / f"{stem}.UZE").write_bytes(uze_bytes)
                        out_lines.append(f"Saved: S:/UZEBOX/{stem}.UZE ({info['size']}B)")
                    # Publish direct web download copy if web root is writable
                    pub = pathlib.Path("/opt/uzenet/uzenet-site/downloads/unos-ide")
                    try:
                        pub.mkdir(parents=True, exist_ok=True)
                        slug = re.sub(r"[^a-z0-9_\-]", "", f"{(user or 'guest').lower()}_{stem.lower()}")[:28] + ".uze"
                        (pub / slug).write_bytes(uze_bytes)
                        out_lines.append(f"Web DL: https://uzenet.us/downloads/unos-ide/{slug}")
                    except Exception:
                        pass
                    self.console = out_lines[:3]
            except Exception as exc:
                self.console = ["BUILD ERROR:", str(exc)[:76]]
            finally:
                self.building = False
                self.render(full=False)

        threading.Thread(target=_worker, daemon=True).start()

    def render(self, full: bool = False):
        rows = [""] * 23
        if self.mode == "templates":
            rows[0] = " UZEBOX GAME STUDIO -- PICK A STARTER TEMPLATE (Mode 1, avr-gcc 644)          "
            rows[1] = "=" * 80
            rows[3] = "  Choose a ready-to-compile ATmega644 Uzebox C game template:"
            for i, (fn, desc, _src) in enumerate(_UZE_TEMPLATES):
                mark = ">>" if i == self.tpl_sel else "  "
                rows[5 + i * 2] = f"  {mark} [{i + 1}] {fn:<10} -- {desc[:58]}"
            rows[16] = "  All templates compile to real hardware-bootable .UZE ROMs in < 0.5 sec!"
            rows[21] = "-" * 80
            rows[22] = " [Up/Dn] Select   [Enter] Load Template   [Esc] Back to Editor"
            self._emit_screen(rows, full=full)
            return

        if self.mode == "open":
            rows[0] = " OPEN UZEBOX C FILE FROM H:/UZEBOX/                                           "
            rows[1] = "=" * 80
            if not self.open_files:
                rows[4] = "  No .C files saved in H:/UZEBOX/ yet (press F2 in editor to save!)."
            else:
                for i, fp in enumerate(self.open_files[:14]):
                    mark = ">>" if i == self.open_sel else "  "
                    rows[4 + i] = f"  {mark} {fp.name:<16} ({fp.stat().st_size} B)"
            rows[21] = "-" * 80
            rows[22] = " [Up/Dn] Select   [Enter] Open   [Esc] Cancel"
            self._emit_screen(rows, full=full)
            return

        self._clamp_cursor()
        rows[0] = f" UZEBOX STUDIO (644) | {self.fname:<10} | Ln {self.cy + 1:3d} Col {self.cx + 1:2d} | [F5]Build .UZE [F6]Quit "
        for i in range(self.ED_ROWS):
            li = self.top + i
            if li < len(self.lines):
                rows[1 + i] = f"{li + 1:3d}|" + self.lines[li][:75]
            else:
                rows[1 + i] = "  ~|"
        rows[17] = "-" * 80
        for i in range(4):
            rows[18 + i] = " " + (self.console[i][:78] if i < len(self.console) else "")
        rows[22] = " [F1]Templates  [F2]Save .C  [F3]Open  [F5]Build .UZE  [F6]Quit"
        cur = (1 + (self.cy - self.top), min(79, 4 + self.cx))
        self._emit_screen(rows, full=full, cur=cur)

    def on_key(self, k: int):
        if self.mode == "templates":
            if k == 27:
                self.mode = "edit"
                self.render(full=True)
            elif k in _usvc2._KEY_UP and self.tpl_sel > 0:
                self.tpl_sel -= 1
                self.render(full=False)
            elif k in _usvc2._KEY_DOWN and self.tpl_sel + 1 < len(_UZE_TEMPLATES):
                self.tpl_sel += 1
                self.render(full=False)
            elif k in (10, 13) or (ord("1") <= k <= ord("4")):
                idx = (k - ord("1")) if (ord("1") <= k <= ord("4")) else self.tpl_sel
                fn, desc, src = _UZE_TEMPLATES[idx % len(_UZE_TEMPLATES)]
                self.fname = fn
                self.lines = src.splitlines()
                self.cy = self.cx = self.top = 0
                self.mode = "edit"
                self.console = [f"Loaded template {fn}: {desc}", "Edit freely and press [F5] to compile a real .UZE ROM!"]
                self.render(full=True)
            return

        if self.mode == "open":
            if k == 27:
                self.mode = "edit"
                self.render(full=True)
            elif k in _usvc2._KEY_UP and self.open_sel > 0:
                self.open_sel -= 1
                self.render(full=False)
            elif k in _usvc2._KEY_DOWN and self.open_sel + 1 < len(self.open_files):
                self.open_sel += 1
                self.render(full=False)
            elif k in (10, 13) and self.open_files:
                fp = self.open_files[self.open_sel]
                self.fname = fp.name.upper()
                self.lines = fp.read_text(encoding="utf-8", errors="ignore").splitlines() or [""]
                self.cy = self.cx = self.top = 0
                self.mode = "edit"
                self.console = [f"Opened H:/UZEBOX/{fp.name} ({len(self.lines)} lines)"]
                self.render(full=True)
            return

        # Editor hotkeys (UOS_KEY_F1=0x0E..F6=0x13)
        if k == 0x13:  # F6 -> Quit
            self._quit()
            return
        if k == 0x0E:  # F1 -> Templates
            self.mode = "templates"
            self.render(full=True)
            return
        if k == 0x0F:  # F2 -> Save .C
            self.console = [self._save_source()]
            self.render(full=False)
            return
        if k == 0x10:  # F3 -> Open .C
            u = self._user()
            self.open_files = []
            if u and self._netfs is not None:
                d = self._netfs.user_root(u) / "UZEBOX"
                if d.is_dir():
                    self.open_files = sorted(f for f in d.iterdir() if f.is_file() and f.suffix.lower() == ".c")
            self.open_sel = 0
            self.mode = "open"
            self.render(full=True)
            return
        if k == 0x12:  # F5 -> Build .UZE!
            self._trigger_build()
            return

        # Navigation & Editing
        self._clamp_cursor()
        ln = self.lines[self.cy]
        if k in _usvc2._KEY_UP:
            self.cy = max(0, self.cy - 1)
        elif k in _usvc2._KEY_DOWN:
            self.cy = min(len(self.lines) - 1, self.cy + 1)
        elif k in _usvc2._KEY_LEFT:
            if self.cx > 0:
                self.cx -= 1
            elif self.cy > 0:
                self.cy -= 1
                self.cx = len(self.lines[self.cy])
        elif k in _usvc2._KEY_RIGHT:
            if self.cx < len(ln):
                self.cx += 1
            elif self.cy + 1 < len(self.lines):
                self.cy += 1
                self.cx = 0
        elif k == 0x07:  # Home
            self.cx = 0
        elif k == 0x0A:  # End (UOS_KEY_END)
            self.cx = len(ln)
        elif k == 0x06:  # Del
            if self.cx < len(ln):
                self.lines[self.cy] = ln[:self.cx] + ln[self.cx + 1:]
            elif self.cy + 1 < len(self.lines):
                self.lines[self.cy] = ln + self.lines.pop(self.cy + 1)
        elif k in (8, 127):  # Backspace
            if self.cx > 0:
                self.lines[self.cy] = ln[:self.cx - 1] + ln[self.cx:]
                self.cx -= 1
            elif self.cy > 0:
                prev_l = self.lines[self.cy - 1]
                self.cx = len(prev_l)
                self.lines[self.cy - 1] = prev_l + self.lines.pop(self.cy)
                self.cy -= 1
        elif k == 13:  # Enter (auto-indent)
            indent = len(ln) - len(ln.lstrip(" "))
            self.lines[self.cy] = ln[:self.cx]
            self.lines.insert(self.cy + 1, (" " * indent) + ln[self.cx:])
            self.cy += 1
            self.cx = indent
        elif k == 9:  # Tab -> 4 spaces
            self.lines[self.cy] = ln[:self.cx] + "    " + ln[self.cx:]
            self.cx += 4
        elif 32 <= k <= 126 and len(ln) < 74:
            self.lines[self.cy] = ln[:self.cx] + chr(k) + ln[self.cx:]
            self.cx += 1
        self.render(full=False)

    def on_click(self, r: int, c: int):
        if self.mode == "templates":
            if r in (5, 7, 9, 11):
                self.tpl_sel = (r - 5) // 2
                self.on_key(13)
            return
        if self.mode == "edit":
            if r == 22:
                if c < 16:
                    self.on_key(0x0E)
                elif c < 29:
                    self.on_key(0x0F)
                elif c < 40:
                    self.on_key(0x10)
                elif c < 56:
                    self.on_key(0x12)
                elif c >= 57:
                    self.on_key(0x13)
            elif 1 <= r <= self.ED_ROWS:
                li = self.top + (r - 1)
                if li < len(self.lines):
                    self.cy = li
                    self.cx = max(0, min(len(self.lines[li]), c - 4))
                    self.render(full=False)
