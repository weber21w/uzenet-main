#!/usr/bin/env python3
"""Standalone UzeNet Radio UMX1 UDP + WebSocket Streaming Server for UNOS v2.

Supports TWO simultaneous transports:
  1. UMX1 HMAC-SHA256 UDP (default 127.0.0.1:19991) for native CUzeBoxEX & ESP8266
  2. Browser WebSocket bridge (--ws-host/--ws-port, e.g. 127.0.0.1:8446 behind
     /unos-radio/ws) for https://uzenet.us/try/ web emulator (pure stdlib, 0 deps)

Streams real-time 2-bit / 1-bit UzeNet Radio ADPCM packets (wire-identical to
UNOS remote/radio_client_protocol.c):
  - Half-rate (7,867 Hz, default): 2-bit ADPCM, 116 samples = 34 B/pkt (~1.97 KB/s)
  - Full-rate (15,734 Hz):         1-bit ADPCM, 176 samples = 27 B/pkt (~2.41 KB/s)

Supports either 3 built-in phase-continuous 3-voice synth stations OR arbitrary
audio files / internet radio URLs via ffmpeg (--input <file-or-url>).
"""
import argparse
import base64
import hashlib
import hmac
import math
import select
import socket
import struct
import subprocess
import threading
import time

HDR_FMT = "<4sIIIBBBBH"
HDR_SIZE = 22
TAG_SIZE = 16
MAX_PAYLOAD = 256
INIT_CREDITS = 4

UMX_HELLO = 0x01
UMX_OPEN = 0x02
UMX_DATA = 0x03
UMX_ACK = 0x04
UMX_CLOSE = 0x05
UMX_RST = 0x06
UMX_PING = 0x07
UMX_HELLO_OK = 0x81
UMX_OPEN_OK = 0x82
UMX_PONG = 0x87

UMX_FLAG_UNRELIABLE = 1 << 0
UMX_FLAG_ACK_REQ = 1 << 1
UMX_SVC_AUDIO = 0x05

DEFAULT_SID = 0x00000001
DEFAULT_KEY = bytes(range(32))

STATIONS = [
    (
        "UzeNet FM: Synthwave",
        [440.0, 0, 523.25, 587.33, 659.25, 0, 587.33, 523.25,
         392.0, 0, 440.0, 523.25, 493.88, 0, 440.0, 392.0],
        [110.0, 110.0, 220.0, 110.0, 87.31, 87.31, 174.61, 87.31,
         98.0, 98.0, 196.0, 98.0, 82.41, 82.41, 164.81, 98.0],
        [220.0, 261.63, 329.63, 261.63, 174.61, 220.0, 261.63, 220.0,
         196.0, 246.94, 293.66, 246.94, 164.81, 207.65, 246.94, 207.65],
    ),
    (
        "ChipRadio: Retro 80s",
        [523.25, 659.25, 783.99, 0, 698.46, 659.25, 587.33, 523.25,
         587.33, 0, 440.0, 523.25, 587.33, 659.25, 523.25, 0],
        [130.81, 130.81, 261.63, 130.81, 146.83, 146.83, 293.66, 146.83,
         110.0, 110.0, 220.0, 110.0, 98.0, 98.0, 196.0, 130.81],
        [261.63, 329.63, 392.0, 329.63, 293.66, 349.23, 440.0, 349.23,
         220.0, 261.63, 329.63, 261.63, 196.0, 246.94, 293.66, 246.94],
    ),
    (
        "Ambient: Late Night",
        [293.66, 349.23, 440.0, 523.25, 440.0, 392.0, 349.23, 329.63,
         261.63, 329.63, 392.0, 493.88, 440.0, 392.0, 329.63, 293.66],
        [73.42, 73.42, 146.83, 73.42, 65.41, 65.41, 130.81, 65.41,
         82.41, 82.41, 164.81, 82.41, 73.42, 73.42, 146.83, 82.41],
        [146.83, 220.0, 293.66, 220.0, 130.81, 196.0, 261.63, 196.0,
         164.81, 246.94, 329.63, 246.94, 146.83, 220.0, 293.66, 220.0],
    ),
]


def ur_mac(key: bytes, domain: int, body: bytes) -> bytes:
    return hmac.new(key, bytes([domain]) + body, hashlib.sha256).digest()[:16]


def encode_ur_adpcm_packet(samples: list[int], bits: int = 2,
                           init_accum: int = 128, init_slope: int = 12) -> tuple[bytes, int, int]:
    """Wire-exact encoder matching UNOS remote/radio_client_protocol.c."""
    count = len(samples)
    levels = 1 << bits
    half = levels >> 1
    accum = max(0, min(255, init_accum))
    slope = max(2, min(127, init_slope))
    hdr = bytes([ord("A"), count, bits, accum, slope])

    last_sign = 0
    sign_run = 0
    quiet_count = 0
    packed = 0
    bit_pos = 0
    out = bytearray(hdr)

    for target in samples:
        best_code = 0
        best_acc = accum
        best_err = 9999
        for code in range(levels):
            pos = (code & half) != 0
            mag = (2 * code + 1 - levels) if pos else (levels - 1 - 2 * code)
            delta = (mag * slope + half) >> bits
            if delta == 0:
                delta = 1
            cand = accum + delta if pos else accum - delta
            if cand < 0:
                cand = 0
            elif cand > 255:
                cand = 255
            err = abs(target - cand)
            if err < best_err:
                best_err = err
                best_code = code
                best_acc = cand
        accum = best_acc
        packed |= (best_code << bit_pos)
        bit_pos += bits
        while bit_pos >= 8:
            out.append(packed & 0xFF)
            packed >>= 8
            bit_pos -= 8

        sign = 1 if (best_code & half) else 0
        if sign_run and sign == last_sign:
            sign_run += 1
        else:
            last_sign = sign
            sign_run = 1
        quiet_count += 1
        if quiet_count >= 4:
            quiet_count = 0
            sign_run = 0
            if slope > 2:
                slope -= 1
        if sign_run >= 2:
            sign_run = 0
            quiet_count = 0
            if slope < 127:
                slope += 1

    if bit_pos > 0:
        out.append(packed & 0xFF)
    return bytes(out), accum, slope


class RadioProgramSource:
    """Per-session PCM synthesizer / ffmpeg stream + ADPCM encoder."""

    def __init__(self, input_src=None, bits=2, pkt_samples=116):
        self.input_src = input_src
        self.bits = bits
        self.pkt_samples = pkt_samples
        self.station_idx = 0
        self.rate_div = 2  # 2 = 7,867 Hz, 1 = 15,734 Hz
        self.sample_idx = 0
        self.ph_lead = 0.0
        self.ph_bass = 0.0
        self.ph_arp = 0.0
        self.accum = 128
        self.slope = 14
        self.pkts_sent = 0
        self.rate_adj = 0.96
        self.ff_proc = None
        self.ff_rate = None

    def cur_bits_and_samples(self) -> tuple[int, int]:
        if self.rate_div == 1:
            return 1, 176
        return self.bits, min(self.pkt_samples, (29 * 8) // self.bits)

    def label(self) -> str:
        if self.input_src:
            return f"Stream: {self.input_src[-12:]}"
        return STATIONS[self.station_idx % len(STATIONS)][0]

    def _start_ffmpeg(self, rate_hz: int):
        self.close()
        if not self.input_src:
            return
        self.ff_rate = rate_hz
        is_net = self.input_src.startswith(("http://", "https://", "rtsp://", "icy://"))
        cmd = ["ffmpeg", "-loglevel", "error"]
        if is_net:
            cmd.append("-re")
        cmd += ["-i", self.input_src, "-f", "u8", "-ac", "1", "-ar", str(rate_hz), "pipe:1"]
        self.ff_proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)

    def next_pcm(self, n: int) -> list[int]:
        rate_hz = 7867 if self.rate_div == 2 else 15734
        if self.input_src:
            if self.ff_proc is None or self.ff_rate != rate_hz:
                self._start_ffmpeg(rate_hz)
            if self.ff_proc and self.ff_proc.stdout:
                raw = self.ff_proc.stdout.read(n)
                if raw and len(raw) == n:
                    return list(raw)
        _, lead_seq, bass_seq, arp_seq = STATIONS[self.station_idx % len(STATIONS)]
        out = []
        two_pi = 2.0 * math.pi
        inv_sr = 1.0 / float(rate_hz)
        step_len = 0.25
        for _ in range(n):
            t = self.sample_idx * inv_sr
            self.sample_idx += 1
            step_f = t / step_len
            step = int(step_f) & 15
            frac = step_f - int(step_f)
            f_lead = lead_seq[step]
            f_bass = bass_seq[step]
            f_arp = arp_seq[step]
            atk = min(1.0, frac * 14.0)
            env_lead = atk * math.exp(-frac * 3.2) if f_lead > 0 else 0.0
            env_bass = min(1.0, frac * 20.0) * math.exp(-frac * 2.2)
            env_arp = min(1.0, frac * 18.0) * (0.45 + 0.55 * math.exp(-frac * 4.0))
            if f_lead > 0:
                self.ph_lead = (self.ph_lead + two_pi * f_lead * inv_sr) % two_pi
            self.ph_bass = (self.ph_bass + two_pi * f_bass * inv_sr) % two_pi
            self.ph_arp = (self.ph_arp + two_pi * f_arp * inv_sr) % two_pi
            w_lead = (0.75 * math.sin(self.ph_lead) + 0.25 * math.sin(2.0 * self.ph_lead)) * env_lead
            w_bass = (0.80 * math.sin(self.ph_bass) + 0.20 * math.sin(2.0 * self.ph_bass)) * env_bass
            w_arp = math.sin(self.ph_arp) * env_arp
            v = 0.44 * w_lead + 0.34 * w_bass + 0.22 * w_arp
            s = int(round(128.0 + 96.0 * v))
            out.append(0 if s < 0 else (255 if s > 255 else s))
        return out

    def next_audio_packet(self) -> bytes:
        bits, n_samp = self.cur_bits_and_samples()
        pcm = self.next_pcm(n_samp)
        pkt, self.accum, self.slope = encode_ur_adpcm_packet(
            pcm, bits=bits, init_accum=self.accum, init_slope=self.slope
        )
        self.pkts_sent += 1
        return pkt

    def on_feedback(self, fill: int):
        target = 1800 if self.rate_div == 2 else 2600
        err = fill - target
        self.rate_adj = 1.0 + max(-0.03, min(0.03, err / 20000.0))

    def on_button_play(self, txt: str):
        parts = txt.split()
        if len(parts) >= 2 and parts[1].isdigit():
            self.station_idx = max(0, int(parts[1]) - 1) % len(STATIONS)
        if len(parts) >= 3 and parts[2] in ("1", "2"):
            self.rate_div = int(parts[2])
        self.rate_adj = 0.95

    def close(self):
        if self.ff_proc:
            try:
                self.ff_proc.terminate()
                self.ff_proc.wait(timeout=1.0)
            except Exception:
                pass
            self.ff_proc = None


class UmxRadioServer:
    """UMX1 UDP Radio Server (native CUzeBoxEX & ESP8266)."""

    def __init__(self, host="127.0.0.1", port=19991, sid=DEFAULT_SID, key=DEFAULT_KEY,
                 input_src=None, bits=2, pkt_samples=116):
        self.host = host
        self.port = port
        self.sid = sid
        self.key = key
        self.src = RadioProgramSource(input_src=input_src, bits=bits, pkt_samples=pkt_samples)
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind((host, port))
        self.sock.setblocking(False)
        self.addr = None
        self.tx_seq = 0
        self.rx_contig = 0
        self.audio_stream = None
        self.stop_ev = threading.Event()

    @property
    def pkts_sent(self):
        return self.src.pkts_sent

    @property
    def rate_adj(self):
        return self.src.rate_adj

    def seal(self, ptype: int, stream_id: int, flags: int, ext: int, payload: bytes = b"") -> bytes:
        self.tx_seq += 1
        hdr = struct.pack(
            HDR_FMT, b"UMX1", self.sid, self.tx_seq, self.rx_contig,
            ptype, stream_id, flags, ext, len(payload),
        )
        body = hdr + payload
        return body + ur_mac(self.key, 1, body)

    def send(self, ptype: int, stream_id: int, flags: int, ext: int, payload: bytes = b""):
        if self.addr is None or self.stop_ev.is_set():
            return
        try:
            self.sock.sendto(self.seal(ptype, stream_id, flags, ext, payload), self.addr)
        except OSError:
            pass

    def _send_metadata(self, sid: int):
        self.send(UMX_DATA, sid, UMX_FLAG_UNRELIABLE, 0, b"M" + self.src.label().encode("ascii", "ignore")[:20])

    def _emit_audio_packet(self):
        if self.audio_stream is None or self.addr is None:
            return
        pkt = self.src.next_audio_packet()
        self.send(UMX_DATA, self.audio_stream, UMX_FLAG_UNRELIABLE, 0, pkt)
        if (self.src.pkts_sent % 40) == 0:
            self._send_metadata(self.audio_stream)

    def handle_packet(self, data: bytes, addr):
        if len(data) < HDR_SIZE + TAG_SIZE or data[:4] != b"UMX1":
            return
        _, sid, pkt_seq, _ack_seq, ptype, stream_id, flags, _ext, plen = struct.unpack(HDR_FMT, data[:HDR_SIZE])
        if sid != self.sid or plen > MAX_PAYLOAD or HDR_SIZE + plen + TAG_SIZE != len(data):
            return
        body = data[:HDR_SIZE + plen]
        tag = data[HDR_SIZE + plen:]
        if not hmac.compare_digest(ur_mac(self.key, 0, body), tag):
            return
        if not (flags & UMX_FLAG_UNRELIABLE) and pkt_seq > self.rx_contig:
            self.rx_contig = pkt_seq
        self.addr = addr
        payload = data[HDR_SIZE:HDR_SIZE + plen]

        if ptype == UMX_HELLO:
            self.tx_seq = 0
            self.rx_contig = pkt_seq
            self.audio_stream = None
            self.src.rate_adj = 0.96
            self.src.accum = 128
            self.src.slope = 14
            print(f"[UMX1] Client connected from {addr[0]}:{addr[1]}", flush=True)
            self.send(UMX_HELLO_OK, 0, UMX_FLAG_UNRELIABLE, 0)
        elif ptype == UMX_PING:
            self.send(UMX_PONG, 0, UMX_FLAG_UNRELIABLE, 0, payload)
        elif ptype == UMX_OPEN and plen >= 1:
            svc = payload[0]
            self.send(UMX_OPEN_OK, stream_id, UMX_FLAG_UNRELIABLE, INIT_CREDITS)
            if svc == UMX_SVC_AUDIO:
                self.audio_stream = stream_id
                self.src.rate_adj = 0.95
                print(f"[UMX1] Audio stream {stream_id} opened", flush=True)
                self._send_metadata(stream_id)
                self._emit_audio_packet()
        elif ptype == UMX_DATA:
            if flags & UMX_FLAG_ACK_REQ:
                self.send(UMX_ACK, stream_id, UMX_FLAG_UNRELIABLE, 1)
            if plen == 3 and payload[0] == ord("B"):
                self.src.on_feedback(payload[1] | (payload[2] << 8))
                return
            txt = payload.decode("ascii", "ignore").strip()
            if txt.startswith("ButtonPlay"):
                self.src.on_button_play(txt)
                self.audio_stream = stream_id
                self._send_metadata(stream_id)
                self._emit_audio_packet()
        elif ptype in (UMX_CLOSE, UMX_RST):
            if self.audio_stream == stream_id:
                self.audio_stream = None
                print(f"[UMX1] Audio stream {stream_id} closed", flush=True)
            if ptype == UMX_CLOSE:
                self.send(UMX_ACK, stream_id, UMX_FLAG_UNRELIABLE, 0)

    def serve_forever(self, pace_scale: float = 1.0):
        next_emit = time.monotonic()
        while not self.stop_ev.is_set():
            now = time.monotonic()
            rate_hz = 7867.0 if self.src.rate_div == 2 else 15734.0
            _, n_samp = self.src.cur_bits_and_samples()
            interval = (n_samp / rate_hz) * pace_scale * self.src.rate_adj
            wait = 0.02 if self.audio_stream is None else max(0.0, min(0.002, next_emit - now))
            ready, _, _ = select.select([self.sock], [], [], wait)
            if ready:
                while not self.stop_ev.is_set():
                    try:
                        data, addr = self.sock.recvfrom(2048)
                    except (BlockingIOError, OSError):
                        break
                    self.handle_packet(data, addr)
            now = time.monotonic()
            if self.audio_stream is not None and now >= next_emit:
                self._emit_audio_packet()
                next_emit += interval
                if now - next_emit > 0.12:
                    next_emit = now + interval
            elif self.audio_stream is None:
                next_emit = now

    def close(self):
        self.stop_ev.set()
        self.src.close()
        try:
            self.sock.close()
        except Exception:
            pass


# =========================================================================
# Zero-dependency RFC-6455 WebSocket Bridge for https://uzenet.us/try/
# =========================================================================
WS_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"


def _ws_send_frame(conn: socket.socket, opcode: int, payload: bytes):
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
        chunk = conn.recv(n - len(buf))
        if not chunk:
            return None
        buf.extend(chunk)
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
    if ln > 65536:
        return None
    mask = _ws_recv_exact(conn, 4) if masked else b""
    data = _ws_recv_exact(conn, ln) if ln else b""
    if data is None or (masked and mask is None):
        return None
    if masked and data:
        data = bytes(b ^ mask[i & 3] for i, b in enumerate(data))
    return op, data


class WsRadioServer:
    """Browser WebSocket bridge matching cuzebox browser_uart.inc UMX framing."""

    def __init__(self, host="127.0.0.1", port=8446, input_src=None, bits=2, pkt_samples=116, max_clients=8):
        self.host = host
        self.port = port
        self.input_src = input_src
        self.bits = bits
        self.pkt_samples = pkt_samples
        self.max_clients = max_clients
        self.stop_ev = threading.Event()
        self.active = 0
        self.lock = threading.Lock()
        self.srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.srv.bind((host, port))
        self.srv.listen(16)
        self.srv.settimeout(0.5)

    def _handle_client(self, conn: socket.socket, addr):
        src = RadioProgramSource(input_src=self.input_src, bits=self.bits, pkt_samples=self.pkt_samples)
        audio_sid = None
        try:
            conn.settimeout(5.0)
            req = b""
            while b"\r\n\r\n" not in req and len(req) < 8192:
                chunk = conn.recv(4096)
                if not chunk:
                    return
                req += chunk
            key = None
            for line in req.decode("latin1", "ignore").split("\r\n"):
                if line.lower().startswith("sec-websocket-key:"):
                    key = line.split(":", 1)[1].strip()
                    break
            if not key:
                conn.sendall(b"HTTP/1.1 400 Bad Request\r\n\r\n")
                return
            accept = base64.b64encode(hashlib.sha1((key + WS_GUID).encode("ascii")).digest()).decode("ascii")
            conn.sendall(
                f"HTTP/1.1 101 Switching Protocols\r\n"
                f"Upgrade: websocket\r\nConnection: Upgrade\r\n"
                f"Sec-WebSocket-Accept: {accept}\r\n\r\n".encode("ascii")
            )
            print(f"[WS] UNOS Radio client connected {addr}", flush=True)
            next_emit = time.monotonic()

            def send_ev(sid: int, ev_type: int, flags: int, payload: bytes = b""):
                _ws_send_frame(conn, 0x02, bytes([sid, ev_type, flags]) + payload)

            def send_meta(sid: int):
                send_ev(sid, UMX_DATA, 0, b"M" + src.label().encode("ascii", "ignore")[:20])

            while not self.stop_ev.is_set():
                now = time.monotonic()
                rate_hz = 7867.0 if src.rate_div == 2 else 15734.0
                _, n_samp = src.cur_bits_and_samples()
                interval = (n_samp / rate_hz) * src.rate_adj
                wait = 0.05 if audio_sid is None else max(0.0, min(0.004, next_emit - now))
                rdy, _, _ = select.select([conn], [], [], wait)
                if rdy:
                    conn.settimeout(2.0)
                    fr = _ws_recv_frame(conn)
                    if fr is None:
                        break
                    op, msg = fr
                    if op == 0x08:
                        break
                    elif op == 0x09:
                        _ws_send_frame(conn, 0x0A, msg)
                    elif op == 0x02 and len(msg) >= 2:
                        sub, sid = msg[0], msg[1]
                        if sub == 1:  # COPROC_UMX_OP_OPEN
                            audio_sid = sid
                            src.rate_adj = 0.95
                            send_ev(sid, UMX_OPEN_OK, INIT_CREDITS)
                            send_meta(sid)
                            send_ev(sid, UMX_DATA, 0, src.next_audio_packet())
                            next_emit = time.monotonic() + interval
                            print(f"[WS] Audio stream {sid} opened", flush=True)
                        elif sub in (2, 3):  # CLOSE / RESET
                            audio_sid = None
                            print(f"[WS] Audio stream {sid} closed", flush=True)
                        elif sub == 4 and len(msg) >= 3:  # SEND
                            pl = msg[3:]
                            if len(pl) == 3 and pl[0] == ord("B"):
                                src.on_feedback(pl[1] | (pl[2] << 8))
                            else:
                                txt = pl.decode("ascii", "ignore").strip()
                                if txt.startswith("ButtonPlay"):
                                    src.on_button_play(txt)
                                    audio_sid = sid
                                    send_meta(sid)
                                    send_ev(sid, UMX_DATA, 0, src.next_audio_packet())
                                    next_emit = time.monotonic() + interval
                now = time.monotonic()
                if audio_sid is not None and now >= next_emit:
                    send_ev(audio_sid, UMX_DATA, 0, src.next_audio_packet())
                    if (src.pkts_sent % 40) == 0:
                        send_meta(audio_sid)
                    next_emit += interval
                    if now - next_emit > 0.12:
                        next_emit = now + interval
                elif audio_sid is None:
                    next_emit = now
        except Exception:
            pass
        finally:
            src.close()
            try:
                conn.close()
            except Exception:
                pass
            with self.lock:
                self.active -= 1
            print(f"[WS] UNOS Radio client disconnected {addr}", flush=True)

    def serve_forever(self):
        while not self.stop_ev.is_set():
            try:
                conn, addr = self.srv.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            with self.lock:
                if self.active >= self.max_clients:
                    conn.close()
                    continue
                self.active += 1
            threading.Thread(target=self._handle_client, args=(conn, addr), daemon=True).start()

    def close(self):
        self.stop_ev.set()
        try:
            self.srv.close()
        except Exception:
            pass


def main():
    ap = argparse.ArgumentParser(description="UzeNet Radio UMX1 UDP + WebSocket Streaming Server for UNOS v2")
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=19991, help="UMX1 UDP port (0 to disable)")
    ap.add_argument("--ws-host", default="127.0.0.1")
    ap.add_argument("--ws-port", type=int, default=0, help="Optional WebSocket bridge port (0 to disable)")
    ap.add_argument("--input", default=None, help="Optional audio file or internet radio URL (via ffmpeg)")
    ap.add_argument("--bits", type=int, default=2, choices=[1, 2, 3, 4], help="ADPCM bits/sample (default 2)")
    args = ap.parse_args()

    udp_srv = None
    ws_srv = None
    threads = []
    if args.port > 0:
        udp_srv = UmxRadioServer(host=args.host, port=args.port, input_src=args.input, bits=args.bits)
        print(f"UNOS UzeNet Radio UMX1 UDP listening on {args.host}:{args.port} ({args.bits}-bit ADPCM)", flush=True)
    if args.ws_port > 0:
        ws_srv = WsRadioServer(host=args.ws_host, port=args.ws_port, input_src=args.input, bits=args.bits)
        print(f"UNOS UzeNet Radio WebSocket listening on {args.ws_host}:{args.ws_port}", flush=True)

    try:
        if udp_srv and ws_srv:
            t = threading.Thread(target=ws_srv.serve_forever, daemon=True)
            t.start()
            threads.append(t)
            udp_srv.serve_forever()
        elif udp_srv:
            udp_srv.serve_forever()
        elif ws_srv:
            ws_srv.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        if udp_srv:
            udp_srv.close()
        if ws_srv:
            ws_srv.close()


if __name__ == "__main__":
    main()
