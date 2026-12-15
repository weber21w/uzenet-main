#!/usr/bin/env python3
"""Actual AVR ROM -> UART/TLS bridge -> Identity/Room -> relay -> HTTP fixture.

Uses only temporary accounts, certificates and fixture tokens. No live Lichess
or UzeNet server is contacted. Requires the native CUzeBox API and AVR tools.
"""
from __future__ import annotations
import argparse
import hashlib
import hmac
import json
import os
from pathlib import Path
import queue
import select
import shutil
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs

PROJECT = Path(__file__).resolve().parents[1]
REPO = PROJECT.parents[1]
sys.path.insert(0, str(REPO / 'uzenet-api'))
from account_store import AccountStore
from esp_cert import generate_esp_certificate, parse_esp_certificate

UID = 42
TOKEN = 'lip_local_transport_fixture'
SECRET = 'local-lichess-transport-test-session-secret'
PEPPER = 'local-lichess-transport-test-device-pepper'
CODE = b'12345678'


def port():
    with socket.socket() as probe:
        probe.bind(('127.0.0.1', 0))
        return probe.getsockname()[1]


def wait_for(predicate, timeout=8):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        value = predicate()
        if value:
            return value
        time.sleep(.02)
    raise TimeoutError('Expected test condition did not occur')


class Fixture:
    def __init__(self, guest_ai=False, minutes=10, increment=5, level=1, direct=False,guest_human=False):
        # Guest mode uses a different UzeNet user's encrypted account row.
        self.guest_ai = guest_ai
        self.direct = direct
        self.guest_human = guest_human
        self.minutes, self.increment, self.level = minutes, increment, level
        self.event_open = threading.Event()
        self.seek = threading.Event()
        self.paired = threading.Event()
        self.updates = queue.Queue()
        self.requests = []
        self.moves = []
        self.errors = []


class Lichess(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def check(self):
        assert self.headers.get('Authorization') == 'Bearer ' + TOKEN
        self.server.fixture.requests.append(self.path)

    def headers_stream(self):
        self.send_response(200)
        self.send_header('Content-Type', 'application/x-ndjson')
        self.end_headers()

    def line(self, value):
        self.wfile.write((json.dumps(value, separators=(',', ':')) + '\n').encode())
        self.wfile.flush()

    def answer(self, status, value):
        body = json.dumps(value).encode()
        self.send_response(status)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)
        self.wfile.flush()

    def state(self, **extra):
        fixture = self.server.fixture
        value = dict(type='gameState', moves=' '.join(fixture.moves), status='started', **extra)
        if fixture.minutes or fixture.increment:
            value.update(wtime=(fixture.minutes * 60 - 1) * 1000,
                         btime=(fixture.minutes * 60 - 2) * 1000,
                         winc=fixture.increment * 1000, binc=fixture.increment * 1000)
        return value

    def do_GET(self):
        fixture = self.server.fixture
        try:
            self.check()
            if self.path == '/api/account/playing?nb=1':
                assert fixture.guest_ai or fixture.direct or fixture.guest_human
                self.answer(200, {'nowPlaying': []})
            elif self.path == '/api/stream/event':
                self.headers_stream()
                fixture.event_open.set()
                assert fixture.seek.wait(30)
                self.line({'type': 'gameStart', 'game': {
                    'gameId': 'game1234', 'fullId': 'game1234ABCD',
                    'color': 'white', 'hasMoved': False}})
                fixture.paired.set()
            elif self.path == '/api/board/game/stream/game1234':
                self.headers_stream()
                self.line({'type': 'gameFull', 'id': 'game1234', 'rated': False,
                           'variant': {'key': 'standard'}, 'initialFen': 'startpos',
                           'state': self.state()})
                while True:
                    value = fixture.updates.get(timeout=90)
                    if value is None:
                        return
                    self.line(value)
                    if value['status'] != 'started':
                        return
            else:
                raise AssertionError('Unexpected GET ' + self.path)
        except (BrokenPipeError, ConnectionResetError):
            pass
        except Exception as exc:
            fixture.errors.append(str(exc))

    def do_POST(self):
        fixture = self.server.fixture
        try:
            self.check()
            body = self.rfile.read(int(self.headers.get('Content-Length', 0)))
            if self.path == '/api/challenge/ai':
                assert fixture.guest_ai
                fields = parse_qs(body.decode())
                expected = {'level': [str(fixture.level)], 'variant': ['standard'], 'color': ['random']}
                if fixture.minutes or fixture.increment:
                    expected.update({'clock.limit': [str(fixture.minutes * 60)],
                                     'clock.increment': [str(fixture.increment)]})
                assert fields == expected, fields
                self.answer(201, {'id': 'game1234', 'player': 'white', 'turns': 0,
                                  'rated': False, 'source': 'ai', 'variant': {'key': 'standard'}})
                fixture.paired.set()
            elif self.path == '/api/challenge/AB':
                assert fixture.direct and fixture.event_open.is_set()
                assert parse_qs(body.decode()) == {'rated':['false'],'clock.limit':['180'],
                    'clock.increment':['3'],'variant':['standard'],'color':['random'],'keepAliveStream':['true']}
                self.headers_stream();self.line({'id':'game1234','status':'created'})
                fixture.seek.set();assert fixture.paired.wait(30)
                self.line({'done':'accepted'})
            elif self.path == '/api/board/seek':
                assert not fixture.guest_ai
                assert fixture.event_open.is_set()
                fields = parse_qs(body.decode())
                assert fields == {'rated': ['false'], 'time': [str(fixture.minutes)],
                                  'increment': [str(fixture.increment)], 'variant': ['standard'],
                                  'color': ['random']}, fields
                self.headers_stream()
                fixture.seek.set()
                assert fixture.paired.wait(30)
            elif self.path == '/api/board/game/game1234/move/e2e4':
                assert not fixture.moves
                fixture.moves.extend(('e2e4', 'e7e5'))
                # One early snapshot contains the accepted move and fast reply.
                fixture.updates.put(self.state())
                self.answer(200, {'ok': True})
            elif self.path == '/api/board/game/game1234/resign':
                self.answer(200, {'ok': True})
                value = self.state()
                value.update(status='resign', winner='black')
                fixture.updates.put(value)
            else:
                raise AssertionError('Unexpected POST ' + self.path)
        except (BrokenPipeError, ConnectionResetError):
            pass
        except Exception as exc:
            fixture.errors.append(str(exc))
            self.answer(500, {'error': 'Fixture request failed'})


def compile_services(root, room_port, identity_port, room_socket, cert, key, log):
    identity = root / 'identity'
    room = root / 'room'
    relay = root / 'lichess'
    common = ['gcc', '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror', '-pthread',
              '-I' + str(REPO / 'uzenet-identity/tests/include')]
    audit = str(REPO / 'uzenet-audit/native.c')
    commands = [
        common + [f'-DIDENTITY_TCP_PORT={identity_port}', '-o', str(identity),
                  str(REPO / 'uzenet-identity/uzenet-identity-server.c'), audit,
                  '-lcrypto', '-l:libsqlite3.so.0'],
        common + [f'-DPORT={room_port}', f'-DUDP_PORT={room_port}',
                  f'-DIDENTITY_TCP_PORT={identity_port}',
                  f'-DROOM_SVC_SOCK_PATH="{room_socket}"',
                  f'-DROOM_STATUS_PATH="{root / "room-status.json"}"',
                  f'-DCERT_FILE="{cert}"', f'-DKEY_FILE="{key}"', '-o', str(room),
                  str(REPO / 'uzenet-room/uzenet-room-server.c'),
                  str(REPO / 'uzenet-identity/uzenet-identity-client.c'), audit,
                  '-lssl', '-lcrypto', '-l:libsqlite3.so.0'],
        common + [f'-DROOM_SOCKET_PATH="{room_socket}"', '-o', str(relay),
                  str(REPO / 'uzenet-lichess/uzenet-lichess.c'), audit,
                  '-lcurl', '-lcrypto', '-l:libsqlite3.so.0']]
    for command in commands:
        subprocess.run(command, check=True, stdout=log, stderr=log)
    return identity, room, relay


def receive_exact(sock, length):
    data = bytearray()
    while len(data) < length:
        part = sock.recv(length - len(data))
        if not part:
            raise EOFError('Room closed connection')
        data.extend(part)
    return bytes(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emulator', type=Path, default=REPO.parent / 'cuzebox-ex/cuzebox')
    parser.add_argument('--api-tools', type=Path, default=REPO.parent / 'cuzebox-ex/tools')
    parser.add_argument('--output', type=Path, default=PROJECT / 'default/transport-verification')
    parser.add_argument('--guest-ai', action='store_true', help='Use a saved account belonging to another UzeNet user')
    args = parser.parse_args()
    if args.guest_ai:
        args.output = args.output / 'guest-ai'
    args.output.mkdir(parents=True, exist_ok=True)
    sys.path.insert(0, str(args.api_tools))
    from cuzebox_api import CUzeBoxApi
    symbols = {}
    for line in subprocess.check_output(['avr-nm', '-n', str(PROJECT / 'default/Lichess.elf')], text=True).splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[1] in 'bBdD':
            symbols[parts[2]] = int(parts[0], 16) - 0x800000
    processes = []
    client = None
    fixture = Fixture(args.guest_ai)
    httpd = None
    bridge = None
    with tempfile.TemporaryDirectory(prefix='lichess-transport-') as temp, (args.output / 'verification.log').open('w') as log:
        root = Path(temp)
        database = root / 'accounts.db'
        store = AccountStore(str(database), PEPPER, scrypt_n=1024)
        store.initialize()
        now = int(time.time())
        with store.connect() as db:
            db.execute("INSERT INTO users(id,display_name,password_hash,status,created_at,updated_at) VALUES(42,'Transport Fixture','unused','active',?,?)", (now, now))
            for permission in ('room.use', 'lichess.use'):
                db.execute('INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(42,?,?)', (permission, now))
            db.execute('INSERT INTO device_codes(id,user_id,label,code_hash,code_last4,created_at) VALUES(1,42,?,?,?,?)',
                       ('Fixture', hmac.new(PEPPER.encode(), CODE, hashlib.sha256).hexdigest(), '5678', now))
        token_owner = UID
        if args.guest_ai:
            token_owner = UID + 1
            with store.connect() as db:
                db.execute("INSERT INTO users(id,display_name,password_hash,status,created_at,updated_at) VALUES(?,'Guest AI Fixture','unused','active',?,?)", (token_owner, now, now))
        store.set_lichess_account(token_owner, 'fixture', 'Fixture', TOKEN, ['board:play'], SECRET)
        cert, key = root / 'server.crt', root / 'server.key'
        subprocess.run(['openssl', 'req', '-x509', '-newkey', 'rsa:2048', '-nodes',
                        '-keyout', str(key), '-out', str(cert), '-days', '1', '-subj', '/CN=localhost'],
                       check=True, stdout=log, stderr=log)
        credential = dict(parse_esp_certificate(generate_esp_certificate()))
        client_cert, client_key = root / 'client.crt', root / 'client.key'
        client_cert.write_bytes(credential['certificate'])
        client_key.write_bytes(credential['private_key'])
        room_port, identity_port = port(), port()
        room_socket = root / 'room.sock'
        binaries = compile_services(root, room_port, identity_port, room_socket, cert, key, log)
        environment = os.environ.copy()
        environment.update(UZENET_DB_PATH=str(database), UZENET_DEVICE_PEPPER=PEPPER,
                           UZENET_SESSION_SECRET=SECRET, PYTHONDONTWRITEBYTECODE='1')
        context = ssl.create_default_context(cafile=str(cert))
        context.load_cert_chain(str(client_cert), str(client_key))

        def tls():
            raw = socket.create_connection(('127.0.0.1', room_port), timeout=5)
            connection = context.wrap_socket(raw, server_hostname='localhost')
            connection.settimeout(5)
            return connection

        def start(binary, env=environment):
            process = subprocess.Popen([str(binary)], env=env, stdout=log, stderr=log)
            processes.append(process)
            return process

        def listening(number):
            try:
                with socket.create_connection(('127.0.0.1', number), timeout=.1):
                    return True
            except OSError:
                return False

        try:
            start(binaries[0])
            wait_for(lambda: listening(identity_port))
            start(binaries[1])
            wait_for(lambda: room_socket.exists())
            with tls() as association:
                association.sendall(CODE + b'\x20UZCHESS1\x26\0\0\x35\0')
                assert receive_exact(association, 10) == b'\x36' + bytes(9)
            httpd = ThreadingHTTPServer(('127.0.0.1', 0), Lichess)
            httpd.daemon_threads = True
            httpd.fixture = fixture
            threading.Thread(target=httpd.serve_forever, daemon=True).start()
            relay_env = environment.copy()
            relay_env['LICHESS_API_BASE'] = f'http://127.0.0.1:{httpd.server_port}'
            relay_env.pop('LICHESS_GUEST_AI_USER_ID', None)
            if args.guest_ai:
                relay_env['LICHESS_GUEST_AI_USER_ID'] = str(token_owner)
            start(binaries[2], relay_env)
            time.sleep(.1)
            bridge = socket.socket()
            bridge.bind(('127.0.0.1', 0))
            bridge.listen(1)
            bridge_port = bridge.getsockname()[1]
            bridge_bytes = {'tx': bytearray(), 'rx': bytearray(), 'errors': []}

            def proxy():
                try:
                    uart, _ = bridge.accept()
                    with uart, tls() as secured:
                        secured.settimeout(None)
                        while True:
                            ready, _, _ = select.select((uart, secured), (), (), .2)
                            for source in ready:
                                data = source.recv(4096)
                                if not data:
                                    return
                                bridge_bytes['tx' if source is uart else 'rx'].extend(data)
                                (secured if source is uart else uart).sendall(data)
                except (OSError, ssl.SSLError) as exc:
                    bridge_bytes['errors'].append(type(exc).__name__)

            threading.Thread(target=proxy, daemon=True).start()
            emulator = root / 'cuzebox'
            shutil.copy2(args.emulator, emulator)
            api_port = port()
            emulator_env = environment.copy()
            emulator_env.update(SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
            process = subprocess.Popen([str(emulator), '--headless', '--paused', '--api-port', str(api_port)],
                                       cwd=root, env=emulator_env, stdout=log, stderr=log)
            processes.append(process)
            client = CUzeBoxApi(port=api_port, timeout=20)
            client.wait_ready(15)

            def command(text):
                result = client.command(text)
                assert result.get('ok'), (text, result)
                return result

            def run(frames):
                command(f'RUN_FRAMES {frames}')
                wait_for(lambda: command('GET_STATE')['run_frames_remaining'] == 0, 20)
                time.sleep(.02)

            def memory(name, length=1):
                return bytes(command(f'READ_MEM SRAM {symbols[name]} {length}')['values'])

            def tiles(x, y, length=1):
                address = symbols['vram'] + x + y * 40
                return bytes(command(f'READ_MEM SRAM {address} {length}')['values'])

            def advance(predicate, limit=100):
                for _ in range(limit):
                    if predicate():
                        return
                    assert process.poll() is None, 'Emulator exited'
                    if memory('uzenet_step') == bytes((3,)):
                        break
                    run(30)
                snapshot = {name: list(memory(name, length)) for name, length in
                            (('uzenet_step', 1), ('uzenet_error', 1), ('event_flags', 1), ('pending_move', 1), ('board', 64))}
                snapshot['serial'] = command('SERIAL_STATUS')
                snapshot['wire_tx'] = bridge_bytes['tx'].hex()
                snapshot['wire_rx'] = bridge_bytes['rx'].hex()
                snapshot['bridge_errors'] = bridge_bytes['errors']
                snapshot['uart_buffers'] = {name: list(memory(name)) for name in
                                            ('uart_rx_head', 'uart_rx_tail', 'uart_tx_head', 'uart_tx_tail')}
                (args.output / 'failure.json').write_text(json.dumps(snapshot, indent=2) + '\n')
                raise AssertionError(snapshot)

            def press(mask):
                command(f'SET_INPUT 0 {mask} 4')
                run(15)

            command('EMU_SET frame_limiter 0')
            command('LOAD_ROM WAIT ' + str((PROJECT / 'default/Lichess.uze').resolve()))
            command('SERIAL_SET TCP_HOST 127.0.0.1')
            command(f'SERIAL_SET TCP_PORT {bridge_port}')
            command('SERIAL_SET TCP_MODE 0')
            command('SERIAL_SET ROUTE 5')
            command('SERIAL_TRACE ON')
            command('EMU_SET frame_limiter 0')
            run(600)
            advance(lambda: memory('uzenet_step') == bytes((2,)))
            if not args.guest_ai: press(128)  # Personal account explicitly chooses Human.
            press(8)  # START, using the actual SNES controller mask.
            advance(lambda: fixture.paired.is_set() and memory('local_side') == bytes((0,))
                    and memory('cursor_position') == b'\x64')
            run(60)
            press(256)  # e2 source
            press(16)
            press(16)   # e4 destination
            press(256)
            advance(lambda: memory('board', 64)[28] == 1 and memory('board', 64)[36] == 9
                    and memory('pending_move') == bytes((0,)))
            assert memory('move_count', 2) == bytes((2, 0))
            assert memory('side_to_move') == bytes((0,))
            advance(lambda: tiles(15, 14) != bytes((173,)))
            command('SCREENSHOT ' + str((args.output / 'moves-confirmed.png').resolve()))
            def text_tiles(value):
                return bytes(201 + ord(character) - ord('A') if character != ' ' else 0
                             for character in value)

            press(4)  # SELECT opens a menu without sending a resignation.
            advance(lambda: tiles(11, 10, 9) == text_tiles('GAME MENU'))
            assert '/api/board/game/game1234/resign' not in fixture.requests
            fixture.updates.put(dict(type='gameState', moves=' '.join(fixture.moves),
                                     wtime=258000, btime=257000, status='started'))
            advance(lambda: memory('white_seconds', 2) in (bytes((1, 1)), bytes((2, 1))))
            run(15)  # Let the complete modal frame reach the capture surface.
            command('SCREENSHOT ' + str((args.output / 'game-menu.png').resolve()))
            press(32)   # DOWN selects Resign.
            press(256)  # A opens confirmation, with Cancel selected.
            advance(lambda: tiles(11, 10, 11) == text_tiles('RESIGN GAME'))
            assert '/api/board/game/game1234/resign' not in fixture.requests
            run(15)
            command('SCREENSHOT ' + str((args.output / 'resign-confirm.png').resolve()))
            press(256)  # Cancel keeps playing and preserves the live position.
            assert '/api/board/game/game1234/resign' not in fixture.requests
            assert memory('board', 64)[28] == 1 and memory('board', 64)[36] == 9
            press(4)
            press(32)
            press(256)
            press(32)   # Explicitly select Resign on the confirmation page.
            press(256)
            advance(lambda: memory('game_finished') == bytes((1,)))
            expected_status = bytes(201 + ord(character) - ord('A') if character != ' ' else 0
                                    for character in 'YOU LOSE')
            advance(lambda: tiles(28, 27, len(expected_status)) == expected_status)
            command('SCREENSHOT ' + str((args.output / 'game-ended.png').resolve()))
            assert '/api/board/game/game1234/resign' in fixture.requests
            if args.guest_ai:
                assert '/api/challenge/ai' in fixture.requests
                assert '/api/board/seek' not in fixture.requests
                assert '/api/stream/event' not in fixture.requests
            assert not fixture.errors, fixture.errors
            assert b'AT+' not in bridge_bytes['tx']
            assert b'12345678' not in bridge_bytes['tx']
            assert b'\xf6\x04\x8b\x0c\x1c\x00' in bridge_bytes['rx']
            assert b'\xf6\x04\x83\x34\x24\x00' in bridge_bytes['rx']
            result = {'ok': True, 'fixture_only': True, 'actual_avr_rom': True,
                      'guest_ai': args.guest_ai,
                      'certificate_authentication': True, 'room_tunnel': 6,
                      'move_acknowledged': True, 'opponent_move_rendered': True,
                      'resignation_verified': True, 'moves': fixture.moves,
                      'resign_confirmation': True, 'menu_live_clock_verified': True,
                      'rom_sha256': hashlib.sha256((PROJECT / 'default/Lichess.uze').read_bytes()).hexdigest(),
                      'requests': fixture.requests}
            (args.output / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
            (args.output / 'failure.json').unlink(missing_ok=True)
            print('PASS: actual AVR ROM -> 9600-baud UART -> certificate TLS -> Identity/Room tunnel 6 -> relay -> Lichess fixture; move acceptance, reply board, and resignation')
        finally:
            fixture.updates.put(None)
            if client:
                try:
                    client.command('QUIT')
                except Exception:
                    pass
                client.close()
            for process in reversed(processes):
                if process.poll() is None:
                    process.terminate()
                try:
                    process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait(timeout=3)
            if bridge:
                bridge.close()
            if httpd:
                httpd.shutdown()
                httpd.server_close()


if __name__ == '__main__':
    main()
