#!/usr/bin/env python3
"""MegaBomber random profile: one human starts immediately with three bots."""
from pathlib import Path
import socket, ssl, subprocess, tempfile, time
ROOT=Path(__file__).resolve().parent
ROM=b"MEGABMBR"
PROBE=bytes((0x20,))+ROM+bytes((0x26,0,0,0x35,0xB9))
def port():
    s=socket.socket(); s.bind(("127.0.0.1",0)); p=s.getsockname()[1]; s.close(); return p
def shared_port():
    for _ in range(50):
        p=port(); u=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
        try: u.bind(("127.0.0.1",p)); u.close(); return p
        except OSError: u.close()
    raise RuntimeError
def cert_pair(root,name):
    c=root/f"{name}.crt"; k=root/f"{name}.key"
    subprocess.run(["openssl","req","-x509","-newkey","rsa:2048","-nodes","-keyout",str(k),"-out",str(c),"-days","1","-subj",f"/CN={name}"],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    return c,k
def connect(p,c,k):
    ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT); ctx.check_hostname=False; ctx.verify_mode=ssl.CERT_NONE
    ctx.minimum_version=ctx.maximum_version=ssl.TLSVersion.TLSv1_2; ctx.load_cert_chain(str(c),str(k))
    s=ctx.wrap_socket(socket.create_connection(("127.0.0.1",p),timeout=3),server_hostname="localhost"); s.settimeout(3); return s
def exact(s,n):
    b=b""
    while len(b)<n:
        x=s.recv(n-len(b)); assert x; b+=x
    return b
def mask(s,local=None):
    st=0; nm=0
    end=time.monotonic()+3
    while time.monotonic()<end:
        b=s.recv(1)[0]
        if st==0: st=1 if b==ord('!') else 0
        elif st==1: st=2 if b==ord('M') else (1 if b==ord('!') else 0)
        elif st==2: nm=b; st=3
        else:
            lm=b; st=0
            if local is None or lm==local: return nm,lm
    raise AssertionError('mask timeout')
def event(s,e,n):
    while True:
        b=s.recv(1)[0]
        if b==e: return exact(s,n)
        if b==ord('!') and s.recv(1)[0]==ord('M'): exact(s,2)
def main():
  with tempfile.TemporaryDirectory(prefix='uz-solo-') as td:
    td=Path(td); sc,sk=cert_pair(td,'server'); ca,ka=cert_pair(td,'A')
    p=shared_port(); sp=port(); exe=td/'room'
    subprocess.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pthread',f'-DPORT={p}',f'-DUDP_PORT={p}',f'-DROOM_SVC_TCP_PORT={sp}','-DUZENET_TEST_IDENTITY_UID=77','-DUZENET_TEST_IDENTITY_PERMISSIONS=0xffffffffu',f'-DCERT_FILE="{sc}"',f'-DKEY_FILE="{sk}"','-o',str(exe),str(ROOT/'uzenet-room-server.c'),'-lssl','-lcrypto'],check=True)
    proc=subprocess.Popen([str(exe)],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    try:
      time.sleep(.2); A=connect(p,ca,ka); assert mask(A)==(0,0); A.sendall(PROBE); assert mask(A,1)==(1,1)
      A.sendall(bytes((0x29,1,4,0)))
      desc=bytes((0,0x55,0,5,0)); A.sendall(bytes((0x28,))+desc)
      st=event(A,0x43,10); assert st[1]==1 and st[5:]==desc
      ep=st[0]; A.sendall(bytes((0x2b,ep,0x3f,ep)))
      A.sendall(bytes((0x3e,0x31,0,0,0)))
      assert event(A,0x45,4)==bytes((0x31,0,0,0))
      A.close()
    finally:
      proc.terminate(); proc.wait(timeout=3)
  print('PASS: one random MegaBomber human starts immediately with three deterministic bot slots')
if __name__=='__main__': main()
