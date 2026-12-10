"""Local web UzeSpy for page development: real Identity, Room and chat sidecar.

Serves uzenet-site, /api and /browser/ws from one origin (http://localhost:PORT),
signs the browser in as SpyTester through /fixture-login, and adds a second
player who chats and holds a public relay match open so the Rooms tab has data.
Not for production. Usage: python3 uzespy_fixture.py [port]
"""
import asyncio
import http
import io
import json
import mimetypes
import os
from pathlib import Path
import shlex
import socket
import struct
import subprocess
import sys
import tempfile
from urllib.parse import urlsplit

from websockets.legacy.client import connect
from websockets.legacy.server import serve
from bridge import Bridge, UzeNetApplication, library

ROOT = Path(__file__).resolve().parents[1]
SITE = ROOT / 'uzenet-site'
sys.path.insert(0, str(ROOT / 'custom-firmware/tests'))
from test_relay_e2e import cert, run
from test_bridge import wire


def wsgi(app, method, path, headers):
    query = urlsplit(path)
    environ = {'REQUEST_METHOD': method, 'PATH_INFO': query.path, 'QUERY_STRING': query.query,
               'wsgi.input': io.BytesIO(b''), 'CONTENT_LENGTH': '0', 'REMOTE_ADDR': '127.0.0.1',
               'SERVER_NAME': 'localhost', 'SERVER_PORT': '80', 'wsgi.url_scheme': 'http'}
    for key, value in headers.raw_items():
        environ['HTTP_' + key.upper().replace('-', '_')] = value
    status = {}
    def start_response(line, response_headers, exc_info=None):
        status['code'] = int(line.split()[0]); status['headers'] = response_headers
    body = b''.join(app(environ, start_response))
    return http.HTTPStatus(status['code']), status['headers'], body


async def main(port):
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        app = UzeNetApplication({'UZENET_DB_PATH': str(root / 'accounts.db'),
            'UZENET_DEVICE_PEPPER': 'p' * 40, 'UZENET_SESSION_SECRET': 's' * 40, 'UZENET_SCRYPT_N': '1024',
            'UZENET_CERT_DOWNLOAD_DIR': str(root / 'certs'), 'UZENET_ROM_DIR': str(root / 'roms')})
        tester, other = (app.store.register(name, 'long-test-password', None)[0] for name in ('SpyTester', 'PixelPal'))
        crt, key = cert(root, 'localhost')
        with socket.socket() as s:
            s.bind(('127.0.0.1', 0)); room_port = s.getsockname()[1]
        ident, room_sock = root / 'identity.sock', root / 'room.sock'
        run('cc', '-std=c11', '-O2', '-pthread', f'-DSOCK_PATH="{ident}"',
            ROOT / 'uzenet-identity/uzenet-identity-server.c', '-lcrypto', '-lsqlite3', '-o', root / 'identity')
        run('cc', '-std=gnu11', '-O2', '-pthread', f'-DPORT={room_port}', f'-DUDP_PORT={room_port}',
            f'-DROOM_SVC_SOCK_PATH="{room_sock}"', f'-DIDENTITY_PATH="{ident}"', f'-DCERT_FILE="{crt}"',
            f'-DKEY_FILE="{key}"', f'-DROOM_STATUS_PATH="{root / "status.json"}"', '-o', root / 'room',
            ROOT / 'uzenet-room/uzenet-room-server.c', ROOT / 'uzenet-identity/uzenet-identity-client.c', '-lssl', '-lcrypto')
        run('cc', '-std=c11', '-O2', f'-I{ROOT / "uzenet-room"}', f'-DROOM_SVC_SOCK_PATH="{room_sock}"',
            ROOT / 'uzenet-uzespy/uzenet-uzespy.c', '-o', root / 'uzespy')
        procs = [subprocess.Popen([str(root / 'identity')], env={**os.environ,
                 'UZENET_DB_PATH': str(root / 'accounts.db'), 'UZENET_DEVICE_PEPPER': 'p' * 40})]
        try:
            while not ident.exists(): await asyncio.sleep(.02)
            procs.append(subprocess.Popen([str(root / 'room')], env={**os.environ, 'UZENET_UN_RELAY_IPV4': '127.0.0.1'}))
            while not room_sock.exists(): await asyncio.sleep(.02)
            procs.append(subprocess.Popen([str(root / 'uzespy')]))
            await asyncio.sleep(.3)
            origin = f'http://localhost:{port}'
            bridge = Bridge(app, library(), origin, room_port=room_port, ca=str(crt))

            async def process_request(path, headers):
                if path == '/browser/ws': return None
                if path == '/fixture-login':
                    cookie = app._session_cookie(tester)[1].replace('; Secure', '')
                    return http.HTTPStatus.FOUND, [('Set-Cookie', cookie), ('Location', '/spy/')], b''
                if path.startswith('/api/'):
                    # This one-origin server only sees GET; presence.js tolerates a failed POST.
                    return wsgi(app, 'GET', path, headers)
                local = (SITE / urlsplit(path).path.lstrip('/')).resolve()
                if local.is_dir(): local = local / 'index.html'
                if SITE.resolve() not in local.parents or not local.is_file():
                    return http.HTTPStatus.NOT_FOUND, [], b'not found'
                kind = mimetypes.guess_type(local.name)[0] or 'application/octet-stream'
                return http.HTTPStatus.OK, [('Content-Type', kind), ('Cache-Control', 'no-store')], local.read_bytes()

            async def friend():
                cookie = app._session_cookie(other)[1].split(';')[0]
                csrf = app._session({'HTTP_COOKIE': cookie})['csrf']
                url = f'ws://127.0.0.1:{port}/browser/ws'
                game = await connect(url, origin=origin, extra_headers={'Cookie': cookie})
                await game.send(json.dumps({'protocol': 'uart-v4', 'csrf': csrf}))
                await game.recv()
                cfg = b'WEBTEST1' + struct.pack('<II', 1, 0) + bytes([1, 2, 0xc2])
                await game.send(wire(bytes([1, 1]) + cfg + bytes([2, 0])))
                lobby = await connect(url, origin=origin, extra_headers={'Cookie': cookie})
                await lobby.send(json.dumps({'protocol': 'uzespy-v1', 'csrf': csrf}))
                lines = ['Anyone up for a match?', 'I opened a room, join from /try/ :)', 'gg last round!']
                n = 0
                while True:
                    try: await asyncio.wait_for(lobby.recv(), 20)
                    except asyncio.TimeoutError:
                        await lobby.send(json.dumps({'op': 'chat', 'text': lines[n % len(lines)]})); n += 1

            async with serve(bridge.handle, '127.0.0.1', port, origins=[origin], max_size=1024,
                             process_request=process_request):
                asyncio.create_task(friend())
                print(f'UzeSpy fixture ready: {origin}/fixture-login', flush=True)
                await asyncio.Future()
        finally:
            for proc in reversed(procs): proc.terminate(); proc.wait(timeout=5)


if __name__ == '__main__':
    asyncio.run(main(int(sys.argv[1]) if len(sys.argv) > 1 else 18850))
