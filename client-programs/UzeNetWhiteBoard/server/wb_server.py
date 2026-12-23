#!/usr/bin/env python3
"""UzeNetWhiteBoard Central Server (UMX1 UDP + WebSocket Bridge).

Server-central collaborative 16-color whiteboard + N-minus-1 multi-user voice mixer.
Bypasses UzeNet Room's 4/8-player limits by hosting rooms centrally over a single
authenticated UMX1 UDP tunnel (default 64 users/room, configurable via --max-users).

Two logical UMX1 streams share one tunnel:
  - Stream 1 (UMX_SVC_WB    = 0x0A): Rooms, authoritative 160x176 4bpp canvas,
                                     drawing ops, cursors, undo, RLE snapshot sync
  - Stream 2 (UMX_SVC_AUDIO = 0x05): Unreliable 4-bit IMA-ADPCM voice chat with
                                     server-side N-minus-1 mixing (zero self-echo)

Pure Python 3 standard library (zero external dependencies).
"""
from __future__ import annotations

import argparse
import base64
import collections
import hashlib
import hmac
import math
import os
import pathlib
import re
import select
import signal
import socket
import struct
import sys
import threading
import time

# =========================================================================
# UMX1 Wire Constants (matches custom-firmware/include/un_mux_core.h)
# =========================================================================
HDR_FMT = "<4sIIIBBBBH"
HDR_SIZE = 22
TAG_SIZE = 16
MAX_PAYLOAD = 256
INIT_CREDITS = 8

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

WB_STREAM_DRAW = 1
WB_STREAM_VOICE = 2
UMX_SVC_AUDIO = 0x05
UMX_SVC_WB = 0x0A

DEFAULT_SID = 0x555A5742  # "UZWB"
DEFAULT_KEY = bytes((0x57 + i * 11) & 0xFF for i in range(32))
WS_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"

# =========================================================================
# Whiteboard Protocol Constants (matches wb_protocol.h)
# =========================================================================
CANVAS_W = 160
CANVAS_H = 176
ROW_STRIDE = 80  # 160 px @ 4bpp = 80 bytes/row
RLE_EOL = 0x80

WB_C_HELLO = 0x01
WB_C_LIST_ROOMS = 0x10
WB_C_CREATE_ROOM = 0x11
WB_C_JOIN_ROOM = 0x12
WB_C_LEAVE_ROOM = 0x13
WB_C_REQ_SYNC = 0x14
WB_C_DRAW_OP = 0x20
WB_C_CURSOR = 0x21

WB_S_HELLO_OK = 0x81
WB_S_ROOM_LIST = 0x90
WB_S_ROOM_JOINED = 0x91
WB_S_ROOM_USERS = 0x92
WB_S_DRAW_OP = 0xA0
WB_S_CURSOR = 0xA1
WB_S_SNAP_ROWS = 0xA2
WB_S_PEER_LEFT = 0xA3

WB_OP_PEN = 1
WB_OP_LINE = 2
WB_OP_RECT = 3
WB_OP_CIRCLE = 4
WB_OP_FILL = 5
WB_OP_TEXT = 6
WB_OP_CLEAR = 7
WB_OP_UNDO = 8

WB_SNAP_COMPLETE = 1 << 0

WB_C_VOICE_TX = 0x30
WB_S_VOICE_RX = 0xB0

WB_VTX_RESET = 1 << 0
WB_VTX_RATE_7867 = 1 << 1
WB_VTX_PTT = 1 << 2
WB_VTX_VAD = 1 << 3
WB_VTX_TEST_TONE = 1 << 4

WB_VRX_VU_MASK = 0x07
WB_VRX_ACTIVE = 1 << 3
WB_VRX_RATE_7867 = 1 << 4
WB_VRX_SELF_ACK = 1 << 5

VOICE_SAMPLES_PER_FRAME = 66  # ~3,933 Hz @ 60 Hz frame rate -> 33 bytes IMA-ADPCM4
VOICE_FRAME_BYTES = 33
MAX_UNDO_LEVELS = 16


# =========================================================================
# IMA-ADPCM4 Codec (bit-exact match with uzemic_protocol.h)
# =========================================================================
IMA_INDEX_TABLE = (
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8,
)
IMA_STEP_TABLE = (
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
)


class ImaAdpcmState:
    __slots__ = ("pred", "step_index")

    def __init__(self, pred: int = 0, step_index: int = 0):
        self.pred = pred
        self.step_index = step_index

    def reset(self):
        self.pred = 0
        self.step_index = 0

    def decode_nibble(self, nibble: int) -> int:
        delta = nibble & 0x0F
        step = IMA_STEP_TABLE[self.step_index]
        vpdiff = step >> 3
        if delta & 4:
            vpdiff += step
        if delta & 2:
            vpdiff += step >> 1
        if delta & 1:
            vpdiff += step >> 2
        pred = self.pred - vpdiff if (delta & 8) else self.pred + vpdiff
        if pred > 32767:
            pred = 32767
        elif pred < -32768:
            pred = -32768
        self.pred = pred
        idx = self.step_index + IMA_INDEX_TABLE[delta]
        if idx < 0:
            idx = 0
        elif idx > 88:
            idx = 88
        self.step_index = idx
        return pred

    def encode_nibble(self, sample: int) -> int:
        diff = sample - self.pred
        sign = 0
        if diff < 0:
            sign = 8
            diff = -diff
        step = IMA_STEP_TABLE[self.step_index]
        delta = 0
        vpdiff = step >> 3
        if diff >= step:
            delta |= 4
            diff -= step
            vpdiff += step
        step >>= 1
        if diff >= step:
            delta |= 2
            diff -= step
            vpdiff += step
        step >>= 1
        if diff >= step:
            delta |= 1
            vpdiff += step
        pred = self.pred - vpdiff if sign else self.pred + vpdiff
        if pred > 32767:
            pred = 32767
        elif pred < -32768:
            pred = -32768
        self.pred = pred
        delta |= sign
        idx = self.step_index + IMA_INDEX_TABLE[delta]
        if idx < 0:
            idx = 0
        elif idx > 88:
            idx = 88
        self.step_index = idx
        return delta

    def decode_bytes(self, data: bytes) -> list[int]:
        out: list[int] = []
        for b in data:
            out.append(self.decode_nibble(b & 0x0F))
            out.append(self.decode_nibble((b >> 4) & 0x0F))
        return out

    def encode_samples(self, samples: list[int]) -> bytes:
        n = len(samples)
        out = bytearray((n + 1) // 2)
        for i in range(0, n, 2):
            lo = self.encode_nibble(samples[i])
            hi = self.encode_nibble(samples[i + 1]) if (i + 1) < n else lo
            out[i >> 1] = lo | (hi << 4)
        return bytes(out)


# =========================================================================
# Helpers: HMAC, Name Packing, 5x7 Font Loader, PackBits RLE
# =========================================================================
def ur_mac(key: bytes, domain: int, body: bytes) -> bytes:
    return hmac.new(key, bytes([domain]) + body, hashlib.sha256).digest()[:16]


def pack_name10(name: str) -> bytes:
    clean = "".join(c for c in name.upper() if 0x20 <= ord(c) <= 0x7E)[:10]
    return clean.encode("ascii").ljust(10, b"\x00")


def load_font5x7() -> list[tuple[int, ...]]:
    """Load 95x5 column-major 5x7 font from ../font5x7.inc if available."""
    inc = pathlib.Path(__file__).resolve().parent.parent / "font5x7.inc"
    glyphs: list[tuple[int, ...]] = []
    if inc.is_file():
        text = inc.read_text("utf-8", errors="ignore")
        for m in re.finditer(r"\{([^}]+)\}", text):
            vals = [int(tok.strip(), 0) & 0xFF for tok in m.group(1).split(",") if tok.strip()]
            if len(vals) == 5:
                glyphs.append(tuple(vals))
    if len(glyphs) < 95:
        glyphs.extend([(0, 0, 0, 0, 0)] * (95 - len(glyphs)))
    return glyphs[:95]


FONT_5X7 = load_font5x7()


def rle_encode_line(raw: bytes) -> bytes:
    """PackBits-style RLE matching custom-firmware/src/uzenet_coproc.c."""
    out = bytearray()
    n = len(raw)
    i = 0
    while i < n:
        run = 1
        while i + run < n and raw[i + run] == raw[i] and run < 127:
            run += 1
        if run >= 3:
            out.append(0x80 | run)
            out.append(raw[i])
            i += run
        else:
            start = i
            lit = 0
            while i < n and lit < 127:
                if i + 2 < n and raw[i] == raw[i + 1] == raw[i + 2]:
                    break
                i += 1
                lit += 1
            out.append(lit)
            out.extend(raw[start : start + lit])
    out.append(RLE_EOL)
    return bytes(out)


# =========================================================================
# Authoritative 160x176 4bpp Whiteboard Canvas
# =========================================================================
class Canvas:
    """Canonical 160x176 16-color whiteboard canvas with 16-level undo history."""

    def __init__(self, fill_color: int = 0):
        self.w = CANVAS_W
        self.h = CANVAS_H
        self.px = bytearray([fill_color & 0x0F] * (self.w * self.h))
        self.undo_stack: collections.deque[bytes] = collections.deque(maxlen=MAX_UNDO_LEVELS)

    def push_undo(self):
        self.undo_stack.append(bytes(self.px))

    def pop_undo(self) -> list[int]:
        """Restore previous snapshot and return list of changed row indices."""
        if not self.undo_stack:
            return []
        prev = self.undo_stack.pop()
        changed: list[int] = []
        for y in range(self.h):
            off = y * self.w
            if self.px[off : off + self.w] != prev[off : off + self.w]:
                changed.append(y)
        self.px[:] = prev
        return changed

    def _put(self, x: int, y: int, c: int):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[y * self.w + x] = c & 0x0F

    def _disc(self, cx: int, cy: int, r: int, c: int):
        if r <= 0:
            self._put(cx, cy, c)
            return
        r2 = r * r
        for dy in range(-r, r + 1):
            py = cy + dy
            if py < 0 or py >= self.h:
                continue
            row = py * self.w
            for dx in range(-r, r + 1):
                if dx * dx + dy * dy <= r2:
                    px = cx + dx
                    if 0 <= px < self.w:
                        self.px[row + px] = c

    def draw_line(self, x0: int, y0: int, x1: int, y1: int, color: int, radius: int = 0):
        c = color & 0x0F
        r = max(0, min(2, radius))
        dx = abs(x1 - x0)
        sx = 1 if x0 < x1 else -1
        dy = -abs(y1 - y0)
        sy = 1 if y0 < y1 else -1
        err = dx + dy
        while True:
            self._disc(x0, y0, r, c)
            if x0 == x1 and y0 == y1:
                break
            e2 = err << 1
            if e2 >= dy:
                err += dy
                x0 += sx
            if e2 <= dx:
                err += dx
                y0 += sy

    def draw_rect(self, x0: int, y0: int, x1: int, y1: int, color: int, filled: bool):
        c = color & 0x0F
        if x0 > x1:
            x0, x1 = x1, x0
        if y0 > y1:
            y0, y1 = y1, y0
        x0 = max(0, min(self.w - 1, x0))
        x1 = max(0, min(self.w - 1, x1))
        y0 = max(0, min(self.h - 1, y0))
        y1 = max(0, min(self.h - 1, y1))
        if filled:
            for y in range(y0, y1 + 1):
                row = y * self.w
                for x in range(x0, x1 + 1):
                    self.px[row + x] = c
        else:
            for x in range(x0, x1 + 1):
                self._put(x, y0, c)
                self._put(x, y1, c)
            for y in range(y0, y1 + 1):
                self._put(x0, y, c)
                self._put(x1, y, c)

    def draw_circle(self, cx: int, cy: int, radius: int, color: int, filled: bool):
        c = color & 0x0F
        r = max(0, min(127, radius))
        if r == 0:
            self._put(cx, cy, c)
            return
        if filled:
            self._disc(cx, cy, r, c)
            return
        # Midpoint circle matching coproc fb_circle outline
        x = r
        y = 0
        err = 1 - x
        while x >= y:
            for px, py in (
                (cx + x, cy + y), (cx + y, cy + x),
                (cx - y, cy + x), (cx - x, cy + y),
                (cx - x, cy - y), (cx - y, cy - x),
                (cx + y, cy - x), (cx + x, cy - y),
            ):
                self._put(px, py, c)
            y += 1
            if err < 0:
                err += 2 * y + 1
            else:
                x -= 1
                err += 2 * (y - x + 1)

    def flood_fill(self, sx: int, sy: int, color: int):
        c = color & 0x0F
        if not (0 <= sx < self.w and 0 <= sy < self.h):
            return
        target = self.px[sy * self.w + sx]
        if target == c:
            return
        stack = [(sx, sy)]
        px = self.px
        w, h = self.w, self.h
        while stack:
            x, y = stack.pop()
            row = y * w
            if px[row + x] != target:
                continue
            lx = x
            while lx > 0 and px[row + lx - 1] == target:
                lx -= 1
            rx = x
            while rx + 1 < w and px[row + rx + 1] == target:
                rx += 1
            for i in range(lx, rx + 1):
                px[row + i] = c
            for ny in (y - 1, y + 1):
                if 0 <= ny < h:
                    nrow = ny * w
                    in_span = False
                    for i in range(lx, rx + 1):
                        if px[nrow + i] == target:
                            if not in_span:
                                stack.append((i, ny))
                                in_span = True
                        else:
                            in_span = False

    def draw_text(self, x: int, y: int, color: int, text: bytes):
        c = color & 0x0F
        cx = x
        for ch in text[:24]:
            idx = ch - 32
            if 0 <= idx < 95:
                cols = FONT_5X7[idx]
                for gx in range(5):
                    bits = cols[gx]
                    for gy in range(7):
                        if bits & (1 << gy):
                            self._put(cx + gx, y + gy, c)
            cx += 6

    def clear(self, color: int):
        c = color & 0x0F
        self.px[:] = bytes([c]) * (self.w * self.h)

    def pack_row_4bpp(self, y: int) -> bytes:
        off = y * self.w
        row = self.px[off : off + self.w]
        out = bytearray(ROW_STRIDE)
        for i in range(ROW_STRIDE):
            out[i] = ((row[i * 2] & 0x0F) << 4) | (row[i * 2 + 1] & 0x0F)
        return bytes(out)

    def to_packed_bytes(self) -> bytes:
        out = bytearray(ROW_STRIDE * self.h)
        for y in range(self.h):
            out[y * ROW_STRIDE : (y + 1) * ROW_STRIDE] = self.pack_row_4bpp(y)
        return bytes(out)

    def load_packed_bytes(self, blob: bytes):
        if len(blob) != ROW_STRIDE * self.h:
            return
        for y in range(self.h):
            off = y * self.w
            boff = y * ROW_STRIDE
            for i in range(ROW_STRIDE):
                b = blob[boff + i]
                self.px[off + i * 2] = (b >> 4) & 0x0F
                self.px[off + i * 2 + 1] = b & 0x0F


# =========================================================================
# Client Session & Room Models
# =========================================================================
class ClientSession:
    def __init__(self, uid: int, send_fn, label: str):
        self.uid = uid
        self.send_fn = send_fn  # send_fn(stream_id: int, payload: bytes, unreliable: bool)
        self.label = label
        self.nick = f"U{uid}"
        self.room_id: int | None = None
        self.last_seen = time.monotonic()

        # Voice state (per-client uplink decoder, jitter queue, downlink encoder)
        self.ul_adpcm = ImaAdpcmState()
        self.dl_adpcm = ImaAdpcmState()
        self.voice_q: collections.deque[list[int]] = collections.deque(maxlen=6)
        self.last_voice_tx = 0.0
        self.tone_phase = 0.0
        self.stream2_open = False
        self.pending_sync_rows: collections.deque[int] = collections.deque()

    def send_draw(self, payload: bytes, unreliable: bool = False):
        self.send_fn(WB_STREAM_DRAW, payload, unreliable)

    def send_voice(self, payload: bytes):
        self.send_fn(WB_STREAM_VOICE, payload, True)


class WhiteboardRoom:
    def __init__(self, room_id: int, name: str, persistent: bool = False):
        self.room_id = room_id
        self.name = name[:10].upper()
        self.name10 = pack_name10(self.name)
        self.persistent = persistent
        self.canvas = Canvas(fill_color=0)
        self.members: dict[int, ClientSession] = {}
        self.created_at = time.monotonic()
        self.last_undo_push = 0.0
        self.dirty_disk = False


# =========================================================================
# Central Whiteboard + Multi-User N-minus-1 Voice Hub
# =========================================================================
class WhiteboardHub:
    def __init__(self, max_users: int = 64, save_dir: pathlib.Path | None = None):
        self.max_users = max(2, min(250, max_users))
        self.save_dir = save_dir
        self.lock = threading.Lock()
        self.rooms: dict[int, WhiteboardRoom] = {}
        self.next_uid = 1
        self.next_room_id = 2

        # Always keep persistent Room 1 ("LOBBY") ready for instant 1-click join
        lobby = WhiteboardRoom(1, "LOBBY", persistent=True)
        self._load_room_disk(lobby)
        self.rooms[1] = lobby

    def _room_path(self, room: WhiteboardRoom) -> pathlib.Path | None:
        if not self.save_dir:
            return None
        return self.save_dir / f"room_{room.room_id}.wb4"

    def _load_room_disk(self, room: WhiteboardRoom):
        p = self._room_path(room)
        if p and p.is_file():
            try:
                room.canvas.load_packed_bytes(p.read_bytes())
            except OSError:
                pass

    def save_dirty_rooms(self):
        if not self.save_dir:
            return
        self.save_dir.mkdir(parents=True, exist_ok=True)
        with self.lock:
            dirty = [(r, r.canvas.to_packed_bytes()) for r in self.rooms.values() if r.dirty_disk]
            for r, _ in dirty:
                r.dirty_disk = False
        for r, blob in dirty:
            p = self._room_path(r)
            if p:
                try:
                    p.write_bytes(blob)
                except OSError:
                    pass

    def new_client(self, send_fn, label: str) -> ClientSession:
        with self.lock:
            uid = self.next_uid
            self.next_uid = (self.next_uid % 65000) + 1
        return ClientSession(uid, send_fn, label)

    def _leave_room_locked(self, client: ClientSession):
        rid = client.room_id
        if rid is None:
            return
        client.room_id = None
        client.voice_q.clear()
        client.pending_sync_rows.clear()
        room = self.rooms.get(rid)
        if not room:
            return
        room.members.pop(client.uid, None)
        ucnt = min(255, len(room.members))
        print(f"[WB] {client.label} (uid={client.uid}) left room #{rid} (users={ucnt})", flush=True)
        pkt = struct.pack("<BHB", WB_S_PEER_LEFT, client.uid, ucnt)
        for m in list(room.members.values()):
            try:
                m.send_draw(pkt, unreliable=True)
            except Exception:
                pass
        if not room.members and not room.persistent:
            self.rooms.pop(rid, None)

    def disconnect(self, client: ClientSession):
        with self.lock:
            self._leave_room_locked(client)

    def _enqueue_rows_for_client(self, client: ClientSession, rows: list[int]):
        client.pending_sync_rows.clear()
        for y in rows:
            if 0 <= y < CANVAS_H:
                client.pending_sync_rows.append(y)

    def pump_sync_snapshots(self):
        """Stream queued RLE snapshot rows in small <=200B bursts to avoid UMX queue overflow."""
        to_send: list[tuple[ClientSession, bytes]] = []
        with self.lock:
            for room in self.rooms.values():
                for m in room.members.values():
                    if not m.pending_sync_rows:
                        continue
                    # Send 1 packet per tick per client (60 pkts/s) so real ESP8266's 4-slot UMX queue never overflows
                    for _ in range(1):
                        if not m.pending_sync_rows:
                            break
                        start_row = m.pending_sync_rows[0]
                        buf = bytearray()
                        cnt = 0
                        while m.pending_sync_rows and m.pending_sync_rows[0] == start_row + cnt and cnt < 16:
                            y = m.pending_sync_rows[0]
                            enc = rle_encode_line(room.canvas.pack_row_4bpp(y))
                            if cnt > 0 and len(buf) + len(enc) > 196:
                                break
                            if len(enc) > 200:
                                # Fallback shouldn't happen for 80B row (worst case 82B)
                                m.pending_sync_rows.popleft()
                                break
                            buf.extend(enc)
                            m.pending_sync_rows.popleft()
                            cnt += 1
                        if cnt > 0:
                            flags = WB_SNAP_COMPLETE if not m.pending_sync_rows else 0
                            pkt = struct.pack("<BBBB", WB_S_SNAP_ROWS, start_row, cnt, flags) + bytes(buf)
                            to_send.append((m, pkt))
        for client, pkt in to_send:
            try:
                client.send_draw(pkt, unreliable=True)
            except Exception:
                pass

    def _apply_draw_op_locked(self, room: WhiteboardRoom, client: ClientSession, pl: bytes) -> tuple[bool, list[int]]:
        """Apply WB_C_DRAW_OP to canonical room canvas. Returns (broadcast_op, dirty_rows)."""
        if len(pl) < 8:
            return False, []
        op = pl[1]
        color = pl[2] & 0x0F
        arg = pl[3]
        x0, y0, x1, y1 = pl[4], pl[5], pl[6], pl[7]
        now = time.monotonic()

        if op == WB_OP_UNDO:
            changed = room.canvas.pop_undo()
            if changed:
                room.dirty_disk = True
            return False, changed

        # Group rapid pen stroke segments within 0.6s into a single undo checkpoint
        if op == WB_OP_PEN:
            if (now - room.last_undo_push) > 0.6:
                room.canvas.push_undo()
            room.last_undo_push = now
            room.canvas.draw_line(x0, y0, x1, y1, color, radius=arg)
        elif op == WB_OP_LINE:
            room.canvas.push_undo()
            room.canvas.draw_line(x0, y0, x1, y1, color, radius=arg)
        elif op == WB_OP_RECT:
            room.canvas.push_undo()
            room.canvas.draw_rect(x0, y0, x1, y1, color, filled=(arg != 0))
        elif op == WB_OP_CIRCLE:
            room.canvas.push_undo()
            room.canvas.draw_circle(x0, y0, x1, color, filled=(arg != 0))
        elif op == WB_OP_FILL:
            room.canvas.push_undo()
            room.canvas.flood_fill(x0, y0, color)
        elif op == WB_OP_TEXT:
            tlen = min(24, arg, max(0, len(pl) - 8))
            if tlen == 0:
                return False, []
            room.canvas.push_undo()
            room.canvas.draw_text(x0, y0, color, pl[8 : 8 + tlen])
        elif op == WB_OP_CLEAR:
            room.canvas.push_undo()
            room.canvas.clear(color)
        else:
            return False, []

        room.dirty_disk = True
        return True, []

    def handle_draw_payload(self, client: ClientSession, pl: bytes):
        client.last_seen = time.monotonic()
        if not pl:
            return
        op = pl[0]

        if op == WB_C_HELLO:
            if len(pl) >= 3:
                nlen = min(8, pl[2], len(pl) - 3)
                nick = pl[3 : 3 + nlen].decode("ascii", "ignore").strip()
                if nick:
                    client.nick = nick.upper()
            with self.lock:
                rcnt = min(255, len(self.rooms))
            client.send_draw(struct.pack("<BHBB", WB_S_HELLO_OK, client.uid, self.max_users, rcnt))
            return

        if op == WB_C_LIST_ROOMS:
            with self.lock:
                rooms = sorted(self.rooms.values(), key=lambda r: r.room_id)[:14]
                out = bytearray([WB_S_ROOM_LIST, len(rooms)])
                for r in rooms:
                    flags = 1 if r.persistent else 0
                    out.extend(struct.pack("<BBB", r.room_id, min(255, len(r.members)), flags))
                    out.extend(r.name10)
            client.send_draw(bytes(out))
            return

        if op == WB_C_CREATE_ROOM:
            name = "ROOM"
            if len(pl) >= 2:
                nlen = min(10, pl[1], len(pl) - 2)
                raw = pl[2 : 2 + nlen].decode("ascii", "ignore").strip()
                if raw:
                    name = raw
            with self.lock:
                self._leave_room_locked(client)
                rid = None
                for _ in range(32):
                    cand = self.next_room_id
                    self.next_room_id = 2 + ((self.next_room_id - 1) % 240)
                    if cand not in self.rooms:
                        rid = cand
                        break
                if rid is None:
                    client.send_draw(struct.pack("<BBBHB", WB_S_ROOM_JOINED, 2, 0, client.uid, 0) + pack_name10(""))
                    return
                room = WhiteboardRoom(rid, name, persistent=False)
                self.rooms[rid] = room
                room.members[client.uid] = client
                client.room_id = rid
                name10 = room.name10
                ucnt = len(room.members)
            print(f"[WB] Room #{rid} '{name}' created by {client.label} (uid={client.uid})", flush=True)
            print(f"[WB] {client.label} (uid={client.uid}) joined room #{rid} '{room.name}' (users={ucnt}, snap_rows={len(non_blank)})", flush=True)
            client.send_draw(struct.pack("<BBBHB", WB_S_ROOM_JOINED, 0, rid, client.uid, ucnt) + name10)
            return

        if op == WB_C_JOIN_ROOM and len(pl) >= 2:
            rid = pl[1]
            notify: list[tuple[ClientSession, bytes]] = []
            with self.lock:
                room = self.rooms.get(rid)
                if room is None:
                    client.send_draw(struct.pack("<BBBHB", WB_S_ROOM_JOINED, 1, rid, client.uid, 0) + pack_name10(""))
                    return
                if client.uid not in room.members and len(room.members) >= self.max_users:
                    client.send_draw(struct.pack("<BBBHB", WB_S_ROOM_JOINED, 2, rid, client.uid, min(255, len(room.members))) + room.name10)
                    return
                if client.room_id != rid:
                    self._leave_room_locked(client)
                room.members[client.uid] = client
                client.room_id = rid
                ucnt = min(255, len(room.members))
                name10 = room.name10
                # Queue non-white canvas rows (or all rows if canvas was painted) for late-joiner sync
                non_blank = [
                    y for y in range(CANVAS_H)
                    if any(room.canvas.px[y * CANVAS_W : (y + 1) * CANVAS_W])
                ]
                if non_blank:
                    self._enqueue_rows_for_client(client, non_blank)
                # Inform everyone in room of new headcount
                u_pkt = struct.pack("<BBBB", WB_S_ROOM_USERS, rid, ucnt, 0)
                for m in room.members.values():
                    if m is not client:
                        notify.append((m, u_pkt))
            print(f"[WB] {client.label} (uid={client.uid}) joined room #{rid} '{room.name}' (users={ucnt}, snap_rows={len(non_blank)})", flush=True)
            client.send_draw(struct.pack("<BBBHB", WB_S_ROOM_JOINED, 0, rid, client.uid, ucnt) + name10)
            for m, pkt in notify:
                try:
                    m.send_draw(pkt, unreliable=True)
                except Exception:
                    pass
            return

        if op == WB_C_LEAVE_ROOM:
            with self.lock:
                self._leave_room_locked(client)
            return

        if op == WB_C_REQ_SYNC:
            start_row = pl[1] if len(pl) >= 2 else 0
            with self.lock:
                room = self.rooms.get(client.room_id) if client.room_id is not None else None
                if room:
                    self._enqueue_rows_for_client(client, list(range(start_row, CANVAS_H)))
            return

        if op == WB_C_DRAW_OP and len(pl) >= 8:
            bcast: list[tuple[ClientSession, bytes]] = []
            with self.lock:
                room = self.rooms.get(client.room_id) if client.room_id is not None else None
                if not room:
                    return
                should_bcast, dirty_rows = self._apply_draw_op_locked(room, client, pl)
                if should_bcast:
                    fwd = struct.pack("<BH", WB_S_DRAW_OP, client.uid) + pl[1:]
                    for m in room.members.values():
                        if m is not client:
                            bcast.append((m, fwd))
                elif dirty_rows:
                    # Undo restored rows -> queue dirty snapshot rows for EVERY member in the room
                    for m in room.members.values():
                        self._enqueue_rows_for_client(m, dirty_rows)
            for m, pkt in bcast:
                try:
                    m.send_draw(pkt, unreliable=True)
                except Exception:
                    pass
            return

        if op == WB_C_CURSOR and len(pl) >= 6:
            bcast = []
            with self.lock:
                room = self.rooms.get(client.room_id) if client.room_id is not None else None
                if not room:
                    return
                fwd = struct.pack("<BH", WB_S_CURSOR, client.uid) + pl[1:6]
                for m in room.members.values():
                    if m is not client:
                        bcast.append((m, fwd))
            for m, pkt in bcast:
                try:
                    m.send_draw(pkt, unreliable=True)
                except Exception:
                    pass

    def handle_voice_payload(self, client: ClientSession, pl: bytes):
        """Receive 4-bit IMA-ADPCM voice frame from a client and enqueue decoded 3,933 Hz PCM."""
        client.last_seen = time.monotonic()
        if len(pl) < 3 or pl[0] != WB_C_VOICE_TX:
            return
        flags = pl[1]
        adpcm = pl[3:]
        if flags & WB_VTX_RESET:
            client.ul_adpcm.reset()

        samples: list[int] = []
        if flags & WB_VTX_TEST_TONE:
            # Synthesize a crisp 440 Hz tone at 3,933 Hz so mic-less users can test room voice
            step = 2.0 * math.pi * 440.0 / 3933.0
            ph = client.tone_phase
            for _ in range(VOICE_SAMPLES_PER_FRAME):
                samples.append(int(12000.0 * math.sin(ph)))
                ph += step
            client.tone_phase = ph % (2.0 * math.pi)
        elif adpcm:
            decoded = client.ul_adpcm.decode_bytes(adpcm)
            if flags & WB_VTX_RATE_7867:
                # Decimate 7,867 Hz -> 3,933 Hz with simple 2-tap average
                for i in range(0, len(decoded) - 1, 2):
                    samples.append((decoded[i] + decoded[i + 1]) >> 1)
            else:
                samples = decoded

        if not samples:
            return
        # Normalize to exact VOICE_SAMPLES_PER_FRAME (66 samples)
        if len(samples) < VOICE_SAMPLES_PER_FRAME:
            samples.extend([samples[-1]] * (VOICE_SAMPLES_PER_FRAME - len(samples)))
        elif len(samples) > VOICE_SAMPLES_PER_FRAME:
            samples = samples[:VOICE_SAMPLES_PER_FRAME]

        with self.lock:
            client.voice_q.append(samples)
            client.last_voice_tx = time.monotonic()

    def mix_voice_tick(self):
        """Run one 60 Hz N-minus-1 server-side voice mix pass across all active rooms."""
        now = time.monotonic()
        out_pkts: list[tuple[ClientSession, bytes]] = []
        with self.lock:
            for room in self.rooms.values():
                if not room.members:
                    continue
                # Collect one 66-sample PCM frame from every currently speaking member
                active_frames: dict[int, tuple[list[int], int]] = {}
                for uid, m in room.members.items():
                    if m.voice_q:
                        frm = m.voice_q.popleft()
                        peak = max(abs(s) for s in frm)
                        active_frames[uid] = (frm, peak)
                if not active_frames:
                    continue

                # Compute total room sum once: O(N) instead of O(N^2)!
                total = [0] * VOICE_SAMPLES_PER_FRAME
                for frm, _ in active_frames.values():
                    for i in range(VOICE_SAMPLES_PER_FRAME):
                        total[i] += frm[i]

                for uid, m in room.members.items():
                    own_entry = active_frames.get(uid)
                    remote_cnt = len(active_frames) - (1 if own_entry else 0)
                    if remote_cnt <= 0:
                        continue

                    # Pick loudest remote speaker for HUD badge
                    top_uid = 0
                    top_peak = -1
                    for suid, (_, pk) in active_frames.items():
                        if suid != uid and pk > top_peak:
                            top_peak = pk
                            top_uid = suid

                    # N-minus-1 mix: subtract listener's own audio -> zero self-echo!
                    own_frm = own_entry[0] if own_entry else None
                    mix = [0] * VOICE_SAMPLES_PER_FRAME
                    mix_peak = 0
                    # Gentle scale when >2 simultaneous talkers to avoid harsh clipping
                    scale_div = 1 if remote_cnt <= 2 else (2 if remote_cnt <= 5 else 3)
                    for i in range(VOICE_SAMPLES_PER_FRAME):
                        v = total[i] - (own_frm[i] if own_frm else 0)
                        if scale_div > 1:
                            v //= scale_div
                        if v > 32767:
                            v = 32767
                        elif v < -32768:
                            v = -32768
                        mix[i] = v
                        av = -v if v < 0 else v
                        if av > mix_peak:
                            mix_peak = av

                    vu = min(7, mix_peak >> 12)
                    status_vu = (vu & WB_VRX_VU_MASK) | WB_VRX_ACTIVE
                    if (now - m.last_voice_tx) < 0.25:
                        status_vu |= WB_VRX_SELF_ACK

                    # Self-synchronizing header: send encoder's starting (pred, step_index)
                    init_pred = m.dl_adpcm.pred
                    init_step = m.dl_adpcm.step_index
                    enc = m.dl_adpcm.encode_samples(mix)
                    pkt = struct.pack(
                        "<BBBHhB",
                        WB_S_VOICE_RX,
                        status_vu,
                        min(255, remote_cnt),
                        top_uid,
                        init_pred,
                        init_step,
                    ) + enc
                    out_pkts.append((m, pkt))

        for m, pkt in out_pkts:
            try:
                m.send_voice(pkt)
            except Exception:
                pass


# =========================================================================
# Transport 1: UMX1 HMAC-SHA256 UDP Server (matches un_mux_core.c)
# =========================================================================
class UdpPeer:
    def __init__(self, addr, sid: int, key: bytes, sock: socket.socket, hub: WhiteboardHub):
        self.addr = addr
        self.sid = sid
        self.key = key
        self.sock = sock
        self.tx_seq = 0
        self.rx_contig = 0
        self.tx_lock = threading.Lock()
        self.client = hub.new_client(self._send_stream, f"udp:{addr[0]}:{addr[1]}")

    def send_umx(self, ptype: int, stream_id: int, flags: int, ext: int, payload: bytes = b""):
        with self.tx_lock:
            self.tx_seq += 1
            body = (
                struct.pack(
                    HDR_FMT, b"UMX1", self.sid, self.tx_seq, self.rx_contig,
                    ptype, stream_id, flags, ext, len(payload),
                )
                + payload
            )
            pkt = body + ur_mac(self.key, 1, body)
        try:
            self.sock.sendto(pkt, self.addr)
        except OSError:
            pass

    def _send_stream(self, stream_id: int, payload: bytes, unreliable: bool = False):
        flags = UMX_FLAG_UNRELIABLE if unreliable else 0
        self.send_umx(UMX_DATA, stream_id, flags, 0, payload)


class UmxUdpServer:
    def __init__(self, host: str, port: int, sid: int, key: bytes, hub: WhiteboardHub):
        self.host, self.port = host, port
        self.sid, self.key = sid, key
        self.hub = hub
        self.peers: dict[tuple[str, int], UdpPeer] = {}
        self.stop_ev = threading.Event()
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind((host, port))
        self.sock.settimeout(0.05)

    def handle_packet(self, data: bytes, addr):
        if len(data) < HDR_SIZE + TAG_SIZE:
            return
        magic, sid, pkt_seq, _ack, ptype, stream_id, flags, _ext, plen = struct.unpack_from(HDR_FMT, data, 0)
        if magic != b"UMX1" or sid != self.sid or plen > MAX_PAYLOAD:
            return
        if len(data) != HDR_SIZE + plen + TAG_SIZE:
            return
        if not hmac.compare_digest(ur_mac(self.key, 0, data[: HDR_SIZE + plen]), data[HDR_SIZE + plen :]):
            return

        peer = self.peers.get(addr)
        if peer is None:
            peer = UdpPeer(addr, self.sid, self.key, self.sock, self.hub)
            self.peers[addr] = peer
            print(f"[WB UDP] New peer {addr[0]}:{addr[1]} (uid={peer.client.uid})", flush=True)
        peer.client.last_seen = time.monotonic()
        if not (flags & UMX_FLAG_UNRELIABLE) and pkt_seq > peer.rx_contig:
            peer.rx_contig = pkt_seq
        payload = data[HDR_SIZE : HDR_SIZE + plen]

        if ptype == UMX_HELLO:
            self.hub.disconnect(peer.client)
            peer.tx_seq = 0
            peer.rx_contig = pkt_seq
            peer.send_umx(UMX_HELLO_OK, 0, UMX_FLAG_UNRELIABLE, 0)
        elif ptype == UMX_PING:
            peer.send_umx(UMX_PONG, 0, UMX_FLAG_UNRELIABLE, 0, payload)
        elif ptype == UMX_OPEN:
            if stream_id == WB_STREAM_VOICE:
                peer.client.stream2_open = True
            peer.send_umx(UMX_OPEN_OK, stream_id, UMX_FLAG_UNRELIABLE, INIT_CREDITS)
        elif ptype == UMX_CLOSE:
            if stream_id == WB_STREAM_DRAW:
                self.hub.disconnect(peer.client)
            elif stream_id == WB_STREAM_VOICE:
                peer.client.stream2_open = False
        elif ptype == UMX_DATA:
            if flags & UMX_FLAG_ACK_REQ:
                peer.send_umx(UMX_ACK, stream_id, UMX_FLAG_UNRELIABLE, 1)
            if stream_id == WB_STREAM_VOICE:
                self.hub.handle_voice_payload(peer.client, payload)
            else:
                self.hub.handle_draw_payload(peer.client, payload)

    def prune_idle(self):
        now = time.monotonic()
        stale = [addr for addr, p in self.peers.items() if (now - p.client.last_seen) > 45.0]
        for addr in stale:
            peer = self.peers.pop(addr, None)
            if peer:
                self.hub.disconnect(peer.client)

    def serve_forever(self):
        last_prune = time.monotonic()
        print(f"[WB] UMX1 UDP listening on {self.host}:{self.port} (sid=0x{self.sid:08x})", flush=True)
        while not self.stop_ev.is_set():
            try:
                data, addr = self.sock.recvfrom(1024)
            except socket.timeout:
                data = None
            except OSError:
                break
            if data:
                self.handle_packet(data, addr)
            now = time.monotonic()
            if (now - last_prune) >= 5.0:
                last_prune = now
                self.prune_idle()

    def close(self):
        self.stop_ev.set()
        try:
            self.sock.close()
        except OSError:
            pass


# =========================================================================
# Transport 2: Browser WebSocket Bridge (for https://uzenet.us/try/)
# =========================================================================
def _ws_send_frame(conn: socket.socket, opcode: int, payload: bytes):
    n = len(payload)
    if n < 126:
        hdr = bytes([0x80 | opcode, n])
    elif n < 65536:
        hdr = struct.pack("!BBH", 0x80 | opcode, 126, n)
    else:
        hdr = struct.pack("!BBQ", 0x80 | opcode, 127, n)
    conn.sendall(hdr + payload)


def _ws_recv_exact(conn: socket.socket, n: int) -> bytes | None:
    buf = bytearray()
    while len(buf) < n:
        try:
            chunk = conn.recv(n - len(buf))
        except OSError:
            return None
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


class UmxWsServer:
    def __init__(self, host: str, port: int, hub: WhiteboardHub, max_clients: int = 128):
        self.host, self.port = host, port
        self.hub = hub
        self.max_clients = max_clients
        self.stop_ev = threading.Event()
        self.active = 0
        self.lock = threading.Lock()
        self.srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.srv.bind((host, port))
        self.srv.listen(64)
        self.srv.settimeout(0.5)

    def _handle_client(self, conn: socket.socket, addr):
        tx_lock = threading.Lock()

        def send_ev(sid: int, ev_type: int, flags: int, payload: bytes = b""):
            with tx_lock:
                try:
                    _ws_send_frame(conn, 0x02, bytes([sid, ev_type, flags]) + payload)
                except OSError:
                    pass

        client = self.hub.new_client(
            lambda sid, pl, unrel=False: send_ev(sid, UMX_DATA, UMX_FLAG_UNRELIABLE if unrel else 0, pl),
            f"ws:{addr[0]}:{addr[1]}",
        )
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
                f"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                f"Sec-WebSocket-Accept: {accept}\r\n\r\n".encode("ascii")
            )
            conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            print(f"[WB WS] Client connected {addr[0]}:{addr[1]} (uid={client.uid})", flush=True)

            while not self.stop_ev.is_set():
                rdy, _, _ = select.select([conn], [], [], 0.25)
                if not rdy:
                    continue
                conn.settimeout(5.0)
                fr = _ws_recv_frame(conn)
                if fr is None:
                    break
                op, msg = fr
                if op == 0x08:
                    break
                elif op == 0x09:
                    with tx_lock:
                        _ws_send_frame(conn, 0x0A, msg)
                elif op == 0x02 and len(msg) >= 2:
                    sub, sid = msg[0], msg[1]
                    if sub == 1:  # OPEN
                        if sid == WB_STREAM_VOICE:
                            client.stream2_open = True
                        send_ev(sid, UMX_OPEN_OK, INIT_CREDITS)
                    elif sub in (2, 3):  # CLOSE / RESET
                        if sid == WB_STREAM_DRAW:
                            self.hub.disconnect(client)
                        elif sid == WB_STREAM_VOICE:
                            client.stream2_open = False
                    elif sub == 4 and len(msg) >= 3:  # SEND
                        if sid == WB_STREAM_VOICE:
                            self.hub.handle_voice_payload(client, msg[3:])
                        else:
                            self.hub.handle_draw_payload(client, msg[3:])
        except Exception as exc:
            print(f"[WB WS] client {addr} error: {exc}", flush=True)
        finally:
            self.hub.disconnect(client)
            try:
                conn.close()
            except OSError:
                pass
            with self.lock:
                self.active -= 1

    def serve_forever(self):
        print(f"[WB] WebSocket listening on {self.host}:{self.port}", flush=True)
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
        except OSError:
            pass


# =========================================================================
# Background 60 Hz Mixer + Snapshot Pump + Disk Saver
# =========================================================================
class TickWorker(threading.Thread):
    def __init__(self, hub: WhiteboardHub):
        super().__init__(daemon=True)
        self.hub = hub
        self.stop_ev = threading.Event()

    def run(self):
        period = 1.0 / 60.0
        next_t = time.monotonic()
        last_save = next_t
        while not self.stop_ev.is_set():
            self.hub.mix_voice_tick()
            self.hub.pump_sync_snapshots()
            now = time.monotonic()
            if (now - last_save) >= 10.0:
                last_save = now
                self.hub.save_dirty_rooms()
            next_t += period
            sleep_s = next_t - time.monotonic()
            if sleep_s > 0:
                self.stop_ev.wait(sleep_s)
            else:
                next_t = time.monotonic()


def main() -> int:
    ap = argparse.ArgumentParser(description="UzeNetWhiteBoard central UMX1 + voice server")
    ap.add_argument("--host", default="0.0.0.0", help="UDP bind host (default 0.0.0.0)")
    ap.add_argument("--port", type=int, default=8449, help="UMX1 UDP port (default 8449, 0=disable)")
    ap.add_argument("--ws-host", default="127.0.0.1", help="WebSocket bind host (default 127.0.0.1)")
    ap.add_argument("--ws-port", type=int, default=8450, help="WebSocket port (default 8450, 0=disable)")
    ap.add_argument("--max-users", type=int, default=64, help="Max users per room (default 64)")
    ap.add_argument("--save-dir", default="", help="Optional directory to persist room snapshots")
    args = ap.parse_args()

    save_dir = pathlib.Path(args.save_dir) if args.save_dir else None
    hub = WhiteboardHub(max_users=args.max_users, save_dir=save_dir)
    ticker = TickWorker(hub)
    ticker.start()

    udp_srv = UmxUdpServer(args.host, args.port, DEFAULT_SID, DEFAULT_KEY, hub) if args.port > 0 else None
    ws_srv = UmxWsServer(args.ws_host, args.ws_port, hub) if args.ws_port > 0 else None

    def _sig(_s, _f):
        ticker.stop_ev.set()
        if udp_srv:
            udp_srv.close()
        if ws_srv:
            ws_srv.close()

    signal.signal(signal.SIGINT, _sig)
    signal.signal(signal.SIGTERM, _sig)

    threads: list[threading.Thread] = []
    if udp_srv:
        t = threading.Thread(target=udp_srv.serve_forever, daemon=True)
        t.start()
        threads.append(t)
    if ws_srv:
        t = threading.Thread(target=ws_srv.serve_forever, daemon=True)
        t.start()
        threads.append(t)

    try:
        while any(t.is_alive() for t in threads):
            time.sleep(0.25)
    except KeyboardInterrupt:
        _sig(None, None)
    hub.save_dirty_rooms()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
