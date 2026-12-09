#!/usr/bin/env python3
"""Running public MegaBomber RSVP: reserve a pending seat, admit only at SYNC."""
from pathlib import Path
import socket, ssl, subprocess, tempfile, time

ROOT=Path(__file__).resolve().parent
ROM=b"MEGABMBR"
PROBE=bytes((0x20,))+ROM+bytes((0x26,0,0,0x35,0xbb))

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

def mask(s,local=None,deadline=3):
    end=time.monotonic()+deadline; st=0; nm=lm=0
    while time.monotonic()<end:
        b=s.recv(1)[0]
        if st==0: st=1 if b==33 else 0
        elif st==1: st=2 if b==77 else (1 if b==33 else 0)
        elif st==2: nm=b; st=3
        else:
            lm=b; st=0
            if local is None or lm==local: return nm,lm
    raise AssertionError("mask timeout")

def event(s,e,n):
    while True:
        b=s.recv(1)[0]
        if b==e: return exact(s,n)
        if b==33:
            tag=s.recv(1)[0]
            if tag==77: exact(s,2)

def main():
  with tempfile.TemporaryDirectory(prefix="uz-late-") as td:
    td=Path(td); sc,sk=cert_pair(td,"server"); ca,ka=cert_pair(td,"A"); cb,kb=cert_pair(td,"B"); cc,kc=cert_pair(td,"C")
    p=shared_port(); sp=port(); exe=td/"room"
    subprocess.run(["gcc","-std=c11","-O2","-Wall","-Wextra","-Werror","-pthread",
                    f"-DPORT={p}",f"-DUDP_PORT={p}",f"-DROOM_SVC_TCP_PORT={sp}",
                    "-DUZENET_TEST_IDENTITY_UID=77","-DUZENET_TEST_IDENTITY_PERMISSIONS=0xffffffffu",
                    f'-DCERT_FILE="{sc}"',f'-DKEY_FILE="{sk}"',"-o",str(exe),str(ROOT/"uzenet-room-server.c"), str(ROOT.parent / "uzenet-audit/native.c"),"-lssl","-lcrypto"],check=True)
    proc=subprocess.Popen([str(exe)],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    try:
      time.sleep(.2)
      A=connect(p,ca,ka); assert mask(A)==(0,0); A.sendall(PROBE); assert mask(A,1)[1]==1
      B=connect(p,cb,kb); assert mask(B)==(0,0); B.sendall(PROBE); assert mask(B,2)[1]==2
      for s in (A,B): s.sendall(bytes((0x29,1,4,0)))
      desc=bytes((0,0x55,0,5,0)); A.sendall(bytes((0x28,))+desc); B.sendall(bytes((0x28,))+desc)
      sa=event(A,0x43,10); sb=event(B,0x43,10); assert sa==sb and sa[1]==3
      ep=sa[0]; A.sendall(bytes((0x2b,ep,0x3f,ep))); B.sendall(bytes((0x2b,ep,0x3f,ep)))
      A.sendall(bytes((0x3e,0x11,0,0,0))); B.sendall(bytes((0x3e,0,0x22,0,0)))
      assert event(A,0x45,4)==bytes((0x11,0x22,0,0)); assert event(B,0x45,4)==bytes((0x11,0x22,0,0))

      # C arrives while the old run is active. It owns P3, but P3 is not yet
      # in network_mask and must not receive the old STATE/frame stream.
      C=connect(p,cc,kc); assert mask(C)==(0,0); C.sendall(PROBE)
      nm,lm=mask(C,4); assert nm==0x03 and lm==0x04
      C.settimeout(.35)
      try:
          x=C.recv(64)
          # periodic !M is fine; a pre-barrier STATE is not.
          assert bytes((0x43,)) not in x
      except socket.timeout:
          pass
      C.settimeout(3)

      # Old participants hit the legal membership barrier. C contributes no
      # SYNC for the round it never joined; all three receive the new STATE.
      A.sendall(bytes((0x46,1,0,0))); B.sendall(bytes((0x46,1,0,0)))
      na=event(A,0x43,10); nb=event(B,0x43,10); nc=event(C,0x43,10)
      assert na==nb==nc and na[1]==0x07 and na[0]!=ep
      A.close(); B.close(); C.close()
    finally:
      proc.terminate(); proc.wait(timeout=3)
  print("PASS: running public RSVP reserves P3 pending, old fixed stream unchanged, SYNC admits P3")

if __name__=='__main__': main()
