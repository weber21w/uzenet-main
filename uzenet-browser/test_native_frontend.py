"""Native transport security, reset, lifecycle and forwarding regression, isolated from live services."""
import asyncio
import ctypes
import hashlib
import hmac
import json
import os
from pathlib import Path
import socket
import ssl
import statistics
import struct
import subprocess
import tempfile
import time
import signal

from websockets import connect
from websockets.exceptions import ConnectionClosed, InvalidHandshake
from packet_gateway import PacketGateway

ROOT = Path(__file__).resolve().parent
KEY = bytes(range(32))
REQUEST = bytes([0x79, 6]) + b"NATIVET1" + bytes(8) + bytes([1, 2, 1]) + b"nonce"[:4]
TICKET = bytearray(68)
TICKET[:4] = b"UNCT"
TICKET[4] = 6
TICKET[6:10] = REQUEST[21:25]
TICKET[10:18] = b"testroom"
TICKET[22] = 1
TICKET[23] = 2
TICKET[25] = 1
TICKET[32:64] = KEY


def packet():
    # UV3 outgoing OOB_DATA (peer=1, flags=0x04, match=TICKET[10:14], nonce=1, rt=0x20, rl=37, mac=16B) -> 65 bytes
    p = bytearray(65)
    p[0] = 0xC0 | (1 << 4) | 0x04
    p[1] = 0
    p[2:6] = TICKET[10:14]
    p[6:10] = b"\x01\x00\x00\x00"
    p[10] = 0x20
    p[11] = 37
    return bytes(p)


def differential(tmp):
    subprocess.run(["cc", "-std=c99", "-shared", "-fPIC", "-O2", str(ROOT / "native_gateway.c"),
                    "-lcrypto", "-o", str(tmp / "gateway.so")], check=True)
    lib = ctypes.CDLL(str(tmp / "gateway.so"))
    class Gateway(ctypes.Structure):
        _fields_ = [("request", ctypes.c_ubyte * 25), ("ticket", ctypes.c_ubyte * 68),
                    ("requested", ctypes.c_int), ("keyed", ctypes.c_int)]
    g = Gateway()
    assert lib.gateway_control(ctypes.byref(g), REQUEST, len(REQUEST)) == 1
    assert lib.gateway_ticket(ctypes.byref(g), bytes(TICKET), 68) == 1
    reference = PacketGateway()
    reference.control(REQUEST); reference.accept_ticket(bytes(TICKET))
    vectors = [packet(), packet()[:28], b"", bytes(257)]
    for offset in range(len(packet())):
        for value in (0, 1, 0x04, 0x05, 0x10, 0x12, 0x20, 0x21, 0x30, 0xD4, 0xD5, 255):
            p = bytearray(packet()); p[offset] = value; vectors.append(bytes(p))
    for outgoing in (False, True):
        for p in vectors:
            if not outgoing and len(p) >= 28:
                dom = 13 if (p[0] & 0x08) else (7 if (p[0] & 0x04) else 1)
                p = p[:-16] + hmac.digest(KEY, bytes([dom]) + p[:-16], "sha256")[:16]
            try:
                expected = reference.seal(p) if outgoing else reference.receive(p)
            except ValueError:
                expected = None
            buf = ctypes.create_string_buffer(p)
            ok = lib.gateway_packet(ctypes.byref(g), buf, len(p), outgoing)
            assert bool(ok) == (expected is not None), (outgoing, p.hex())
            if ok:
                assert buf.raw[:len(p)] == expected
    print("Native/Python packet rules agree on", len(vectors) * 2, "vectors", flush=True)


async def record(reader):
    kind, size = struct.unpack("!BH", await reader.readexactly(3))
    assert size <= 4096
    return kind, await reader.readexactly(size)


async def send(writer, kind, data=b""):
    writer.write(struct.pack("!BH", kind, len(data)) + data)
    await writer.drain()


class Echo(asyncio.DatagramProtocol):
    def connection_made(self, transport):
        self.transport = transport
        self.count = 0

    def datagram_received(self, data, addr):
        assert data[-16:] == hmac.digest(KEY, b"\x06" + data[:-16], "sha256")[:16]
        self.count += 1
        p = bytearray(data)
        p[0] |= 0x01
        p[-16:] = hmac.digest(KEY, b"\x07" + p[:-16], "sha256")[:16]
        burst=getattr(self,'burst',0)
        if burst:
            self.burst=0;os.kill(self.frontend_pid,signal.SIGSTOP)
            for i in range(burst):
                p[15]=i;p[-16:]=hmac.digest(KEY,b"\x07"+p[:-16],"sha256")[:16]
                self.transport.sendto(p,addr)
            asyncio.get_running_loop().call_later(.05,os.kill,self.frontend_pid,signal.SIGCONT)
        else:self.transport.sendto(p, addr)


async def test(tmp, tls=False):
    records = []
    errors = []
    controls = set()
    async def control(reader, writer):
        controls.add(writer)
        try:
            kind, headers = await record(reader)
            assert kind == 1 and json.loads(headers)["Origin"] == "https://localhost"
            meta = json.loads(headers)
            assert meta['Peer'] == '127.0.0.1'
            if tls:
                assert meta['X-Forwarded-For'] == '', 'Direct clients can spoof their IP'
            kind, initial = await record(reader)
            assert kind == 2
            if json.loads(initial).get("deny"):
                await send(writer, 4, struct.pack("!H", 1008) + b"Denied")
                return
            await send(writer, 7)
            await send(writer, 2, b'{"status":"connected"}')
            while True:
                kind, body = await record(reader)
                if kind == 8:
                    assert len(body) == 16
                    continue
                records.append((kind, body))
                assert kind == 3 and body[0] in (1, 3), "Gameplay entered Python"
                if body[0] == 1:
                    assert body[1:] == REQUEST
                    await send(writer, 5, bytes(TICKET))
                else:
                    assert body == b"\x03"
                    # A completed ticket can race an early cancel. It must be
                    # discarded while closing, not terminate the connection.
                    await send(writer, 5, bytes(TICKET))
                    await send(writer, 6)
        except (asyncio.IncompleteReadError, ConnectionError):
            pass
        except Exception as exc:
            errors.append(exc)
        finally:
            controls.discard(writer)
            writer.close()
            await writer.wait_closed()

    ipc = tmp / "control.sock"
    server = await asyncio.start_unix_server(control, str(ipc))
    loop = asyncio.get_running_loop()
    transport, echo = await loop.create_datagram_endpoint(Echo, local_addr=("127.0.0.1", 0))
    udp_port = transport.get_extra_info("sockname")[1]
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0)); port = sock.getsockname()[1]
    binary = os.environ.get("NATIVE_FRONTEND", str(ROOT / "packet-frontend"))
    tls_env, options = {}, {}
    if tls:
        cert, key = tmp / 'test.crt', tmp / 'test.key'
        subprocess.run(['openssl', 'req', '-x509', '-newkey', 'rsa:2048', '-nodes',
                        '-keyout', str(key), '-out', str(cert), '-days', '1',
                        '-subj', '/CN=localhost', '-addext', 'subjectAltName=DNS:localhost'],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        with socket.socket() as sock:
            sock.bind(('127.0.0.1', 0)); tls_port = sock.getsockname()[1]
        tls_env = {'UZENET_PACKET_TLS_PORT': str(tls_port),
                   'UZENET_PACKET_TLS_CERT': str(cert), 'UZENET_PACKET_TLS_KEY': str(key)}
        options = {'ssl': ssl.create_default_context(cafile=str(cert)),
                   'extra_headers': {'X-Forwarded-For': '203.0.113.19'}}
    process = subprocess.Popen([binary], env={**os.environ, "UZENET_PUBLIC_URL": "https://localhost",
        "UZENET_BROWSER_CONTROL": str(ipc), "UZENET_PACKET_PORT": str(port), "UZENET_ROOM_PORT": str(udp_port), **tls_env})
    url = "ws://127.0.0.1:%d/browser/packets" % port
    if tls: url = 'wss://localhost:%d/browser/packets' % tls_port
    async def open_client():
        ws = await connect(url, origin="https://localhost", compression=None, **options)
        await ws.send(json.dumps({"protocol": "packets-v1"}))
        assert json.loads(await ws.recv())["status"] == "connected"
        return ws
    try:
        # Wait until the frontend listens; a fixed pause was too short on a busy machine.
        deadline = time.monotonic() + 10
        while True:
            assert process.poll() is None, "packet frontend exited during startup"
            try:
                _, writer = await asyncio.open_connection("127.0.0.1", tls_port if tls else port)
                writer.close(); await writer.wait_closed(); break
            except OSError:
                assert time.monotonic() < deadline, "packet frontend did not start listening"
                await asyncio.sleep(.02)
        try:
            async with connect(url, origin="https://evil.example", **options): pass
        except (InvalidHandshake, ConnectionClosed): pass
        else: raise AssertionError("Bad origin accepted")
        async with connect(url, origin="https://localhost", **options) as ws:
            await ws.send('{"deny":true}')
            try: await ws.recv()
            except ConnectionClosed as exc: assert exc.code == 1008
            else: raise AssertionError("Denied connection accepted")
        ws = await open_client()
        await ws.send(b"\x01" + REQUEST)
        ticket = await ws.recv()
        assert ticket == b"\x01" + bytes(TICKET[:32]) + bytes(32) + bytes(TICKET[64:])
        timings = []
        for i in range(200):
            started = time.perf_counter()
            await ws.send(b"\x02" + packet())
            reply = await asyncio.wait_for(ws.recv(), 2)
            timings.append((time.perf_counter() - started) * 1000)
            assert len(reply) == 66 and reply[1] == 0xD5 and reply[11] == 0x20 and reply[-16:] == bytes(16)
            await asyncio.sleep(.001)
        echo.burst=128;echo.frontend_pid=process.pid
        await ws.send(b"\x02"+packet())
        for i in range(128):
            reply=await asyncio.wait_for(ws.recv(),3)
            assert reply[16]==i,('Burst reorder/loss',i,reply[16])
        print("PASS bounded UDP burst: 128 authenticated packets delivered in order without closing or increasing the queue",flush=True)
        assert len(records) == 1, "Gameplay packets reached Python IPC"
        await ws.send(b"\x03")
        assert json.loads(await ws.recv())["status"] == "reset"
        await ws.send([b"\x01" + REQUEST[:8], REQUEST[8:]])
        assert (await ws.recv())[0] == 1
        bad = bytearray(packet()); bad[-1] = 1
        await ws.send(b"\x02" + bad)
        try: await ws.recv()
        except ConnectionClosed as exc: assert exc.code == 1008
        else: raise AssertionError("Forged MAC accepted")
        await ws.close()
        for _ in range(20):
            ws = await open_client(); await ws.close()
        ws = await open_client()
        await asyncio.sleep(22)
        assert not ws.closed, "Heartbeat closed a healthy client"
        await ws.close()
        await asyncio.sleep(.1)
        assert not controls and not errors, errors
        assert process.poll() is None
        print("Native forwarding RTT: median %.3f ms, p99 %.3f ms, max %.3f ms" %
              (statistics.median(timings), sorted(timings)[197], max(timings)), flush=True)
        print("PASS: origin, denial, ticket redaction, fragmented control, reset, MAC, disconnect cleanup; no gameplay IPC", flush=True)
    finally:
        process.terminate()
        await asyncio.to_thread(process.wait) if hasattr(asyncio, "to_thread") else process.wait()
        transport.close(); server.close(); await server.wait_closed()
        for writer in list(controls): writer.close()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as path:
        root = Path(path)
        differential(root)
        asyncio.run(asyncio.wait_for(test(root), 45))
        asyncio.run(asyncio.wait_for(test(root, tls=True), 45))
