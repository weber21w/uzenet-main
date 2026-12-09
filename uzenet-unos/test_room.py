#!/usr/bin/env python3
"""Actual Room binary + service engine over real loopback tunnel sockets.
Test-only identities and temporary TLS fixtures; no installed server is touched.
"""
import argparse
from pathlib import Path
import socket
import subprocess
import tempfile
import time
import server
from test_server import exact,request

def port():
    with socket.socket() as s:s.bind(('127.0.0.1',0));return s.getsockname()[1]

def check(root,staged,allowed):
    with tempfile.TemporaryDirectory(prefix='uos-room-') as d:
        tmp=Path(d);tcp,svc=port(),port()
        subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes',
            '-keyout',str(tmp/'fixture.key'),'-out',str(tmp/'fixture.crt'),'-days','1','-subj','/CN=localhost'],
            check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        command=['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pthread',
            '-I'+str(root/'uzenet-room'),f'-DPORT={tcp}',f'-DUDP_PORT={tcp}',f'-DROOM_SVC_TCP_PORT={svc}',
            '-DUZENET_TEST_IDENTITY_UID=42',f'-DUZENET_TEST_IDENTITY_PERMISSIONS={0x820 if allowed else 0x20}',
            '-DALLOW_PLAINTEXT=1',f'-DCERT_FILE="{tmp}/fixture.crt"',f'-DKEY_FILE="{tmp}/fixture.key"',
            f'-DROOM_STATUS_PATH="{tmp}/status.json"','-o',str(tmp/'room'),
            str(staged/'uzenet-room-server.c'),str(root/'uzenet-audit/native.c'),'-lssl','-lcrypto']
        subprocess.run(command,check=True)
        process=subprocess.Popen([str(tmp/'room')],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        engine=server.Service()
        try:
            deadline=time.monotonic()+5
            while True:
                try:sidecar=socket.create_connection(('127.0.0.1',svc),timeout=.2);break
                except OSError:
                    if time.monotonic()>deadline:raise
                    time.sleep(.02)
            with sidecar,socket.create_connection(('127.0.0.1',tcp),timeout=3) as client:
                sidecar.settimeout(1);client.settimeout(2)
                # Room's explicit test identity backend; this is not a real login.
                client.sendall(b'12345678'+bytes((0x20,))+b'UNOS0001'+bytes((0x26,0,0,0x35,0)))
                assert exact(client,10)==b'\x36\x00'+b'\0'*8
                hello=request(1,1,0,bytes((60,14,2))+b'ABCDEF')
                client.sendall(bytes((0xf9,len(hello)))+hello)
                if not allowed:
                    assert exact(client,1)==b'\xf9'
                    n=exact(client,1)[0];assert b'PERMISSION DENIED' in exact(client,n)
                    # Even a local sidecar cannot inject terminal output into a
                    # client without the terminal permission.
                    payload=b'PRIVATE';sidecar.sendall(server.ENVELOPE.pack(42,9,len(payload))+payload)
                    client.settimeout(.15)
                    try:client.recv(1)
                    except socket.timeout:pass
                    else:raise AssertionError('unauthorized terminal output delivered')
                else:
                    uid,tid,n=server.ENVELOPE.unpack(exact(sidecar,5));body=exact(sidecar,n)
                    assert (uid,tid,body)==(42,9,hello)
                    reply=engine.handle(uid,body)
                    sidecar.sendall(server.ENVELOPE.pack(uid,tid,len(reply))+reply)
                    assert exact(client,2)==bytes((0xf9,len(reply))) and exact(client,len(reply))==reply
                    # Broadcast is never permitted for terminal output.
                    sidecar.sendall(server.ENVELOPE.pack(65535,9,7)+b'PRIVATE');client.settimeout(.15)
                    try:client.recv(1)
                    except socket.timeout:pass
                    else:raise AssertionError('terminal broadcast delivered')
            print('PASS: actual Room tunnel 9 '+('routing and private output' if allowed else 'permission denial in both directions'))
        finally:
            engine.close();process.terminate()
            try:process.wait(timeout=3)
            except subprocess.TimeoutExpired:process.kill();process.wait()

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--uzenet-root',type=Path,required=True)
    p.add_argument('--room-source',type=Path,default=Path(__file__).resolve().parent.parent/'uzenet-room')
    args=p.parse_args()
    for allow in (False,True):check(args.uzenet_root,args.room_source,allow)
