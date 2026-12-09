"""Real WebSocket -> firmware endpoint -> Room TLS/UDP regression; no live accounts."""
import asyncio
import json
import os
from pathlib import Path
import socket
import shlex
import struct
import subprocess
import sys
import tempfile
from contextlib import asynccontextmanager

from websockets.legacy.client import connect
from websockets.exceptions import ConnectionClosed, InvalidHandshake
from websockets.legacy.server import serve
from bridge import Bridge, UzeNetApplication, library

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'custom-firmware/tests'))
from test_relay_e2e import cert, run


def wire(payload):
    body=bytes([0x30])+payload; crc=0
    for byte in body:
        crc ^= byte
        for _ in range(8): crc=((crc<<1)^(7 if crc&128 else 0))&255
    return b'\x7e'+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in body+bytes([crc]))+b'\x7e'


def decode(raw):
    out=bytearray(); escaped=False
    for b in raw[1:-1]:
        if escaped: out.append(b^32); escaped=False
        elif b==125: escaped=True
        else: out.append(b)
    return bytes(out[:-1])


@asynccontextmanager
async def frontend(bridge, root, native, room_port):
    async with serve(bridge.handle,'127.0.0.1',0,origins=['https://localhost'],max_size=1024) as web:
        legacy=f'ws://127.0.0.1:{web.sockets[0].getsockname()[1]}/browser/ws'
        if not native:
            yield legacy, legacy
            return
        from native_control import serve_native
        ipc = root/'control.sock'
        control = await serve_native(bridge, str(ipc))
        with socket.socket() as sock:
            sock.bind(('127.0.0.1',0)); port=sock.getsockname()[1]
        process=subprocess.Popen([str(ROOT/'uzenet-browser/packet-frontend')],env={**os.environ,
            'UZENET_PUBLIC_URL':'https://localhost','UZENET_BROWSER_CONTROL':str(ipc),
            'UZENET_PACKET_PORT':str(port),'UZENET_ROOM_PORT':str(room_port)})
        try:
            await asyncio.sleep(.2)
            yield f'ws://127.0.0.1:{port}/browser/packets', legacy
        finally:
            process.terminate(); await asyncio.to_thread(process.wait)
            control.close(); await control.wait_closed()


async def test(guests=False, mixed=False, packets=False, native=False):
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp)
        app=UzeNetApplication({'UZENET_DB_PATH':str(root/'accounts.db'),
            'UZENET_DEVICE_PEPPER':'p'*40,'UZENET_SESSION_SECRET':'s'*40,'UZENET_SCRYPT_N':'1024',
            'UZENET_CERT_DOWNLOAD_DIR':str(root/'certs'),'UZENET_ROM_DIR':str(root/'roms')})
        users=[app.store.register('Browser'+str(i),'long-test-password',None)[0] for i in range(2)]
        if guests: app.store.set_browser_guest_settings({"browser_guests":True,"browser_guests_registered":mixed}, users[0], "test")
        cookies=[app._session_cookie(uid)[1].split(';')[0] for uid in users]
        tokens=[app._session({'HTTP_COOKIE':cookie})['csrf'] for cookie in cookies]
        print("Preparing local relay", flush=True)
        crt,key=cert(root,'localhost')
        with socket.socket() as s: s.bind(('127.0.0.1',0)); port=s.getsockname()[1]
        identity_socket = root/'identity.sock'
        run('cc','-std=c11','-O2','-pthread',f'-DSOCK_PATH="{identity_socket}"',
            ROOT/'uzenet-identity/uzenet-identity-server.c','-lcrypto','-lsqlite3','-o',root/'identity')
        identity=subprocess.Popen([str(root/'identity')],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,
            env={**os.environ,'UZENET_DB_PATH':str(root/'accounts.db'),'UZENET_DEVICE_PEPPER':'p'*40})
        for _ in range(100):
            if identity_socket.exists(): break
            await asyncio.sleep(.02)
        run('cc','-std=gnu11' ,'-O2','-pthread',*shlex.split(os.environ.get('UZENET_TEST_CFLAGS','')),f'-DPORT={port}',f'-DUDP_PORT={port}',
            f'-DROOM_SVC_SOCK_PATH="{root / "room.sock"}"',
            f'-DIDENTITY_PATH="{identity_socket}"',
            f'-DCERT_FILE="{crt}"',f'-DKEY_FILE="{key}"',f'-DROOM_STATUS_PATH="{root / "status.json"}"','-o',root/'room',
            ROOT/'uzenet-room/uzenet-room-server.c',ROOT/'uzenet-identity/uzenet-identity-client.c','-lssl','-lcrypto')
        log=(root/'room.log').open('w+')
        server=subprocess.Popen([str(root/'room')],stdout=log,stderr=log,
            env={**os.environ,'UZENET_UN_RELAY_IPV4':'127.0.0.1'})
        try:
            await asyncio.sleep(.3)
            print("Opening browser bridge", flush=True)
            bridge=Bridge(app,library(),'https://localhost',room_port=port,ca=str(crt))
            async with frontend(bridge, root, native, port) as (url, legacy_url):
                print("Checking origin rejection", flush=True)
                try:
                    async with connect(url,origin='https://evil.example'): pass
                except InvalidHandshake: pass
                else: raise AssertionError('Cross-origin request allowed')
                async with connect(url,origin='https://localhost',extra_headers={'Cookie':cookies[0]}) as bad:
                    await bad.send(json.dumps({'csrf':'wrong', 'protocol':'packets-v1' if packets else 'uart-v4'}))
                    try: await bad.recv()
                    except ConnectionClosed: pass
                    else: raise AssertionError('Bad CSRF accepted')
                if guests:
                    print('Checking guest Radio transparent TLS bootstrap', flush=True)
                    async with connect(legacy_url,origin='https://localhost') as radio:
                        await radio.send(json.dumps({'guest':True,'protocol':'radio-v1'}))
                        assert json.loads(await asyncio.wait_for(radio.recv(),15))['protocol']=='radio-v1'
                        await radio.send(b'\x37')
                        received=b''
                        while b'\x38' not in received:
                            received += await asyncio.wait_for(radio.recv(),5)
                        await radio.send(b'\x20UZRADIO1\x26\x00\x00\x35\x00')
                        received=b''
                        while b'\x36' not in received or len(received.split(b'\x36',1)[1])<9:
                            received += await asyncio.wait_for(radio.recv(),5)
                        await radio.send(b'\x20OTHERROM')
                        await asyncio.wait_for(radio.wait_closed(),5)
                        assert radio.close_code == 1011
                    for _ in range(100):
                        if not bridge.active: break
                        await asyncio.sleep(.02)
                    assert not bridge.active
                cfg=b'WEBTEST1'+struct.pack('<II',1,12345)+bytes([1,2,0xc2])
                print('Leaving an unmatched room, then reusing its matchmaking key', flush=True)
                async with connect(url,origin='https://localhost',extra_headers={'Cookie':cookies[0]}) as abandoned:
                    await abandoned.send(json.dumps({**({'guest':True} if guests else {'csrf':tokens[0]}), 'protocol':'packets-v1' if packets else 'uart-v4'}))
                    assert json.loads(await asyncio.wait_for(abandoned.recv(),15))['transport']=='relay'
                    if packets:
                        from packet_test_client import PacketClient
                        departed = PacketClient(abandoned)
                    else: departed = abandoned
                    await departed.send(wire(bytes([1,1])+cfg+bytes([2,0])))
                    # One player cannot complete START; let Room reserve the seat.
                    try: await asyncio.wait_for(departed.recv(),1)
                    except asyncio.TimeoutError: pass
                    else: raise AssertionError('Unmatched START completed')
                    if packets: await departed.close()
                for _ in range(100):
                    if not bridge.active: break
                    await asyncio.sleep(.02)
                assert not bridge.active
                print('Connecting players', flush=True)
                sockets=[]
                for i in range(2):
                    ws=await connect(url,origin='https://localhost',extra_headers={'Cookie':cookies[i]})
                    await ws.send(json.dumps({**({'guest':True} if guests and (not mixed or i == 0) else {'csrf':tokens[i]}), 'protocol':'packets-v1' if packets else 'uart-v4'}))
                    assert json.loads(await asyncio.wait_for(ws.recv(), 15))['transport']=='relay'
                    sockets.append(PacketClient(ws) if packets else ws)
                if guests:
                    with app.store.connect() as db:
                        assert db.execute("SELECT COUNT(*) FROM browser_guests g JOIN users u ON u.id=g.user_id WHERE u.status='active'").fetchone()[0] == (1 if mixed else 2)
                await asyncio.sleep(10)  # More than the old 128-byte beacon scan bound.
                for ws in sockets: await ws.send(wire(bytes([1,1])+cfg+bytes([2,0])))
                seats=[]
                for ws in sockets:
                    reply=decode(await asyncio.wait_for(ws.recv(),10))
                    assert reply[:3]==b'\xb1\x01\x80',reply
                    seats.append(reply[3])
                assert sorted(seats)==[1,2],seats
                if not guests:
                    members = list(bridge.chat.members.values())
                    assert len(members) == 2, 'Expected chat capabilities for registered players'
                    assert members[0].room and members[0].room == members[1].room, 'Chat must follow Room match assignment'
                async def play(i):
                    ws=sockets[i]
                    for f in range(120):
                        await ws.send(wire(bytes([(f+2)&255,3])+struct.pack('<H',f+i*1000)))
                        reply=decode(await asyncio.wait_for(ws.recv(),5))
                        assert reply[:3]==bytes([0xb1,(f+2)&255,0x80]),reply
                        expected=(0,0) if f<2 else tuple(f-2+seats.index(mask)*1000 for mask in (1,2))
                        assert struct.unpack('<HH',reply[3:])==expected,(f,reply,expected)
                        await asyncio.sleep(.017)
                await asyncio.gather(play(0),play(1))
                if packets:
                    identities = set(bridge.active)
                    for round_number in range(2):
                        await asyncio.gather(*(ws.reset() for ws in sockets))
                        assert all(m.room is None for m in bridge.chat.members.values()), 'Reset must leave chat room'
                        assert bridge.active == identities, 'Reset replaced player identities'
                        for ws in sockets: await ws.send(wire(bytes([1,1])+cfg+bytes([2,0])))
                        seats.clear()
                        for ws in sockets:
                            reply = decode(await asyncio.wait_for(ws.recv(),10))
                            assert reply[:3] == b'\xb1\x01\x80', reply
                            seats.append(reply[3])
                        assert sorted(seats) == [1,2]
                        await asyncio.gather(play(0),play(1))
                    print('PASS: two rematches on the same WebSockets and player identities', flush=True)
                print('Checking active peer departure', flush=True)
                survivor=0 if mixed else 1
                await sockets[1-survivor].close()
                await asyncio.sleep(.2)
                for sequence in range(122,130):
                    await sockets[survivor].send(wire(bytes([sequence,3])+b'\0\0'))
                    reply=decode(await asyncio.wait_for(sockets[survivor].recv(),3))
                    if reply[2]&0x10: break
                else: raise AssertionError('Departed peer did not end the match')
                if guests:
                    app.store.set_browser_guest_settings({"browser_guests":False},users[0],"test")
                    await asyncio.wait_for(sockets[survivor].wait_closed(),15)
                    assert sockets[survivor].close_code == 1008, (sockets[survivor].close_code, sockets[survivor].socket.close_reason if packets else sockets[survivor].close_reason)
                for ws in sockets: await ws.close()
                await asyncio.sleep(.1)
                assert not bridge.active
                assert not bridge.chat.members, 'Disconnect must revoke chat capabilities'
                with app.store.connect() as db:
                    assert db.execute('SELECT count(*) FROM browser_devices').fetchone()[0]==0
                    assert db.execute('SELECT count(*) FROM device_codes').fetchone()[0]==0
        except BaseException:
            log.flush(); log.seek(0); print(log.read())
            if (root/'status.json').exists(): print((root/'status.json').read_text())
            raise
        finally:
            server.terminate(); server.wait(timeout=5)
            identity.terminate(); identity.wait(timeout=5)
            log.close()
    print(('GUEST/MIXED: ' if guests else 'REGISTERED: ') + 'PASS: browser auth/CSRF/origin, two real WebSocket sessions, Room TLS/UDP, 120 exact gameplay inputs and credential cleanup')


if __name__=='__main__': asyncio.run(asyncio.wait_for(test('--guests' in sys.argv or '--mixed' in sys.argv, '--mixed' in sys.argv, '--packets' in sys.argv or '--native' in sys.argv, '--native' in sys.argv), 90))
