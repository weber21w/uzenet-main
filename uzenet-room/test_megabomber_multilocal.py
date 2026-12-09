#!/usr/bin/env python3
"""End-to-end Pair8 multi-local seats keyed by certificate/device."""
from pathlib import Path
import socket, ssl, subprocess, tempfile, time

ROOT=Path(__file__).resolve().parent
ROM=b"MEGABMBR"
SET_LOCAL=0x2c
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
    ctx.minimum_version=ctx.maximum_version=ssl.TLSVersion.TLSv1_2
    ctx.load_cert_chain(str(c),str(k)); raw=socket.create_connection(("127.0.0.1",p),timeout=3)
    s=ctx.wrap_socket(raw,server_hostname="localhost"); s.settimeout(3); return s

def recv_exact(s,n):
    b=b""
    while len(b)<n:
        x=s.recv(n-len(b)); assert x; b+=x
    return b

def wait_mask(s,want_local=None,deadline=3.0):
    end=time.monotonic()+deadline; state=0; nm=lm=0
    while time.monotonic()<end:
        b=s.recv(1)[0]
        if state==0: state=1 if b==ord('!') else 0
        elif state==1: state=2 if b==ord('M') else (1 if b==ord('!') else 0)
        elif state==2: nm=b; state=3
        else:
            lm=b; state=0
            if want_local is None or lm==want_local: return nm,lm
    raise AssertionError("mask timeout")

def wait_state(s):
    while True:
        b=s.recv(1)[0]
        if b==0x43: return recv_exact(s,10)

def wait_frame(s):
    while True:
        b=s.recv(1)[0]
        if b==0x45: return recv_exact(s,4)


def wait_name(s):
    while True:
        if recv_exact(s,1) != b'!': continue
        tag=recv_exact(s,1)
        if tag==b'M': recv_exact(s,2); continue
        if tag!=b'P': continue
        slot,width=recv_exact(s,2)
        return slot,width,recv_exact(s,width)

def main():
    with tempfile.TemporaryDirectory(prefix="uz-multi-") as td:
        td=Path(td); sc,sk=cert_pair(td,"server"); a,ak=cert_pair(td,"A"); b,bk=cert_pair(td,"B")
        p=shared_port(); sp=port()
        exe=td/"room"
        subprocess.run(["gcc","-std=c11","-O2","-Wall","-Wextra","-Werror","-pthread",
                        f"-DPORT={p}",f"-DUDP_PORT={p}",f"-DROOM_SVC_TCP_PORT={sp}",
                        "-DUZENET_TEST_IDENTITY_UID=77","-DUZENET_TEST_IDENTITY_PERMISSIONS=0xffffffffu",
                        f'-DCERT_FILE="{sc}"',f'-DKEY_FILE="{sk}"',"-o",str(exe),str(ROOT/"uzenet-room-server.c"), str(ROOT.parent / "uzenet-audit/native.c"),"-lssl","-lcrypto"],check=True)
        proc=subprocess.Popen([str(exe)],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        try:
            time.sleep(.2)
            A=connect(p,a,ak); assert wait_mask(A)==(0,0)
            A.sendall(bytes((SET_LOCAL,2))+PROBE)
            nm,lm=wait_mask(A,3); assert lm==0x03 and (nm&lm)==lm

            B=connect(p,b,bk); assert wait_mask(B)==(0,0)
            B.sendall(bytes((SET_LOCAL,1))+PROBE)
            nm2,lm2=wait_mask(B,4); assert lm2==0x04 and nm2==0x07
            # A learns the expanded network mask from its repeated beacon.
            end=time.monotonic()+2
            while time.monotonic()<end:
                n,l=wait_mask(A,3,deadline=2)
                if n==0x07: break
            assert n==0x07 and l==0x03

            # Guest seats inherit account authority but remain explicit guest
            # identities for display.  Same-account certificate B has its own
            # primary seat rather than becoming A's GUEST2.
            A.sendall(bytes((0x22,0,13))); assert wait_name(A)==(0,13,b'USER77       ')
            A.sendall(bytes((0x22,1,13))); assert wait_name(A)==(1,13,b'USER77-G1    ')
            A.sendall(bytes((0x22,2,6))); assert wait_name(A)==(2,6,b'USER77')

            # Both clients declare Pair8 format and ready. A owns P1/P2 so its
            # descriptor is authoritative; B owns P3.
            for s in (A,B): s.sendall(bytes((0x29,1,4,0)))
            desc=bytes((0,0x55,0,5,0))
            A.sendall(bytes((0x28,))+desc); B.sendall(bytes((0x28,))+desc)
            sa=wait_state(A); sb=wait_state(B); assert sa==sb
            epoch=sa[0]; assert sa[1]==0x07 and sa[2]==1 and sa[3]==4
            A.sendall(bytes((0x2b,epoch,0x3f,epoch)))
            B.sendall(bytes((0x2b,epoch,0x3f,epoch)))
            A.sendall(bytes((0x3e,0x11,0x22,0,0)))
            B.sendall(bytes((0x3e,0,0,0x33,0)))
            assert wait_frame(A)==bytes((0x11,0x22,0x33,0))
            assert wait_frame(B)==bytes((0x11,0x22,0x33,0))
            A.close(); B.close()

            # Same account UID but certificate B cannot steal A's bound P1/P2;
            # reconnecting certificate A gets its exact two-seat mask back.
            A2=connect(p,a,ak); assert wait_mask(A2)==(0,0)
            A2.sendall(bytes((SET_LOCAL,2))+PROBE)
            _,lm=wait_mask(A2,3); assert lm==0x03
            A2.close()
        finally:
            proc.terminate(); proc.wait(timeout=3)
    print("PASS: !M masks, two-local certificate group, same-account second device, fixed four-pad Pair8 frame")
if __name__=='__main__': main()
