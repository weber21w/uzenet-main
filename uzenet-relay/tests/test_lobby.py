#!/usr/bin/env python3
"""Emulator lobby tests: build uzenet-relay, run it and the WebSocket gateway
on loopback, and check lobby listing, filters, version checks and relaying
between a UDP client and a WebSocket (browser) client.

    python3 uzenet-relay/tests/test_lobby.py
"""
import base64
import os
import socket
import struct
import subprocess
import sys
import tempfile
import time
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RELAY_DIR = os.path.dirname(HERE)

MAGIC = 0x555A524C
HDR = struct.Struct("!IBBBBIIIHH")
CREATE, JOIN, HEARTBEAT, LEAVE, LIST, LOBBY_LIST_REQ, RELAY_DATA = 0x10, 0x11, 0x12, 0x13, 0x15, 0x16, 0x20
ROOM_CREATED, ROOM_JOINED, PEER_INFO, RELAY_FROM_PEER, LOBBY_LIST, ERROR = 0x30, 0x31, 0x32, 0x35, 0x38, 0x3F
PEER_LEFT = 0x33
PUBLIC, EMU_LOBBY, IN_PROGRESS = 0x10, 0x20, 0x40
ENTRY = struct.Struct("!8s16s48sI32sHBB32s")
CHAT_REQ, LOBBY_CHAT = 0x17, 0x39
CHAT_ENTRY = struct.Struct("!IHBx16s120s")
CHAT_FLAG_MATCH, CHAT_FLAG_WANTED = 0x01, 0x02
STREAM_DATA, SPECTATE_REQ, STREAM_ACK, SPECTATE_DATA = 0x1A, 0x1B, 0x3B, 0x3C
SPECTATE, STREAM_CHUNK = 0x80, 1024
HEARTBEAT_ACK, LIST_WATCHERS = 0x36, 0x04
PUNCH_OK, STATS_REQ, STATS, CHAT_ADMIN_REQ, CHAT_ADMIN = 0x14, 0x1E, 0x3E, 0x19, 0x3A
RANKINGS_REQ, RESULT_REPORT, RANKINGS = 0x1C, 0x1D, 0x3D
RANK_ENTRY = struct.Struct("!16sIIII")


def free_port(kind=socket.SOCK_DGRAM):
    s = socket.socket(socket.AF_INET, kind)
    s.bind(("127.0.0.1", 0))
    p = s.getsockname()[1]
    s.close()
    return p


def packet(ptype, payload=b"", sid=0, rid=0, flags=0):
    return HDR.pack(MAGIC, 1, ptype, flags, HDR.size, sid, rid, 0, len(payload), 0) + payload


def room_req(code="", crc=0, name="P", room_flags=PUBLIC | EMU_LOBBY, title="GAME", version=None, direct=1, note=None):
    base = struct.pack("!8sI16sBB2x", code.encode(), crc, name.encode(), direct, 1)
    if version is None:
        return base
    base += struct.pack("!B3x48s32s", room_flags, title.encode(), version.encode())
    if note is None:
        return base
    return base + struct.pack("!32s", note.encode())


def cstr(b):
    return b.split(b"\0", 1)[0].decode()


def parse(data):
    magic, ver, ptype, flags, hlen, sid, rid, seq, plen, _ = HDR.unpack_from(data)
    assert magic == MAGIC and hlen == HDR.size
    return ptype, flags, sid, rid, data[HDR.size:HDR.size + plen]


class UdpClient:
    def __init__(self, port):
        self.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.s.settimeout(2)
        self.addr = ("127.0.0.1", port)
        self.sid = 0
        self.rid = 0

    def send(self, ptype, payload=b""):
        self.s.sendto(packet(ptype, payload, self.sid, self.rid), self.addr)

    def recv(self, want=None):
        while True:
            ptype, flags, sid, rid, payload = parse(self.s.recv(2048))
            if want is None or ptype in want or ptype == ERROR:
                return ptype, flags, sid, rid, payload

    def enter(self, ptype, payload):
        self.send(ptype, payload)
        t, flags, sid, rid, p = self.recv({ROOM_CREATED, ROOM_JOINED})
        if t in (ROOM_CREATED, ROOM_JOINED):
            self.sid = struct.unpack_from("!I", p, 16)[0]
            self.rid = rid
            return t, cstr(p[:8])
        return t, p

    def close(self):
        if self.sid:
            self.send(LEAVE)
        self.s.close()


class WsClient:
    """Minimal masked-frame WebSocket client for the gateway."""

    def __init__(self, port, emscripten_port_msg=False, origin=None, host="lobby.example"):
        self.s = socket.create_connection(("127.0.0.1", port), timeout=2)
        key = base64.b64encode(os.urandom(16)).decode()
        extra = "Origin: %s\r\n" % origin if origin else ""
        self.s.sendall(("GET /emu_lobby/ws HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n%s"
                        "Sec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Protocol: binary\r\n\r\n"
                        % (host, extra, key)).encode())
        head = b""
        while b"\r\n\r\n" not in head:
            chunk = self.s.recv(1)
            if not chunk:
                break
            head += chunk
        self.status = int(head.split(b" ", 2)[1]) if head.startswith(b"HTTP/") else 0
        if self.status != 101:
            self.s.close()
            raise PermissionError(self.status)
        self.sid = 0
        self.rid = 0
        if emscripten_port_msg:
            self.raw(b"\xff\xff\xff\xffport\x12\x34")

    def raw(self, data):
        mask = os.urandom(4)
        n = len(data)
        head = struct.pack("!BB", 0x82, 0x80 | n) if n < 126 else struct.pack("!BBH", 0x82, 0x80 | 126, n)
        self.s.sendall(head + mask + bytes(b ^ mask[i & 3] for i, b in enumerate(data)))

    def send(self, ptype, payload=b""):
        self.raw(packet(ptype, payload, self.sid, self.rid))

    def _read(self, n):
        out = b""
        while len(out) < n:
            chunk = self.s.recv(n - len(out))
            if not chunk:
                raise EOFError
            out += chunk
        return out

    def recv(self, want=None):
        while True:
            b0, b1 = self._read(2)
            n = b1 & 0x7F
            if n == 126:
                n = struct.unpack("!H", self._read(2))[0]
            data = self._read(n)
            if b0 & 0x0F != 2:
                continue
            ptype, flags, sid, rid, payload = parse(data)
            if want is None or ptype in want or ptype == ERROR:
                return ptype, flags, sid, rid, payload

    enter = UdpClient.enter

    def close(self):
        self.s.close()


class LobbyTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp()
        subprocess.check_call(["make", "-s", "-C", RELAY_DIR])
        cls.port = free_port()
        cls.ws_port = free_port(socket.SOCK_STREAM)
        # Like the installed service: the local gateway is exempt from the per-address room limit.
        cls.relay = cls.start_relay(cls.port, "--gateway", "127.0.0.1")
        cls.ws = subprocess.Popen([sys.executable, os.path.join(RELAY_DIR, "uzenet-relay-ws.py"), "--port", str(cls.ws_port),
                                   "--relay-port", str(cls.port), "--allowed-origin", "https://partner.example"])
        for _ in range(50):
            try:
                socket.create_connection(("127.0.0.1", cls.ws_port), timeout=0.2).close()
                break
            except OSError:
                time.sleep(0.1)

    @classmethod
    def start_relay(cls, port, *extra):
        return subprocess.Popen([os.path.join(RELAY_DIR, "uzenet-relay"), "--bind", "127.0.0.1",
                                 "--port", str(port), "--state-dir", cls.tmp] + list(extra), stdout=subprocess.DEVNULL)

    @classmethod
    def tearDownClass(cls):
        cls.ws.terminate()
        cls.relay.terminate()
        cls.ws.wait()
        cls.relay.wait()

    def test_room_limit_per_address(self):
        port = free_port()
        relay = self.start_relay(port, "--max-rooms-per-ip", "2")
        clients = [UdpClient(port) for _ in range(3)]
        try:
            time.sleep(0.3)
            self.assertEqual(clients[0].enter(CREATE, room_req(version="v1"))[0], ROOM_CREATED)
            self.assertEqual(clients[1].enter(CREATE, room_req(version="v1"))[0], ROOM_CREATED)
            t, p = clients[2].enter(CREATE, room_req(version="v1"))
            self.assertEqual((t, struct.unpack_from("!H", p)[0]), (ERROR, 11))
            # A host opening a new room replaces its old one, so it is not refused.
            self.assertEqual(clients[1].enter(CREATE, room_req(version="v1"))[0], ROOM_CREATED)
            clients[0].close()
            clients[0] = UdpClient(port)
            time.sleep(0.2)
            self.assertEqual(clients[2].enter(CREATE, room_req(version="v1"))[0], ROOM_CREATED)
        finally:
            for c in clients:
                c.close()
            relay.terminate()
            relay.wait()

    def test_gateway_origin(self):
        for origin, host in (("https://lobby.example", "lobby.example"), ("https://partner.example", "lobby.example"),
                             (None, "lobby.example")):
            WsClient(self.ws_port, origin=origin, host=host).close()
        for origin in ("https://evil.example", "https://lobby.example.evil.example", "null"):
            with self.assertRaises(PermissionError) as ctx:
                WsClient(self.ws_port, origin=origin, host="lobby.example")
            self.assertEqual(ctx.exception.args[0], 403)

    def test_note(self):
        host = UdpClient(self.port)
        old = UdpClient(self.port)
        host.enter(CREATE, room_req(crc=0xBEEF, name="N", version="v9", note="best of 3\x01"))
        old.enter(CREATE, room_req(crc=0xBEEF, name="O", version="v9"))  # v3 request: no note
        watcher = UdpClient(self.port)
        _, entries = self.lobby(watcher, crc=0xBEEF, version="v9")
        self.assertEqual([(e["host"], e["note"]) for e in entries], [("N", "best of 3"), ("O", "")])
        for c in (host, old, watcher):
            c.close()

    def chat(self, client, after=0, name="", text="", wanted=False):
        """Returns (latest_id, [(id, name, text[, "match"|"wanted"])]) or ("error", code)."""
        client.send(CHAT_REQ, struct.pack("!I16s120sB3x", after, name.encode(), text.encode(), CHAT_FLAG_WANTED if wanted else 0))
        t, _, _, _, p = client.recv({LOBBY_CHAT})
        if t == ERROR:
            return "error", struct.unpack_from("!H", p)[0]
        latest, count = struct.unpack_from("!IB", p)
        self.assertEqual(len(p), 8 + count * CHAT_ENTRY.size)
        out = []
        for i in range(count):
            mid, age, mflags, mname, mtext = CHAT_ENTRY.unpack_from(p, 8 + i * CHAT_ENTRY.size)
            out.append((mid, cstr(mname), cstr(mtext)) + (("match",) if mflags & CHAT_FLAG_MATCH else ())
                       + (("wanted",) if mflags & CHAT_FLAG_WANTED else ()))
        return latest, out

    def admin(self, port, token, op, mid=0, minutes=0):
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.settimeout(2)
        s.sendto(packet(0x19, struct.pack("!64sB3xII", token.encode(), op, mid, minutes)), ("127.0.0.1", port))
        t, _, _, _, p = parse(s.recv(2048))
        s.close()
        return ("error", struct.unpack_from("!H", p)[0]) if t == ERROR else p.decode()

    def test_chat_moderation(self):
        port = free_port()
        words = os.path.join(self.tmp, "words.txt")
        token_file = os.path.join(self.tmp, "token")
        with open(words, "w") as f:
            f.write("# comment\nbadword\n")
        with open(token_file, "w") as f:
            f.write("0123456789abcdefTOKEN\n")
        relay = self.start_relay(port, "--chat-blocklist", words, "--admin-token-file", token_file)
        a, b = UdpClient(port), UdpClient(port)
        b.s.bind(("127.0.0.2", 0))
        try:
            time.sleep(0.3)
            # Blocked words, any case, in the text or the name.
            self.assertEqual(self.chat(a, name="Ann", text="you BadWord"), ("error", 14))
            self.assertEqual(self.chat(a, name="xbadwordx", text="hi"), ("error", 14))
            # The list is re-read when it changes.
            time.sleep(1.1)
            with open(words, "w") as f:
                f.write("other\n")
            self.assertEqual(self.chat(a, name="Ann", text="you badword")[0], 1)
            # Names: Ann is a's now; b cannot use it (any case), Player is anyone's.
            self.assertEqual(self.chat(b, name="ANN", text="I am Ann"), ("error", 15))
            self.assertEqual(self.chat(b, text="hello")[0], 2)
            # Game requests: one a minute.
            self.assertEqual(self.chat(b, after=2, name="Bo", text="MEGATRIS", wanted=True),
                             (3, [(3, "Bo", "wants to play MEGATRIS", "wanted")]))
            self.assertEqual(self.chat(b, name="Bo", text="TETRIS", wanted=True), ("error", 12))
            # Admin: a wrong token is refused; list shows senders.
            self.assertEqual(self.admin(port, "wrong-token-xxxxxxxx", 1), ("error", 14))
            listing = self.admin(port, "0123456789abcdefTOKEN", 1)
            self.assertIn("1 127.0.0.1 Ann: you badword", listing)
            self.assertIn("3 127.0.0.2 Bo: wants to play MEGATRIS", listing)
            # Hide one message; block b, which hides all of b's and refuses more.
            self.assertIn("hid 1", self.admin(port, "0123456789abcdefTOKEN", 2, 1))
            self.assertIn("blocked 127.0.0.2 for 5 minutes", self.admin(port, "0123456789abcdefTOKEN", 3, 3, 5))
            self.assertEqual(self.chat(a)[1], [])
            self.assertEqual(self.chat(b, name="Bo", text="let me in"), ("error", 14))
            # The same through the admin tool.
            out = subprocess.check_output([sys.executable, os.path.join(RELAY_DIR, "uzenet-relay-admin.py"), "unblock",
                                           "--relay", "127.0.0.1:%d" % port, "--token-file", token_file]).decode()
            self.assertIn("unblocked", out)
            self.assertEqual([m[0] for m in self.chat(a)[1]], [2, 3])
        finally:
            a.close()
            b.close()
            relay.terminate()
            relay.wait()

    def test_chat_gateway_clients(self):
        # Through the gateway each browser counts as its own address: two
        # WebSockets from one browser share a name; the relay never trusts a
        # GATEWAY_CLIENT claim from anyone but a gateway.
        a1 = WsClient(self.ws_port, host="lobby.example")
        a2 = WsClient(self.ws_port, host="lobby.example")
        direct = UdpClient(self.port)
        try:
            time.sleep(0.2)
            latest = self.chat(a1, name="Webby", text="one")[0]
            self.assertEqual(self.chat(a2, after=latest, name="Webby", text="two")[1][0][1:], ("Webby", "two"))
            direct.s.bind(("127.0.0.3", 0))
            direct.send(0x18, b"127.0.0.1".ljust(48, b"\0"))
            self.assertEqual(self.chat(direct, name="Webby", text="me too"), ("error", 15))
        finally:
            a1.close()
            a2.close()
            direct.close()

    def test_chat_match_posts(self):
        port, off_port = free_port(), free_port()
        relay = self.start_relay(port)
        off = self.start_relay(off_port, "--no-chat")
        host, other, quiet = UdpClient(port), UdpClient(port), UdpClient(off_port)
        try:
            time.sleep(0.3)
            _, code = host.enter(CREATE, room_req(name="Lee", title="MEGATRIS", version="v1", note="best of 3"))
            latest, msgs = self.chat(other)
            self.assertEqual(msgs, [(1, "Lee", "is hosting MEGATRIS - best of 3 - room " + code, "match")])
            # Re-hosting within a minute is not announced again; nor are private rooms.
            host.enter(CREATE, room_req(name="Lee", title="MEGATRIS", version="v1"))
            other.enter(CREATE, room_req(name="Pat", room_flags=EMU_LOBBY, version="v1"))
            self.assertEqual(self.chat(other, after=1), (1, []))
            # A long title and note are cut, never the room code; ordinary
            # messages have no flag.
            third = UdpClient(port)
            third.s.bind(("127.0.0.2", 0))
            _, code3 = third.enter(CREATE, room_req(name="Max", title="T" * 47, version="v1", note="N" * 31))
            text = self.chat(other, after=1)[1][0][2]
            self.assertTrue(text.endswith(" - room " + code3) and len(text) <= 119, text)
            self.assertEqual(self.chat(other, after=2, text="hi")[1], [(3, "Player", "hi")])
            third.close()
            # No chat, no announcement, and hosting still works.
            self.assertEqual(quiet.enter(CREATE, room_req(version="v1"))[0], ROOM_CREATED)
            self.assertEqual(self.chat(quiet), ("error", 13))
        finally:
            for c in (host, other, quiet):
                c.close()
            for r in (relay, off):
                r.terminate()
                r.wait()

    def test_chat(self):
        port = free_port()
        relay = self.start_relay(port)
        a, b = UdpClient(port), UdpClient(port)
        try:
            time.sleep(0.3)
            self.assertEqual(self.chat(a), (0, []))
            self.assertEqual(self.chat(a, name="Ann", text="hello"), (1, [(1, "Ann", "hello")]))
            # Control characters and outer spaces go; an empty name becomes Player.
            self.assertEqual(self.chat(b, after=1, text="  \x01hi  "), (2, [(2, "Player", "hi")]))
            # Only spaces: nothing is posted, the request just fetches.
            self.assertEqual(self.chat(b, after=2, text="   "), (2, []))
            self.assertEqual(self.chat(a, after=2, name="Ann", text="3")[0], 3)
            self.assertEqual(self.chat(a, after=3, name="Ann", text="4")[0], 4)
            # One address gets a burst of 4, shared by every client there.
            self.assertEqual(self.chat(b, after=4, text="5"), ("error", 12))
            self.assertEqual(self.chat(a, after=4, text="5"), ("error", 12))
            # after 0: the newest; otherwise the ones after after_id.
            self.assertEqual([m[0] for m in self.chat(b)[1]], [1, 2, 3, 4])
            self.assertEqual([m[0] for m in self.chat(b, after=2)[1]], [3, 4])
            # An id from before a relay restart: start over with the newest.
            self.assertEqual([m[0] for m in self.chat(b, after=999)[1]], [1, 2, 3, 4])
            time.sleep(3.1)
            self.assertEqual(self.chat(b, after=4, text="later")[0], 5)
        finally:
            a.close()
            b.close()
            relay.terminate()
            relay.wait()

    def test_chat_paging_and_off(self):
        port, off_port = free_port(), free_port()
        relay = self.start_relay(port, "--gateway", "127.0.0.1")
        off = self.start_relay(off_port, "--no-chat")
        clients = [UdpClient(port) for _ in range(3)]
        quiet = UdpClient(off_port)
        try:
            time.sleep(0.3)
            # Behind a gateway each port is a sender of its own.
            for i in range(12):
                self.assertNotEqual(self.chat(clients[i % 3], text="m%d" % (i + 1))[0], "error")
            latest, newest = self.chat(clients[0])
            self.assertEqual((latest, [m[0] for m in newest]), (12, list(range(5, 13))))
            first = self.chat(clients[0], after=1)[1]
            self.assertEqual([m[2] for m in first], ["m%d" % i for i in range(2, 10)])
            self.assertEqual([m[0] for m in self.chat(clients[0], after=first[-1][0])[1]], [10, 11, 12])
            self.assertEqual(self.chat(quiet, text="hi"), ("error", 13))
        finally:
            for c in clients + [quiet]:
                c.close()
            for r in (relay, off):
                r.terminate()
                r.wait()

    def test_chat_through_gateway(self):
        a = WsClient(self.ws_port, host="lobby.example")
        b = WsClient(self.ws_port, host="lobby.example")
        try:
            latest = self.chat(a, name="Web", text="from a")[0]
            self.assertEqual(self.chat(b, after=latest - 1), (latest, [(latest, "Web", "from a")]))
        finally:
            a.close()
            b.close()

    def lobby(self, client, crc=0, version="", flags=0, offset=0, limit=0):
        client.send(LOBBY_LIST_REQ, struct.pack("!IHBB32s", crc, offset, limit, flags, version.encode()))
        t, _, _, _, p = client.recv({LOBBY_LIST})
        self.assertEqual(t, LOBBY_LIST)
        total, off, count = struct.unpack_from("!HHB", p)
        watchers = bool(flags & LIST_WATCHERS)
        self.assertEqual(len(p), 8 + count * ENTRY.size + (count if watchers else 0))
        entries = []
        for i in range(count):
            code, host, title, app, ver, age, members, eflags, note = ENTRY.unpack_from(p, 8 + i * ENTRY.size)
            entries.append(dict(code=cstr(code), host=cstr(host), title=cstr(title), crc=app,
                                version=cstr(ver), members=members, flags=eflags, note=cstr(note)))
            if watchers:
                entries[-1]["watchers"] = p[8 + count * ENTRY.size + i]
        return total, entries

    def heartbeat_watchers(self, client):
        client.send(HEARTBEAT, struct.pack("!I", 0x1234))
        t, _, _, _, p = client.recv({HEARTBEAT_ACK})
        self.assertEqual((t, len(p)), (HEARTBEAT_ACK, 12))
        return struct.unpack_from("!H", p, 8)[0]

    def test_lobby_filter_join_and_relay(self):
        host = UdpClient(self.port)
        other = UdpClient(self.port)
        legacy = UdpClient(self.port)
        private = UdpClient(self.port)
        t, code = host.enter(CREATE, room_req(crc=0x1234, name="Alice", title="MEGATRIS", version="v1.0"))
        self.assertEqual(t, ROOM_CREATED)
        other.enter(CREATE, room_req(crc=0x5678, name="Bob", title="BUGZ", version="v1.0"))
        legacy.enter(CREATE, room_req(crc=0x1234, name="Old"))  # v1 payload: public, but not a lobby match
        private.enter(CREATE, room_req(crc=0x1234, name="Eve", room_flags=EMU_LOBBY, version="v1.0"))

        watcher = UdpClient(self.port)
        total, entries = self.lobby(watcher, version="v1.0")
        self.assertEqual([e["host"] for e in entries], ["Alice", "Bob"])  # oldest first
        total, entries = self.lobby(watcher, crc=0x1234, version="v1.0")
        self.assertEqual((total, entries[0]["code"], entries[0]["title"], entries[0]["crc"]), (1, code, "MEGATRIS", 0x1234))
        self.assertEqual(self.lobby(watcher, version="v2.0")[0], 0)
        self.assertEqual(self.lobby(watcher, limit=1, offset=1)[1][0]["host"], "Bob")

        # A different version is refused with a message naming the host's version.
        wrong = UdpClient(self.port)
        t, p = wrong.enter(JOIN, room_req(code=code, crc=0x1234, name="W", version="v0.9"))
        self.assertEqual(t, ERROR)
        self.assertEqual(struct.unpack_from("!H", p)[0], 10)
        self.assertIn("v1.0", cstr(p[2:]))
        t, p = wrong.enter(JOIN, room_req(code=code, crc=0x1234, name="W"))  # no version at all
        self.assertEqual(t, ERROR)

        # A browser joins through the gateway, relay-only, and data flows both ways.
        browser = WsClient(self.ws_port, emscripten_port_msg=True)
        t, joined = browser.enter(JOIN, room_req(code=code, crc=0x1234, name="Web", version="v1.0", direct=0))
        self.assertEqual((t, joined), (ROOM_JOINED, code))
        t, flags, _, _, info = host.recv({PEER_INFO})
        self.assertEqual(t, PEER_INFO)
        self.assertFalse(flags & 0x01, "browser must not be offered for direct punching")
        self.assertEqual(cstr(info[12:28]), "Web")
        host.send(RELAY_DATA, b"hello browser")
        self.assertEqual(browser.recv({RELAY_FROM_PEER})[4], b"hello browser")
        browser.send(RELAY_DATA, b"hello native")
        self.assertEqual(host.recv({RELAY_FROM_PEER})[4], b"hello native")

        # Full matches are hidden unless asked for, then marked in progress.
        self.assertEqual(self.lobby(watcher, crc=0x1234)[0], 0)
        total, entries = self.lobby(watcher, crc=0x1234, flags=1)
        self.assertEqual((total, entries[0]["members"]), (1, 2))
        self.assertTrue(entries[0]["flags"] & IN_PROGRESS)

        # The legacy public list still sees the old-style room.
        watcher.send(LIST, struct.pack("!IB3x", 0, 8))
        p = watcher.recv({0x37})[4]
        self.assertIn("Old", [cstr(p[4 + i * 76 + 8:4 + i * 76 + 24]) for i in range(p[0])])

        for c in (host, other, legacy, private, watcher, wrong, browser):
            c.close()

    def stream(self, host, sid, offset, data, start=False):
        host.send(STREAM_DATA, struct.pack("!IIB3x", sid, offset, 1 if start else 0) + data)
        t, _, _, _, p = host.recv({STREAM_ACK})
        return (t,) + struct.unpack_from("!IIH", p) if t == STREAM_ACK else (t, struct.unpack_from("!H", p)[0])

    def spectate(self, client, code, sid=0, offset=0, room=STREAM_CHUNK):
        client.send(SPECTATE_REQ, struct.pack("!8sII", code.encode(), sid, offset) + bytes(room))
        t, _, _, _, p = client.recv({SPECTATE_DATA})
        if t != SPECTATE_DATA:
            return t, struct.unpack_from("!H", p)[0]
        sid, off, length, flags = struct.unpack_from("!IIIB", p)
        return t, sid, off, length, flags, p[16:]

    def test_spectate(self):
        host = UdpClient(self.port)
        guest = UdpClient(self.port)
        fan = UdpClient(self.port)
        stranger = UdpClient(self.port)
        _, code = host.enter(CREATE, room_req(crc=0x77, name="Streamer", title="STREAMED", version="v1.0"))
        guest.enter(JOIN, room_req(code=code, crc=0x77, name="Guest", version="v1.0"))

        # Nothing streamed yet: the match can't be watched and isn't listed as watchable.
        self.assertEqual(self.spectate(fan, code), (ERROR, 16))
        self.assertEqual(self.spectate(fan, "NOSUCH"), (ERROR, 4))
        self.assertEqual(self.lobby(fan, crc=0x77, flags=2)[0], 0)
        # Only the host streams.
        self.assertEqual(self.stream(guest, 5, 0, b"x", start=True), (ERROR, 7))
        self.assertEqual(self.stream(stranger, 5, 0, b"x", start=True), (ERROR, 7))

        blob = bytes((i * 7) & 0xFF for i in range(3000))
        self.assertEqual(self.stream(host, 5, 0, blob[:1000], start=True), (STREAM_ACK, 5, 1000, 0))
        self.assertEqual(self.stream(host, 5, 2000, blob[2000:3000]), (STREAM_ACK, 5, 1000, 0))  # a gap: ignored
        self.assertEqual(self.stream(host, 5, 500, blob[500:1500]), (STREAM_ACK, 5, 1500, 0))     # overlap: the new part kept
        self.assertEqual(self.stream(host, 5, 1500, blob[1500:2500]), (STREAM_ACK, 5, 2500, 0))
        self.assertEqual(self.stream(host, 9, 100, b"zz"), (STREAM_ACK, 0, 0, 0))                  # another stream needs offset 0

        total, entries = self.lobby(fan, crc=0x77, flags=2)
        self.assertEqual(total, 1)
        self.assertTrue(entries[0]["flags"] & IN_PROGRESS and entries[0]["flags"] & SPECTATE)

        # A spectator reads it all, never more than it asked room for.
        got = b""
        while True:
            t, sid, off, length, flags, data = self.spectate(fan, code, 5, len(got), room=700)
            self.assertEqual((t, sid, off, length, flags & 1), (SPECTATE_DATA, 5, len(got), 2500, 1))
            self.assertLessEqual(len(data), 700)
            if not data:
                break
            got += data
        self.assertEqual(got, blob[:2500])
        self.assertEqual(self.stream(host, 5, 2500, blob[2500:]), (STREAM_ACK, 5, 3000, 1))      # one spectator
        # Both players hear how many watch (in heartbeat replies), and so does the lobby list when asked.
        self.assertEqual((self.heartbeat_watchers(host), self.heartbeat_watchers(guest)), (1, 1))
        self.assertEqual(self.lobby(fan, crc=0x77, flags=2 | LIST_WATCHERS)[1][0]["watchers"], 1)
        self.assertNotIn("watchers", self.lobby(fan, crc=0x77, flags=2)[1][0])
        # Asking for an old stream starts from the beginning of the current one.
        self.assertEqual(self.spectate(fan, code, 4, 1200)[2], 0)

        # A new match in the same room replaces the stream.
        self.assertEqual(self.stream(host, 6, 0, b"new match", start=True)[:3], (STREAM_ACK, 6, 9))
        self.assertEqual(self.spectate(fan, code, 5, 2000)[1:], (6, 0, 9, 1, b"new match"))

        # After the host leaves, the stream can still be watched to the end.
        host.close()
        time.sleep(0.2)
        self.assertEqual(self.spectate(fan, code)[1:], (6, 0, 9, 0, b"new match"))
        for c in (guest, fan, stranger):
            c.close()

    def test_spectating_off(self):
        port = free_port()
        relay = self.start_relay(port, "--stream-budget", "0")
        try:
            time.sleep(0.3)
            host = UdpClient(port)
            _, code = host.enter(CREATE, room_req(crc=1, name="H", version="v1.0"))
            self.assertEqual(self.stream(host, 1, 0, b"x", start=True), (ERROR, 16))
            host.close()
        finally:
            relay.terminate()
            relay.wait()

    def rankings(self, client, crc=0, offset=0, limit=0, room=RANK_ENTRY.size * 8):
        client.send(RANKINGS_REQ, struct.pack("!IHBx", crc, offset, limit) + bytes(room))
        t, _, _, _, p = client.recv({RANKINGS})
        self.assertEqual(t, RANKINGS)
        total, off, count = struct.unpack_from("!HHB", p)
        rows = [RANK_ENTRY.unpack_from(p, 8 + i * RANK_ENTRY.size) for i in range(count)]
        return total, [(cstr(r[0]),) + r[1:] for r in rows]

    def match(self, port, host_name, guest_name, crc, result=None, frame=600, p1=None, p2=None, reporter="host"):
        host, guest = UdpClient(port), UdpClient(port)
        _, code = host.enter(CREATE, room_req(crc=crc, name=host_name, title="RANKED", version="v1.0"))
        guest.enter(JOIN, room_req(code=code, crc=crc, name=guest_name, version="v1.0"))
        if result:
            who = host if reporter == "host" else guest
            who.send(RESULT_REPORT, struct.pack("!B3xI16s16s", result, frame, (p1 or host_name).encode(), (p2 or guest_name).encode()))
        return host, guest

    def test_rankings(self):
        port = free_port()
        state = tempfile.mkdtemp()
        cmd = [os.path.join(RELAY_DIR, "uzenet-relay"), "--bind", "127.0.0.1", "--port", str(port),
               "--state-dir", state, "--played-seconds", "1"]
        relay = subprocess.Popen(cmd, stdout=subprocess.DEVNULL)
        c = UdpClient(port)
        try:
            time.sleep(0.3)
            self.assertEqual(self.rankings(c), (0, []))
            # A result from the host, naming the room's players: counted, and the match is played.
            h, g = self.match(port, "Ann", "Bob", 0xAA, result=1)
            time.sleep(0.1)
            # Repeats, within a few seconds, are not counted.
            h.send(RESULT_REPORT, struct.pack("!B3xI16s16s", 2, 900, b"Ann", b"Bob"))
            time.sleep(0.1)
            h.close(); g.close()
            time.sleep(0.2)
            self.assertEqual(self.rankings(c, 0xAA), (2, [("Ann", 1, 1, 0, 0), ("Bob", 1, 0, 1, 0)]))
            # The guest can't report; names that aren't the room's players don't count;
            # a short match without a result isn't played.
            for kw in ({"reporter": "guest"}, {"p1": "Ann", "p2": "Zed"}, {}):
                h, g = self.match(port, "Ann", "Bob", 0xAA, result=None if not kw else 2, **kw)
                time.sleep(0.1)
                h.close(); g.close()
            time.sleep(0.2)
            self.assertEqual(self.rankings(c, 0xAA)[1][0], ("Ann", 1, 1, 0, 0))
            # A match lasting long enough is played; player 2 named first works; draws.
            h, g = self.match(port, "Cy", "Ann", 0xAA)
            time.sleep(1.2)
            h.close(); g.close()
            h, g = self.match(port, "Cy", "Bob", 0xAA, result=3)
            h.close(); g.close()
            h, g = self.match(port, "Bob", "Cy", 0xBB, result=1, p1="Cy", p2="Bob")  # the guest is player 1, and wins
            h.close(); g.close()
            # The default name is not ranked; the other player still is.
            h, g = self.match(port, "Player", "Ann", 0xBB, result=2)
            h.close(); g.close()
            time.sleep(0.2)
            # Most wins first, then most played, then fewest losses.
            self.assertEqual(self.rankings(c, 0xAA), (3, [("Ann", 2, 1, 0, 0), ("Cy", 2, 0, 0, 1), ("Bob", 2, 0, 1, 1)]))
            self.assertEqual(self.rankings(c, 0xBB), (3, [("Ann", 1, 1, 0, 0), ("Cy", 1, 1, 0, 0), ("Bob", 1, 0, 1, 0)]))
            # All games together, a page at a time, never more than the request's room.
            total, rows = self.rankings(c)
            self.assertEqual((total, rows), (3, [("Ann", 3, 2, 0, 0), ("Cy", 3, 1, 0, 1), ("Bob", 3, 0, 2, 1)]))
            self.assertEqual(self.rankings(c, offset=1, limit=1)[1], [("Cy", 3, 1, 0, 1)])
            self.assertEqual(len(self.rankings(c, room=RANK_ENTRY.size * 2)[1]), 2)
            self.assertEqual(len(self.rankings(c, room=RANK_ENTRY.size * 2 - 1)[1]), 1)
            # Kept across a restart.
            relay.terminate(); relay.wait()
            self.assertTrue(os.path.exists(os.path.join(state, "rankings.tsv")))
            relay = subprocess.Popen(cmd, stdout=subprocess.DEVNULL)
            time.sleep(0.3)
            self.assertEqual(self.rankings(c), (total, rows))
        finally:
            c.close()
            relay.terminate()
            relay.wait()

    def stats(self, client, days=7):
        client.send(STATS_REQ, struct.pack("!B3x", days))
        t, _, _, _, p = client.recv({STATS})
        self.assertEqual(t, STATS)
        n, kinds = p[0], p[1]
        counts = struct.unpack_from("!%dI" % (2 * kinds), p, 4)
        return n, [(counts[k], counts[kinds + k]) for k in range(kinds)]  # (direct, relayed) per kind

    def test_punch_stats(self):
        port = free_port()
        state = tempfile.mkdtemp()
        token_file = os.path.join(state, "token")
        with open(token_file, "w") as f:
            f.write("0123456789abcdefTOKEN\n")
        cmd = [os.path.join(RELAY_DIR, "uzenet-relay"), "--bind", "127.0.0.1", "--port", str(port), "--state-dir", state,
               "--gateway", "127.0.0.1", "--pair-seconds", "1", "--admin-token-file", token_file]
        relay = subprocess.Popen(cmd, stdout=subprocess.DEVNULL)
        c = UdpClient(port)
        try:
            time.sleep(0.3)
            self.assertEqual(self.stats(c), (7, [(0, 0), (0, 0), (0, 0)]))

            def pair(direct_ok=False, guest_direct=1, stay=1.2):
                host, guest = UdpClient(port), UdpClient(port)
                _, code = host.enter(CREATE, room_req(crc=0x5A, name="H", version="v1.0"))
                guest.enter(JOIN, room_req(code=code, crc=0x5A, name="G", version="v1.0", direct=guest_direct))
                if direct_ok:
                    host.send(PUNCH_OK)
                    guest.send(PUNCH_OK)
                time.sleep(stay)
                guest.close()
                host.close()

            pair(direct_ok=True)                 # both reached each other: direct
            pair(direct_ok=True)
            pair()                               # never did: relayed
            pair(guest_direct=0)                 # a browser (relay only)
            pair(direct_ok=True, stay=0.1)       # too short to count
            time.sleep(0.2)
            self.assertEqual(self.stats(c), (7, [(2, 1), (0, 0), (0, 1)]))
            self.assertEqual(self.stats(c, days=200)[0], 30)

            # Only gateways get an answer: nothing to bounce at anyone else.
            other = UdpClient(port)
            other.s.bind(("127.0.0.2", 0))
            other.s.settimeout(0.5)
            other.send(STATS_REQ, b"\x07\x00\x00\x00")
            self.assertRaises(socket.timeout, other.s.recv, 2048)
            other.s.close()

            # The admin report, with the token.
            c.send(CHAT_ADMIN_REQ, struct.pack("!64sB3xII", b"0123456789abcdefTOKEN", 5, 0, 0))
            t, _, _, _, p = c.recv({CHAT_ADMIN})
            self.assertEqual(t, CHAT_ADMIN)
            self.assertIn("7 days:  ipv4 2/1  ipv6 0/0  relay-only 0/1  (67% direct where tried)", p.decode())

            # Kept across a restart.
            relay.terminate(); relay.wait()
            self.assertTrue(os.path.exists(os.path.join(state, "stats.tsv")))
            relay = subprocess.Popen(cmd, stdout=subprocess.DEVNULL)
            time.sleep(0.3)
            self.assertEqual(self.stats(c), (7, [(2, 1), (0, 0), (0, 1)]))
        finally:
            c.close()
            relay.terminate()
            relay.wait()

    def test_stats_through_gateway(self):
        ws = WsClient(self.ws_port, host="lobby.example")
        try:
            self.assertEqual(self.stats(ws)[0], 7)
        finally:
            ws.close()

    def test_compatible_versions(self):
        # Versions carrying the same key ("+" and 8 hex digits) list and join
        # across release names; other keys and keyless names do not.
        crc = 0xC0FFEE
        host = UdpClient(self.port)
        t, code = host.enter(CREATE, room_req(crc=crc, name="Key", version="v2026.12.12.1+3F0A19C2"))
        self.assertEqual(t, ROOM_CREATED)
        watcher = UdpClient(self.port)
        self.assertEqual(self.lobby(watcher, crc=crc, version="v2026.12.20.1+3f0a19c2")[0], 1)
        self.assertEqual(self.lobby(watcher, crc=crc, version="v2026.12.20.1+00000001")[0], 0)
        self.assertEqual(self.lobby(watcher, crc=crc, version="v2026.12.12.1")[0], 0)
        self.assertEqual(self.lobby(watcher, crc=crc, version="v2026.12.12.1+3F0A19C")[0], 0)  # 7 digits: no key
        for version in ("v2026.12.12.1+00000001", "v2026.12.12.1", "v2026.12.12.1+3F0A19CZ"):
            c = UdpClient(self.port)
            t, p = c.enter(JOIN, room_req(code=code, crc=crc, name="No", version=version))
            self.assertEqual((t, struct.unpack_from("!H", p)[0]), (ERROR, 10), version)
            c.close()
        guest = UdpClient(self.port)
        t, joined = guest.enter(JOIN, room_req(code=code, crc=crc, name="Newer", version="v2027.01.05.2+3F0A19C2"))
        self.assertEqual((t, joined), (ROOM_JOINED, code))
        for c in (host, watcher, guest):
            c.close()

    def test_new_release_entry(self):
        # A client on an older release that cannot play the newest one seen
        # gets one extra entry, last on the first page and not counted, naming
        # that release; joining it answers where to get it.
        port = free_port()
        relay = self.start_relay(port)
        c = UdpClient(port)
        try:
            time.sleep(0.3)
            old, new = "v2026.12.12+AAAAAAAA", "v2026.12.13+1CC8F953"
            self.assertEqual(self.lobby(c, version=old), (0, []))  # nothing newer seen yet
            self.assertEqual(self.lobby(c, version=new), (0, []))  # learnt from this request
            total, entries = self.lobby(c, version=old)
            self.assertEqual(total, 0)
            self.assertEqual([(e["code"], e["title"], e["host"], e["crc"], e["version"], e["note"]) for e in entries],
                             [("UPDATE1", "CUEX v2026.12.13 IS OUT", "LOBBY", 0, new, "UPDATE TO SEE MOST MATCHES")])
            self.assertEqual(len(self.lobby(c, crc=0x1234, version=old)[1]), 1)       # with THIS GAME ONLY too
            self.assertEqual(len(self.lobby(c, version="v2026.12.05")[1]), 1)         # builds without a key too
            self.assertEqual(self.lobby(c, version=old, offset=1)[1], [])              # first page only
            self.assertEqual(self.lobby(c, version="v2026.12.10+1cc8f953")[1], [])     # older but compatible
            self.assertEqual(self.lobby(c, version=new)[1], [])
            self.assertEqual(self.lobby(c, version="")[1], [])                         # the web page
            # Not believed: a release after tomorrow, or a name that is not just the numbers.
            self.lobby(c, version="v2099.01.01+12345678")
            self.lobby(c, version="v2026.12.13.5x+12345678")
            self.assertEqual(self.lobby(c, version=old)[1][0]["title"], "CUEX v2026.12.13 IS OUT")
            # Its entry sits after the real matches.
            host = UdpClient(port)
            t, code = host.enter(CREATE, room_req(crc=7, name="Al", version="v2026.12.11+AAAAAAAA"))
            self.assertEqual(t, ROOM_CREATED)
            total, entries = self.lobby(c, version=old)
            self.assertEqual((total, [e["code"] for e in entries]), (1, [code, "UPDATE1"]))
            self.assertEqual([e["code"] for e in self.lobby(c, version=old, limit=1)[1]], [code])  # no room left
            # Joining it: the address, as a version mismatch.
            joiner = UdpClient(port)
            t, p = joiner.enter(JOIN, room_req(code="UPDATE1", name="Old", version=old))
            self.assertEqual((t, struct.unpack_from("!H", p)[0], cstr(p[2:])),
                             (ERROR, 10, "NEW CUEX: GITHUB.COM/WEBER21W/CUZEBOX-EX"))
            # A newer build of the same day, learnt from a hosted match, takes over.
            newer = UdpClient(port)
            newer.enter(CREATE, room_req(crc=8, name="Bo", version="v2026.12.13.1+DEADBEEF"))
            self.assertEqual(self.lobby(c, version=new)[1][-1]["title"], "CUEX v2026.12.13.1 IS OUT")
            for x in (host, joiner, newer):
                x.close()
        finally:
            c.close()
            relay.terminate()
            relay.wait()

    def test_quiet_host_unlisted(self):
        # A match whose host stopped sending (closed without LEAVE) drops out
        # of the list after 7 s, before the 15 s timeout; heartbeats keep one listed.
        crc = 0xDEAD01
        quiet = UdpClient(self.port)
        alive = UdpClient(self.port)
        quiet.enter(CREATE, room_req(crc=crc, name="Quiet", version="v1"))
        alive.enter(CREATE, room_req(crc=crc, name="Alive", version="v1"))
        watcher = UdpClient(self.port)
        self.assertEqual(self.lobby(watcher, crc=crc)[0], 2)
        for _ in range(3):
            time.sleep(3)
            alive.send(HEARTBEAT, struct.pack("!I", 1))
        total, entries = self.lobby(watcher, crc=crc)
        self.assertEqual([e["host"] for e in entries], ["Alive"])
        quiet.sid = 0   # it "crashed": no LEAVE
        for c in (quiet, alive, watcher):
            c.close()

    def test_dropped_player_comes_back(self):
        # In a match being played a silent player keeps the seat 35 s, not 15;
        # coming back from another address with its session id, both players
        # get each other's endpoints again and the match goes on.
        host = UdpClient(self.port)
        guest = UdpClient(self.port)
        _, code = host.enter(CREATE, room_req(crc=0xD20901, name="Host", version="v1"))
        guest.enter(JOIN, room_req(code=code, crc=0xD20901, name="Guest", version="v1"))
        host.recv({PEER_INFO})
        guest.recv({PEER_INFO})
        for _ in range(7):                  # 21 s: past the 15 s timeout
            time.sleep(3)
            host.send(HEARTBEAT, struct.pack("!I", 1))
            self.assertEqual(host.recv({HEARTBEAT_ACK, PEER_LEFT})[0], HEARTBEAT_ACK)

        moved = UdpClient(self.port)        # the same player, a new socket
        moved.sid, moved.rid = guest.sid, guest.rid
        guest.sid = 0
        guest.close()
        moved.send(HEARTBEAT, struct.pack("!I", 2))
        t, _, _, _, info = host.recv({PEER_INFO, PEER_LEFT})
        self.assertEqual((t, cstr(info[12:28])), (PEER_INFO, "Guest"))
        self.assertEqual(struct.unpack_from("!H", info, 8)[0], moved.s.getsockname()[1])
        t, _, _, _, info = moved.recv({PEER_INFO})
        self.assertEqual((t, cstr(info[12:28])), (PEER_INFO, "Host"))
        moved.send(RELAY_DATA, b"back")
        self.assertEqual(host.recv({RELAY_FROM_PEER})[4], b"back")
        host.send(RELAY_DATA, b"welcome")
        self.assertEqual(moved.recv({RELAY_FROM_PEER})[4], b"welcome")

        # Silent past 35 s: the seat goes and the host is told.
        for _ in range(12):
            time.sleep(3)
            host.send(HEARTBEAT, struct.pack("!I", 3))
            if host.recv({HEARTBEAT_ACK, PEER_LEFT})[0] == PEER_LEFT:
                break
        else:
            self.fail("no PEER_LEFT after the seat hold")
        moved.sid = 0
        for c in (host, moved):
            c.close()


if __name__ == "__main__":
    unittest.main()
