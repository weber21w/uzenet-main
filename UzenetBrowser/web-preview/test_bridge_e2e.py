#!/usr/bin/env python3
"""Disposable staged website bridge -> real Identity/TLS Room -> browser test.

Run with web-preview/.venv/bin/python. Accounts, certificates, sockets, logs,
and native binaries live in one temporary directory. No production databases,
configuration, credentials, daemon, or public service is used. The fixture
wraps native bind() only to constrain Room's test listeners to loopback.
"""
from __future__ import annotations

import asyncio
import argparse
import hashlib
import importlib.util
import json
import os
from http import HTTPStatus
from pathlib import Path
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import time
from unittest.mock import patch
from urllib.parse import urlsplit

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parent
PREVIEW = ROOT / 'web-preview'
ORIGIN = 'https://localhost'
IDENTITY = b'\x20UZWEB001\x26\0\0\x35\0'
HEADER = struct.Struct('<BBHI')


def import_bridge():
    # Import the generated production bridge, with its actual dependencies.
    # The remote-baseline UzeSpy module is newer than the parent checkout.
    for directory in reversed((PREVIEW / 'bridge', PREVIEW / 'remote-baseline',
                                REPO / 'uzenet-browser', REPO / 'uzenet-api',
                                REPO / 'custom-firmware/tests')):
        sys.path.insert(0, str(directory))
    spec = importlib.util.spec_from_file_location('staged_uzeweb_bridge', PREVIEW / 'bridge/bridge.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    from test_relay_e2e import cert
    return module, cert


def compile_native(command):
    result = subprocess.run(list(map(str, command)), text=True, capture_output=True, timeout=90)
    if result.returncode:
        raise AssertionError('Native fixture compilation failed:\n' + result.stderr)


def free_port():
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        return sock.getsockname()[1]


async def until(predicate, description, processes=(), timeout=10):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        for name, process in processes:
            if process.poll() is not None:
                raise AssertionError(f'{name} exited with status {process.returncode}')
        if predicate():
            return
        await asyncio.sleep(.02)
    raise AssertionError('Timed out: ' + description)


class SerialReader:
    """Incremental UART record reader, independent of WebSocket boundaries."""
    def __init__(self, ws):
        self.ws, self.pending = ws, bytearray()

    async def more(self):
        data = await asyncio.wait_for(self.ws.recv(), 5)
        assert isinstance(data, bytes), 'Unexpected JSON after connection acknowledgement'
        self.pending.extend(data)

    async def record(self, marker, length):
        while True:
            index = self.pending.find(marker)
            if index >= 0 and len(self.pending) >= index + length:
                result = bytes(self.pending[index:index + length])
                del self.pending[:index + length]
                return result
            await self.more()

    async def browser(self):
        while True:
            while not self.pending:
                await self.more()
            if self.pending[0] & 0xf0 != 0xf0:
                del self.pending[0]
                continue
            while len(self.pending) < 2:
                await self.more()
            channel, length = self.pending[0] & 15, self.pending[1]
            while len(self.pending) < length + 2:
                await self.more()
            result = bytes(self.pending[2:length + 2])
            del self.pending[:length + 2]
            assert channel == 11, 'Browser received an unrelated service frame'
            assert 8 <= length <= 80, 'Browser reply exceeds firmware bounds'
            return result


def payload(kind, sequence, token, body=b''):
    raw = HEADER.pack(2, kind, sequence, token) + body
    return b'\xfb' + bytes((len(raw),)) + raw


async def exercise(serve_frontend=False, ready=None, backend='static'):
    from websockets.legacy.client import connect
    from websockets.legacy.server import serve
    from websockets.exceptions import ConnectionClosed, InvalidHandshake

    stop = asyncio.Event()
    if serve_frontend:
        loop = asyncio.get_running_loop()
        for sig in (signal.SIGINT, signal.SIGTERM):
            loop.add_signal_handler(sig, stop.set)

    with tempfile.TemporaryDirectory(prefix='uzeweb-bridge-e2e-') as temporary:
        work = Path(temporary)
        # Neither the API nor native children inherit live UZENET settings.
        environment = {'PATH': os.environ.get('PATH', '/usr/bin:/bin'),
                       'LANG': 'C.UTF-8', 'PYTHONUNBUFFERED': '1'}
        with patch.dict(os.environ, environment, clear=True):
            bridge_module, cert = import_bridge()
            app = bridge_module.UzeNetApplication({
                'UZENET_DB_PATH': str(work / 'accounts.db'),
                'UZENET_DEVICE_PEPPER': 'disposable-fixture-pepper-' * 2,
                'UZENET_SESSION_SECRET': 'disposable-fixture-session-' * 2,
                'UZENET_SCRYPT_N': '1024',
                'UZENET_CERT_DOWNLOAD_DIR': str(work / 'downloads'),
                'UZENET_ROM_DIR': str(work / 'roms'),
                'UZENET_ROM_UPDATER_DIR': str(work / 'updater'),
                'UZENET_PREFERENCES_ROOT': str(work / 'preferences'),
                'UZENET_ENROLLMENT_BASE': str(work / 'enrollment'),
                'UZENET_DEVELOPMENT_CA_CERT': str(work / 'unused-development-ca.crt'),
                'UZENET_ROOM_STATUS_PATH': str(work / 'room-status.json'),
                'UZENET_RADIO_STATUS_PATH': str(work / 'radio-status.json'),
                'UZENET_ROMS_STATUS_PATH': str(work / 'roms-status.json'),
                'UZENET_RADIO_CONTROL_PATH': str(work / 'radio-control.sock'),
                'UZENET_RADIO_HEALTH_PATH': str(work / 'radio-health.tsv'),
            })
            users = [app.store.register(name, 'disposable-fixture-password', None)[0]
                     for name in ('WebAllowed', 'WebDenied', 'WebNoRoom')]
            allowed, missing_browser, missing_room = users
            with app.store.connect() as db:
                db.execute("DELETE FROM user_permissions WHERE permission!='room.use'")
                db.execute('DELETE FROM user_permissions WHERE user_id=?', (missing_room,))
            for user in (allowed, missing_room):
                app.store.set_user_permission(allowed, user, 'browser.use', True, None)
            assert set(app.store.get_user(allowed)['permissions']) == {'room.use', 'browser.use'}
            assert not app.store.get_user(allowed)['is_founder']
            app.store.set_browser_guest_settings({'browser_guests': True}, allowed, None)
            cookies = [app._session_cookie(user)[1].split(';')[0] for user in users]
            csrf = [app._session({'HTTP_COOKIE': cookie})['csrf'] for cookie in cookies]

            crt, key = await asyncio.to_thread(cert, work, 'localhost')
            room_port = free_port()
            frontend_port = free_port() if serve_frontend else 0
            origin = f'http://localhost:{frontend_port}' if serve_frontend else ORIGIN
            identity_socket, room_socket = work / 'identity.sock', work / 'room.sock'
            bind_wrapper = work / 'loopback-bind.c'
            bind_wrapper.write_text('''#include <sys/socket.h>
#include <netinet/in.h>
int __real_bind(int,const struct sockaddr*,socklen_t);
int __wrap_bind(int fd,const struct sockaddr *addr,socklen_t len){
 if(addr && addr->sa_family==AF_INET && len>=sizeof(struct sockaddr_in)){
  struct sockaddr_in local=*(const struct sockaddr_in*)addr;
  if(local.sin_addr.s_addr==htonl(INADDR_ANY))local.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
  return __real_bind(fd,(const struct sockaddr*)&local,len);
 }
 return __real_bind(fd,addr,len);
}
''')
            flags = ['cc', '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror', '-pthread']
            compile_native([*flags, f'-DSOCK_PATH="{identity_socket}"',
                            REPO / 'uzenet-identity/uzenet-identity-server.c',
                            '-lcrypto', '-lsqlite3', '-o', work / 'identity'])
            compile_native([*flags, f'-DPORT={room_port}', f'-DUDP_PORT={room_port}',
                            f'-DROOM_SVC_SOCK_PATH="{room_socket}"',
                            f'-DIDENTITY_PATH="{identity_socket}"',
                            f'-DCERT_FILE="{crt}"', f'-DKEY_FILE="{key}"',
                            f'-DROOM_STATUS_PATH="{work}/room-status.json"',
                            '-DUZENET_UNFS_ENABLED=1', '-DUZENET_SUPPORT_ENABLED=1',
                            REPO / 'uzenet-room/uzenet-room-server.c',
                            REPO / 'uzenet-identity/uzenet-identity-client.c',
                            REPO / 'uzenet-audit/native.c', bind_wrapper, '-Wl,--wrap=bind',
                            '-lssl', '-lcrypto', '-lsqlite3', '-o', work / 'room'])

            processes, logs = [], []
            def launch(name, command, extra=None):
                log = (work / (name + '.log')).open('w')
                logs.append(log)
                process = subprocess.Popen(list(map(str, command)), cwd=work,
                    env={**environment, **(extra or {})}, stdin=subprocess.DEVNULL,
                    stdout=log, stderr=log)
                processes.append((name, process))
                return process

            def count(table):
                assert table in ('browser_devices', 'device_codes', 'device_certificates')
                with app.store.connect() as db:
                    return db.execute('SELECT COUNT(*) FROM ' + table).fetchone()[0]

            def room_status():
                try:
                    return json.loads((work / 'room-status.json').read_text())
                except (OSError, ValueError):
                    return {}

            try:
                launch('identity', [work / 'identity'], {
                    'UZENET_DB_PATH': str(work / 'accounts.db'),
                    'UZENET_DEVICE_PEPPER': 'disposable-fixture-pepper-' * 2})
                await until(identity_socket.exists, 'Identity UNIX listener', processes)
                launch('room', [work / 'room'], {'UZENET_UN_RELAY_IPV4': '127.0.0.1'})
                await until(room_socket.exists, 'Room UNIX listener', processes)
                log_config=work/'browser-log.json';log_config.write_text(json.dumps({'directory':str(work/'connections'),'max_bytes':1048576}))
                launch('sidecar', [sys.executable, ROOT / 'server/server.py',
                    '--backend', backend, '--room-socket', room_socket, '--log-config', log_config,
                    *(['--allow-loopback'] if serve_frontend else [])])
                await until(lambda: room_status().get('summary', {}).get('sidecars', 0) >= 1,
                            'browser sidecar attached to actual Room', processes)

                # This route uses transparent UART and must not instantiate the
                # gameplay endpoint; no endpoint library or simulated auth is used.
                bridge = bridge_module.Bridge(app, None, origin, room_port=room_port, ca=str(crt))
                rom = (ROOT / 'default/UZEBROWS.uze').read_bytes() if serve_frontend else b''
                metadata = json.loads((ROOT / 'official-rom.json').read_text()) if serve_frontend else {}
                # Keep the exact token paired with csrf[0]. This local fixture
                # omits Secure solely because its HTTP listener is loopback.
                cookie_header = cookies[0] + '; Path=/; HttpOnly; SameSite=Lax'
                assets = {'index.html', 'app.js', 'uzenet.js', 'cuzebox.js', 'cuzebox.wasm',
                          'source.tar.gz', 'frontend-source.tar.gz', 'LICENSE', 'README.md',
                          'build.json', 'manifest.json'}

                async def http_request(path, headers):
                    if headers.get('Upgrade', '').lower() == 'websocket':
                        return None
                    if not serve_frontend:
                        return HTTPStatus.NOT_FOUND, [('Content-Length', '0')], b''
                    path = urlsplit(path).path
                    mime = 'application/json'
                    if path == '/api/me':
                        session = app._session({'HTTP_COOKIE': headers.get('Cookie', '')})
                        if not session or session.get('uid') != allowed:
                            return HTTPStatus.UNAUTHORIZED, [('Content-Length', '0')], b''
                        body = json.dumps({**app.store.get_user(allowed), 'csrf_token': csrf[0]}).encode()
                    elif path == '/api/roms':
                        body = json.dumps({'roms': [{**metadata, 'id': 40,
                            'file_size': len(rom), 'sha256': hashlib.sha256(rom).hexdigest()}]}).encode()
                    elif path == '/api/roms/40/download':
                        body = rom;mime = 'application/octet-stream'
                    elif path == '/fixture/inline.html':
                        mime = 'text/html'
                        body = b'''<title>Inline image test</title>
                        <p id="dynamic">Waiting for JavaScript</p>
                        <p>Above image: 64-column text stays sharp.</p>
                        <p>ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+-</p>
                        <img src="/fixture/mountain.png" alt="Inline mountain">
                        <p>Below image: text continues on this same screen.</p>
                        <script>document.getElementById('dynamic').textContent='JavaScript text rendered on the server';</script>'''
                    elif path == '/fixture/mountain.png':
                        sys.path.insert(0, str(ROOT / 'server'))
                        from backends import demo_image
                        body = demo_image();mime = 'image/png'
                    elif path == '/fixture/vector.svg':
                        body = b'<svg xmlns="http://www.w3.org/2000/svg" width="240" height="80"><rect width="240" height="80" fill="red"/><rect x="120" width="120" height="80" fill="blue"/></svg>'
                        mime = 'image/svg+xml'
                    elif path == '/fixture/status':
                        snapshot = room_status()
                        body = json.dumps({'active_bridge_sessions': len(bridge.active),
                            'pending_bridge_sessions': bridge.pending,
                            'temporary_device_codes': count('device_codes'),
                            'temporary_certificates': count('device_certificates'),
                            'room_summary': snapshot.get('summary', {}),
                            'room_clients': [{key: client.get(key) for key in
                                ('uid', 'certificate', 'rsvp_id', 'tcp_gameplay')}
                                for client in snapshot.get('clients', [])]}).encode()
                    elif path in ('/', '/favicon.ico'):
                        if path == '/':
                            return HTTPStatus.FOUND, [('Location', '/try/browser/'),
                                ('Set-Cookie', cookie_header), ('Content-Length', '0')], b''
                        body=b'';mime='image/x-icon'
                    else:
                        prefix = '/try/browser/'
                        name = path[len(prefix):] if path.startswith(prefix) else ''
                        if name == '' and path == prefix:
                            name = 'index.html'
                        if name not in assets:
                            return HTTPStatus.NOT_FOUND, [('Content-Length', '0')], b''
                        body = (PREVIEW / 'frontend' / name).read_bytes()
                        mime = ('application/wasm' if name.endswith('.wasm') else
                                'text/javascript' if name.endswith('.js') else
                                'text/html' if name.endswith('.html') else
                                'application/gzip' if name.endswith('.gz') else
                                'application/json' if name.endswith('.json') else 'text/plain')
                    return HTTPStatus.OK, [('Content-Type', mime), ('Content-Length', str(len(body))),
                        ('Cache-Control', 'no-store'), ('Set-Cookie', cookie_header)], body

                async with serve(bridge.handle, '127.0.0.1', frontend_port, origins=[origin],
                                 process_request=http_request, max_size=1024) as listener:
                    url = f'ws://127.0.0.1:{listener.sockets[0].getsockname()[1]}/browser/ws'
                    async def clean():
                        await until(lambda: not bridge.active and bridge.pending == 0 and
                                    all(count(table) == 0 for table in
                                        ('browser_devices', 'device_codes', 'device_certificates')),
                                    'ephemeral browser identity cleanup', processes)

                    async def denied(request, cookie=None, code=1011):
                        headers = {'Cookie': cookie} if cookie else None
                        async with connect(url, origin=origin, extra_headers=headers) as ws:
                            await ws.send(json.dumps({'protocol': 'uzeweb-v1', **request}))
                            try:
                                await asyncio.wait_for(ws.recv(), 5)
                            except ConnectionClosed:
                                pass
                            else:
                                raise AssertionError('Unauthorized browser connection was accepted')
                            assert ws.close_code == code
                        await clean()

                    try:
                        async with connect(url, origin='https://untrusted.invalid'):
                            raise AssertionError('Cross-origin WebSocket was accepted')
                    except InvalidHandshake:
                        pass
                    app.store.set_browser_guest_settings({'browser_guests': False}, allowed, None)
                    await denied({'guest': True})
                    app.store.set_browser_guest_settings({'browser_guests': True}, allowed, None)
                    await denied({'csrf': csrf[1]}, cookies[1])
                    await denied({'csrf': csrf[2]}, cookies[2])
                    await denied({'csrf': 'wrong-fixture-token'}, cookies[0])

                    async with connect(url, origin=origin, extra_headers={'Cookie': cookies[0]}) as ws:
                        await ws.send(json.dumps({'protocol': 'uzeweb-v1', 'csrf': csrf[0]}))
                        ack = json.loads(await asyncio.wait_for(ws.recv(), 15))
                        assert ack['protocol'] == 'uzeweb-v1' and ack['status'] == 'connected'
                        assert ack['transport'] == 'relay'
                        assert all(count(table) == 1 for table in
                                   ('browser_devices', 'device_codes', 'device_certificates'))
                        reader = SerialReader(ws)
                        await ws.send(b'\x37')
                        assert await reader.record(b'\x38', 1) == b'\x38'
                        # Fragment the real ROM probe across WebSocket records.
                        for fragment in (IDENTITY[:3], IDENTITY[3:10], IDENTITY[10:]):
                            await ws.send(fragment)
                        assert await reader.record(b'\x36', 10) == b'\x36' + bytes(9)
                        mac = bytes((2, 0, 0, 0, 0, 1))
                        await ws.send(payload(0x20, 1, 0, mac))
                        hello = await reader.browser()
                        version, kind, sequence, token = HEADER.unpack_from(hello)
                        assert (version, kind, sequence) == (2, 0xa0, 1) and token
                        assert hello[8:] == mac

                        rows = [bytearray(b' ' * 64) for _ in range(28)]
                        commands = idle = 0
                        text = ''
                        for sequence in range(2, 260):
                            request = payload(0x21, sequence, token, bytes(3))
                            await ws.send(request)
                            response = await reader.browser()
                            version, kind, echoed, session = HEADER.unpack_from(response)
                            assert version == 2 and echoed == sequence and session == token
                            assert kind in (0xa1, 0xa2), 'Browser sidecar rejected a valid POLL'
                            if kind == 0xa1:
                                command = response[8:];assert command;commands += 1;idle = 0
                                if command[0] == 1:
                                    rows = [bytearray(b' ' * 64) for _ in range(28)]
                                elif command[0] == 3:
                                    _, row, col, flags, length = command[:5]
                                    assert row < 28 and col + length <= 64 and flags < 2
                                    assert len(command) == 5 + length
                                    rows[row][col:col + length] = command[5:]
                            else:
                                idle += 1
                                await asyncio.sleep(.01)
                            text = '\n'.join(row.decode('ascii') for row in rows)
                            if idle >= 3 and 'Uzenet Browser' in text and 'built-in color picture' in text:
                                # Retrying a request must replay the same response.
                                await ws.send(request)
                                assert await reader.browser() == response
                                break
                        else:
                            raise AssertionError('Built-in browser page did not converge through actual Room')
                        assert commands > 10
                        await until(lambda: any(client.get('uid') == allowed and client.get('certificate')
                                        for client in room_status().get('clients', [])),
                                    'Room certificate identity belongs to the regular API account', processes)
                        snapshot = room_status()
                        assert not snapshot['summary']['open_matches'] and not snapshot['summary']['running_matches']
                        assert all(not client['rsvp_id'] and not client['tcp_gameplay']
                                   for client in snapshot['clients'])

                        # Identified browser clients cannot reach UNOS through
                        # this route, even with a correctly framed request.
                        await ws.send(b'\xf9\x08' + bytes(8))
                        await asyncio.wait_for(ws.wait_closed(), 5)
                        assert ws.close_code == 1011
                    await clean()
                    assert set(app.store.get_user(allowed)['permissions']) == {'room.use', 'browser.use'}
                    # A web guest receives its own short-lived certificate and
                    # only browser/Room permissions, with normal revocation.
                    async with connect(url, origin=origin) as ws:
                        await ws.send(json.dumps({'protocol': 'uzeweb-v1', 'guest': True}))
                        ack = json.loads(await asyncio.wait_for(ws.recv(), 15))
                        assert ack['protocol'] == 'uzeweb-v1' and ack['status'] == 'connected'
                        guest_uid = next(iter(bridge.active))
                        guest_user = app.store.get_user(guest_uid)
                        assert guest_uid != allowed and guest_user['display_name'].startswith('Guest')
                        assert {'room.use', 'browser.use', 'browser.guest'}.issubset(guest_user['permissions'])
                        assert set(guest_user['permissions']) <= {'room.use', 'browser.use', 'browser.guest', 'browser.guest.isolated'}
                        reader = SerialReader(ws)
                        await ws.send(b'\x37' + IDENTITY)
                        assert await reader.record(b'\x38', 1) == b'\x38'
                        assert await reader.record(b'\x36', 10) == b'\x36' + bytes(9)
                        mac = bytes((2, 0, 0, 0, 0, 2))
                        await ws.send(payload(0x20, 1, 0, mac))
                        hello = await reader.browser()
                        assert hello[1] == 0xa0 and hello[8:] == mac
                        guest_token = HEADER.unpack_from(hello)[3]
                        assert guest_token != token
                        await ws.send(payload(0x21, 2, guest_token, bytes(3)))
                        assert (await reader.browser())[1] in (0xa1, 0xa2)
                        await ws.send(payload(0x21, 3, token, bytes(3)))
                        denied_token = await reader.browser()
                        assert denied_token[1] == 0xff and denied_token[8] == 2
                    await clean()
                    assert app.store.get_user(guest_uid)['status'] == 'suspended'
                    assert not app.store.get_user(guest_uid)['permissions']
                    if serve_frontend:
                        ready.parent.mkdir(parents=True, exist_ok=True)
                        ready.write_text(json.dumps({'url': origin + '/try/browser/', 'pid': os.getpid()}) + '\n')
                        print('Fixture ready: ' + origin + '/try/browser/', flush=True)
                        try:
                            await stop.wait()
                        finally:
                            ready.unlink(missing_ok=True)
                # Closing the HTTP/WebSocket listener also closes any live
                # frontend clients; verify their real credentials were revoked.
                await clean()
            finally:
                for _, process in reversed(processes):
                    if process.poll() is None:
                        process.terminate()
                    try:
                        process.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        process.kill();process.wait(timeout=5)
                for log in logs:
                    log.close()
    print('PASS: staged uzeweb-v1 WebSocket bridge, regular account without SSH, real Identity/mTLS Room,')
    print('      built-in page, origin/CSRF/permission/guest denial, tunnel isolation and ephemeral identity cleanup')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serve-frontend', action='store_true',
                        help='After the real bridge checks, serve the actual frontend until terminated')
    parser.add_argument('--ready', type=Path, help='Write only the local frontend URL and PID here when ready')
    parser.add_argument('--backend', choices=('static', 'chromium'), default='static')
    options = parser.parse_args()
    if options.serve_frontend and not options.ready:
        parser.error('--serve-frontend requires --ready PATH')
    if options.serve_frontend:
        asyncio.run(exercise(True, options.ready.resolve(), options.backend))
    else:
        asyncio.run(asyncio.wait_for(exercise(backend=options.backend), 90))
