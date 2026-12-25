#!/usr/bin/env python3
"""UNOS Build 14 Services: UzeWave Sound Recorder & Waveform Editor
  1. SoundStudioSession (Stream 4 "sound"):
     - Native 15,734 Hz mono PCM sample buffer (up to 16s = 251,744 samples)
     - Built-in retro Synth & Drum/SFX generator (Square/Saw/Tri/Noise + Kick/Snare/Hat/Laser/Coin/Jump)
     - Live 6-digit Web Microphone / Audio File Bridge (/mic/ws -> https://uzenet.us/mic/)
     - Interactive 80-column peak waveform display with A..B selection, playhead & 1-level Undo
     - Real DSP editor: Trim, Cut, Reverse, Fade In/Out, Normalize, Echo, Bitcrush, Pitch Up/Down
     - Live Uzebox Stream 1 ADPCM playback via RadioProgramSource.start_live_pcm_mode / push_live_pcm
     - Save/Load standard 15,734 Hz 8-bit mono .WAV in H:/SOUNDS/
     - Export Uzebox PROGMEM C header (.H) straight to H:/UZEBOX/ for Uzebox Game Studio!
  2. MIC_HUB + handle_mic_ws_client (/mic/ws on WsRadioServer :8446):
     - Lets any PC/phone browser record real microphone audio or drop a WAV/MP3/OGG file
       straight into the active UNOS SOUND.UAP session using a 6-digit code!
"""
from __future__ import annotations

import json
import math
import pathlib
import random
import secrets
import select
import socket
import struct
import threading
import time
import wave

SAMPLE_RATE = 15734
MAX_SAMPLES = SAMPLE_RATE * 16  # 16 seconds max (~251 KB)


# =========================================================================
# Retro Synth / SFX Generators (Returns list[float] in -1.0 .. +1.0)
# =========================================================================
def _gen_tone(freq: float, dur_s: float, wf: int = 0) -> list[float]:
    """wf: 0=Square, 1=Saw, 2=Triangle, 3=Noise."""
    n = max(1, int(SAMPLE_RATE * dur_s))
    out = [0.0] * n
    ph = 0.0
    inc = freq / SAMPLE_RATE
    rng = random.Random(int(freq * 100) ^ n)
    att = max(1, int(SAMPLE_RATE * 0.008))
    rel = max(1, int(SAMPLE_RATE * 0.06))
    for i in range(n):
        env = 1.0
        if i < att:
            env = i / att
        elif i > n - rel:
            env = max(0.0, (n - i) / rel)
        if wf == 0:
            v = 0.8 if ph < 0.5 else -0.8
        elif wf == 1:
            v = (2.0 * ph - 1.0) * 0.8
        elif wf == 2:
            v = (4.0 * ph - 1.0 if ph < 0.5 else 3.0 - 4.0 * ph) * 0.85
        else:
            v = rng.uniform(-0.8, 0.8)
        out[i] = v * env
        ph = (ph + inc) % 1.0
    return out


def _gen_sfx(kind: str) -> list[float]:
    rng = random.Random(1337)
    if kind == "kick":
        n = int(SAMPLE_RATE * 0.22)
        out = []
        ph = 0.0
        for i in range(n):
            t = i / SAMPLE_RATE
            f = 150.0 * math.exp(-t * 22.0) + 42.0
            ph += 2.0 * math.pi * f / SAMPLE_RATE
            out.append(math.sin(ph) * math.exp(-t * 14.0) * 0.95)
        return out
    if kind == "snare":
        n = int(SAMPLE_RATE * 0.18)
        out = []
        ph = 0.0
        for i in range(n):
            t = i / SAMPLE_RATE
            ph += 2.0 * math.pi * 190.0 / SAMPLE_RATE
            body = math.sin(ph) * math.exp(-t * 25.0) * 0.55
            nz = rng.uniform(-1.0, 1.0) * math.exp(-t * 18.0) * 0.65
            out.append(max(-1.0, min(1.0, body + nz)))
        return out
    if kind == "hat":
        n = int(SAMPLE_RATE * 0.09)
        return [rng.uniform(-0.75, 0.75) * math.exp(-(i / SAMPLE_RATE) * 45.0) for i in range(n)]
    if kind == "laser":
        n = int(SAMPLE_RATE * 0.24)
        out = []
        ph = 0.0
        for i in range(n):
            t = i / SAMPLE_RATE
            f = 1400.0 * math.exp(-t * 10.0) + 180.0
            ph = (ph + f / SAMPLE_RATE) % 1.0
            out.append((0.75 if ph < 0.35 else -0.75) * math.exp(-t * 6.0))
        return out
    if kind == "coin":
        return _gen_tone(987.77, 0.09, 0) + _gen_tone(1318.51, 0.28, 0)
    if kind == "jump":
        n = int(SAMPLE_RATE * 0.22)
        out = []
        ph = 0.0
        for i in range(n):
            t = i / SAMPLE_RATE
            f = 240.0 + t * 2400.0
            ph = (ph + f / SAMPLE_RATE) % 1.0
            out.append((0.75 if ph < 0.5 else -0.75) * (1.0 - t / 0.22))
        return out
    return _gen_tone(440.0, 0.25, 0)


def _u8_to_floats(data: bytes) -> list[float]:
    return [(b - 128) / 128.0 for b in data]


def _floats_to_u8(samples: list[float]) -> bytes:
    return bytes(max(0, min(255, int(round(s * 127.0 + 128.0)))) for s in samples)


def _resample_linear(samples: list[float], ratio: float) -> list[float]:
    if not samples or ratio <= 0.0:
        return list(samples)
    out_n = max(1, min(MAX_SAMPLES, int(len(samples) / ratio)))
    n = len(samples)
    out = [0.0] * out_n
    for i in range(out_n):
        pos = i * ratio
        idx = int(pos)
        if idx >= n - 1:
            out[i] = samples[-1]
        else:
            frac = pos - idx
            out[i] = samples[idx] * (1.0 - frac) + samples[idx + 1] * frac
    return out


# =========================================================================
# Global 6-Digit Web Mic Bridge Hub (/mic/ws <-> SoundStudioSession)
# =========================================================================
class MicHub:
    def __init__(self):
        self.lock = threading.Lock()
        self.sessions: dict[str, "SoundStudioSession"] = {}

    def register(self, sess: "SoundStudioSession") -> str:
        with self.lock:
            for k, v in list(self.sessions.items()):
                if v is sess:
                    return k
            for _ in range(32):
                code = f"{secrets.randbelow(900000) + 100000:06d}"
                if code not in self.sessions:
                    self.sessions[code] = sess
                    return code
            code = f"{secrets.randbelow(900000) + 100000:06d}"
            self.sessions[code] = sess
            return code

    def get(self, code: str) -> "SoundStudioSession | None":
        digits = "".join(ch for ch in str(code) if ch.isdigit())
        if len(digits) != 6:
            return None
        with self.lock:
            s = self.sessions.get(digits)
            return s if (s and not s.closed) else None

    def unregister(self, sess: "SoundStudioSession"):
        with self.lock:
            for k in [k for k, v in self.sessions.items() if v is sess]:
                self.sessions.pop(k, None)


MIC_HUB = MicHub()


# =========================================================================
# Stream 4 Sound Recorder & Waveform Editor Session ("sound")
# =========================================================================
class SoundStudioSession:
    """Backend for SOUND.UAP (UzeWave Sound Recorder & Editor)."""

    def __init__(self, emit_fn, user_fn, netfs=None, radio_src=None):
        self.emit = emit_fn
        self.user_fn = user_fn
        self.netfs = netfs
        self.radio_src = radio_src
        self.closed = False
        self.lock = threading.Lock()
        self.rx_buf = bytearray()

        # Default starter chime so editor immediately shows a live waveform!
        self.samples: list[float] = _gen_sfx("coin") + [0.0] * 1200 + _gen_sfx("laser")
        self.undo_buf: list[float] | None = None
        self.sel_a = 0     # 0..79
        self.sel_b = 79    # 0..79
        self.wf = 0        # 0=Sqr, 1=Saw, 2=Tri, 3=Noise
        self.clip_name = "DEMO.WAV"
        self.status = "Ready (Synth/Mic/DSP)"
        self.mic_code = MIC_HUB.register(self)

        # Playback state
        self.playing = False
        self.play_pos = 0
        self.play_stop = threading.Event()
        self._play_thread: threading.Thread | None = None
        self._clip_cache: list[str] = []

    def _send_pkt(self, payload: bytes):
        if self.closed:
            return
        hdr = bytes([0xAA, len(payload) & 0xFF, (len(payload) >> 8) & 0xFF])
        raw = hdr + payload
        for off in range(0, len(raw), 44):
            self.emit(raw[off:off + 44])

    def _sounds_dir(self) -> pathlib.Path | None:
        u = self.user_fn() if self.user_fn else None
        if not u or self.netfs is None:
            return None
        try:
            d = self.netfs.user_root(u) / "SOUNDS"
            d.mkdir(parents=True, exist_ok=True)
            return d
        except Exception:
            return None

    def _uzebox_dir(self) -> pathlib.Path | None:
        u = self.user_fn() if self.user_fn else None
        if not u or self.netfs is None:
            return None
        try:
            d = self.netfs.user_root(u) / "UZEBOX"
            d.mkdir(parents=True, exist_ok=True)
            return d
        except Exception:
            return None

    def _list_wavs(self) -> list[str]:
        d = self._sounds_dir()
        if not d:
            return []
        try:
            return sorted([p.name[:16] for p in d.glob("*.WAV")] + [p.name[:16] for p in d.glob("*.wav")])[:6]
        except Exception:
            return []

    def _save_undo(self):
        self.undo_buf = list(self.samples)

    def _sel_range(self) -> tuple[int, int]:
        n = len(self.samples)
        if n == 0:
            return 0, 0
        a, b = min(self.sel_a, self.sel_b), max(self.sel_a, self.sel_b)
        i0 = (a * n) // 80
        i1 = min(n, ((b + 1) * n) // 80)
        if i1 <= i0:
            return 0, n
        return i0, i1

    def _compute_wave80(self) -> bytes:
        """Pack 80 columns of (lo4 << 4 | hi4) peak envelope (0..15 each) = 80 bytes."""
        with self.lock:
            s = self.samples
            n = len(s)
        out = bytearray(80)
        if n == 0:
            return bytes([0x88] * 80)
        for col in range(80):
            i0 = (col * n) // 80
            i1 = max(i0 + 1, ((col + 1) * n) // 80)
            mn = 1.0
            mx = -1.0
            step = max(1, (i1 - i0) // 64)
            for idx in range(i0, min(n, i1), step):
                v = s[idx]
                if v < mn:
                    mn = v
                if v > mx:
                    mx = v
            if mn > mx:
                mn = mx = 0.0
            lo = max(0, min(15, int(round((mn + 1.0) * 7.5))))
            hi = max(0, min(15, int(round((mx + 1.0) * 7.5))))
            out[col] = (lo << 4) | hi
        return bytes(out)

    def _emit_state(self, include_wave: bool = True):
        with self.lock:
            n = len(self.samples)
            dur_ds = min(255, int(round((n / SAMPLE_RATE) * 10.0)))  # tenths of a second
            ph_col = int((self.play_pos * 79) // max(1, n)) if self.playing else 255
            sa, sb = self.sel_a, self.sel_b
            wf = self.wf
            fl = (1 if self.playing else 0) | ((wf & 3) << 1)
            st = self.status[:26].encode("ascii", "ignore")
            code_b = self.mic_code[:6].encode("ascii", "ignore").ljust(6, b"0")
        # Packet 0x01: [0x01, fl, dur_ds, sa, sb, ph_col, code(6B), status...]
        self._send_pkt(bytes([0x01, fl, dur_ds, sa & 0x7F, sb & 0x7F, ph_col & 0xFF]) + code_b + st)
        if include_wave:
            w80 = self._compute_wave80()
            # Packet 0x02: [0x02, 80 bytes]
            self._send_pkt(bytes([0x02]) + w80)

    def _emit_files(self):
        wavs = self._list_wavs()
        self._clip_cache = wavs
        txt = "|".join(wavs).encode("ascii", "ignore")[:54]
        self._send_pkt(bytes([0x03]) + txt)

    def receive_mic_pcm(self, u8_pcm: bytes, mode: str = "replace") -> tuple[bool, str]:
        """Called by /mic/ws browser bridge when user records mic or uploads audio."""
        if not u8_pcm:
            return False, "Empty audio"
        flts = _u8_to_floats(u8_pcm[:MAX_SAMPLES])
        self._stop_playback()
        with self.lock:
            self._save_undo()
            if mode == "append" and self.samples:
                self.samples = (self.samples + flts)[:MAX_SAMPLES]
            else:
                self.samples = flts
            self.sel_a, self.sel_b = 0, 79
            dur = len(self.samples) / SAMPLE_RATE
            self.status = f"Mic Rec {dur:.1f}s ({len(self.samples)//1000}K)"
        self._emit_state(include_wave=True)
        return True, f"Loaded {dur:.1f}s into UNOS UzeWave!"

    def _stop_playback(self):
        self.play_stop.set()
        self.playing = False
        if self.radio_src is not None:
            try:
                self.radio_src.stop_live_pcm_mode()
            except Exception:
                pass

    def _start_playback(self):
        self._stop_playback()
        with self.lock:
            if not self.samples:
                self.status = "Empty clip!"
                return
            i0, i1 = self._sel_range()
            if self.sel_a == 0 and self.sel_b == 79:
                i0, i1 = 0, len(self.samples)
            clip = list(self.samples[i0:i1])
            base_off = i0
        if not clip:
            return
        self.play_stop = threading.Event()
        self.playing = True
        self.play_pos = base_off
        self.status = "Playing..."

        def _worker():
            try:
                rs = self.radio_src
                if rs is None:
                    return
                rs.start_live_pcm_mode(f"Wav: {self.clip_name[:14]}")
                rate_hz = 7867 if getattr(rs, "rate_div", 2) == 2 else 15734
                step = 2 if rate_hz == 7867 else 1
                pcm_play = _floats_to_u8(clip[::step])
                pos = 0
                total = len(pcm_play)
                while pos < total and not self.play_stop.is_set() and not self.closed:
                    with rs.pcm_lock:
                        qlen = len(rs.live_pcm_q)
                    if qlen < 3600:
                        chunk = pcm_play[pos:pos + 1024]
                        rs.push_live_pcm(chunk)
                        pos += len(chunk)
                        self.play_pos = base_off + pos * step
                    else:
                        time.sleep(0.03)
                # Let tail drain
                t_end = time.monotonic() + 0.35
                while time.monotonic() < t_end and not self.play_stop.is_set():
                    time.sleep(0.04)
            finally:
                self.playing = False
                if self.radio_src is not None:
                    try:
                        self.radio_src.stop_live_pcm_mode()
                    except Exception:
                        pass

        self._play_thread = threading.Thread(target=_worker, daemon=True)
        self._play_thread.start()

    def _apply_fx(self, fx: str):
        self._stop_playback()
        with self.lock:
            n = len(self.samples)
            if n == 0:
                self.status = "Empty clip"
                return
            self._save_undo()
            i0, i1 = self._sel_range()
            seg = self.samples[i0:i1]
            if fx == "TRIM":
                self.samples = seg
                self.sel_a, self.sel_b = 0, 79
                self.status = "Trimmed to A..B"
            elif fx == "CUT":
                self.samples = self.samples[:i0] + self.samples[i1:]
                self.sel_a, self.sel_b = 0, 79
                self.status = "Cut A..B"
            elif fx == "REV":
                self.samples[i0:i1] = list(reversed(seg))
                self.status = "Reversed"
            elif fx == "FADE":
                m = len(seg)
                fl = max(1, min(m // 3, int(SAMPLE_RATE * 0.15)))
                for i in range(fl):
                    g = i / fl
                    seg[i] *= g
                    seg[m - 1 - i] *= g
                self.samples[i0:i1] = seg
                self.status = "Fade In/Out"
            elif fx == "NORM":
                pk = max((abs(v) for v in seg), default=0.0)
                if pk > 1e-4:
                    g = 0.95 / pk
                    self.samples[i0:i1] = [max(-1.0, min(1.0, v * g)) for v in seg]
                self.status = "Normalized 95%"
            elif fx == "ECHO":
                dly = int(SAMPLE_RATE * 0.16)
                out = list(seg)
                for i in range(dly, len(out)):
                    out[i] = max(-1.0, min(1.0, out[i] + out[i - dly] * 0.48))
                self.samples[i0:i1] = out
                self.status = "Echo 160ms"
            elif fx == "CRUSH":
                # 4-bit retro crunch + 2x sample-and-hold
                out = []
                hold = 0.0
                for i, v in enumerate(seg):
                    if (i & 1) == 0:
                        hold = round(v * 7.0) / 7.0
                    out.append(hold)
                self.samples[i0:i1] = out
                self.status = "4-bit Crushed"
            elif fx == "UP":
                res = _resample_linear(seg, 1.12246)  # +2 semitones
                self.samples = (self.samples[:i0] + res + self.samples[i1:])[:MAX_SAMPLES]
                self.status = "Pitch +2st"
            elif fx == "DN":
                res = _resample_linear(seg, 0.89090)  # -2 semitones
                self.samples = (self.samples[:i0] + res + self.samples[i1:])[:MAX_SAMPLES]
                self.status = "Pitch -2st"
            elif fx == "CLEAR":
                self.samples = []
                self.sel_a, self.sel_b = 0, 79
                self.status = "Cleared buffer"

    def _save_wav(self, name: str | None = None):
        d = self._sounds_dir()
        if not d:
            self.status = "Sign in to save H:/"
            return
        with self.lock:
            u8 = _floats_to_u8(self.samples)
        if not u8:
            self.status = "Nothing to save"
            return
        if not name:
            idx = 1
            while (d / f"CLIP{idx:02d}.WAV").exists() and idx < 99:
                idx += 1
            name = f"CLIP{idx:02d}.WAV"
        clean = "".join(c for c in name.upper() if c.isalnum() or c in "._-")[:12]
        if not clean.endswith(".WAV"):
            clean = clean[:8] + ".WAV"
        p = d / clean
        try:
            with wave.open(str(p), "wb") as wf:
                wf.setnchannels(1)
                wf.setsampwidth(1)
                wf.setframerate(SAMPLE_RATE)
                wf.writeframes(u8)
            self.clip_name = clean
            self.status = f"Saved H:/SOUNDS/{clean}"
        except Exception:
            self.status = "Save failed"

    def _load_wav(self, name: str):
        d = self._sounds_dir()
        if not d:
            self.status = "Sign in for H:/SOUNDS"
            return
        p = (d / name).resolve()
        if not str(p).startswith(str(d.resolve())) or not p.is_file():
            self.status = "WAV not found"
            return
        try:
            with wave.open(str(p), "rb") as wf:
                ch = wf.getnchannels()
                sw = wf.getsampwidth()
                sr = wf.getframerate()
                raw = wf.readframes(min(wf.getnframes(), sr * 16))
            if sw == 1:
                mono = [(raw[i] - 128) / 128.0 for i in range(0, len(raw), ch)]
            elif sw == 2:
                vals = struct.unpack(f"<{len(raw)//2}h", raw)
                mono = [vals[i] / 32768.0 for i in range(0, len(vals), ch)]
            else:
                self.status = "Unsupported WAV"
                return
            if sr != SAMPLE_RATE:
                mono = _resample_linear(mono, sr / SAMPLE_RATE)
            self._stop_playback()
            with self.lock:
                self._save_undo()
                self.samples = mono[:MAX_SAMPLES]
                self.sel_a, self.sel_b = 0, 79
                self.clip_name = p.name[:12]
                self.status = f"Loaded {self.clip_name}"
        except Exception:
            self.status = "Bad WAV file"

    def _export_c_header(self):
        d = self._uzebox_dir()
        if not d:
            self.status = "Sign in for H:/UZEBOX"
            return
        with self.lock:
            # Cap C header export to 8,192 samples (~0.52s @ 15.7kHz or ~1.04s @ 7.8kHz) for ATmega644 flash!
            i0, i1 = self._sel_range()
            seg = self.samples[i0:i1] if self.samples else []
        if not seg:
            self.status = "Nothing to export"
            return
        # Downsample 2x to 7,867 Hz signed 8-bit for compact Uzebox SFX PROGMEM arrays!
        s8 = [max(-128, min(127, int(round(v * 127.0)))) for v in seg[::2][:8192]]
        base = pathlib.Path(self.clip_name).stem.upper()
        sym = "".join(c if c.isalnum() else "_" for c in base)[:10] or "SFX1"
        if sym[0].isdigit():
            sym = "S_" + sym
        fname = f"{sym[:8]}.H"
        lines = [
            f"/* Exported by UNOS UzeWave Sound Studio ({len(s8)} B @ 7867 Hz 8-bit signed PCM) */",
            "#include <avr/pgmspace.h>",
            f"#define {sym}_LEN {len(s8)}u",
            f"const signed char {sym.lower()}_pcm[{len(s8)}] PROGMEM = {{",
        ]
        for off in range(0, len(s8), 16):
            lines.append("    " + ", ".join(str(x) for x in s8[off:off + 16]) + ",")
        lines.append("};")
        try:
            (d / fname).write_text("\n".join(lines) + "\n", "utf-8")
            self.status = f"Exp H:/UZEBOX/{fname}"
        except Exception:
            self.status = "Export failed"

    def on_open(self):
        self._emit_files()
        self._emit_state(include_wave=True)

    def on_data(self, data: bytes):
        self.rx_buf.extend(data)
        while b"\n" in self.rx_buf:
            idx = self.rx_buf.index(b"\n")
            line = bytes(self.rx_buf[:idx]).decode("ascii", "ignore").strip()
            del self.rx_buf[:idx + 1]
            if line:
                self._handle_cmd(line)

    def _handle_cmd(self, line: str):
        parts = line.split()
        cmd = parts[0].upper()
        if cmd == "POLL":
            self._emit_state(include_wave=False)
        elif cmd == "SYNC":
            self._emit_files()
            self._emit_state(include_wave=True)
        elif cmd == "PLAY":
            self._start_playback()
            self._emit_state(include_wave=False)
        elif cmd == "STOP":
            self._stop_playback()
            self.status = "Stopped"
            self._emit_state(include_wave=False)
        elif cmd == "SEL" and len(parts) >= 3:
            try:
                a = max(0, min(79, int(parts[1])))
                b = max(0, min(79, int(parts[2])))
                self.sel_a, self.sel_b = a, b
                self.status = f"Sel {a}..{b}"
            except ValueError:
                pass
            self._emit_state(include_wave=False)
        elif cmd == "WF":
            self.wf = (self.wf + 1) & 3
            names = ("Square", "Saw", "Tri", "Noise")
            self.status = f"Wave: {names[self.wf]}"
            self._emit_state(include_wave=False)
        elif cmd == "NOTE" and len(parts) >= 2:
            # NOTE midi_note [clear]
            try:
                midi = max(36, min(96, int(parts[1])))
            except ValueError:
                midi = 60
            freq = 440.0 * (2.0 ** ((midi - 69) / 12.0))
            tone = _gen_tone(freq, 0.22, self.wf)
            with self.lock:
                self._save_undo()
                self.samples = (self.samples + tone)[:MAX_SAMPLES]
                self.sel_a, self.sel_b = 0, 79
                self.status = f"Rec {int(freq)}Hz ({len(self.samples)/SAMPLE_RATE:.1f}s)"
            self._emit_state(include_wave=True)
        elif cmd == "SFX" and len(parts) >= 2:
            kind = parts[1].lower()
            s = _gen_sfx(kind)
            with self.lock:
                self._save_undo()
                self.samples = (self.samples + s)[:MAX_SAMPLES]
                self.sel_a, self.sel_b = 0, 79
                self.status = f"+SFX:{kind} ({len(self.samples)/SAMPLE_RATE:.1f}s)"
            self._emit_state(include_wave=True)
        elif cmd == "FX" and len(parts) >= 2:
            self._apply_fx(parts[1].upper())
            self._emit_state(include_wave=True)
        elif cmd == "UNDO":
            with self.lock:
                if self.undo_buf is not None:
                    self.samples, self.undo_buf = self.undo_buf, list(self.samples)
                    self.status = "Undo OK"
                else:
                    self.status = "Nothing to undo"
            self._emit_state(include_wave=True)
        elif cmd == "SAVE":
            nm = parts[1] if len(parts) > 1 else None
            self._save_wav(nm)
            self._emit_files()
            self._emit_state(include_wave=False)
        elif cmd == "LOAD" and len(parts) >= 2:
            self._load_wav(parts[1])
            self._emit_state(include_wave=True)
        elif cmd == "EXPC":
            self._export_c_header()
            self._emit_state(include_wave=False)

    def close(self):
        self.closed = True
        self._stop_playback()
        MIC_HUB.unregister(self)


# =========================================================================
# Web Browser Microphone / Audio File Bridge WebSocket (/mic/ws)
# =========================================================================
def handle_mic_ws_client(conn: socket.socket, ws_recv_frame, ws_send_frame, stop_ev: threading.Event):
    """Receive recorded 15,734 Hz 8-bit unsigned mono PCM from https://uzenet.us/mic/."""
    send_lock = threading.Lock()
    target_sess: SoundStudioSession | None = None
    rec_mode = "replace"
    pcm_buf = bytearray()

    def send_json(obj: dict):
        data = json.dumps(obj, separators=(",", ":")).encode("utf-8")
        with send_lock:
            ws_send_frame(conn, 0x01, data)

    try:
        send_json({"t": "hello", "rate": SAMPLE_RATE, "max_bytes": MAX_SAMPLES})
        while not stop_ev.is_set():
            rdy, _, _ = select.select([conn], [], [], 0.25)
            if not rdy:
                continue
            conn.settimeout(3.0)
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
            if op == 0x01:
                try:
                    req = json.loads(msg.decode("utf-8", "ignore"))
                except Exception:
                    continue
                t = req.get("t", "")
                if t == "pair":
                    sess = MIC_HUB.get(str(req.get("code", "")))
                    if not sess:
                        send_json({"t": "err", "msg": "Invalid or expired 6-digit Mic code."})
                        continue
                    target_sess = sess
                    send_json({"t": "paired", "clip": sess.clip_name})
                elif t == "begin":
                    rec_mode = "append" if req.get("mode") == "append" else "replace"
                    pcm_buf.clear()
                elif t == "end":
                    if not target_sess or target_sess.closed:
                        send_json({"t": "err", "msg": "UNOS UzeWave session closed."})
                    else:
                        ok, note = target_sess.receive_mic_pcm(bytes(pcm_buf), mode=rec_mode)
                        send_json({"t": "done" if ok else "err", "msg": note})
                    pcm_buf.clear()
            elif op == 0x02:
                if len(pcm_buf) < MAX_SAMPLES:
                    pcm_buf.extend(msg[:MAX_SAMPLES - len(pcm_buf)])
    except Exception:
        pass
