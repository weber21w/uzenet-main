#!/usr/bin/env python3
"""Run the actual C client against temporary local Room/Identity TLS daemons.
Usage (Linux): python3 tools/test_uzenet_rcproam_tls.py /path/to/uzenet-room
All credentials, binaries, sockets and databases are temporary test fixtures.
"""
import ctypes as C
import os, socket, sqlite3, subprocess, sys, tempfile, time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(Path(sys.argv[1]).resolve()))
from test_certificate_login import (
    PEPPER, choose_shared_tcp_udp_port, choose_tcp_port, wait_for_tcp, stop_process,
    create_accounts_db, make_cert, make_uzenet_client_cert, compile_daemons,
    tls_connect, login, code_hash,
)
class Client(C.Structure):
    _fields_=[('ticks',C.c_uint16)]+[(name,C.c_uint8) for name in
        ['stage','mask','local','epoch','seed','difficulty','track','event','pos']]+[
        ('rx',C.c_uint8*10),('tx',C.c_uint8*12)]+[(name,C.c_uint8) for name in
        ['tx_len','tx_pos','identify','ready','ack','read','write','pending']]

def main():
    with tempfile.TemporaryDirectory(prefix='rcp-room-tls-') as td:
        t=Path(td); db=t/'accounts.db'; create_accounts_db(db)
        codes=[b'12345678',b'87654321']; now=int(time.time())
        if '--pending-cancel' in sys.argv: codes.append(b'13572468')
        with sqlite3.connect(db) as d:
            d.execute("INSERT INTO users(id,display_name,password_hash,status,created_at,updated_at) VALUES(2,'P2','x','active',?,?)",(now,now))
            d.execute("INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(2,'room.use',?)",(now,))
            d.execute("INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) VALUES(2,'P2',?,?,?)",(code_hash(codes[1]),'4321',now))
            if len(codes)==3:
                d.execute("INSERT INTO users(id,display_name,password_hash,status,created_at,updated_at) VALUES(3,'P3','x','active',?,?)",(now,now))
                d.execute("INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(3,'room.use',?)",(now,))
                d.execute("INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) VALUES(3,'P3',?,?,?)",(code_hash(codes[2]),'2468',now))
        sc,sk=t/'server.crt',t/'server.key'; make_cert(sc,sk,'localhost')
        certs=[]
        for i in range(len(codes)):
            cert,key=t/f'c{i}.crt',t/f'c{i}.key'; make_uzenet_client_cert(cert,key); certs.append((cert,key))
        port=choose_shared_tcp_udp_port(); ip=choose_tcp_port(); sp=choose_tcp_port()
        if '--serialize-tls' in sys.argv:
            # Trial fix in the disposable build, before editing shared sources.
            source=Path(sys.argv[1]).resolve(); local=t/'uzenet-room'; local.mkdir()
            (t/'uzenet-identity').symlink_to(source.parent/'uzenet-identity',target_is_directory=True)
            for h in source.glob('*.h'): (local/h.name).write_bytes(h.read_bytes())
            from install_uzenet_rcproam_server_fixes import fixed_source
            text=fixed_source((source/'uzenet-room-server.c').read_text())
            (local/'uzenet-room-server.c').write_text(text)
            compile_daemons.__globals__['ROOT']=local
        ib,rb=compile_daemons(t,port,ip,sp,sc,sk)
        so=t/'client.so'
        subprocess.run(['gcc','-shared','-fPIC','-O2','-std=c99','-I'+str(ROOT),
                        str(ROOT/'rcp_online.c'),str(ROOT/'tools/online_tls_bridge.c'),'-o',str(so)],check=True)
        lib=C.CDLL(str(so)); assert lib.RcpOnlineTestSize()==C.sizeof(Client)
        for name in ['RcpOnlineBegin','RcpOnlineFeed','RcpOnlineTxByte','RcpOnlineReady','RcpOnlineTick']:
            getattr(lib,name).argtypes=[C.POINTER(Client)]+{
                'RcpOnlineBegin':[], 'RcpOnlineFeed':[C.c_uint8],
                'RcpOnlineTxByte':[C.POINTER(C.c_uint8)], 'RcpOnlineReady':[C.c_uint8],
                'RcpOnlineTick':[C.c_uint8,C.POINTER(C.c_uint8)]}[name]
        env=os.environ.copy(); env['UZENET_DB_PATH']=str(db); env['UZENET_DEVICE_PEPPER']=PEPPER
        ident=subprocess.Popen([str(ib)],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
        room=None; sockets=[]
        try:
            wait_for_tcp(ip,ident)
            room=subprocess.Popen([str(rb)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
            wait_for_tcp(port,room)
            generic=bytes([0x20])+b'CERTTEST'+bytes([0x26,0,0,0x35,0x20])
            for i in range(len(codes)):
                assert login(port,codes[i]+generic,*certs[i])==bytes([0x36,0,255])
            states=[Client(),Client()]; histories=[[],[]]
            for i in range(2):
                lib.RcpOnlineBegin(C.byref(states[i]))
                sock=tls_connect(port,*certs[i]); sock.settimeout(0.002); sockets.append(sock)
            def pump(i):
                lib.RcpOnlineTestSide(i); state=states[i]; sock=sockets[i]
                try:
                    data=sock.recv(4096)
                    assert data, f'TLS disconnected: client {i}, stages {[s.stage for s in states]}, frames {list(map(len,histories))}'
                    for b in data: lib.RcpOnlineFeed(C.byref(state),b)
                except (socket.timeout,BlockingIOError): pass
                wire=bytearray(); b=C.c_uint8()
                while lib.RcpOnlineTxByte(C.byref(state),C.byref(b)): wire.append(b.value)
                if wire: sock.sendall(wire)
            deadline=time.monotonic()+10
            while any(s.stage!=1 for s in states):
                assert time.monotonic()<deadline, 'matchmaking timeout'
                for i in range(2): pump(i)
                time.sleep(0.005)
            assert {s.local for s in states}=={1,2}, [(s.mask,s.local) for s in states]
            host=next(i for i,s in enumerate(states) if s.local==1)
            states[host].track=1
            lib.RcpOnlineReady(C.byref(states[host]),2)
            while any(s.stage!=3 for s in states):
                assert time.monotonic()<deadline, 'STATE/loading timeout'
                for i in range(2): pump(i)
                time.sleep(0.005)
            assert all(s.mask==3 and s.difficulty==2 and s.track==1 for s in states)
            assert states[0].seed==states[1].seed and states[0].epoch==states[1].epoch
            if '--pending-cancel' in sys.argv:
                pending=tls_connect(port,*certs[2]); pending.settimeout(2)
                try:
                    def exact(n):
                        out=b''
                        while len(out)<n:
                            b=pending.recv(n-len(out)); assert b; out+=b
                        return out
                    assert exact(4)==b'!M\0\0'
                    pending.sendall(bytes([0x2c,1,0x20])+b'RCPROAM1'+bytes([0x26,0,0,0x35,0xbb]))
                    while True:
                        if exact(1)==b'!' and exact(1)==b'M':
                            masks=exact(2)
                            if masks[1]: break
                    assert masks==bytes([3,4]), masks
                    pending.sendall(bytes([0x32]))
                finally: pending.close()
                print('PASS pending late join can cancel without aborting active racers')
            deadline=time.monotonic()+12
            while min(map(len,histories))<300:
                assert time.monotonic()<deadline, 'gameplay timeout'
                for i in range(2):
                    pump(i); out=(C.c_uint8*4)()
                    if lib.RcpOnlineTick(C.byref(states[i]),4+i,out): histories[i].append(bytes(out))
                    assert states[i].stage==3
                    pump(i)
                time.sleep(1/60)
            expected=[0,0,0,0]
            for i,s in enumerate(states): expected[0 if s.local==1 else 1]=4+i
            assert histories[0][:300]==histories[1][:300]==[bytes(expected)]*300
            if '--drop-peer' in sys.argv: sockets[0].close()
            else: sockets[0].sendall(bytes([0x32]))
            deadline=time.monotonic()+3
            while states[1].stage!=4:
                assert time.monotonic()<deadline, 'leave event timeout'
                pump(1); time.sleep(0.005)
            print('PASS actual RCPROAM1 C clients: certificate TLS login, matchmaking, authoritative STATE, ACK/loading, 300 identical frames, '+('dropped peer' if '--drop-peer' in sys.argv else 'peer leave'))
        finally:
            for sock in sockets: sock.close()
            ro=stop_process(room) if room else ''; io=stop_process(ident)
            if sys.exc_info()[0]: print('Room test diagnostics:\n'+ro[-4000:])
            if room and room.returncode not in (-15,0): raise AssertionError(f'Room exit {room.returncode}: '+ro)
            if ident.returncode not in (-15,0): raise AssertionError(io)
if __name__=='__main__': main()
