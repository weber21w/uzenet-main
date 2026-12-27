"""Real KittyBros frontend/UART adapter through ESP endpoint and local Room.

Starts solo, admits three machines during play, copies the real frozen world,
and compares resumed canonical hashes. Requires localhost sockets and OpenSSL.
No live services, deployed firmware or saved credentials are touched.
"""
import argparse
from collections import deque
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

BASE=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--uzenet',type=Path,default=BASE.parents[2]/'uzenet-master')
p.add_argument('--drop-every',type=int,default=0)
p.add_argument('--join-paused',action='store_true')
p.add_argument('--overlap',action='store_true',help='Add two machines during the first state transfer.')
p.add_argument('--corrupt-snapshot',action='store_true')
p.add_argument('--locals',default='1,1,1,1')
p.add_argument('--ready-wait-ms',type=int,default=100,help='Hold the initial roster open before pressing Start.')
p.add_argument('--join-in-lobby',action='store_true',help='Admit the second machine before the first match starts.')
p.add_argument('--roster-preview',type=Path,help='Save the first complete roster as a native framebuffer PPM.')
p.add_argument('--output',type=Path,default=BASE/'build/room-integration/dropin-results.json')
a=p.parse_args();locals_=list(map(int,a.locals.split(',')))
assert len(locals_)==4 and all(n in (1,2) for n in locals_)
ROOT=a.uzenet.resolve()/'custom-firmware';ROOM=a.uzenet.resolve()/'uzenet-room'
sys.dont_write_bytecode=True;sys.path.insert(0,str(ROOT/'tests'))
from test_relay_e2e import cert,read_record
buf=C.create_string_buffer
def build(*args): subprocess.run(list(map(str,args)),check=True,stdout=subprocess.DEVNULL)
def crc(data):
    value=0
    for b in data:
        value^=b
        for _ in range(8): value=((value<<1)^(7 if value&128 else 0))&255
    return value
def frame(body):
    wire=bytearray([126])
    for b in body+bytes([crc(body)]):
        if b in (125,126):wire.extend((125,b^32))
        else:wire.append(b)
    wire.append(126);return wire

with tempfile.TemporaryDirectory(prefix='kitty-dropin-') as directory:
    tmp=Path(directory);crt,key=cert(tmp,'localhost')
    devices=[cert(tmp,'kitty-drop'+str(i)) for i in range(4)]
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    server_exe,endpoint_so,game_so=tmp/'room',tmp/'endpoint.so',tmp/'game.so'
    build('cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror','-pthread',
        f'-DPORT={port}',f'-DUDP_PORT={port}','-DUZENET_TEST_IDENTITY_UID=1',
        '-DUZENET_TEST_IDENTITY_PERMISSIONS=96',f'-DCERT_FILE="{crt}"',f'-DKEY_FILE="{key}"',
        f'-DROOM_SVC_SOCK_PATH="{tmp}/room.sock"',f'-DROOM_STATUS_PATH="{tmp}/status.json"',
        ROOM/'uzenet-room-server.c',ROOT.parent/'uzenet-identity/uzenet-identity-client.c',ROOT.parent/'uzenet-audit/native.c',
        '-lssl','-lcrypto','-o',server_exe)
    build('cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared',
        '-I'+str(ROOT/'include'),'-I'+str(ROOT/'tests'),
        *[ROOT/'src'/('un_'+n+'.c') for n in ('wire','relay','client','direct','pace','oob','game','endpoint','services')],
        ROOT/'tests/relay_crypto.c',BASE/'tests/room_endpoint_harness.c','-lcrypto','-o',endpoint_so)
    build('cc','-std=gnu99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared',
        '-DKITTY_NETWORK=1','-I'+str(BASE/'tests/render_include'),
        '-I'+str(BASE/'vendor/uzenet/include'),'-I'+str(BASE/'vendor/uzenet/client'),BASE/'tests/drop_game_harness.c',
        BASE/'kitty_drop.c',BASE/'kitty_roster.c',BASE/'vendor/uzenet/client/un_minimal.c',BASE/'vendor/uzenet/client/un_pad.c',BASE/'vendor/uzenet/src/un_wire.c','-o',game_so)
    ep,game=C.CDLL(str(endpoint_so)),C.CDLL(str(game_so))
    ep.kb_names_fixture(1)
    game.kb_drop_hash.restype=C.c_uint32
    controls=[None]*4;sockets=[None]*4;tickets=[];peer_console={}
    def control(i):
        ctx=ssl.create_default_context(cafile=str(crt));ctx.check_hostname=False
        ctx.load_cert_chain(*map(str,devices[i]))
        return ctx.wrap_socket(socket.create_connection(('127.0.0.1',port),timeout=2),server_hostname='localhost')
    with (tmp/'room.log').open('w+') as log:
        server=subprocess.Popen([str(server_exe)],stdout=log,stderr=log,
            env={**os.environ,'UZENET_UN_RELAY_IPV4':'127.0.0.1','UZENET_AUDIT_SOCKET':str(tmp/'audit.sock')})
        try:
            for _ in range(100):
                try:s=control(0);s.close();break
                except OSError:time.sleep(.03)
            else:raise AssertionError('Room startup failed')
            enabled=1;now=1000;game.kb_drop_init(0,locals_[0],now)
            entry=[False]*4;wire_in=[deque() for _ in range(4)]
            wire_out=[bytearray() for _ in range(4)];escaped=[False]*4
            started=[False]*4;join_started=[0]*4;join_finished=[0]*4
            records={};matched={};traffic={'outgoing':0,'dropped':0};commands={}
            checks=[0]*4;joins=[];injected_uart_loss=False;last_replies={};corrupted=False;expected_failure=False;corrupt_reads=0
            roster_checks=[0]*4
            first_roster_at=None
            profiles=((b'ALICE-UZEN',b'BOB'),(b'CHARLIE.LO',b'DANA!'),(b'EVE---',b'FOX'),(None,b'HANA'))
            def udp_send(i,packet,destination,n):
                traffic['outgoing']+=1
                if a.drop_every and traffic['outgoing']%a.drop_every==0:
                    traffic['dropped']+=1;return
                sockets[i].sendto(packet.raw[:n if n>1 else 48+8*(packet.raw[23]>>6)],destination)
            def reply(i,data):
                global corrupted,corrupt_reads
                if data and a.corrupt_snapshot and i==1 and len(data)==19:
                    corrupt_reads+=1
                    if corrupt_reads==2 and not corrupted:
                        data=bytearray(data);data[3]^=1;data=bytes(data);corrupted=True
                if data:
                    last_replies[i]=('wire',data.hex());wire_in[i].extend(frame(data))
            def command(i,body):
                global injected_uart_loss
                assert body[0]==48 and len(body)>=3,body
                commands[body[2]]=commands.get(body[2],0)+1
                out=buf(26);n=ep.kb_raw_command(i,body,len(body),now,out)
                request=buf(25)
                if ep.kb_take_ticket(i,request):
                    controls[i]=control(i);controls[i].sendall(request.raw)
                    ticket=read_record(controls[i],b'UNCT',68)
                    assert ticket[4:6]==bytes([9,0]) and ticket[23] in (1,2,4,8),ticket[:26]
                    assert ep.probe_ticket(i,ticket,now)
                    if tickets:assert ticket[10:18]==tickets[0][10:18]
                    tickets.append(ticket)
                    peer_console[ticket[22]]=i
                    u=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
                    u.bind(('127.0.0.1',0));u.setblocking(False);sockets[i]=u
                if n:
                    last_replies[i]=(body[2],out.raw[:n].hex())
                    # Lose one host snapshot write acknowledgement. The real
                    # minimal codec must retry the same tag and immutable bytes.
                    if body[2]==26 and len(body)==21 and not injected_uart_loss:
                        injected_uart_loss=True
                    else:reply(i,out.raw[:n])
                    if body[2]==18 and out.raw[2]==128:checks[i]+=1
            deadline=time.monotonic()+80
            next_join=96
            while time.monotonic()<deadline:
                now+=1
                # UDP endpoint work and deferred UART replies keep running
                # while foreground/video are modeled on the AVR side.
                for i in range(enabled):
                    if sockets[i] is None:continue
                    ep.probe_tick(i,now)
                    packet=buf(256);dst=buf(6)
                    n=ep.probe_next(i,now,packet)
                    if n:udp_send(i,packet,('127.0.0.1',port),n)
                    for fn in (ep.probe_pacing_next,ep.probe_oob_next):
                        n=fn(i,now,packet,dst)
                        if n:udp_send(i,packet,(socket.inet_ntoa(dst.raw[:4]),struct.unpack('<H',dst.raw[4:])[0]),n)
                    for _ in range(32):
                        try:data,source=sockets[i].recvfrom(300)
                        except BlockingIOError:break
                        assert source[0]=='127.0.0.1'
                        ep.probe_receive(i,data,len(data),now)
                    assert ep.probe_state(i)!=5,(i,ep.probe_error(i),enabled,now,matched)
                    out=buf(26);n=ep.probe_service(i,now,out)
                    if n:reply(i,out.raw[:n])
                for i in range(enabled):
                    # Distinct local controls; initial configured secondary
                    # humans are encoded by the real frontend capture path.
                    f=game.kb_drop_sequence(i)
                    primary=(1 if (f//45+i)&1 else 2)|(4 if (f+i*7)%41<9 else 0)
                    before_phase=game.kb_drop_phase(i)
                    if before_phase==8:
                        primary=0
                        known=game.kb_drop_roster_known(i);all_=game.kb_drop_roster_all(i)
                        if known and known==all_:
                            if i==0 and first_roster_at is None:
                                first_roster_at=now
                                if a.roster_preview:
                                    a.roster_preview.parent.mkdir(parents=True,exist_ok=True)
                                    game.kb_drop_roster_preview(i,str(a.roster_preview.resolve()).encode())
                            for cat in range(4):
                                peer=game.kb_drop_row_peer(i,cat)
                                if peer==255:continue
                                local_port=game.kb_drop_row_port(i,cat)
                                name=profiles[peer_console[peer]][local_port]
                                if name is None:name=f'PLAYER {peer+1}'.encode()
                                assert game.kb_drop_name_check(i,cat,name.ljust(10)[:10]),('name',i,cat,peer,name)
                            roster_checks[i]+=1
                            initial_wait=i==0 and enabled==1 and now-first_roster_at<a.ready_wait_ms
                            if a.join_in_lobby and i==0 and not join_started[0]:initial_wait=True
                            if initial_wait:assert f==0,'Gameplay advanced before Start'
                            if not initial_wait and not game.kb_drop_roster_ready(i)&(1<<game.kb_drop_peer(i)) and (now//100)&1:primary=8
                    else:
                        if enabled==4 and f in (80,100) and i==0:primary|=8
                        if a.join_paused and i==0 and ((enabled==1 and f==80) or (enabled==2 and f==12)):primary|=8
                    game.kb_drop_input(i,0,primary)
                    game.kb_drop_input(i,1,(2 if (f//31+i)&1 else 1)|(4 if f%37<8 else 0))
                    events=game.kb_drop_tick(i,now+i*2)
                    phase=game.kb_drop_phase(i)
                    if phase==6 and a.corrupt_snapshot and corrupted and i==1:
                        assert not join_finished[i] and not game.kb_drop_sequence(i)
                        expected_failure=True;break
                    assert phase!=6,('AVR failed',i,now,hex(game.kb_drop_debug(i)),entry,len(wire_in[i]),list(wire_out[i]),commands,join_started,join_finished,last_replies,matched,[game.kb_drop_sequence(j) for j in range(enabled)],[hex(game.kb_drop_stats(j)) for j in range(enabled)],[game.kb_drop_last(j) for j in range(enabled)])
                    if game.kb_drop_entry(i) and not entry[i]:
                        reply(i,bytes([128])+b'UN'+bytes([4,2,0xe5,1,0,7,6,40]));entry[i]=True
                    out=buf(8);n=game.kb_drop_uart_out(i,out,6)
                    for b in out.raw[:n]:
                        if b==126:
                            if wire_out[i]:
                                assert crc(wire_out[i])==0,wire_out[i]
                                command(i,bytes(wire_out[i][:-1]));wire_out[i].clear()
                            escaped[i]=False
                        elif b==125:escaped[i]=True
                        else:
                            wire_out[i].append(b^32 if escaped[i] else b);escaped[i]=False
                    # PA7 backpressure; small rings and video pauses are real
                    # adapter decisions, not a predecoded host transport.
                    for _ in range(6):
                        if not wire_in[i] or not game.kb_drop_ready(i):break
                        game.kb_drop_uart_in(i,wire_in[i].popleft())
                    if events&2:
                        if a.join_in_lobby and i==0 and not join_started[0]:assert game.kb_game_mode(i)==10,'Admission must preserve the pre-match world'
                        join_started[i]+=1
                    if events&4:join_finished[i]+=1
                    if events&1:
                        active=game.kb_drop_active(i);seq=game.kb_drop_sequence(i)
                        h=game.kb_drop_hash(i);key=(active,seq)
                        records.setdefault(key,{})[i]=h
                        values=records[key]
                        if len(values)==active.bit_count():
                            assert len(set(values.values()))==1,(key,values)
                            matched[active]=matched.get(active,0)+1
                    if phase==5:started[i]=True
                if expected_failure:break
                # Add one machine while existing peers are already playing,
                # including one arrival adjacent to a checksum fence.
                active=(1<<enabled)-1
                if a.join_in_lobby and enabled==1 and first_roster_at is not None and now-first_roster_at>=100:
                    assert game.kb_drop_sequence(0)==0
                    joins.append({'newcomer':1,'before_first_match':True})
                    game.kb_drop_init(1,locals_[1],now);enabled=2;next_join=128
                if a.overlap and enabled==2 and join_started[0]:
                    for newcomer in (2,3):
                        joins.append({'newcomer':newcomer,'during_handoff':True})
                        game.kb_drop_init(newcomer,locals_[newcomer],now)
                    enabled=4
                if enabled<4 and matched.get(active,0)>=next_join:
                    joins.append({'newcomer':enabled,'at_sequence':game.kb_drop_sequence(0),
                                  'host_wave':game.kb_game_wave(0),'host_humans':game.kb_game_humans(0),'host_paused':game.kb_game_paused(0)})
                    game.kb_drop_init(enabled,locals_[enabled],now);enabled+=1
                    next_join=128 if enabled==2 else 96
                if enabled==4 and matched.get(15,0)>=192:break
                time.sleep(.001)
            if a.corrupt_snapshot:
                assert expected_failure,'Corrupt state must be rejected before commit'
            else:
                assert enabled==4 and matched.get(15,0)>=192,(enabled,matched,commands,join_started,join_finished,last_replies,matched,[game.kb_drop_sequence(j) for j in range(enabled)],[hex(game.kb_drop_stats(j)) for j in range(enabled)],[game.kb_drop_last(j) for j in range(enabled)],[(game.kb_drop_phase(j),game.kb_drop_roster_known(j),game.kb_drop_roster_all(j),game.kb_drop_roster_ready(j)) for j in range(enabled)])
                if a.overlap:assert all(join_finished),join_finished
                else:assert join_finished==[3,3,2,1],join_finished
                assert injected_uart_loss and all(checks),checks
                assert all(game.kb_game_humans(i)==15 for i in range(4))
                assert all(roster_checks),roster_checks
                if a.join_paused:assert joins[0]['host_paused']==1
            result=dict(status='passed',corrupt_snapshot_rejected=expected_failure,paused_handoff_verified=a.join_paused and not expected_failure,compatibility=re.search(r'0x([0-9a-f]+)',(BASE/'data/net_compat.h').read_text())[1],
                local_players=locals_,joins=joins,matched_frames_by_active_mask=matched,
                snapshot_bytes=game.kb_drop_snapshot_size(),join_completions=join_finished,
                primary_cats=[game.kb_drop_primary(i) for i in range(enabled)],
                saved_name_roster_checks=roster_checks,
                initial_ready_wait_ms=a.ready_wait_ms,pre_match_admission_verified=a.join_in_lobby,
                checksum_rounds=checks,uart_lost_ack_recovered=injected_uart_loss,
                udp_traffic=traffic,server_modified=False,live_service_used=False,
                scope='Real frontend, UART adapter/codec, ESP endpoint and localhost TLS/UDP Room; no physical AVR/ESP')
            a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(result,indent=2)+'\n')
            print(json.dumps(result,indent=2))
        except BaseException:
            log.flush();log.seek(0);print(log.read()[-5000:],file=sys.stderr);raise
        finally:
            for s in controls+sockets:
                if s is not None:s.close()
            server.terminate()
            try:server.wait(timeout=3)
            except subprocess.TimeoutExpired:server.kill();server.wait()
