#!/usr/bin/env python3
from pathlib import Path
import os, socket, sqlite3, subprocess, tempfile, time
from test_certificate_login import (
    PEPPER, choose_shared_tcp_udp_port, choose_tcp_port, wait_for_tcp, stop_process,
    create_accounts_db, make_cert, make_uzenet_client_cert, compile_daemons,
    tls_connect, login, code_hash,
)

ROOT=Path(__file__).resolve().parent
CODE1=b"12345678"; CODE2=b"87654321"
GENERIC_PROBE=bytes((0x20,))+b"CERTTEST"+bytes((0x26,0,0,0x35,0x20))
MB_PROBE=bytes((0x20,))+b"MEGABMBR"+bytes((0x26,0,0,0x35,0xBB))

def recv_record(sock, event, n, timeout=5.0):
    sock.settimeout(timeout)
    while True:
        b=sock.recv(1)
        if not b: raise AssertionError("socket closed")
        if b[0] != event: continue
        out=bytearray()
        while len(out)<n:
            c=sock.recv(n-len(out))
            if not c: raise AssertionError("socket closed in record")
            out.extend(c)
        return bytes(out)

def recv_info(sock, timeout=5.0):
    """Scan past repeated !M mask beacons and return one opt-in !I payload."""
    sock.settimeout(timeout)
    while True:
        b=sock.recv(1)
        if not b: raise AssertionError("socket closed")
        if b != b'!': continue
        tag=sock.recv(1)
        if not tag: raise AssertionError("socket closed in ! record")
        if tag == b'M':
            # network_mask + local_mask
            if len(sock.recv(2)) != 2: raise AssertionError("socket closed in !M")
            continue
        if tag != b'I':
            continue
        n=sock.recv(1)
        if not n: raise AssertionError("socket closed before INFO length")
        n=n[0]
        out=bytearray()
        while len(out)<n:
            c=sock.recv(n-len(out))
            if not c: raise AssertionError("socket closed in INFO payload")
            out.extend(c)
        return bytes(out)

def main():
  with tempfile.TemporaryDirectory(prefix='uz-mb223-') as td:
    t=Path(td); db=t/'accounts.db'; create_accounts_db(db)
    # add player 2 + second device code
    now=int(time.time())
    with sqlite3.connect(db) as d:
      d.execute("INSERT INTO users(id,display_name,password_hash,status,created_at,updated_at) VALUES(2,'P2','x','active',?,?)",(now,now))
      d.execute("INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(2,'room.use',?)",(now,))
      d.execute("INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) VALUES(2,'P2',?,?,?)",(code_hash(CODE2),CODE2[-4:].decode(),now))
      d.commit()
    sc,sk=t/'server.crt',t/'server.key'; c1,k1=t/'c1.crt',t/'c1.key'; c2,k2=t/'c2.crt',t/'c2.key'
    make_cert(sc,sk,'localhost'); make_uzenet_client_cert(c1,k1); make_uzenet_client_cert(c2,k2)
    port=choose_shared_tcp_udp_port(); ip=choose_tcp_port(); sp=choose_tcp_port()
    ib,rb=compile_daemons(t,port,ip,sp,sc,sk)
    env=os.environ.copy(); env['UZENET_DB_PATH']=str(db); env['UZENET_DEVICE_PEPPER']=PEPPER
    ident=subprocess.Popen([str(ib)],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    room=None
    try:
      wait_for_tcp(ip,ident); room=subprocess.Popen([str(rb)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); wait_for_tcp(port,room)
      assert login(port,CODE1+GENERIC_PROBE,c1,k1)==bytes((0x36,0,0xff))
      assert login(port,CODE2+GENERIC_PROBE,c2,k2)==bytes((0x36,0,0xff))
      a=tls_connect(port,c1,k1); b=tls_connect(port,c2,k2)
      try:
        assert a.recv(4)==b'!M\x00\x00'; assert b.recv(4)==b'!M\x00\x00'
        # INFO is one-shot and opt-in. A tiny client that never sends 0x21 sees
        # only the four-byte !M network/local ownership beacon.
        a.sendall(bytes((0x21,)))
        info0=recv_info(a)
        assert len(info0)==10 and info0[0]==1 and info0[4]==0 and info0[5]==0
        a.sendall(MB_PROBE); ma=a.recv(4); assert ma[:2]==b'!M' and ma[3]==0x01
        b.sendall(MB_PROBE); mb=b.recv(4); assert mb[:2]==b'!M' and mb[3]==0x02
        a.sendall(bytes((0x21,)))
        info1=recv_info(a)
        assert len(info1)==10 and info1[0]==1 and info1[4]==1 and info1[5] in (1,2,3)
        a.sendall(bytes((0x29,1,4,0))); b.sendall(bytes((0x29,1,4,0)))
        desc1=bytes((0x12,0x51,0x00,5,7)); desc2=bytes((0x99,0x99,0x99,9,9))
        a.sendall(bytes((0x28,))+desc1); b.sendall(bytes((0x28,))+desc2)
        sa=recv_record(a,0x43,10); sb=recv_record(b,0x43,10)
        assert sa==sb
        epoch,mask,inb,maxp,seed=sa[:5]
        assert epoch and mask==0x03 and inb==1 and maxp==4 and seed
        assert sa[5:]==desc1
        # Both ACK the snapshot. P1 then simulates a same-game ROM chainload:
        # HANDOFF keeps the device-owned mask but clears its ACK, so Room restates !M + STATE.
        a.sendall(bytes((0x2b,epoch))); b.sendall(bytes((0x2b,epoch)))
        a.sendall(bytes((0x2a,epoch)))
        # Scan to the next ownership beacon (STATE may arrive in either serialized write order).
        while True:
          x=a.recv(1)
          if x==b'!':
            assert a.recv(1)==b'M'
            masks=a.recv(2)
            assert masks[1]==0x01
            break
        sa2=recv_record(a,0x43,10); assert sa2==sa
        a.sendall(bytes((0x2b,epoch,0x3f,epoch)))
        b.sendall(bytes((0x3f,epoch)))
        a.sendall(bytes((0x3e,0xA1,0,0,0))); b.sendall(bytes((0x3e,0,0xB2,0,0)))
        fa=recv_record(a,0x45,4); fb=recv_record(b,0x45,4)
        assert fa==fb==bytes((0xA1,0xB2,0,0))
        a.sendall(bytes((0x46,1,0,0))); b.sendall(bytes((0x46,1,0,0)))
        ya=recv_record(a,0x43,10); yb=recv_record(b,0x43,10)
        assert ya==yb and ya[0] != epoch and ya[1]==0x03
      finally:
        a.close(); b.close()
    finally:
      ro=stop_process(room) if room else ''; io=stop_process(ident)
      if room and room.returncode not in (-15,0): raise AssertionError(ro)
      if ident.returncode not in (-15,0): raise AssertionError(io)
  print('PASS: passive !M masks, opt-in bounded !I, fixed STATE, fixed-four PAD/FRAME data, zero-length SYNC')
if __name__=='__main__': main()
