#!/usr/bin/env python3
"""WebSocket gateway to the UzeNet UDP relay, for browsers.

Browsers cannot send UDP, so each WebSocket connection gets its own UDP socket
to uzenet-relay and every binary WebSocket message is one relay datagram, in
both directions. The relay sees a browser as an ordinary relay client, so the
emulator lobby page and the browser build of CUzeboxEX use the same protocol
(uzenet_relay_protocol.h) as native emulators, and can be matched with them.

Emscripten's POSIX sockets send UDP the same way, one datagram per binary
WebSocket message, after a 10-byte "port" announcement that is dropped here.

Browsers are never offered for direct UDP punching: the relay forwards their
gameplay packets (they request relay-only in their CREATE/JOIN).

Only pages from the same site may connect: a browser's Origin header must
name the host the request was sent to (Caddy passes the Host header on), or
one of the --allowed-origin values, so other websites cannot use the gateway
as a free relay. Requests without an Origin (not from a browser) are let
through, since such clients can reach the UDP relay directly anyway.

Standard library only. Usually run behind Caddy at /emu_lobby/ws.
"""

import argparse
import asyncio
import base64
import hashlib
import logging
import os
import struct
import time
from urllib.parse import urlsplit

WS_GUID = b"258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
EMSCRIPTEN_PORT_MSG = b"\xff\xff\xff\xffport"
MAX_MESSAGE = 1500
GATEWAY_CLIENT = 0x18

log = logging.getLogger("uzenet-relay-ws")


class Limits:
    def __init__(self, args):
        self.max_clients = args.max_clients
        self.max_per_ip = args.max_per_ip
        self.rate = args.rate
        self.clients = 0
        self.per_ip = {}


class RelayProtocol(asyncio.DatagramProtocol):
    def __init__(self, conn):
        self.conn = conn

    def datagram_received(self, data, addr):
        self.conn.from_relay(data)

    def error_received(self, exc):
        log.debug("udp error: %s", exc)


class Connection:
    def __init__(self, reader, writer, args, limits, ip):
        self.reader = reader
        self.writer = writer
        self.args = args
        self.limits = limits
        self.ip = ip
        self.transport = None
        self.tokens = float(args.rate)
        self.last = time.monotonic()
        self.closed = False

    def from_relay(self, data):
        if not self.closed:
            self.send_frame(0x2, data)

    def send_frame(self, opcode, payload):
        n = len(payload)
        if n < 126:
            head = struct.pack("!BB", 0x80 | opcode, n)
        elif n < 65536:
            head = struct.pack("!BBH", 0x80 | opcode, 126, n)
        else:
            head = struct.pack("!BBQ", 0x80 | opcode, 127, n)
        try:
            self.writer.write(head + payload)
        except Exception:
            self.closed = True

    def allow(self):
        now = time.monotonic()
        self.tokens = min(float(self.args.rate), self.tokens + (now - self.last) * self.args.rate)
        self.last = now
        if self.tokens < 1.0:
            return False
        self.tokens -= 1.0
        return True

    async def read_frame(self):
        b0, b1 = await self.reader.readexactly(2)
        opcode = b0 & 0x0F
        masked = b1 & 0x80
        n = b1 & 0x7F
        if n == 126:
            (n,) = struct.unpack("!H", await self.reader.readexactly(2))
        elif n == 127:
            (n,) = struct.unpack("!Q", await self.reader.readexactly(8))
        if not masked or n > MAX_MESSAGE:
            raise ValueError("bad frame")
        mask = await self.reader.readexactly(4)
        data = bytearray(await self.reader.readexactly(n))
        for i in range(n):
            data[i] ^= mask[i & 3]
        return b0 & 0x80, opcode, bytes(data)

    async def run(self):
        loop = asyncio.get_running_loop()
        self.transport, _ = await loop.create_datagram_endpoint(
            lambda: RelayProtocol(self), remote_addr=(self.args.relay_host, self.args.relay_port))
        # Tell the relay whose browser this UDP port carries, so lobby chat
        # limits, names and blocks apply per player (GATEWAY_CLIENT).
        ip = self.ip.encode("ascii", "replace")[:47]
        self.transport.sendto(struct.pack("!IBBBBIIIHH", 0x555A524C, 1, GATEWAY_CLIENT, 0, 24, 0, 0, 0, 48, 0)
                              + ip.ljust(48, b"\0"))
        log.info("open %s", self.ip)
        fragments = b""
        try:
            while not self.closed:
                fin, opcode, data = await self.read_frame()
                if opcode == 0x8:
                    self.send_frame(0x8, b"")
                    break
                if opcode == 0x9:
                    self.send_frame(0xA, data)
                    continue
                if opcode == 0xA:
                    continue
                if opcode in (0x1, 0x2):
                    fragments = data
                elif opcode == 0x0:
                    fragments += data
                    if len(fragments) > MAX_MESSAGE:
                        break
                else:
                    break
                if not fin:
                    continue
                msg, fragments = fragments, b""
                if msg.startswith(EMSCRIPTEN_PORT_MSG) and len(msg) == 10:
                    continue
                if not msg or not self.allow():
                    continue
                self.transport.sendto(msg)
                await self.writer.drain()
        except (asyncio.IncompleteReadError, ConnectionError, ValueError):
            pass
        finally:
            self.closed = True
            self.transport.close()
            log.info("close %s", self.ip)


def origin_allowed(headers, args):
    """True when the page that opened this WebSocket may use the gateway."""
    origin = headers.get("origin", "").strip().lower().rstrip("/")
    if not origin or args.any_origin:
        return True
    if origin in args.allowed_origins:
        return True
    parsed = urlsplit(origin)
    host = headers.get("host", "").strip().lower()
    return bool(parsed.netloc) and parsed.scheme in ("http", "https") and parsed.netloc == host


async def handshake(reader, writer, args):
    request = await asyncio.wait_for(reader.readuntil(b"\r\n\r\n"), 10)
    lines = request.decode("latin-1").split("\r\n")
    headers = {}
    for line in lines[1:]:
        if ":" in line:
            k, v = line.split(":", 1)
            headers[k.strip().lower()] = v.strip()
    key = headers.get("sec-websocket-key")
    if not lines[0].startswith("GET ") or "websocket" not in headers.get("upgrade", "").lower() or not key:
        writer.write(b"HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n")
        return None
    if not origin_allowed(headers, args):
        log.info("refused origin %s", headers.get("origin", ""))
        writer.write(b"HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n")
        return None
    accept = base64.b64encode(hashlib.sha1(key.encode() + WS_GUID).digest()).decode()
    reply = ["HTTP/1.1 101 Switching Protocols", "Upgrade: websocket", "Connection: Upgrade",
             "Sec-WebSocket-Accept: " + accept]
    protocols = [p.strip() for p in headers.get("sec-websocket-protocol", "").split(",") if p.strip()]
    if "binary" in protocols:
        reply.append("Sec-WebSocket-Protocol: binary")
    writer.write(("\r\n".join(reply) + "\r\n\r\n").encode())
    await writer.drain()
    return headers


def client_ip(writer, headers, trust_proxy):
    peer = writer.get_extra_info("peername")
    ip = peer[0] if peer else "?"
    if trust_proxy and ip in ("127.0.0.1", "::1"):
        # The last entry is the one the local proxy added; earlier ones come
        # from the client and could be anything.
        forwarded = headers.get("x-forwarded-for", "")
        if forwarded:
            ip = forwarded.split(",")[-1].strip() or ip
    return ip


async def serve_client(reader, writer, args, limits):
    ip = "?"
    counted = False
    try:
        headers = await handshake(reader, writer, args)
        if headers is None:
            return
        ip = client_ip(writer, headers, args.trust_proxy)
        if limits.clients >= limits.max_clients or limits.per_ip.get(ip, 0) >= limits.max_per_ip:
            writer.write(struct.pack("!BB", 0x88, 2) + struct.pack("!H", 1013))
            return
        limits.clients += 1
        limits.per_ip[ip] = limits.per_ip.get(ip, 0) + 1
        counted = True
        await Connection(reader, writer, args, limits, ip).run()
    except (asyncio.TimeoutError, asyncio.IncompleteReadError, asyncio.LimitOverrunError, ConnectionError):
        pass
    finally:
        if counted:
            limits.clients -= 1
            limits.per_ip[ip] -= 1
            if not limits.per_ip[ip]:
                del limits.per_ip[ip]
        try:
            writer.close()
        except Exception:
            pass


async def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--bind", default=os.environ.get("UZENET_RELAY_WS_BIND", "127.0.0.1"))
    ap.add_argument("--port", type=int, default=int(os.environ.get("UZENET_RELAY_WS_PORT", "43811")))
    ap.add_argument("--relay-host", default=os.environ.get("UZENET_RELAY_HOST", "127.0.0.1"))
    ap.add_argument("--relay-port", type=int, default=int(os.environ.get("UZENET_RELAY_PORT", "43810")))
    ap.add_argument("--max-clients", type=int, default=256)
    ap.add_argument("--max-per-ip", type=int, default=8)
    ap.add_argument("--rate", type=int, default=400, help="messages per second per connection")
    ap.add_argument("--trust-proxy", action="store_true", help="use X-Forwarded-For from a local proxy")
    ap.add_argument("--allowed-origin", action="append", default=[], metavar="ORIGIN",
                    help="also accept pages from ORIGIN, e.g. https://example.org (repeatable)")
    ap.add_argument("--any-origin", action="store_true", help="accept pages from any website")
    ap.add_argument("--verbose", action="store_true")
    args = ap.parse_args()
    env_origins = os.environ.get("UZENET_RELAY_WS_ORIGINS", "")
    args.allowed_origins = {o.strip().lower().rstrip("/") for o in args.allowed_origin + env_origins.split(",") if o.strip()}
    logging.basicConfig(level=logging.INFO if args.verbose else logging.WARNING,
                        format="%(asctime)s %(name)s %(message)s")
    limits = Limits(args)
    server = await asyncio.start_server(lambda r, w: serve_client(r, w, args, limits), args.bind, args.port)
    log.warning("listening on %s:%d, relay %s:%d", args.bind, args.port, args.relay_host, args.relay_port)
    async with server:
        await server.serve_forever()


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass
