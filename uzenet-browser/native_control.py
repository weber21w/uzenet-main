"""Private session control for the native gameplay frontend; never forwards UDP."""
import asyncio
import json
import os
import struct
from pathlib import Path


class NativeDisconnected(ConnectionError):
    pass


class NativeSocket:
    native = True

    def __init__(self, reader, writer, headers):
        self.reader, self.writer = reader, writer
        self.request_headers = {k: v for k, v in headers.items() if k != "Peer"}
        self.remote_address = (headers["Peer"], 0)
        self.close_code = None
        self.native_bytes_in = self.native_bytes_out = 0

    async def record(self, kind, body=b""):
        if len(body) > 4096:
            raise ValueError("Control record too large")
        self.writer.write(struct.pack("!BH", kind, len(body)) + body)
        await self.writer.drain()

    async def recv(self):
        try:
            while True:
                kind, size = struct.unpack("!BH", await self.reader.readexactly(3))
                if size > 1024 or kind not in (2, 3, 8):
                    raise ValueError("Invalid native control record")
                body = await self.reader.readexactly(size)
                if kind == 8:
                    self.native_bytes_in, self.native_bytes_out = struct.unpack("!QQ", body)
                    continue
                return body.decode("utf-8") if kind == 2 else body
        except asyncio.IncompleteReadError as exc:
            raise NativeDisconnected() from exc

    async def send(self, data):
        if not isinstance(data, str):
            raise ValueError("Gameplay must remain in native frontend")
        await self.record(2, data.encode("utf-8"))

    async def close(self, code=1000, reason=""):
        if self.close_code is None:
            self.close_code = code
            await self.record(4, struct.pack("!H", code) + reason.encode("utf-8")[:123])


async def serve_native(bridge, path):
    async def accept(reader, writer):
        ws = None
        try:
            kind, size = struct.unpack("!BH", await asyncio.wait_for(reader.readexactly(3), 5))
            if kind != 1 or size > 4096:
                raise ValueError("Invalid native handshake")
            headers = json.loads(await asyncio.wait_for(reader.readexactly(size), 5))
            if (not isinstance(headers, dict) or
                    set(headers) != {"Origin", "Cookie", "X-Forwarded-For", "Peer"} or
                    any(not isinstance(v, str) for v in headers.values())):
                raise ValueError("Invalid native headers")
            ws = NativeSocket(reader, writer, headers)
            await bridge.handle(ws, "/browser/ws")
        except (asyncio.IncompleteReadError, ConnectionError, asyncio.TimeoutError, ValueError):
            pass
        finally:
            if ws and ws.close_code is not None:
                # Let the frontend deliver its WebSocket close before losing IPC.
                async def drain_close():
                    while await reader.read(1024):
                        pass
                try:
                    await asyncio.wait_for(drain_close(), 2)
                except (asyncio.TimeoutError, ConnectionError):
                    pass
            writer.close()
            await writer.wait_closed()

    target = Path(path)
    # The service owns a private RuntimeDirectory; no public IPC listener.
    if target.exists():
        if not target.is_socket():
            raise ValueError("Control path is not a socket")
        target.unlink()
    server = await asyncio.start_unix_server(accept, path=path, limit=8192)
    os.chmod(path, 0o600)
    return server


async def run_native(bridge, ws, reader, writer, session, uid, device):
    from packet_gateway import PacketGateway
    gateway = PacketGateway()
    tickets = asyncio.Queue(maxsize=1)
    closed = asyncio.Event()

    async def read_control():
        while True:
            header = await reader.readexactly(2)
            if header == b"!M":
                await reader.readexactly(2)
            elif header == b"UN":
                suffix = await reader.readexactly(2)
                if suffix == b"CT":
                    tickets.put_nowait(b"UNCT" + await reader.readexactly(64))
                elif suffix == b"CX":
                    closed.set()
                    bridge.chat.bind(ws.chat_token)
                else:
                    raise ValueError("Unexpected Room control record")
            else:
                raise ValueError("Unexpected Room control record")

    async def requests():
        nonlocal gateway
        while True:
            payload = await ws.recv()
            if not isinstance(payload, bytes) or not payload:
                raise ValueError("Invalid native match control")
            if payload == b"\x03":
                bridge.chat.bind(ws.chat_token)
                closed.clear()
                writer.write(b"\x7a")
                await writer.drain()
                await asyncio.wait_for(closed.wait(), 5)
                gateway = PacketGateway()
                while not tickets.empty():
                    tickets.get_nowait()
                await ws.record(6)
            elif payload[0] == 1:
                writer.write(gateway.control(payload[1:]))
                await writer.drain()
                ticket = await asyncio.wait_for(tickets.get(), 5)
                gateway.accept_ticket(ticket)
                bridge.chat.bind(ws.chat_token, ticket)
                await ws.record(5, ticket)
            else:
                raise ValueError("Gameplay reached Python control service")

    async def policy():
        import time
        while True:
            await asyncio.sleep(10)
            if "guest_settings" in session:
                current = bridge.app.store.browser_guest_settings()
                if any(session["guest_settings"][k] != current[k]
                       for k in ("browser_guests", "browser_guests_registered")):
                    await ws.close(1008, "Guest settings changed; reconnect")
                    return
            user = bridge.app.store.get_user(uid)
            with bridge.app.store.connect() as db:
                valid = db.execute("SELECT 1 FROM device_codes WHERE id=? AND revoked_at IS NULL", (device,)).fetchone()
            if (not valid or not user or user["status"] != "active" or time.time() >= session["exp"] or
                    not {"room.use", "gameplay.use"}.issubset(user["permissions"])):
                await ws.close(1008, "Sign in or gameplay permission required")
                return

    tasks = [asyncio.create_task(fn()) for fn in (read_control, requests, policy)]
    try:
        done, _ = await asyncio.wait(tasks, timeout=7200, return_when=asyncio.FIRST_COMPLETED)
        for task in done:
            task.result()
    finally:
        for task in tasks:
            task.cancel()
        await asyncio.gather(*tasks, return_exceptions=True)
