#!/usr/bin/env python3
"""UzeNet Emulator Hub Server (uzenet-emunet): Public ROM Catalog + 2P Netplay + Host->Client ROM Transfer.

Supports TWO simultaneous transports sharing the exact same rooms and catalog:
  1. UMX1 HMAC-SHA256 UDP (default 0.0.0.0:8448) for real Uzebox+ESP8266 & desktop CUzeBoxEX
  2. WebSocket bridge (default 127.0.0.1:8447 behind /emunet/ws) for https://uzenet.us/try/

Pure Python 3 standard library (zero external dependencies).

Protocol on UMX Stream 0 (svc = 0x09, every payload <= 220 B):
  Client -> Server:
    0x01 HELLO        [0x01][plat_len:u8][platform_ascii...]  (e.g. "intv")
    0x10 LIST_ROMS    [0x10][start_idx:u8]
    0x11 GET_ROM      [0x11][rom_idx:u8][offset:u32le][req_len:u16le]
    0x12 GET_SYS_ROM  [0x12][name_len:u8][name_ascii...][offset:u32le][req_len:u16le]
    0x20 LIST_ROOMS   [0x20]
    0x21 CREATE_ROOM  [0x21][rom_size:u32le][rom_crc32:u32le][rom_name:12B]
    0x22 JOIN_ROOM    [0x22][room_id:u8]
    0x23 LEAVE_ROOM   [0x23]
    0x24 ROM_STATUS   [0x24][status:u8]   (0=NEED_ROM, 1=ROM_READY)
    0x25 ROM_CHUNK    [0x25][offset:u32le][bytes...] (Owner -> Peer, <=192 B)
    0x26 ROM_ACK      [0x26][next_offset:u32le]      (Peer -> Owner flow ctrl)
    0x27 PEER_ROMS    [0x27][flags:u8][count:u8] + count*([idx:u8][size:u32le][crc32:u32le][name:12B])
    0x28 PROPOSE_GAME [0x28][source:u8][rom_idx:u8][size:u32le][crc32:u32le][name:12B]
    0x29 VOTE_GAME    [0x29][accept:u8]   (0=decline/cancel, 1=accept)
    0x2A PARTY_CHAT   [0x2A][preset_id:u8][text_len:u8][ascii...]
    0x2B BACK_TO_LOBBY[0x2B]
    0x30 INPUT        [0x30][step:u16le][ctrl:u16le] (Lockstep 2P input)

  Server -> Client:
    0x81 HELLO_OK     [0x81][rom_count:u8][room_count:u8][sys_count:u8]
    0x90 ROM_LIST     [0x90][total:u8][start_idx:u8][count:u8]
                      + count * ([rom_idx:u8][size:u32le][crc32:u32le][name:12B]) (21 B each, <=6/pkt)
    0x91 ROM_DATA     [0x91][rom_idx:u8][offset:u32le][bytes...] (<=192 B)
    0x92 SYS_ROM_DATA [0x92][status:u8][total_size:u32le][offset:u32le][bytes...] (status: 0=OK, 1=NOT_FOUND)
    0xA0 ROOM_LIST    [0xA0][count:u8]
                      + count * ([room_id:u8][players:u8][size:u32le][crc32:u32le][name:12B]) (22 B each, <=8/pkt)
    0xA1 ROOM_JOINED  [0xA1][status:u8][room_id:u8][seat:u8][size:u32le][crc32:u32le][name:12B]
                      status: 0=OK, 1=NOT_FOUND, 2=FULL, 3=BAD
    0xA2 PEER_JOINED  [0xA2][room_id:u8]
    0xA3 PEER_LEFT    [0xA3][reason:u8]
    0xA4 ROM_REQ      [0xA4][offset:u32le] (to Owner: send next chunk at offset)
    0xA5 ROM_CHUNK    [0xA5][offset:u32le][bytes...] (to Peer)
    0xA6 MATCH_START  [0xA6][seat:u8][seed:u32le]
    0xA7 PEER_ROMS    [0xA7][seat:u8][flags:u8][count:u8] + count*([idx:u8][size:u32le][crc32:u32le][name:12B])
    0xA8 GAME_PROPOSED[0xA8][by_seat:u8][source:u8][rom_idx:u8][size:u32le][crc32:u32le][name:12B]
    0xA9 GAME_VOTE    [0xA9][by_seat:u8][accept:u8]
    0xAA GAME_LOCKED  [0xAA][source:u8][rom_idx:u8][owner_seat:u8][size:u32le][crc32:u32le][name:12B]
    0xAB PARTY_CHAT   [0xAB][seat:u8][preset_id:u8][text_len:u8][ascii...]
    0xAC LOBBY_RETURN [0xAC][by_seat:u8]
    0xB0 STEP_INPUTS  [0xB0][step:u16le][p1_ctrl:u16le][p2_ctrl:u16le]
"""
import argparse
import base64
import collections
import hashlib
import hmac
import os
import pathlib
import random
import select
import signal
import socket
import struct
import sys
import threading
import time
import zlib

# ---- UMX1 Wire Constants (must match un_mux_core.h / browser_uart.inc) ----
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

UMX_SVC_EMUNET = 0x09

# Public UzeNet Emulator Hub UMX1 credentials (public service like UzeNet Radio/Tube)
DEFAULT_SID = 0x55454D55  # "UEMU"
DEFAULT_KEY = bytes((0x45 + i * 7) & 0xFF for i in range(32))

WS_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"

# ---- Application Protocol Opcodes ----
C_HELLO = 0x01
C_LIST_ROMS = 0x10
C_GET_ROM = 0x11
C_GET_SYS_ROM = 0x12
C_LIST_ROOMS = 0x20
C_CREATE_ROOM = 0x21
C_JOIN_ROOM = 0x22
C_LEAVE_ROOM = 0x23
C_ROM_STATUS = 0x24
C_ROM_CHUNK = 0x25
C_ROM_ACK = 0x26
C_PEER_ROMS = 0x27
C_PROPOSE_GAME = 0x28
C_VOTE_GAME = 0x29
C_PARTY_CHAT = 0x2A
C_BACK_TO_LOBBY = 0x2B
C_START_MATCH = 0x2C
C_VOICE_FRAME = 0x2D
C_INPUT = 0x30

S_HELLO_OK = 0x81
S_ROM_LIST = 0x90
S_ROM_DATA = 0x91
S_SYS_ROM_DATA = 0x92
S_ROOM_LIST = 0xA0
S_ROOM_JOINED = 0xA1
S_PEER_JOINED = 0xA2
S_PEER_LEFT = 0xA3
S_ROM_REQ = 0xA4
S_ROM_CHUNK = 0xA5
S_MATCH_START = 0xA6
S_PEER_ROMS = 0xA7
S_GAME_PROPOSED = 0xA8
S_GAME_VOTE = 0xA9
S_GAME_LOCKED = 0xAA
S_PARTY_CHAT = 0xAB
S_LOBBY_RETURN = 0xAC
S_VOICE_FRAME = 0xAD
S_STEP_INPUTS = 0xB0
S_STEP_INPUTS_N = 0xB1

MAX_ROM_CHUNK = 192
MAX_ROM_BYTES = 65536
VALID_PLATFORMS = {
    "intv", "coleco", "atom", "pet", "a2600", "prion", "alchem", "vectrex",
    "coco", "a800", "spec", "apple2", "cpc", "msx", "c64", "vic20", "sms",
    "nes", "a7800", "ti86", "ti89", "hp48", "casio", "g850", "pv1000",
    "gb", "bbc", "zx81", "c16", "sg1000", "supervision", "channelf",
    "studio2", "chip8", "vmu", "microvision",
    "advvis", "creativision", "arcadia", "apf1000", "rx78",
    "oric", "cosmac1802",
}
VALID_EXTS = {
    ".bin", ".int", ".rom", ".atm", ".prg", ".d64", ".a26", ".vec", ".ccc",
    ".a8", ".car", ".xex", ".spx", ".sna", ".tap", ".a2", ".cpx", ".cpr",
    ".mx1", ".crt", ".a0", ".sms", ".gg", ".sg", ".nes", ".a78", ".86p",
    ".85s", ".85p", ".8xp", ".83p", ".82p", ".73p", ".89z", ".9xz", ".89p",
    ".ch8", ".sc8", ".c8", ".cat", ".bas", ".fxi", ".g85", ".pv1",
    ".gb", ".gbc", ".md", ".md1", ".md2", ".duck", ".ssd", ".bbc", ".p",
    ".p81", ".81", ".c16", ".p00", ".sc", ".sf7", ".sv", ".chf", ".st2",
    ".vms", ".mv", ".adv", ".vip", ".mpt", ".vis", ".t18", ".nan", ".a52", ".xeg",
}
SYSTEM_ROMS: dict[str, set[str]] = {
    "intv": {"EXEC.BIN", "GROM.BIN"},
    "coleco": {"COLECO.ROM"},
    "atom": {"ABASIC.ROM", "AKERNEL.ROM", "AFLOAT.ROM", "ATOM.ROM"},
    "vectrex": {"BIOS.BIN", "EXEC.BIN"},
    "coco": {"BASIC.ROM", "EXTBAS.ROM"},
    "a800": {"ATARIXL.ROM", "ATARIBAS.ROM", "5200.ROM"},
    "apple2": {"APPLE2.ROM"},
    "msx": {"MSX.ROM", "MSX1.ROM"},
    "bbc": {"OS12.ROM", "BASIC2.ROM"},
    "zx81": {"ZX81.ROM"},
    "c16": {"C16KERN.ROM", "C16BAS.ROM"},
    "c64": {"KERNAL.ROM", "BASIC.ROM", "CHAR.ROM"},
    "vic20": {"KERNAL.ROM", "BASIC.ROM", "CHAR.ROM"},
    "sms": {"BIOS.SMS"},
    "ti86": {"TI86.ROM", "TI85.ROM", "TI83PLUS.ROM", "TI84PLUS.ROM", "TI83.ROM", "TI82.ROM", "TI73.ROM", "TI81.ROM"},
    "ti89": {"TI89.ROM", "TI89T.ROM", "TI92P.ROM"},
    "hp48": {"HP48GX.ROM", "HP48G.ROM", "HP48SX.ROM"},
    "g850": {"G850V.ROM", "G850VS.ROM"},
    "advvis": {"ADVBIOS.ROM"},
    "creativision": {"BIOS.ROM"},
    "apf1000": {"APFBIOS.ROM"},
    "oric": {"BASIC10.ROM", "BASIC11B.ROM"},
    "cosmac1802": {"VIP.ROM", "STUDIO2.ROM", "MPT02.ROM", "TELMAC.ROM", "NANO.ROM"},
}


def ur_mac(key: bytes, domain: int, body: bytes) -> bytes:
    return hmac.new(key, bytes([domain]) + body, hashlib.sha256).digest()[:16]


def pack_name12(name: str) -> bytes:
    clean = "".join(c for c in name.upper() if 0x20 <= ord(c) <= 0x7E)[:12]
    return clean.encode("ascii").ljust(12, b"\x00")


def unpack_name12(raw: bytes) -> str:
    return raw[:12].split(b"\x00", 1)[0].decode("ascii", "ignore").strip()


class PublicRomCatalog:
    """Loads public ROMs (<root>/<platform>/) and optional system/BIOS ROMs (<root>/<platform>/ or /sys/)."""

    def __init__(self, root_dir: pathlib.Path):
        self.root_dir = root_dir
        self._lock = threading.Lock()
        self._cache: dict[str, tuple[float, list[dict]]] = {}
        self._sys_cache: dict[str, tuple[float, dict[str, bytes]]] = {}

    def list_platform(self, platform: str) -> list[dict]:
        if platform not in VALID_PLATFORMS:
            return []
        pdir = self.root_dir / platform
        sys_names = SYSTEM_ROMS.get(platform, set())
        now = time.monotonic()
        with self._lock:
            cached = self._cache.get(platform)
            if cached and (now - cached[0]) < 5.0:
                return cached[1]
            entries: list[dict] = []
            if pdir.is_dir():
                for fp in sorted(pdir.iterdir(), key=lambda p: p.name.upper()):
                    if not fp.is_file() or fp.suffix.lower() not in VALID_EXTS:
                        continue
                    if fp.name.upper() in sys_names:
                        continue
                    try:
                        data = fp.read_bytes()
                    except OSError:
                        continue
                    if not data or len(data) > MAX_ROM_BYTES:
                        continue
                    entries.append({
                        "name": fp.name.upper()[:12],
                        "name12": pack_name12(fp.name),
                        "size": len(data),
                        "crc32": zlib.crc32(data) & 0xFFFFFFFF,
                        "data": data,
                    })
                    if len(entries) >= 32:
                        break
            self._cache[platform] = (now, entries)
            return entries

    def list_sys_roms(self, platform: str) -> dict[str, bytes]:
        if platform not in VALID_PLATFORMS:
            return {}
        pdir = self.root_dir / platform
        sdir = pdir / "sys"
        sys_names = SYSTEM_ROMS.get(platform, set())
        now = time.monotonic()
        with self._lock:
            cached = self._sys_cache.get(platform)
            if cached and (now - cached[0]) < 5.0:
                return cached[1]
            out: dict[str, bytes] = {}
            if pdir.is_dir():
                for fp in sorted(pdir.iterdir(), key=lambda p: p.name.upper()):
                    up = fp.name.upper()
                    if not fp.is_file() or up not in sys_names:
                        continue
                    try:
                        data = fp.read_bytes()
                    except OSError:
                        continue
                    if data and len(data) <= MAX_ROM_BYTES:
                        out[up] = data
            if sdir.is_dir():
                for fp in sorted(sdir.iterdir(), key=lambda p: p.name.upper()):
                    if not fp.is_file() or fp.suffix.lower() not in VALID_EXTS:
                        continue
                    try:
                        data = fp.read_bytes()
                    except OSError:
                        continue
                    if data and len(data) <= MAX_ROM_BYTES:
                        out[fp.name.upper()] = data
            self._sys_cache[platform] = (now, out)
            return out

    def get_sys_rom(self, platform: str, name: str) -> bytes | None:
        clean = name.strip().upper()
        if not clean or "/" in clean or "\\" in clean or ".." in clean:
            return None
        return self.list_sys_roms(platform).get(clean)


class ClientSession:
    """Transport-agnostic client handle (UDP or WebSocket)."""

    def __init__(self, cid: int, send_fn, label: str):
        self.cid = cid
        self.send_fn = send_fn  # send_fn(payload: bytes)
        self.label = label
        self.platform = "intv"
        self.room_id: int | None = None
        self.seat: int = 0
        self.last_seen = time.monotonic()

    def send(self, payload: bytes):
        self.send_fn(payload)


class Room:
    def __init__(self, room_id: int, platform: str, host: ClientSession,
                 rom_name: str, rom_size: int, rom_crc32: int, max_players: int = 2):
        self.room_id = room_id
        self.platform = platform
        self.max_players = max(2, min(8, int(max_players)))
        self.active_players = 2
        self.seats: list[ClientSession | None] = [None] * self.max_players
        self.seats[0] = host
        self.is_party = (rom_size == 0)
        self.rom_name = rom_name
        self.rom_name12 = pack_name12(rom_name)
        self.rom_size = rom_size
        self.rom_crc32 = rom_crc32
        self.rom_source = 0 if self.is_party else 1  # 0=public, 1=seat0 SD, 2=seat1 SD
        self.rom_idx = 0
        self.rom_owner = 0xFF if self.is_party else 0  # 0 or 1 for SD transfer, 0xFF for public/none
        self.ready = [False] * self.max_players
        if not self.is_party:
            self.ready[0] = True
        self.need_rom = [False] * self.max_players
        self.seat_roms: list[list[tuple[int, int, int, bytes]]] = [[] for _ in range(self.max_players)]
        self.proposal: dict | None = None
        self.started = False
        self.seed = random.getrandbits(32) or 0x12345678
        self.pending_inputs: dict[int, list[int | None]] = {}
        self.completed_inputs: collections.OrderedDict[int, bytes] = collections.OrderedDict()
        self.created_at = time.monotonic()

    def player_count(self) -> int:
        return sum(1 for s in self.seats if s is not None)

    def encode_peer_roms_pkts(self, seat: int) -> list[bytes]:
        items = self.seat_roms[seat]
        if not items:
            return [bytes([S_PEER_ROMS, seat, 1, 0])]
        pkts: list[bytes] = []
        for off in range(0, len(items), 8):
            chunk = items[off:off + 8]
            flags = 1 if off == 0 else 0
            buf = bytearray([S_PEER_ROMS, seat, flags, len(chunk)])
            for idx, sz, crc, name12 in chunk:
                buf.append(idx & 0xFF)
                buf.extend(struct.pack("<II", sz, crc))
                buf.extend(name12)
            pkts.append(bytes(buf))
        return pkts


class EmuNetHub:
    """Thread-safe shared hub for public ROM browsing, rooms, ROM transfer, and 2P lockstep."""

    def __init__(self, catalog: PublicRomCatalog):
        self.catalog = catalog
        self.lock = threading.Lock()
        self.rooms: dict[int, Room] = {}
        self.next_room_id = 1
        self.next_cid = 1

    def new_client(self, send_fn, label: str) -> ClientSession:
        with self.lock:
            cid = self.next_cid
            self.next_cid += 1
        return ClientSession(cid, send_fn, label)

    def _leave_room_locked(self, client: ClientSession, reason: int = 1):
        rid = client.room_id
        if rid is None:
            return
        client.room_id = None
        room = self.rooms.get(rid)
        if not room:
            return
        left_seat = client.seat
        for i in range(len(room.seats)):
            if room.seats[i] is client:
                room.seats[i] = None
                room.ready[i] = False
        rem = [s for s in room.seats if s is not None]
        if room.max_players <= 2 or not rem or (not room.started and room.seats[0] is None):
            for other in rem:
                other.room_id = None
                try:
                    other.send(bytes([S_PEER_LEFT, reason, left_seat & 0xFF]))
                except Exception:
                    pass
            self.rooms.pop(rid, None)
        else:
            # Multi-player room (3..8P): keep room alive for remaining players!
            for other in rem:
                try:
                    other.send(bytes([S_PEER_LEFT, reason, left_seat & 0xFF]))
                except Exception:
                    pass

    def disconnect(self, client: ClientSession):
        with self.lock:
            self._leave_room_locked(client, reason=2)

    def handle_app_payload(self, client: ClientSession, pl: bytes):
        client.last_seen = time.monotonic()
        if not pl:
            return
        op = pl[0]

        if op == C_HELLO:
            if len(pl) >= 2:
                plen = pl[1]
                plat = pl[2:2 + plen].decode("ascii", "ignore").lower()
                if plat in VALID_PLATFORMS:
                    client.platform = plat
            roms = self.catalog.list_platform(client.platform)
            sys_roms = self.catalog.list_sys_roms(client.platform)
            with self.lock:
                open_rooms = sum(
                    1 for r in self.rooms.values()
                    if r.platform == client.platform and not r.started
                )
            client.send(bytes([S_HELLO_OK, len(roms), min(open_rooms, 255), min(len(sys_roms), 255)]))
            return

        if op == C_LIST_ROMS:
            start = pl[1] if len(pl) >= 2 else 0
            roms = self.catalog.list_platform(client.platform)
            total = len(roms)
            chunk = roms[start:start + 6]
            out = bytearray([S_ROM_LIST, total, start, len(chunk)])
            for i, entry in enumerate(chunk):
                out.append(start + i)
                out.extend(struct.pack("<II", entry["size"], entry["crc32"]))
                out.extend(entry["name12"])
            client.send(bytes(out))
            return

        if op == C_GET_ROM and len(pl) >= 8:
            rom_idx = pl[1]
            offset, req_len = struct.unpack_from("<IH", pl, 2)
            roms = self.catalog.list_platform(client.platform)
            if rom_idx >= len(roms):
                client.send(struct.pack("<BBI", S_ROM_DATA, rom_idx, offset))
                return
            data = roms[rom_idx]["data"]
            n = min(req_len, MAX_ROM_CHUNK)
            slice_bytes = data[offset:offset + n] if offset < len(data) else b""
            client.send(struct.pack("<BBI", S_ROM_DATA, rom_idx, offset) + slice_bytes)
            return

        if op == C_GET_SYS_ROM and len(pl) >= 2:
            nlen = pl[1]
            if len(pl) < 2 + nlen + 6 or nlen == 0 or nlen > 32:
                client.send(struct.pack("<BBII", S_SYS_ROM_DATA, 1, 0, 0))
                return
            rname = pl[2:2 + nlen].decode("ascii", "ignore")
            offset, req_len = struct.unpack_from("<IH", pl, 2 + nlen)
            data = self.catalog.get_sys_rom(client.platform, rname)
            if data is None:
                client.send(struct.pack("<BBII", S_SYS_ROM_DATA, 1, 0, offset))
                return
            n = min(req_len, MAX_ROM_CHUNK)
            slice_bytes = data[offset:offset + n] if offset < len(data) else b""
            client.send(struct.pack("<BBII", S_SYS_ROM_DATA, 0, len(data), offset) + slice_bytes)
            return

        if op == C_LIST_ROOMS:
            with self.lock:
                avail = [
                    r for r in self.rooms.values()
                    if r.platform == client.platform and not r.started
                    and r.seats[0] is not None and r.player_count() < r.max_players
                ][:8]
                out = bytearray([S_ROOM_LIST, len(avail)])
                for r in avail:
                    players = r.player_count()
                    out.extend(struct.pack("<BBII", r.room_id, players, r.rom_size, r.rom_crc32))
                    out.extend(r.rom_name12)
            client.send(bytes(out))
            return

        if op == C_CREATE_ROOM and len(pl) >= 21:
            rom_size, rom_crc32 = struct.unpack_from("<II", pl, 1)
            rom_name = unpack_name12(pl[9:21]) or ("PARTY LOBBY" if rom_size == 0 else "CART.BIN")
            max_pl = pl[21] if len(pl) >= 22 and 2 <= pl[21] <= 8 else 2
            if rom_size > MAX_ROM_BYTES:
                client.send(struct.pack("<BBBBII", S_ROOM_JOINED, 3, 0, 0, 0, 0) + pack_name12(""))
                return
            with self.lock:
                self._leave_room_locked(client, reason=1)
                # Allocate free room_id 1..250
                rid = None
                for _ in range(250):
                    cand = self.next_room_id
                    self.next_room_id = (self.next_room_id % 250) + 1
                    if cand not in self.rooms:
                        rid = cand
                        break
                if rid is None:
                    client.send(struct.pack("<BBBBII", S_ROOM_JOINED, 2, 0, 0, 0, 0) + pack_name12(""))
                    return
                room = Room(rid, client.platform, client, rom_name, rom_size, rom_crc32, max_players=max_pl)
                self.rooms[rid] = room
                client.room_id = rid
                client.seat = 0
            kind = "PARTY" if room.is_party else f"{rom_name} ({rom_size} B, max={max_pl}P, crc={rom_crc32:08x})"
            print(f"[EMUNET] Room #{rid} created ({client.platform}): {kind} by {client.label}", flush=True)
            client.send(
                struct.pack("<BBBBII", S_ROOM_JOINED, 0, rid, 0, rom_size, rom_crc32) + room.rom_name12
            )
            return

        if op == C_JOIN_ROOM and len(pl) >= 2:
            rid = pl[1]
            extra_to_cli: list[bytes] = []
            notify_peers: list[tuple[ClientSession, bytes]] = []
            with self.lock:
                self._leave_room_locked(client, reason=1)
                room = self.rooms.get(rid)
                if not room or room.platform != client.platform or room.seats[0] is None:
                    client.send(struct.pack("<BBBBII", S_ROOM_JOINED, 1, rid, 0, 0, 0) + pack_name12(""))
                    return
                free_seat = None
                for si in range(1, room.max_players):
                    if room.seats[si] is None:
                        free_seat = si
                        break
                if free_seat is None or room.started:
                    client.send(struct.pack("<BBBBII", S_ROOM_JOINED, 2, rid, 0, 0, 0) + pack_name12(""))
                    return
                room.seats[free_seat] = client
                room.ready[free_seat] = False
                room.need_rom[free_seat] = False
                client.room_id = rid
                client.seat = free_seat
                pcount = room.player_count()
                join_msg = struct.pack(
                    "<BBBBII", S_ROOM_JOINED, 0, rid, free_seat, room.rom_size, room.rom_crc32
                ) + room.rom_name12
                if room.max_players == 2 and room.seat_roms[0]:
                    extra_to_cli = room.encode_peer_roms_pkts(0)
                peer_msg = bytes([S_PEER_JOINED, rid, pcount])
                for si, peer in enumerate(room.seats):
                    if peer is not None and peer is not client:
                        notify_peers.append((peer, peer_msg))
            print(f"[EMUNET] Room #{rid} seat {free_seat} joined by {client.label} ({pcount}/{room.max_players}P)", flush=True)
            client.send(join_msg)
            for peer, msg in notify_peers:
                peer.send(msg)
            for pkt in extra_to_cli:
                client.send(pkt)
            return

        if op == C_LEAVE_ROOM:
            with self.lock:
                self._leave_room_locked(client, reason=1)
            return

        if op == C_ROM_STATUS and len(pl) >= 2:
            status = pl[1]
            to_send: list[tuple[ClientSession, bytes]] = []
            with self.lock:
                room = self.rooms.get(client.room_id) if client.room_id else None
                if not room:
                    return
                owner = room.rom_owner
                if status == 0 and owner in (0, 1) and client.seat != owner:
                    room.need_rom[client.seat] = True
                    if room.seats[owner] is not None and room.ready[owner]:
                        to_send.append((room.seats[owner], struct.pack("<BI", S_ROM_REQ, 0)))
                elif status == 1:
                    if len(pl) >= 10 and owner == client.seat:
                        rsz, rcrc = struct.unpack_from("<II", pl, 2)
                        if 0 < rsz <= MAX_ROM_BYTES:
                            room.rom_size = rsz
                            room.rom_crc32 = rcrc
                    room.ready[client.seat] = True
                    room.need_rom[client.seat] = False
                    other_seat = 1 - client.seat
                    # If owner just staged an SD ROM whose size wasn't known at lock time, notify peer with exact size+CRC
                    if len(pl) >= 10 and owner == client.seat and room.seats[other_seat] is not None and not room.ready[other_seat]:
                        meta = struct.pack(
                            "<BBBBII", S_GAME_LOCKED, room.rom_source, room.rom_idx,
                            owner, room.rom_size, room.rom_crc32
                        ) + room.rom_name12
                        to_send.append((room.seats[other_seat], meta))
                    # If owner just finished loading SD ROM while receiver was waiting, kick off transfer!
                    if owner == client.seat and room.need_rom[other_seat] and room.seats[other_seat] is not None:
                        to_send.append((client, struct.pack("<BI", S_ROM_REQ, 0)))
                    elif room.max_players == 2 and room.seats[0] and room.seats[1] and room.ready[0] and room.ready[1] and not room.started:
                        room.started = True
                        room.active_players = 2
                        room.pending_inputs.clear()
                        room.completed_inputs.clear()
                        to_send.append((room.seats[0], struct.pack("<BBIB", S_MATCH_START, 0, room.seed, 2)))
                        to_send.append((room.seats[1], struct.pack("<BBIB", S_MATCH_START, 1, room.seed, 2)))
                        print(f"[EMUNET] Room #{room.room_id} MATCH START (2P, seed={room.seed:08x})", flush=True)
                    elif room.max_players > 2 and room.player_count() == room.max_players and all(room.ready) and not room.started:
                        room.started = True
                        room.active_players = room.max_players
                        room.pending_inputs.clear()
                        room.completed_inputs.clear()
                        for si, peer in enumerate(room.seats):
                            if peer is not None:
                                to_send.append((peer, struct.pack("<BBIB", S_MATCH_START, si, room.seed, room.active_players)))
                        print(f"[EMUNET] Room #{room.room_id} MATCH START ({room.active_players}P, seed={room.seed:08x})", flush=True)
            for peer, msg in to_send:
                peer.send(msg)
            return

        if op == C_START_MATCH:
            # Host starts a 2..8P room immediately with all currently seated players!
            to_send = []
            with self.lock:
                room = self.rooms.get(client.room_id) if client.room_id else None
                if room and client.seat == 0 and not room.started and room.player_count() >= 2:
                    # Compact seats tightly 0..N-1 so lockstep slots have zero gaps
                    active = [p for p in room.seats if p is not None]
                    n = len(active)
                    room.seats = active + [None] * (room.max_players - n)
                    room.active_players = n
                    room.started = True
                    room.pending_inputs.clear()
                    room.completed_inputs.clear()
                    for si, peer in enumerate(active):
                        peer.seat = si
                        to_send.append((peer, struct.pack("<BBIB", S_MATCH_START, si, room.seed, n)))
                    print(f"[EMUNET] Room #{room.room_id} MATCH START ({n}P host-launched, seed={room.seed:08x})", flush=True)
            for peer, msg in to_send:
                peer.send(msg)
            return

        if op == C_ROM_CHUNK and len(pl) >= 5:
            # Owner -> Peer ROM chunk (supports both P1->P2 and P2->P1!)
            offset = struct.unpack_from("<I", pl, 1)[0]
            chunk_data = pl[5:5 + MAX_ROM_CHUNK]
            target = None
            with self.lock:
                room = self.rooms.get(client.room_id) if client.room_id else None
                if room and room.rom_owner == client.seat:
                    other = room.seats[1 - client.seat]
                    if other is not None:
                        target = other
            if target is not None:
                target.send(struct.pack("<BI", S_ROM_CHUNK, offset) + chunk_data)
            return

        if op == C_ROM_ACK and len(pl) >= 5:
            # Peer -> Owner flow-control request for next chunk offset
            next_off = struct.unpack_from("<I", pl, 1)[0]
            target = None
            with self.lock:
                room = self.rooms.get(client.room_id) if client.room_id else None
                if room and room.rom_owner in (0, 1) and client.seat != room.rom_owner:
                    owner_cli = room.seats[room.rom_owner]
                    if owner_cli is not None:
                        target = owner_cli
            if target is not None:
                target.send(struct.pack("<BI", S_ROM_REQ, next_off))
            return

        if op == C_PEER_ROMS and len(pl) >= 3:
            flags, cnt = pl[1], pl[2]
            entries: list[tuple[int, int, int, bytes]] = []
            pos = 3
            for _ in range(min(cnt, 8)):
                if pos + 21 > len(pl):
                    break
                ridx = pl[pos]
                rsz, rcrc = struct.unpack_from("<II", pl, pos + 1)
                rname12 = pl[pos + 9:pos + 21]
                entries.append((ridx, rsz, rcrc, rname12))
                pos += 21
            to_send: list[tuple[ClientSession, bytes]] = []
            with self.lock:
                room = self.rooms.get(client.room_id) if client.room_id else None
                if not room or room.started:
                    return
                if flags & 1:
                    room.seat_roms[client.seat] = []
                for ent in entries:
                    if len(room.seat_roms[client.seat]) < 16:
                        room.seat_roms[client.seat].append(ent)
                other = room.seats[1 - client.seat]
                if other is not None:
                    buf = bytearray([S_PEER_ROMS, client.seat, flags, len(entries)])
                    for ridx, rsz, rcrc, rname12 in entries:
                        buf.append(ridx & 0xFF)
                        buf.extend(struct.pack("<II", rsz, rcrc))
                        buf.extend(rname12)
                    to_send.append((other, bytes(buf)))
            for peer, msg in to_send:
                peer.send(msg)
            return

        if op == C_PROPOSE_GAME and len(pl) >= 23:
            source, ridx = pl[1], pl[2]
            rsz, rcrc = struct.unpack_from("<II", pl, 3)
            rname12 = pl[11:23]
            if source == 0:
                roms = self.catalog.list_platform(client.platform)
                if ridx >= len(roms):
                    return
                rsz = roms[ridx]["size"]
                rcrc = roms[ridx]["crc32"]
                rname12 = roms[ridx]["name12"]
            elif source not in (1, 2):
                return
            to_send = []
            with self.lock:
                room = self.rooms.get(client.room_id) if client.room_id else None
                if not room or room.started or not room.seats[0] or not room.seats[1]:
                    return
                # If peer already proposed this exact same game -> instant lock-in!
                cur = room.proposal
                if (cur is not None and cur["by"] != client.seat and
                        cur["source"] == source and cur["idx"] == ridx and
                        cur["size"] == rsz and cur["crc"] == rcrc):
                    owner = 0xFF if source == 0 else (source - 1)
                    room.rom_source = source
                    room.rom_idx = ridx
                    room.rom_owner = owner
                    room.rom_size = rsz
                    room.rom_crc32 = rcrc
                    room.rom_name12 = rname12
                    room.rom_name = unpack_name12(rname12)
                    room.ready = [False, False]
                    room.need_rom = [False, False]
                    room.proposal = None
                    locked = struct.pack("<BBBBII", S_GAME_LOCKED, source, ridx, owner, rsz, rcrc) + rname12
                    to_send.append((room.seats[0], locked))
                    to_send.append((room.seats[1], locked))
                else:
                    room.proposal = {
                        "by": client.seat, "source": source, "idx": ridx,
                        "size": rsz, "crc": rcrc, "name12": rname12,
                    }
                    msg = struct.pack("<BBBBII", S_GAME_PROPOSED, client.seat, source, ridx, rsz, rcrc) + rname12
                    to_send.append((room.seats[0], msg))
                    to_send.append((room.seats[1], msg))
            for peer, msg in to_send:
                peer.send(msg)
            return

        if op == C_VOTE_GAME and len(pl) >= 2:
            accept = 1 if pl[1] else 0
            to_send = []
            with self.lock:
                room = self.rooms.get(client.room_id) if client.room_id else None
                if not room or room.started or room.proposal is None:
                    return
                prop = room.proposal
                if accept == 0:
                    room.proposal = None
                    msg = bytes([S_GAME_VOTE, client.seat, 0])
                    if room.seats[0]:
                        to_send.append((room.seats[0], msg))
                    if room.seats[1]:
                        to_send.append((room.seats[1], msg))
                elif accept == 1 and prop["by"] != client.seat and room.seats[0] and room.seats[1]:
                    src = prop["source"]
                    owner = 0xFF if src == 0 else (src - 1)
                    room.rom_source = src
                    room.rom_idx = prop["idx"]
                    room.rom_owner = owner
                    room.rom_size = prop["size"]
                    room.rom_crc32 = prop["crc"]
                    room.rom_name12 = prop["name12"]
                    room.rom_name = unpack_name12(prop["name12"])
                    room.ready = [False, False]
                    room.need_rom = [False, False]
                    room.proposal = None
                    locked = struct.pack("<BBBBII", S_GAME_LOCKED, src, prop["idx"], owner, prop["size"], prop["crc"]) + prop["name12"]
                    to_send.append((room.seats[0], locked))
                    to_send.append((room.seats[1], locked))
                    print(f"[EMUNET] Room #{room.room_id} GAME LOCKED: {room.rom_name} (src={src}, owner={owner})", flush=True)
            for peer, msg in to_send:
                peer.send(msg)
            return

        if op == C_PARTY_CHAT and len(pl) >= 3:
            preset_id = pl[1]
            tlen = min(pl[2], 24, len(pl) - 3)
            txt = bytes(b for b in pl[3:3 + tlen] if 0x20 <= b <= 0x7E)
            to_send = []
            with self.lock:
                room = self.rooms.get(client.room_id) if client.room_id else None
                if not room:
                    return
                msg = bytes([S_PARTY_CHAT, client.seat, preset_id, len(txt)]) + txt
                for s in room.seats:
                    if s:
                        to_send.append((s, msg))
            for peer, msg in to_send:
                peer.send(msg)
            return

        if op == C_VOICE_FRAME and len(pl) >= 2:
            flags = pl[1]
            vdata = pl[2:58]  # up to 56 B IMA-ADPCM4 (112 samples @ 3933 Hz = 28.5 ms)
            to_send = []
            with self.lock:
                room = self.rooms.get(client.room_id) if client.room_id else None
                if not room:
                    return
                msg = bytes([S_VOICE_FRAME, client.seat & 0xFF, flags]) + vdata
                for s in room.seats:
                    if s and s is not client:
                        to_send.append((s, msg))
            for peer, msg in to_send:
                peer.send(msg)
            return

        if op == C_BACK_TO_LOBBY:
            to_send = []
            with self.lock:
                room = self.rooms.get(client.room_id) if client.room_id else None
                if not room:
                    return
                room.started = False
                room.is_party = True
                room.ready = [False, False]
                room.need_rom = [False, False]
                room.proposal = None
                room.rom_owner = 0xFF
                room.rom_size = 0
                room.rom_crc32 = 0
                room.rom_name = "PARTY LOBBY"
                room.rom_name12 = pack_name12(room.rom_name)
                room.seed = random.getrandbits(32) or 0x12345678
                room.pending_inputs.clear()
                room.completed_inputs.clear()
                msg = bytes([S_LOBBY_RETURN, client.seat])
                if room.seats[0]:
                    to_send.append((room.seats[0], msg))
                if room.seats[1]:
                    to_send.append((room.seats[1], msg))
                print(f"[EMUNET] Room #{room.room_id} returned to Party Lobby by P{client.seat + 1}", flush=True)
            for peer, msg in to_send:
                peer.send(msg)
            return

        if op == C_INPUT and len(pl) >= 5:
            step, ctrl = struct.unpack_from("<HH", pl, 1)
            out_msgs: list[tuple[ClientSession, bytes]] = []
            with self.lock:
                room = self.rooms.get(client.room_id) if client.room_id else None
                if not room or not room.started:
                    return
                cached = room.completed_inputs.get(step)
                if cached is not None:
                    out_msgs.append((client, cached))
                else:
                    n = room.active_players
                    arr = room.pending_inputs.get(step)
                    if arr is None:
                        arr = [None] * n
                        room.pending_inputs[step] = arr
                    if client.seat < n:
                        arr[client.seat] = ctrl
                    # Auto-fill 0 for any departed seat so remaining players never stall
                    for si in range(n):
                        if room.seats[si] is None and arr[si] is None:
                            arr[si] = 0
                    if all(v is not None for v in arr):
                        if n == 2:
                            pkt = struct.pack("<BHHH", S_STEP_INPUTS, step, arr[0], arr[1])
                        else:
                            pkt = struct.pack("<BHB" + "H" * n, S_STEP_INPUTS_N, step, n, *arr)
                        del room.pending_inputs[step]
                        room.completed_inputs[step] = pkt
                        while len(room.completed_inputs) > 64:
                            room.completed_inputs.popitem(last=False)
                        if len(room.pending_inputs) > 64:
                            for old_k in list(room.pending_inputs.keys())[:32]:
                                room.pending_inputs.pop(old_k, None)
                        for si in range(n):
                            if room.seats[si] is not None:
                                out_msgs.append((room.seats[si], pkt))
            for peer, msg in out_msgs:
                peer.send(msg)
            return


# =========================================================================
# Transport 1: Multi-Client UMX1 HMAC-SHA256 UDP Server (ESP8266 & Desktop)
# =========================================================================
class UdpPeer:
    def __init__(self, addr, sid: int, key: bytes, sock: socket.socket, hub: EmuNetHub):
        self.addr = addr
        self.sid = sid
        self.key = key
        self.sock = sock
        self.tx_seq = 0
        self.rx_contig = 0
        self.stream_id = 0
        self.lock = threading.Lock()
        self.client = hub.new_client(self.send_app, f"udp:{addr[0]}:{addr[1]}")

    def send_umx(self, ptype: int, stream_id: int, flags: int, ext: int, payload: bytes = b""):
        with self.lock:
            self.tx_seq += 1
            hdr = struct.pack(
                HDR_FMT, b"UMX1", self.sid, self.tx_seq, self.rx_contig,
                ptype, stream_id, flags, ext, len(payload),
            )
            body = hdr + payload
            pkt = body + ur_mac(self.key, 1, body)
        try:
            self.sock.sendto(pkt, self.addr)
        except OSError:
            pass

    def send_app(self, payload: bytes):
        self.send_umx(UMX_DATA, self.stream_id, UMX_FLAG_UNRELIABLE, 0, payload)


class UmxUdpServer:
    def __init__(self, host: str, port: int, sid: int, key: bytes, hub: EmuNetHub):
        self.host, self.port = host, port
        self.sid, self.key = sid, key
        self.hub = hub
        self.stop_ev = threading.Event()
        self.peers: dict[tuple[str, int], UdpPeer] = {}
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind((host, port))
        self.sock.settimeout(0.25)

    def handle_packet(self, data: bytes, addr):
        if len(data) < HDR_SIZE + TAG_SIZE or data[:4] != b"UMX1":
            return
        _, sid, pkt_seq, _ack_seq, ptype, stream_id, flags, _ext, plen = struct.unpack(HDR_FMT, data[:HDR_SIZE])
        if sid != self.sid or plen > MAX_PAYLOAD or HDR_SIZE + plen + TAG_SIZE != len(data):
            return
        if not hmac.compare_digest(ur_mac(self.key, 0, data[:HDR_SIZE + plen]), data[HDR_SIZE + plen:]):
            return

        peer = self.peers.get(addr)
        if peer is None:
            peer = UdpPeer(addr, self.sid, self.key, self.sock, self.hub)
            self.peers[addr] = peer
        peer.client.last_seen = time.monotonic()
        if not (flags & UMX_FLAG_UNRELIABLE) and pkt_seq > peer.rx_contig:
            peer.rx_contig = pkt_seq
        payload = data[HDR_SIZE:HDR_SIZE + plen]

        if ptype == UMX_HELLO:
            self.hub.disconnect(peer.client)
            peer.tx_seq = 0
            peer.rx_contig = pkt_seq
            peer.send_umx(UMX_HELLO_OK, 0, UMX_FLAG_UNRELIABLE, 0)
        elif ptype == UMX_PING:
            peer.send_umx(UMX_PONG, 0, UMX_FLAG_UNRELIABLE, 0, payload)
        elif ptype == UMX_OPEN:
            peer.stream_id = stream_id
            peer.send_umx(UMX_OPEN_OK, stream_id, UMX_FLAG_UNRELIABLE, INIT_CREDITS)
        elif ptype == UMX_CLOSE:
            self.hub.disconnect(peer.client)
        elif ptype == UMX_DATA:
            if flags & UMX_FLAG_ACK_REQ:
                peer.send_umx(UMX_ACK, stream_id, UMX_FLAG_UNRELIABLE, 1)
            peer.stream_id = stream_id
            self.hub.handle_app_payload(peer.client, payload)

    def prune_idle(self):
        now = time.monotonic()
        stale = [addr for addr, p in self.peers.items() if (now - p.client.last_seen) > 45.0]
        for addr in stale:
            peer = self.peers.pop(addr, None)
            if peer:
                self.hub.disconnect(peer.client)

    def serve_forever(self):
        last_prune = time.monotonic()
        print(f"[EMUNET] UMX1 UDP listening on {self.host}:{self.port} (sid=0x{self.sid:08x})", flush=True)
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
# Transport 2: Browser WebSocket Bridge (matches cuzebox browser_uart.inc)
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
    def __init__(self, host: str, port: int, hub: EmuNetHub, max_clients: int = 32):
        self.host, self.port = host, port
        self.hub = hub
        self.max_clients = max_clients
        self.stop_ev = threading.Event()
        self.active = 0
        self.lock = threading.Lock()
        self.srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.srv.bind((host, port))
        self.srv.listen(32)
        self.srv.settimeout(0.5)

    def _handle_client(self, conn: socket.socket, addr):
        tx_lock = threading.Lock()
        stream_id_box = [0]

        def send_ev(sid: int, ev_type: int, flags: int, payload: bytes = b""):
            with tx_lock:
                try:
                    _ws_send_frame(conn, 0x02, bytes([sid, ev_type, flags]) + payload)
                except OSError:
                    pass

        client = self.hub.new_client(
            lambda pl: send_ev(stream_id_box[0], UMX_DATA, 0, pl),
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
                    if sub == 1:  # COPROC_UMX_OP_OPEN
                        stream_id_box[0] = sid
                        send_ev(sid, UMX_OPEN_OK, INIT_CREDITS)
                    elif sub == 2:  # COPROC_UMX_OP_CLOSE
                        self.hub.disconnect(client)
                    elif sub == 3:  # COPROC_UMX_OP_RESET
                        self.hub.disconnect(client)
                    elif sub == 4 and len(msg) >= 3:  # COPROC_UMX_OP_SEND
                        stream_id_box[0] = sid
                        self.hub.handle_app_payload(client, msg[3:])
        except Exception as exc:
            print(f"[EMUNET WS] client {addr} error: {exc}", flush=True)
        finally:
            self.hub.disconnect(client)
            try:
                conn.close()
            except OSError:
                pass
            with self.lock:
                self.active -= 1

    def serve_forever(self):
        print(f"[EMUNET] WebSocket listening on {self.host}:{self.port}", flush=True)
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
            t = threading.Thread(target=self._handle_client, args=(conn, addr), daemon=True)
            t.start()

    def close(self):
        self.stop_ev.set()
        try:
            self.srv.close()
        except OSError:
            pass


def main():
    ap = argparse.ArgumentParser(description="UzeNet Emulator Hub (UMX1 UDP + WebSocket)")
    ap.add_argument("--host", default="0.0.0.0", help="UDP bind host")
    ap.add_argument("--port", type=int, default=8448, help="UDP bind port (0=disable)")
    ap.add_argument("--ws-host", default="127.0.0.1", help="WebSocket bind host")
    ap.add_argument("--ws-port", type=int, default=8447, help="WebSocket bind port (0=disable)")
    ap.add_argument("--rom-dir", default="/var/lib/uzenet/emunet-roms", help="Public ROM root dir")
    args = ap.parse_args()

    catalog = PublicRomCatalog(pathlib.Path(args.rom_dir))
    hub = EmuNetHub(catalog)

    udp_srv = UmxUdpServer(args.host, args.port, DEFAULT_SID, DEFAULT_KEY, hub) if args.port > 0 else None
    ws_srv = UmxWsServer(args.ws_host, args.ws_port, hub) if args.ws_port > 0 else None

    def on_sig(_sig, _frame):
        if udp_srv:
            udp_srv.close()
        if ws_srv:
            ws_srv.close()

    signal.signal(signal.SIGINT, on_sig)
    signal.signal(signal.SIGTERM, on_sig)

    threads = []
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
            time.sleep(0.2)
    finally:
        if udp_srv:
            udp_srv.close()
        if ws_srv:
            ws_srv.close()


if __name__ == "__main__":
    main()
