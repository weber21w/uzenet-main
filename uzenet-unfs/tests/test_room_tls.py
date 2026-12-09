#!/usr/bin/env python3
"""Real Room TLS routing: two connections for one account remain isolated."""
import binascii,json,os,socket,ssl,struct,subprocess,tempfile,time
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from index_catalog import build
ROOT=Path(__file__).resolve().parents[2]
def exact(s,n):
 out=b''
 while len(out)<n:
  b=s.recv(n-len(out));assert b,'unexpected EOF';out+=b
 return out
with tempfile.TemporaryDirectory(prefix='unfs-tls-') as td:
 d=Path(td);(d/'files').mkdir();(d/'files/music.mod').write_bytes(bytes(range(256))*8)
 build({'exports':[{'mount':'/music/mod','root':str(d/'files'),'members':True}]},d/'catalog.db')
 cert=d/'cert.pem';key=d/'key.pem'
 subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-keyout',str(key),'-out',str(cert),'-subj','/CN=localhost','-days','1'],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 with socket.socket() as p:p.bind(('127.0.0.1',0));port=p.getsockname()[1]
 defs=[f'-DPORT={port}',f'-DCERT_FILE="{cert}"',f'-DKEY_FILE="{key}"',f'-DROOM_STATUS_PATH="{d}/status.json"',f'-DROOM_SVC_SOCK_PATH="{d}/room.sock"','-DUZENET_TEST_IDENTITY_UID=42','-DUZENET_UNFS_ENABLED=1']
 subprocess.run(['cc','-O2','-pthread',*defs,str(ROOT/'uzenet-room/uzenet-room-server.c'),str(ROOT/'uzenet-identity/uzenet-identity-client.c'),str(ROOT/'uzenet-audit/native.c'),'-lssl','-lcrypto','-lsqlite3','-o',str(d/'room')],check=True)
 ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT);ctx.check_hostname=False;ctx.verify_mode=ssl.CERT_NONE;ctx.load_cert_chain(cert,key)
 with (d/'log').open('w') as log:
  server=subprocess.Popen([str(d/'room')],env={**os.environ,'UZENET_UNFS_CATALOG':str(d/'catalog.db')},stdout=log,stderr=log)
  clients=[]
  try:
   deadline=time.monotonic()+5
   while not (d/'room.sock').exists():
    assert server.poll() is None
    if time.monotonic()>deadline:raise TimeoutError('Room startup')
    time.sleep(.02)
   def connect():
    c=ctx.wrap_socket(socket.create_connection(('127.0.0.1',port)),server_hostname='localhost');c.settimeout(2)
    c.sendall(b'\x37');buf=b''
    while b'8' not in buf:buf+=exact(c,1)
    c.sendall(b'\x20UZEMOD01\x26\x00\x00\x35\x20');buf=b''
    while b'\x36' not in buf:buf+=exact(c,1)
    exact(c,2);clients.append(c);return c
   seq=0
   def request(c,op,body=b'',mount=0):
    global seq
    seq+=1;p=struct.pack('<BBHBBH',op,1,seq,0,0,mount)+body;p+=struct.pack('<H',binascii.crc_hqx(p,0))
    c.sendall(bytes([0xfa,len(p)])+p)
    assert exact(c,1)==b'\xfa';n=exact(c,1)[0];r=exact(c,n)
    assert binascii.crc_hqx(r[:-2],0)==struct.unpack('<H',r[-2:])[0] and r[2:4]==p[2:4]
    return r
   a=connect();b=connect();ra=request(a,2,b'/music/mod');assert ra[4]==0;ma=struct.unpack_from('<H',ra,6)[0]
   b.settimeout(.1)
   try:assert not b.recv(1),'private reply leaked to second account connection'
   except TimeoutError:pass
   b.settimeout(2);assert request(b,3,struct.pack('<IIB',0,0,0),ma)[4]==5
   rb=request(b,2,b'/music/mod');mb=struct.unpack_from('<H',rb,6)[0];assert mb and mb!=ma
   a.close();clients.remove(a);time.sleep(.1)
   c=connect();assert request(c,3,struct.pack('<IIB',0,0,0),ma)[4]==5
   assert request(b,3,struct.pack('<IIB',0,0,0),mb)[4]==0
   print('PASS: actual TLS Room mount/list, same-UID isolation, foreign-handle rejection, reconnect and cleanup')
  finally:
   for c in clients:c.close()
   server.send_signal(2)
   try:server.wait(timeout=5)
   except subprocess.TimeoutExpired:server.kill();server.wait()
