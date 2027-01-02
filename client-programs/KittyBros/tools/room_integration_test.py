"""Real KittyBros frontends through ESP endpoint + isolated TLS/UDP Room.

Run under Linux/WSL. Uses temporary self-signed test identities, never the live
service or saved module provisioning. Requires cc and OpenSSL development files.
"""
import argparse
import ctypes as C
import hashlib
import json
import os
from pathlib import Path
import re
import socket
import ssl
import struct
import subprocess
import sys
import tempfile
import time

sys.dont_write_bytecode = True
BASE = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--uzenet', type=Path, default=BASE.parents[2] / 'uzenet-master')
p.add_argument('--frames', type=int, default=640)
p.add_argument('--players', type=int, choices=(2,4), default=4)
p.add_argument('--local-players', type=int, choices=(1,2), default=1)
p.add_argument('--locals', help='Local player counts per console, e.g. 1,2,1.')
p.add_argument('--drop-every', type=int, default=0, help='Drop every Nth outgoing UDP packet (0 disables).')
p.add_argument('--output', type=Path, default=BASE / 'build/room-integration/results.json')
a = p.parse_args()
assert a.frames >= 256, 'Need at least 256 frames to exercise pause and resume.'
assert a.drop_every >= 0
assert a.local_players <= a.players
local_counts=list(map(int,a.locals.split(','))) if a.locals else [a.local_players]*(a.players//a.local_players)
assert len(local_counts)>=1 and sum(local_counts)==a.players and all(n in (1,2) for n in local_counts)
consoles=len(local_counts)
seat_offsets=[sum(local_counts[:i]) for i in range(consoles)]
seat_masks=[((1<<n)-1)<<seat_offsets[i] for i,n in enumerate(local_counts)]
all_mask=(1<<a.players)-1
ROOT = a.uzenet.resolve() / 'custom-firmware'
ROOM = a.uzenet.resolve() / 'uzenet-room'
sys.path.insert(0, str(ROOT / 'tests'))
from test_relay_e2e import run, cert, read_record

compat = int(re.search(r'0x([0-9a-f]+)', (BASE/'data/net_compat.h').read_text())[1], 16)
buf = C.create_string_buffer
with tempfile.TemporaryDirectory(prefix='kitty-room-') as directory:
    tmp = Path(directory)
    crt, key = cert(tmp, 'localhost')
    devices = [cert(tmp, 'kitty'+str(i)) for i in range(5)]
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0)); port = s.getsockname()[1]
    exe, so, game_so = tmp/'room', tmp/'endpoint.so', tmp/'game.so'
    # Redirect every service side effect into the temporary test directory.
    run('cc', '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror', '-pthread',
        f'-DPORT={port}', f'-DUDP_PORT={port}', '-DUZENET_TEST_IDENTITY_UID=1',
        '-DUZENET_TEST_IDENTITY_PERMISSIONS=96', f'-DCERT_FILE="{crt}"', f'-DKEY_FILE="{key}"',
        f'-DROOM_SVC_SOCK_PATH="{tmp}/room.sock"', f'-DROOM_STATUS_PATH="{tmp}/status.json"',
        '-o', exe, ROOM/'uzenet-room-server.c',
        ROOT.parent/'uzenet-identity/uzenet-identity-client.c',ROOT.parent/'uzenet-audit/native.c', '-lssl', '-lcrypto')
    run('cc', '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror', '-fPIC', '-shared',
        '-I'+str(ROOT/'include'), '-I'+str(ROOT/'tests'),
        *[ROOT/'src'/('un_'+n+'.c') for n in
          ('wire', 'relay', 'client', 'direct', 'pace', 'oob', 'game', 'endpoint', 'services')],
        ROOT/'tests/relay_crypto.c', BASE/'tests/room_endpoint_harness.c', '-lcrypto', '-o', so)
    run('cc', '-std=gnu99', '-O2', '-fPIC', '-shared', '-DKITTY_NETWORK=1',
        '-I'+str(BASE/'tests/render_include'), BASE/'tests/room_game_harness.c', '-o', game_so)
    lib, game = C.CDLL(str(so)), C.CDLL(str(game_so))
    game.kb_game_step.restype = C.c_uint32
    def control(i):
        ctx = ssl.create_default_context(cafile=str(crt)); ctx.check_hostname = False
        ctx.load_cert_chain(*map(str, devices[i]))
        return ctx.wrap_socket(socket.create_connection(('127.0.0.1', port), timeout=2), server_hostname='localhost')
    controls, sockets, tickets = [], [], []
    with (tmp/'room.log').open('w+') as log:
        server = subprocess.Popen([str(exe)], stdout=log, stderr=log,
            env={**os.environ, 'UZENET_UN_RELAY_IPV4':'127.0.0.1','UZENET_AUDIT_SOCKET':str(tmp/'audit.sock')})
        try:
            for _ in range(100):
                try: s=control(0); s.close(); break
                except OSError: time.sleep(.03)
            else: raise AssertionError('Room startup failed')
            now=1000
            for i in range(consoles):
                # Exact KittyBros START layout: ROM ID, compatibility, room zero,
                # selected local/total seats / one-byte deferred with repeats / auto max4 / no rollback.
                args=b'KITTYBR1'+struct.pack('<II', compat, 0)+bytes([local_counts[i],a.players,0xc1,0x84,0])
                request=buf(25); assert lib.kb_start(i,args,now,request)
                s=control(i); controls.append(s); s.sendall(request.raw)
                ticket=read_record(s,b'UNCT',68); assert ticket[5]==0
                assert lib.probe_ticket(i,ticket,now); tickets.append(ticket)
                u=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
                u.bind(('127.0.0.1',0)); u.setblocking(False); sockets.append(u)
            assert {t[23] for t in tickets}==set(seat_masks)
            assert len({t[10:22] for t in tickets})==1
            # A different rules/source fingerprint must never enter this match.
            incompatible=bytearray(request.raw); incompatible[10]^=1
            incompatible[21:25]=b'DIFF'
            with control(4) as extra:
                extra.sendall(incompatible)
                isolated=read_record(extra,b'UNCT',68)
                assert isolated[5]==0 and isolated[10:18]!=tickets[0][10:18]
                extra.sendall(b'\x7a'); assert read_record(extra,b'UNCX',4)==b'UNCX'
            game.kb_game_begin(a.players)
            frames=[0]*consoles; tags=[1]*consoles; waiting=[True]*consoles; ready=[False]*consoles
            checking=[False]*consoles; checks=[0]*consoles; attempts=[0]*consoles; hashes=[0]*consoles
            histories=[[] for _ in range(consoles)]; pads_history=[[] for _ in range(consoles)]
            positions=[set() for _ in range(4)]
            pause_states=set(); traffic={'outgoing':0,'dropped':0}
            epoch=time.monotonic(); deadline=epoch+35
            def command(i,op,args=b''):
                tags[i]=(tags[i]+1)&255; payload=bytes([tags[i],op])+args
                out=buf(26); n=lib.probe_command(i,0x30,payload,len(payload),now,out)
                return out.raw[:n]
            def pump():
                def send(packet,size,i,destination):
                    traffic['outgoing']+=1
                    if a.drop_every and traffic['outgoing']%a.drop_every==0:
                        traffic['dropped']+=1; return
                    sockets[i].sendto(packet.raw[:size],destination)
                for i in range(consoles):
                    lib.probe_tick(i,now)
                    packet=buf(256); dst=buf(6)
                    size=lib.probe_next(i,now,packet)
                    if size>0:
                        send(packet,size,i,('127.0.0.1',port))
                    for fn in (lib.probe_pacing_next,lib.probe_oob_next):
                        size=fn(i,now,packet,dst)
                        if size>0:
                            send(packet,size,i,(socket.inet_ntoa(dst.raw[:4]),struct.unpack('<H',dst.raw[4:])[0]))
                    for _ in range(64):
                        try: data,source=sockets[i].recvfrom(512)
                        except BlockingIOError: break
                        assert source in {('127.0.0.1',port),*(s.getsockname() for s in sockets)}, (source, port, [s.getsockname() for s in sockets])
                        lib.probe_receive(i,data,len(data),now)
            while (min(frames)<a.frames or any(checking)) and time.monotonic()<deadline:
                now=1000+int((time.monotonic()-epoch)*1000); pump()
                for i in range(consoles):
                    assert lib.probe_state(i)!=5, (i,lib.probe_error(i))
                    if (frames[i]>=a.frames and not checking[i]) or now<attempts[i]: continue
                    reply=b''
                    if waiting[i]:
                        out=buf(26); n=lib.probe_service(i,now,out); reply=out.raw[:n]
                    elif ready[i] and all(ready):
                        if checking[i]: reply=command(i,18,struct.pack('<I',hashes[i]))
                        else:
                            # Distinct controls; P4 also pauses and resumes canonically.
                            f=frames[i]
                            values=[]
                            for pad_port in range(local_counts[i]):
                                seat=seat_offsets[i]+pad_port
                                value=(1 if (f//45+seat)&1 else 2) | (4 if (f+seat*7)%41<9 else 0)
                                if seat==a.players-1 and f in (200,230): value|=8
                                if a.players==2 and consoles==2 and f>=300:
                                    value|=128|((1 if (f//29+seat)&1 else 2)<<4)|(64 if f%37<8 else 0)
                                values.append(value)
                            reply=command(i,3,bytes(values))
                    if not reply:
                        if not waiting[i] and ready[i] and all(ready): waiting[i]=True
                        continue
                    waiting[i]=False
                    assert reply[:2]==bytes([0xb1,tags[i]]), reply
                    assert not reply[2]&0x30, (i,frames[i],reply)
                    if not ready[i]:
                        assert len(reply)==10 and reply[2]==0x80 and reply[3:6]==bytes([seat_masks[i],all_mask,1]), reply
                        status=command(i,14)
                        assert len(status)==23 and status[2]==0x80 and status[6:8]==bytes([seat_masks[i],all_mask]), status
                        assert 1<=status[10]<=4 and status[10]==lib.probe_delay(i), status
                        ready[i]=True
                    elif checking[i]:
                        assert len(reply)==3 and reply[2] in (0,0x80), reply
                        if reply[2]==0x80: checking[i]=False; checks[i]+=1
                    else:
                        assert len(reply)==3+a.players and reply[2]&0x80, reply
                        pads=reply[3:3+a.players]+bytes(4-a.players)
                        assert all((v&128 or not v&0x70) if a.players==2 else not v&~15 for v in pads)
                        hashes[i]=game.kb_game_step(i,pads)
                        pause_states.add(game.kb_game_paused(i))
                        histories[i].append(hashes[i]); pads_history[i].append(pads.hex())
                        for seat in range(4): positions[seat].add(game.kb_game_x(i,seat))
                        frames[i]+=1
                        checking[i]=frames[i]%64==0
                        # Independently paced consoles, like separate video clocks.
                        attempts[i]=now+(16 if i%2 else 17)
                time.sleep(.001)
            assert min(frames)==a.frames, (frames,checks)
            assert all(h==histories[0] for h in histories)
            assert all(h==pads_history[0] for h in pads_history)
            assert all(len(p)>1 for p in positions)
            assert pause_states=={0,1}, pause_states
            assert checks==[a.frames//64]*consoles, checks
            expected_humans=15 if a.players==4 or consoles==2 else 3
            assert all(game.kb_game_humans(i)==expected_humans for i in range(consoles))
            result=dict(status='passed',players=a.players,consoles=consoles,local_players=local_counts,frames=frames,checks=checks,
                compatibility=f'{compat:08x}',delay=lib.probe_delay(0),
                distinct_cat_positions=list(map(len,positions)),
                matched_simulation_hashes=len(histories[0]),
                pause_resume_verified=True,compatibility_isolation_verified=True,
                bot_companions_verified=a.players==2,bot_takeover_verified=a.players==2 and consoles==2,
                udp_traffic=traffic,drop_every=a.drop_every,
                server_source_sha256=hashlib.sha256((ROOM/'uzenet-room-server.c').read_bytes()).hexdigest(),
                server_modified=False,live_service_used=False,
                scope='Native production game/frontend, ESP endpoint, real local TLS/UDP Room; no AVR/ESP hardware')
            a.output.parent.mkdir(parents=True,exist_ok=True)
            a.output.write_text(json.dumps(result,indent=2)+'\n')
            print(json.dumps(result,indent=2))
        except BaseException:
            log.flush(); log.seek(0); print(log.read()[-6000:],file=sys.stderr); raise
        finally:
            for s in controls+sockets: s.close()
            server.terminate()
            try: server.wait(timeout=3)
            except subprocess.TimeoutExpired: server.kill(); server.wait()
