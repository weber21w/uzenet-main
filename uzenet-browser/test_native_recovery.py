"""Opt-in WebSocket replacement keeps the private lease and UDP socket intact."""
import asyncio
import json
import os
import socket
import subprocess
import tempfile
from pathlib import Path
from websockets import connect
from websockets.exceptions import ConnectionClosed
from test_native_frontend import record, send, Echo, packet, TICKET

ROOT = Path(__file__).resolve().parent
REQUEST = bytes([0x79, 8]) + b'RCF1SNP2' + bytes(4) + b'RC\1\0' + bytes([1, 4, 33]) + b'test'
TICKET[4] = 8
TICKET[6:10] = b'test'


async def test(tmp):
    live, authenticated, errors = set(), [], []
    async def control(reader, writer):
        live.add(writer)
        try:
            kind, body = await record(reader)
            assert kind == 1
            kind, body = await record(reader)
            assert kind == 2
            authenticated.append(writer)
            await send(writer, 7)
            await send(writer, 2, b'{"status":"connected"}')
            while True:
                kind, body = await record(reader)
                if kind == 8:
                    continue
                assert kind == 3
                if body[0] == 1:
                    assert body[1:] == REQUEST
                    await send(writer, 5, bytes(TICKET))
                else:
                    assert body == b'\3'
                    await send(writer, 6)
        except (asyncio.IncompleteReadError, ConnectionError):
            pass
        except Exception as exc:
            errors.append(exc)
        finally:
            live.discard(writer)
            writer.close()
            await writer.wait_closed()
    ipc = tmp / 'control.sock'
    server = await asyncio.start_unix_server(control, str(ipc))
    loop = asyncio.get_running_loop()
    transport, echo = await loop.create_datagram_endpoint(Echo, local_addr=('127.0.0.1', 0))
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0)); port = sock.getsockname()[1]
    process = subprocess.Popen([os.environ.get('NATIVE_FRONTEND', str(ROOT / 'packet-frontend'))], env={
        **os.environ, 'UZENET_PUBLIC_URL': 'https://localhost', 'UZENET_BROWSER_CONTROL': str(ipc),
        'UZENET_PACKET_PORT': str(port), 'UZENET_ROOM_PORT': str(transport.get_extra_info('sockname')[1])})
    url = f'ws://127.0.0.1:{port}/browser/packets'
    async def open_client(token=None):
        ws = await connect(url, origin='https://localhost', compression=None)
        await ws.send(json.dumps({'resume': token} if token else {'protocol': 'packets-v1'}))
        reply = json.loads(await ws.recv())
        assert reply['status'] == ('resumed' if token else 'connected')
        return ws
    async def request(ws):
        await ws.send(b'\1' + REQUEST)
        assert (await ws.recv())[0] == 1
        info = json.loads(await ws.recv())
        assert info['status'] == 'recovery_ready' and len(info['resume']) == 32
        return info['resume']
    async def rejected(token):
        ws = await connect(url, origin='https://localhost')
        await ws.send(json.dumps({'resume': token}))
        try:
            await ws.recv()
        except ConnectionClosed as exc:
            assert exc.code == 1008
        else:
            raise AssertionError('Invalidated capability was accepted')
    try:
        await asyncio.sleep(.2)
        ws = await open_client(); token = await request(ws)
        lease = authenticated[-1]
        # Lost TCP connection: the auth control socket and Room lease survive.
        ws.transport.abort()
        await asyncio.sleep(.1)
        assert lease in live
        ws = await open_client(token)
        assert len(authenticated) == 1
        await ws.send(b'\2' + packet())
        assert (await asyncio.wait_for(ws.recv(), 2))[1] == 0xD5
        # A half-open socket can be fenced without waiting for TCP timeouts.
        old = ws; ws = await open_client(token)
        await old.wait_closed()
        assert old.close_code == 1001 and len(authenticated) == 1
        await ws.send(b'\2' + packet())
        assert (await asyncio.wait_for(ws.recv(), 2))[1] == 0xD5
        await ws.send(b'\3')
        assert json.loads(await ws.recv())['status'] == 'reset'
        await rejected(token)
        # Explicit normal close is a leave, never a reserved browser session.
        token = await request(ws)
        await ws.close(); await asyncio.sleep(.1)
        await rejected(token)
        ws = await open_client(); token = await request(ws)
        ws.transport.abort()
        await asyncio.sleep(17.2)
        await rejected(token)
        await asyncio.sleep(.1)
        assert not live and not errors, errors
        assert process.poll() is None
        print('PASS native recovery: same auth lease, UDP forwarding, live socket fence, reset/leave invalidation, bounded expiry')
    finally:
        process.terminate(); process.wait(timeout=5)
        transport.close(); server.close(); await server.wait_closed()


if __name__ == '__main__':
    with tempfile.TemporaryDirectory(prefix='native-recovery-') as directory:
        asyncio.run(test(Path(directory)))
