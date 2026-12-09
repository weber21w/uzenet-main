#!/usr/bin/env python3
"""Real mTLS Room support dispatch, fragmentation, certificate binding and exit."""
import functools
import os
from pathlib import Path
import sqlite3
import subprocess
import sys
import tempfile
import time
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import test_certificate_login as fixture

def send(client,op,payload=b'',fragment=False):
 frame=b'\x76UH\x01'+bytes((op,len(payload)))+payload
 if fragment:
  for b in frame:client.sendall(bytes((b,)))
 else:client.sendall(frame)
 data=bytearray()
 while b'UH\x01' not in data:
  chunk=client.recv(1)
  assert chunk,'EOF before support reply'
  data+=chunk
 data=bytearray(b'UH\x01')
 while len(data)<12:
  chunk=client.recv(12-len(data));assert chunk,'EOF in support reply';data+=chunk
 return data[3],bytes(data[4:]).decode('ascii')

def send_v2(client,op,payload=b'',fragment=False):
 frame=b'\x76UH\x02'+bytes((op,len(payload)))+payload
 if fragment:
  for byte in frame:client.sendall(bytes((byte,)))
 else:client.sendall(frame)
 data=bytearray()
 while not data.endswith(b'UH\x02'):
  chunk=client.recv(1);assert chunk,'EOF before v2 reply';data+=chunk
 data=bytearray(b'UH\x02')
 while len(data)<19:
  chunk=client.recv(19-len(data));assert chunk,'EOF inside v2 reply';data+=chunk
 assert data[18]==op
 return data[3],bytes(data[4:12]),int.from_bytes(data[12:16],'little'),int.from_bytes(data[16:18],'little')

def exercise_v2(port,support,payload,cert,key,wrong_cert,wrong_key):
 with fixture.tls_connect(port,cert,key) as first:
  status,code,expiry,remaining=send_v2(first,1,payload,True)
  assert status==0 and 0<remaining<=600
  with sqlite3.connect(support) as db:db.execute("UPDATE support_sessions SET state='claimed',claimed_by=42 WHERE code=?",(code.decode(),))
  assert send_v2(first,6)[:3]==(1,code,expiry)
  first.sendall(b'\x37');assert first.recv(1)==b'\x38'
 with fixture.tls_connect(port,wrong_cert,wrong_key) as wrong:
  assert send_v2(wrong,5,code)[0]==2
 with fixture.tls_connect(port,cert,key) as old:
  assert send_v2(old,5,code,True)[:3]==(1,code,expiry)
  with fixture.tls_connect(port,cert,key) as current:
   assert send_v2(current,5,code)[:3]==(1,code,expiry)
   assert send_v2(old,4)[0]==7
   assert send_v2(current,3)[:3]==(1,code,expiry)
   assert send_v2(current,4)[0]==2
 with fixture.tls_connect(port,cert,key) as ended:assert send_v2(ended,5,code)[0]==2
 with sqlite3.connect(support) as db:
  row=db.execute('SELECT expires_at,claimed_by,generation FROM support_sessions WHERE code=?',(code.decode(),)).fetchone()
  assert row==(expiry,42,3),row
 with fixture.tls_connect(port,cert,key) as first:
  st,expired,original,_=send_v2(first,1,payload);assert st==0
  with sqlite3.connect(support) as db:db.execute('UPDATE support_sessions SET expires_at=? WHERE code=?',(int(time.time())-1,expired.decode()))
  with fixture.tls_connect(port,cert,key) as again:assert send_v2(again,5,expired)[0]==3
 with sqlite3.connect(support) as db:
  assert db.execute('SELECT count(*) FROM support_sessions WHERE resumable=1').fetchone()[0]==2

def main():
 with tempfile.TemporaryDirectory(prefix='support-tls-') as temp:
  root=Path(temp);accounts=root/'accounts.db';support=root/'support.db'
  fixture.create_accounts_db(accounts)
  with sqlite3.connect(support) as db:db.executescript((fixture.API/'support_schema.sql').read_text())
  cert,key=root/'server.crt',root/'server.key';cc,ck=root/'client.crt',root/'client.key'
  fixture.make_cert(cert,key,'localhost');fixture.make_uzenet_client_cert(cc,ck)
  port=fixture.choose_shared_tcp_udp_port();ip=fixture.choose_tcp_port();sp=fixture.choose_tcp_port()
  identity,room=fixture.compile_daemons(root,port,ip,sp,cert,key,support=True)
  env=os.environ.copy();env.update(UZENET_DB_PATH=str(accounts),UZENET_DEVICE_PEPPER=fixture.PEPPER,UZENET_SUPPORT_DB=str(support))
  processes=[]
  try:
   p=subprocess.Popen([identity],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True);processes.append(p);fixture.wait_for_tcp(ip,p)
   p=subprocess.Popen([room],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True);processes.append(p);fixture.wait_for_tcp(port,p)
   payload=(2026120402).to_bytes(4,'little')+(0x1c2b813c).to_bytes(4,'little')
   # Anonymous TLS cannot create a support session, even though legacy code login exists.
   with fixture.tls_connect(port) as client:
    client.sendall(b'\x76UH\x01\x01\x08'+payload)
    try:assert not client.recv(1)
    except (ConnectionResetError,__import__('ssl').SSLError):pass
   with sqlite3.connect(support) as db:assert db.execute('SELECT count(*) FROM support_sessions').fetchone()[0]==0
   assert fixture.login(port,fixture.CODE+fixture.probe(),cc,ck)==bytes((0x36,0,0xff))
   with fixture.tls_connect(port,cc,ck) as client:
    status,code=send(client,1,payload,True);assert status==0 and len(code)==8
    record=bytearray([0,0,2,1,0,5,0,0]);record[7]=functools.reduce(int.__xor__,record[:7])
    assert send(client,2,record,True)==(0,code)
    with sqlite3.connect(support) as db:
     row=db.execute('SELECT user_id,tool_build,firmware_build,event_count,length(certificate) FROM support_sessions WHERE code=?',(code,)).fetchone()
     assert row==(1,2026120402,0x1c2b813c,1,64),row
     db.execute("UPDATE support_sessions SET state='claimed',claimed_by=42 WHERE code=?",(code,))
    assert send(client,3)==(1,code)
    assert send(client,4)==(2,code)
    # Closing support returns the SAME socket to the existing pre-ROM protocol.
    client.sendall(b'\x37');assert client.recv(1)==b'\x38'
   with fixture.tls_connect(port,cc,ck) as client:
    st,second=send(client,1,payload);assert st==0
    # A corrupt trace never enters storage and terminates support cleanly.
    record[7]^=1;assert send(client,2,record)==(6,second)
   deadline=time.monotonic()+2
   while time.monotonic()<deadline:
    with sqlite3.connect(support) as db: row=db.execute('SELECT event_count,state FROM support_sessions WHERE code=?',(second,)).fetchone()
    if row==(0,'disconnected'):break
    time.sleep(.01)
   assert row==(0,'disconnected'),row
   with fixture.tls_connect(port,cc,ck) as client:
    st,third=send(client,1,payload);assert st==0
   deadline=time.monotonic()+2
   while time.monotonic()<deadline:
    with sqlite3.connect(support) as db:state=db.execute('SELECT state FROM support_sessions WHERE code=?',(third,)).fetchone()[0]
    if state=='disconnected':break
    time.sleep(.01)
   assert state=='disconnected'
   cc2,ck2=root/'resumable.crt',root/'resumable.key';fixture.make_uzenet_client_cert(cc2,ck2)
   second_code=b'87654321'
   with sqlite3.connect(accounts) as db:db.execute('INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) VALUES(1,?,?,?,?)',('Resume test',fixture.code_hash(second_code),'4321',int(time.time())))
   assert fixture.login(port,second_code+fixture.probe(),cc2,ck2)==bytes((0x36,0,0xff))
   exercise_v2(port,support,payload,cc2,ck2,cc,ck)
  finally:
   for p in reversed(processes):fixture.stop_process(p)
 print('PASS: actual mTLS support dispatch, anonymous denial, fragmented frames, certificate-bound identity, trace validation, admin status, clean CLOSE/ping reuse and EOF cleanup; v2 detach/reset resume, immutable expiry/claim, certificate isolation, operation echo, stale lease and end/expiry rejection')
if __name__=='__main__':main()
