#!/usr/bin/env python3
"""Actual public browser WASM -> browser gateway -> TLS Room -> AI fixture.

Only disposable accounts and local fixture tokens are used. Supply a directory
containing the public emulator's index.html, JavaScript and WASM via --assets.
Requires the repo's requirements-test.txt and Playwright Chromium (NODE_PATH).
"""
import argparse
import asyncio
import hashlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import time
from urllib.parse import urlsplit

from test_transport_emulator import (PROJECT, REPO, Fixture, Lichess, PEPPER,
                                    SECRET, TOKEN, compile_services, port)
from websockets.legacy.server import serve

PROMOTION_ROUNDS = [
    ('e2e4', 'e7e5'), ('g1f3', 'b8c6'), ('f1c4', 'f8c5'),
    ('d2d3', 'd7d6'), ('b1c3', 'g8f6'), ('d1e2', 'd8e7'),
    ('f3g1', 'c6b8'), ('c1e3', 'c8e6'),
    ('a2a4', 'h7h5'), ('a4a5', 'h5h4'), ('a5a6', 'h4h3'),
    ('a6b7', 'h3g2'), ('b7a8q', 'g2h1q'),
    ('a8a7', 'h1h2'), ('a7a8', 'h2h1'), ('a8a7', 'h1h2'),
]


class PromotionLichess(Lichess):
    """Both sides promote after the visible history fills, then move normally."""
    def do_POST(self):
        prefix = '/api/board/game/game1234/move/'
        if not self.path.startswith(prefix):
            return super().do_POST()
        fixture = self.server.fixture
        try:
            self.check()
            self.rfile.read(int(self.headers.get('Content-Length', 0)))
            pair = PROMOTION_ROUNDS[len(fixture.moves) // 2]
            assert self.path[len(prefix):] == pair[0], self.path
            fixture.moves.extend(pair)
            fixture.updates.put(self.state())
            self.answer(200, {'ok': True})
        except Exception as exc:
            fixture.errors.append(str(exc))
            self.answer(500, {'error': 'Fixture request failed'})


async def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--assets', type=Path, required=True)
    ap.add_argument('--gateway-dir', type=Path, default=REPO / 'uzenet-browser')
    ap.add_argument('--promotion-test', action='store_true')
    ap.add_argument('--human', action='store_true')
    ap.add_argument('--direct-challenge', action='store_true')
    ap.add_argument('--guest-human', action='store_true')
    ap.add_argument('--ai-level', type=int, default=1, choices=range(1,9))
    ap.add_argument('--unlimited', action='store_true')
    ap.add_argument('--disconnect-test', action='store_true')
    ap.add_argument('--output', type=Path, default=PROJECT / 'default/browser-verification')
    args = ap.parse_args()
    args.human = args.human or args.direct_challenge or args.guest_human
    sys.path.insert(0, str(REPO / 'uzenet-browser'))
    sys.path.insert(0, str(args.gateway_dir.resolve()))
    from bridge import Bridge, UzeNetApplication
    args.output.mkdir(parents=True, exist_ok=True)
    fixture = Fixture(guest_ai=not args.human, minutes=3 if args.direct_challenge else 0 if args.unlimited else 10,
                      increment=3 if args.direct_challenge else 0 if args.unlimited else 5, level=args.ai_level,direct=args.direct_challenge,guest_human=args.guest_human)
    processes = []
    servers = []
    with tempfile.TemporaryDirectory(prefix='lichess-browser-') as directory, (args.output / 'verification.log').open('w') as log:
        root = Path(directory)
        http_port, ws_port, room_port, identity_port = [port() for _ in range(4)]
        origin = f'http://localhost:{http_port}'
        app = UzeNetApplication({'UZENET_DB_PATH': str(root / 'accounts.db'),
            'UZENET_DEVICE_PEPPER': PEPPER, 'UZENET_SESSION_SECRET': SECRET,
            'UZENET_SCRYPT_N': '1024', 'UZENET_CERT_DOWNLOAD_DIR': str(root / 'certs'),
            'UZENET_ROM_DIR': str(root / 'roms')})
        owner = app.store.register('ChessFixture', 'local-fixture-password', None)[0]
        with app.store.connect() as db:
            db.execute('INSERT INTO account_founders VALUES(?,?)', (owner, int(time.time())))
        app.store.set_browser_guest_settings({'browser_guests': True}, owner, '127.0.0.1')
        app.store.set_lichess_account(owner, 'fixture', 'Fixture', TOKEN, ['board:play'], SECRET)
        cookie = app._session_cookie(owner)[1].split(';')[0]
        csrf = app._session({'HTTP_COOKIE': cookie})['csrf']
        cert, key = root / 'server.crt', root / 'server.key'
        subprocess.run(['openssl', 'req', '-x509', '-newkey', 'rsa:2048', '-nodes',
            '-keyout', str(key), '-out', str(cert), '-days', '1', '-subj', '/CN=localhost'],
            check=True, stdout=log, stderr=log)
        binaries = await asyncio.to_thread(compile_services, root, room_port, identity_port,
                                           root / 'room.sock', cert, key, log)
        env = dict(os.environ, UZENET_DB_PATH=str(root / 'accounts.db'),
                   UZENET_DEVICE_PEPPER=PEPPER, UZENET_SESSION_SECRET=SECRET,
                   PYTHONDONTWRITEBYTECODE='1')
        def start(binary, environment=env):
            process = subprocess.Popen([str(binary)], env=environment, stdout=log, stderr=log)
            processes.append(process)
        async def until(predicate, timeout=10):
            deadline = time.monotonic() + timeout
            while time.monotonic() < deadline:
                if predicate(): return
                await asyncio.sleep(.02)
            raise TimeoutError('Local fixture did not start')
        def listening(number):
            import socket
            try:
                with socket.create_connection(('127.0.0.1', number), timeout=.1): return True
            except OSError: return False
        rom = (PROJECT / 'default/Lichess.uze').read_bytes()
        symbols = {}
        for line in subprocess.check_output(['avr-nm', '-n', str(PROJECT / 'default/Lichess.elf')], text=True).splitlines():
            fields = line.split()
            if len(fields) == 3 and fields[1] in 'bBdD': symbols[fields[2]] = int(fields[0], 16) - 0x800000
        index = (args.assets / 'index.html').read_bytes()
        class Handler(BaseHTTPRequestHandler):
            def log_message(self, *a): pass
            def do_POST(self): self.answer(b'{}', 'application/json')
            def answer(self, data, mime):
                self.send_response(200)
                self.send_header('Content-Type', mime)
                self.send_header('Content-Length', str(len(data)))
                self.send_header('Cache-Control', 'no-store')
                self.send_header('Set-Cookie', cookie + '; Path=/; SameSite=Lax')
                self.end_headers(); self.wfile.write(data)
            def do_GET(self):
                path = urlsplit(self.path).path
                if path == '/test/info':
                    data = json.dumps({'symbols': symbols, 'requests': fixture.requests, 'errors': fixture.errors,
                        'promotion_rounds': PROMOTION_ROUNDS if args.promotion_test else [],
                        'human': args.human, 'direct_challenge':args.direct_challenge,'guest_human':args.guest_human,'ai_level': args.ai_level, 'unlimited': args.unlimited,
                        'disconnect_test': args.disconnect_test}).encode(); mime = 'application/json'
                elif path == '/api/me':
                    data = json.dumps({'csrf_token': csrf}).encode(); mime = 'application/json'
                elif path == '/api/config': data = b'{"browser_guests":true}'; mime = 'application/json'
                elif path == '/api/roms':
                    data = json.dumps({'roms': [dict(id=41, title='Lichess', room_rom_id='UZCHESS1',
                        build=6, file_name='LICHESS.UZE', file_size=len(rom), sha256=hashlib.sha256(rom).hexdigest())]}).encode(); mime = 'application/json'
                elif path == '/api/roms/41/download': data = rom; mime = 'application/octet-stream'
                elif path.endswith('/') or path.endswith('index.html'): data = index; mime = 'text/html'
                else:
                    name = Path(path).name
                    if name.startswith('uzenet') and name.endswith('.js'):
                        data = (REPO / 'uzenet-site/try/uzenet-options-20261214.js').read_bytes()
                        data = data.replace(b'location.host + packetPath', f"(location.hostname + ':{ws_port}') + packetPath".encode())
                    elif name.startswith('cuzebox') and name.endswith('.js'):
                        data = (args.assets / 'served-cuzebox.js').read_bytes()
                    elif name.endswith('.wasm'): data = (args.assets / name).read_bytes()
                    else:
                        source = REPO / 'uzenet-site/try' / name
                        data = source.read_bytes() if source.is_file() and name in ('library.js', 'audio.js', 'sd-files.js') else b''
                    mime = 'application/wasm' if name.endswith('.wasm') else 'text/javascript'
                self.answer(data, mime)
        try:
            start(binaries[0]); await until(lambda: listening(identity_port))
            start(binaries[1]); await until(lambda: (root / 'room.sock').exists())
            provider = ThreadingHTTPServer(('127.0.0.1', 0), PromotionLichess if args.promotion_test else Lichess)
            provider.daemon_threads = True; provider.fixture = fixture
            servers.append(provider); threading.Thread(target=provider.serve_forever, daemon=True).start()
            start(binaries[2], dict(env, LICHESS_API_BASE=f'http://127.0.0.1:{provider.server_port}', LICHESS_GUEST_AI_USER_ID=str(owner),LICHESS_GUEST_HUMAN='1' if args.guest_human else '0'))
            await asyncio.sleep(.2)
            http = ThreadingHTTPServer(('127.0.0.1', http_port), Handler)
            http.daemon_threads = True; servers.append(http)
            threading.Thread(target=http.serve_forever, daemon=True).start()
            bridge = Bridge(app, None, origin, room_port=room_port, ca=str(cert))
            async with serve(bridge.handle, '127.0.0.1', ws_port, origins=[origin], max_size=1024):
                node = await asyncio.create_subprocess_exec('node', str(PROJECT / 'tests/test_browser_transport.cjs'),
                    origin + '/try/', str(args.output.resolve()))
                assert await node.wait() == 0, 'Browser integration failed; see screenshots/log'
            assert not fixture.errors, fixture.errors
            assert ('/api/challenge/ai' in fixture.requests) == (not args.human)
            assert ('/api/board/seek' in fixture.requests) == (args.human and not args.direct_challenge)
            assert ('/api/challenge/AB' in fixture.requests) == args.direct_challenge
            assert ('/api/board/game/game1234/resign' in fixture.requests) == (not args.disconnect_test or not args.human)
            assert fixture.moves == ([m for pair in PROMOTION_ROUNDS for m in pair]
                                     if args.promotion_test else ['e2e4', 'e7e5'])
            (args.output / 'result.json').write_text(json.dumps(dict(ok=True, actual_browser_wasm=True,
                fixture_only=True, late_connection_retry=True, guest_ai_only=not args.human,
                human_opponent=args.human, direct_challenge=args.direct_challenge,guest_human=args.guest_human,ai_level=args.ai_level, unlimited=args.unlimited,
                certificate_authentication=True, moves=fixture.moves, resignation_verified=not args.disconnect_test or not args.human,
                disconnect_cleanup_verified=args.disconnect_test,
                scrolling_promotions_verified=args.promotion_test,
                rom_sha256=hashlib.sha256(rom).hexdigest(), requests=fixture.requests), indent=2) + '\n')
            print('PASS: actual browser WASM, late guest connection, certificate TLS, AI game, moves and resignation')
        finally:
            fixture.updates.put(None)
            for process in reversed(processes):
                process.terminate()
                try: process.wait(timeout=3)
                except subprocess.TimeoutExpired: process.kill(); process.wait()
            for server in servers: server.shutdown(); server.server_close()

if __name__ == '__main__': asyncio.run(main())
