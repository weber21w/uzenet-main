"""Compare native and existing Python forwarding over real loopback WebSocket/UDP sockets."""
import asyncio
import json
import os
from pathlib import Path
import socket
import statistics
import struct
import subprocess
import sys
import tempfile
import time
from websockets.legacy.client import connect
from websockets.legacy.server import serve
from bridge import Bridge
from test_native_frontend import Echo, ROOT, REQUEST, TICKET, packet, record, send


async def measure(url, connections, hz):
    async def client():
        delays = []
        async with connect(url, origin="https://localhost", compression=None) as ws:
            await ws.send('{"protocol":"packets-v1"}')
            await ws.recv()
            await ws.send(b"\x01" + REQUEST)
            await ws.recv()
            start = time.perf_counter()
            pending = {}
            async def receive():
                for _ in range(hz * 5):
                    reply = await ws.recv()
                    sequence = struct.unpack_from("<I", reply, 15)[0]
                    delays.append((time.perf_counter() - pending.pop(sequence)) * 1000)
            rx = asyncio.create_task(receive())
            for sequence in range(hz * 5):
                p = bytearray(packet())
                struct.pack_into("<I", p, 14, sequence)
                pending[sequence] = time.perf_counter()
                await ws.send(b"\x02" + p)
                await asyncio.sleep(max(0, start + (sequence + 1) / hz - time.perf_counter()))
            await asyncio.wait_for(rx, 2)
        return delays
    values = sorted(v for group in await asyncio.gather(*(client() for _ in range(connections))) for v in group)
    return dict(connections=connections, packets_per_second=connections*hz, samples=len(values),
        median_ms=round(statistics.median(values), 3), p99_ms=round(values[int((len(values)-1)*.99)], 3),
        max_ms=round(max(values), 3))


async def baseline_server(port, udp_address):
    class Writer:
        def __init__(self, reader): self.reader = reader
        def write(self, data):
            assert data == REQUEST
            self.reader.feed_data(bytes(TICKET))
        async def drain(self): pass
    async def baseline(ws, path):
        udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        udp.connect(udp_address); udp.setblocking(False)
        try:
            await ws.recv(); await ws.send('{"status":"connected"}')
            reader = asyncio.StreamReader()
            await Bridge.run(None, ws, None, reader, Writer(reader), udp, {}, 0, 0)
        except Exception as exc:
            if type(exc).__name__ not in ("ConnectionClosedOK", "ConnectionClosedError"):
                raise
        finally: udp.close()
    async with serve(baseline, "127.0.0.1", port, compression=None):
        print("ready", flush=True)
        await asyncio.Future()


async def main(tmp):
    loop = asyncio.get_running_loop()
    transport, _ = await loop.create_datagram_endpoint(Echo, local_addr=("127.0.0.1", 0))
    udp_address = transport.get_extra_info("sockname")
    async def control(reader, writer):
        try:
            assert (await record(reader))[0] == 1
            assert (await record(reader))[0] == 2
            await send(writer, 7); await send(writer, 2, b'{"status":"connected"}')
            while True:
                assert await record(reader) == (3, b"\x01" + REQUEST)
                await send(writer, 5, bytes(TICKET))
        except (asyncio.IncompleteReadError, ConnectionError): pass
        finally: writer.close(); await writer.wait_closed()
    ipc = tmp / "control.sock"
    control_server = await asyncio.start_unix_server(control, str(ipc))
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0)); port = sock.getsockname()[1]
    process = subprocess.Popen([str(ROOT / "packet-frontend")], env={**os.environ,
        "UZENET_PUBLIC_URL":"https://localhost", "UZENET_BROWSER_CONTROL":str(ipc),
        "UZENET_PACKET_PORT":str(port), "UZENET_ROOM_PORT":str(udp_address[1])})
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0)); python_port = sock.getsockname()[1]
    python = subprocess.Popen([sys.executable, str(Path(__file__).resolve()), "--baseline",
                               str(python_port), str(udp_address[1])], stdout=subprocess.PIPE)
    try:
        assert await asyncio.wait_for(asyncio.to_thread(python.stdout.readline), 10) == b"ready\n"
        urls = {"python": "ws://127.0.0.1:%d/browser/ws" % python_port,
                "native": "ws://127.0.0.1:%d/browser/packets" % port}
        for connections, hz in ((2, 40), (8, 100)):
            for name, url in urls.items():
                print(json.dumps(dict(implementation=name, **await measure(url, connections, hz))), flush=True)
    finally:
        python.terminate(); await asyncio.to_thread(python.wait)
        process.terminate(); await asyncio.to_thread(process.wait)
        control_server.close(); await control_server.wait_closed(); transport.close()


if __name__ == "__main__":
    if "--baseline" in sys.argv:
        asyncio.run(baseline_server(int(sys.argv[2]), ("127.0.0.1", int(sys.argv[3]))))
    else:
        with tempfile.TemporaryDirectory() as path:
            asyncio.run(main(Path(path)))
