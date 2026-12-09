"""Web UzeSpy lobby against real Identity, Room TLS and the uzenet-uzespy chat sidecar.

Covers sign-in/CSRF/guest rules, display names, chat fan-out between two browser
players, input checks, rate limiting, the live room list (including a room held
open by a concurrent gameplay session of the same account), one lobby tab per
account, the Room idle keepalive, permission revocation and credential cleanup.
No live accounts.
"""
import asyncio
import json
import os
from pathlib import Path
import shlex
import socket
import struct
import subprocess
import sys
import tempfile

from websockets.legacy.client import connect
from websockets.exceptions import ConnectionClosed
from websockets.legacy.server import serve
from bridge import Bridge, UzeNetApplication, library

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'custom-firmware/tests'))
from test_relay_e2e import cert, run
from test_bridge import wire


async def event(ws, kind, timeout=10):
    """Return the next JSON event of this type, skipping unrelated ones."""
    while True:
        data = json.loads(await asyncio.wait_for(ws.recv(), timeout))
        if data.get('type') == kind:
            return data


async def closed(ws, timeout=15):
    try:
        while True: await asyncio.wait_for(ws.recv(), timeout)
    except ConnectionClosed:
        return ws.close_code, ws.close_reason


async def test():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        app = UzeNetApplication({'UZENET_DB_PATH': str(root / 'accounts.db'),
            'UZENET_DEVICE_PEPPER': 'p' * 40, 'UZENET_SESSION_SECRET': 's' * 40, 'UZENET_SCRYPT_N': '1024',
            'UZENET_CERT_DOWNLOAD_DIR': str(root / 'certs'), 'UZENET_ROM_DIR': str(root / 'roms')})
        names = ['SpyAlice', 'SpyBob']
        users = [app.store.register(name, 'long-test-password', None)[0] for name in names]
        cookies = [app._session_cookie(uid)[1].split(';')[0] for uid in users]
        tokens = [app._session({'HTTP_COOKIE': cookie})['csrf'] for cookie in cookies]
        crt, key = cert(root, 'localhost')
        with socket.socket() as s:
            s.bind(('127.0.0.1', 0)); port = s.getsockname()[1]
        identity_socket, room_socket = root / 'identity.sock', root / 'room.sock'
        run('cc', '-std=c11', '-O2', '-pthread', f'-DSOCK_PATH="{identity_socket}"',
            ROOT / 'uzenet-identity/uzenet-identity-server.c', '-lcrypto', '-lsqlite3', '-o', root / 'identity')
        run('cc', '-std=gnu11', '-O2', '-pthread', *shlex.split(os.environ.get('UZENET_TEST_CFLAGS', '')),
            f'-DPORT={port}', f'-DUDP_PORT={port}', f'-DROOM_SVC_SOCK_PATH="{room_socket}"',
            f'-DIDENTITY_PATH="{identity_socket}"', f'-DCERT_FILE="{crt}"', f'-DKEY_FILE="{key}"',
            f'-DROOM_STATUS_PATH="{root / "status.json"}"', '-o', root / 'room',
            ROOT / 'uzenet-room/uzenet-room-server.c', ROOT / 'uzenet-identity/uzenet-identity-client.c', '-lssl', '-lcrypto')
        run('cc', '-std=c11', '-O2', '-Wall', '-Wextra', f'-I{ROOT / "uzenet-room"}', f'-DROOM_SVC_SOCK_PATH="{room_socket}"',
            ROOT / 'uzenet-uzespy/uzenet-uzespy.c', '-o', root / 'uzespy')
        procs = []
        log = (root / 'services.log').open('w+')
        try:
            procs.append(subprocess.Popen([str(root / 'identity')], stdout=log, stderr=log,
                env={**os.environ, 'UZENET_DB_PATH': str(root / 'accounts.db'), 'UZENET_DEVICE_PEPPER': 'p' * 40}))
            for _ in range(100):
                if identity_socket.exists(): break
                await asyncio.sleep(.02)
            procs.append(subprocess.Popen([str(root / 'room')], stdout=log, stderr=log,
                env={**os.environ, 'UZENET_UN_RELAY_IPV4': '127.0.0.1'}))
            for _ in range(100):
                if room_socket.exists(): break
                await asyncio.sleep(.02)
            procs.append(subprocess.Popen([str(root / 'uzespy')], stdout=log, stderr=log))
            await asyncio.sleep(.3)
            bridge = Bridge(app, library(), 'https://localhost', room_port=port, ca=str(crt))
            async with serve(bridge.handle, '127.0.0.1', 0, origins=['https://localhost'], max_size=1024) as web:
                url = f'ws://127.0.0.1:{web.sockets[0].getsockname()[1]}/browser/ws'

                async def lobby(i):
                    ws = await connect(url, origin='https://localhost', extra_headers={'Cookie': cookies[i]})
                    await ws.send(json.dumps({'protocol': 'uzespy-v1', 'csrf': tokens[i]}))
                    return ws

                print('Guests and bad CSRF are refused', flush=True)
                async with connect(url, origin='https://localhost') as guest:
                    await guest.send(json.dumps({'protocol': 'uzespy-v1', 'guest': True}))
                    assert (await closed(guest))[0] == 1008
                async with connect(url, origin='https://localhost', extra_headers={'Cookie': cookies[0]}) as bad:
                    await bad.send(json.dumps({'protocol': 'uzespy-v1', 'csrf': 'wrong'}))
                    assert (await closed(bad))[0] == 1011

                print('Two players join the lobby', flush=True)
                alice, bob = await lobby(0), await lobby(1)
                hello = [await event(ws, 'connected', 20) for ws in (alice, bob)]
                assert [h['player'] for h in hello] == names and [h['uid'] for h in hello] == users, hello

                print('A second lobby tab for the same account is refused', flush=True)
                again = await lobby(0)
                code, reason = await closed(again)
                assert code == 1013 and 'another tab' in reason, (code, reason)

                print('Chat reaches both players with display names', flush=True)
                await alice.send(json.dumps({'op': 'chat', 'chan': 0, 'text': 'hello bob'}))
                for ws in (alice, bob):
                    line = await event(ws, 'chat')
                    assert line == {'type': 'chat', 'chan': 0, 'uid': users[0], 'name': 'SpyAlice', 'text': 'hello bob'}, line
                await bob.send(json.dumps({'op': 'chat', 'chan': 3, 'text': 'on channel three'}))
                line = await event(alice, 'chat')
                assert (line['chan'], line['name'], line['text']) == (3, 'SpyBob', 'on channel three'), line

                print('Non-ASCII text is refused without disconnecting', flush=True)
                await bob.send(json.dumps({'op': 'chat', 'text': 'café'}))
                assert 'ASCII' in (await event(bob, 'error'))['text']

                print('Room list: empty, then a room held by a gameplay tab', flush=True)
                async def lists():
                    """One refresh returns the classic and the relay list."""
                    await alice.send(json.dumps({'op': 'rooms'}))
                    got = {}
                    while len(got) < 2:
                        reply = await event(alice, 'rooms')
                        got[reply['source']] = reply['rooms']
                    return got
                assert await lists() == {'classic': [], 'relay': []}
                game = await connect(url, origin='https://localhost', extra_headers={'Cookie': cookies[1]})
                await game.send(json.dumps({'protocol': 'uart-v4', 'csrf': tokens[1]}))
                assert json.loads(await asyncio.wait_for(game.recv(), 15))['transport'] == 'relay'
                # Private code 0: a public match. Private matches stay off the public list.
                cfg = b'WEBTEST1' + struct.pack('<II', 1, 0) + bytes([1, 2, 0xc2])
                await game.send(wire(bytes([1, 1]) + cfg + bytes([2, 0])))
                for _ in range(20):
                    await asyncio.sleep(1.05)  # The bridge serves at most one refresh per second.
                    rooms = (await lists())['relay']
                    if rooms: break
                assert len(rooms) == 1, rooms
                room = rooms[0]
                assert (room['rom'], room['players'], room['slots'], room['state'], room['kind']) == \
                    ('WEBTEST1', 1, 2, 'waiting', 'relay'), room
                await game.close()

                print('A quiet lobby outlives Room\'s 30-second idle limit', flush=True)
                await asyncio.sleep(35)
                await bob.send(json.dumps({'op': 'chat', 'text': 'still here'}))
                assert (await event(alice, 'chat'))['text'] == 'still here'

                print('Chat is rate limited', flush=True)
                for n in range(6):
                    await alice.send(json.dumps({'op': 'chat', 'text': f'spam {n}'}))
                assert 'wait' in (await event(alice, 'error'))['text']

                print('Removing chat permission closes the lobby', flush=True)
                with app.store.connect() as db:
                    db.execute("DELETE FROM user_permissions WHERE user_id=? AND permission='chat.use'", (users[1],))
                code, reason = await closed(bob, 20)
                assert code == 1008 and 'Sign in again' in reason, (code, reason)

                await alice.close()
                for _ in range(100):
                    if not bridge.lobby and not bridge.active: break
                    await asyncio.sleep(.05)
                assert not bridge.lobby and not bridge.active
                with app.store.connect() as db:
                    assert db.execute('SELECT count(*) FROM device_codes').fetchone()[0] == 0
        except BaseException:
            log.flush(); log.seek(0); print(log.read())
            raise
        finally:
            for proc in reversed(procs):
                proc.terminate(); proc.wait(timeout=5)
            log.close()
    print('PASS: web UzeSpy lobby auth, names, chat fan-out and checks, room list, one tab per account, revocation, cleanup')


if __name__ == '__main__':
    asyncio.run(asyncio.wait_for(test(), 220))
