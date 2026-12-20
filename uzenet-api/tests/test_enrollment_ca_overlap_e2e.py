#!/usr/bin/env python3
from __future__ import annotations

import os
from pathlib import Path
import socket
import ssl
import subprocess
import sys
import tempfile
import time

HERE=Path(__file__).resolve().parent
API=HERE.parent
sys.path.insert(0,str(API))

from account_store import AccountStore
import signup_terms
from enrollment_ca import create
from runtime_ca import create as create_runtime
from enroll_protocol import unpack_response

PEPPER="ca-overlap-e2e-pepper-with-at-least-32-characters"


def reserve_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1",0)); return s.getsockname()[1]


def wait_port(port, proc):
    end=time.monotonic()+8
    while time.monotonic()<end:
        if proc.poll() is not None:
            raise AssertionError(proc.stdout.read() if proc.stdout else "server exited")
        try:
            with socket.create_connection(("127.0.0.1",port),timeout=.1): return
        except OSError: time.sleep(.03)
    raise AssertionError("enrollment endpoint did not start")


def request(port, ca, code):
    ctx=ssl.create_default_context(cafile=str(ca)); ctx.check_hostname=True
    with socket.create_connection(("127.0.0.1",port),timeout=3) as raw:
        with ctx.wrap_socket(raw,server_hostname="localhost") as tls:
            tls.sendall(f"UZENROLL2 {code} AGREE:{signup_terms.VERSION}\n".encode("ascii"))
            out=bytearray()
            while True:
                chunk=tls.recv(8192)
                if not chunk: break
                out.extend(chunk)
            return bytes(out)


def start(port, tls, db, bundles):
    env=os.environ.copy(); env.update({
        "UZENET_DB_PATH":str(db),"UZENET_DEVICE_PEPPER":PEPPER,"UZENET_SCRYPT_N":"1024",
        "UZENET_ENROLL_HOST":"127.0.0.1","UZENET_ENROLL_PORT":str(port),
        "UZENET_ENROLL_BUNDLE_DIR":str(bundles),
        "UZENET_ENROLL_TLS_CERT":str(tls/"enroll-server.crt"),
        "UZENET_ENROLL_TLS_KEY":str(tls/"enroll-server.key"),
    })
    return subprocess.Popen([sys.executable,str(API/"uzenet-enroll-server.py")],env=env,
                            stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)


def main():
    with tempfile.TemporaryDirectory(prefix="uzenet-ca-overlap-") as temp:
        root=Path(temp); current=root/"current"; nxt=root/"next"; db=root/"accounts.db"; bundles=root/"bundles"
        runtime=root/"runtime"; create_runtime(runtime,"localhost",ca_days=30,server_days=30)
        create(current,"localhost",days=30,runtime_ca=runtime/"runtime-ca.crt"); create(nxt,"localhost",days=30,runtime_ca=runtime/"runtime-ca.crt")
        store=AccountStore(str(db),PEPPER,scrypt_n=1024); store.initialize()
        _,code=store.create_invite("OVERLAP",expires_seconds=3600)
        p1,p2=reserve_port(),reserve_port(); s1=start(p1,current,db,bundles); s2=start(p2,nxt,db,bundles)
        try:
            wait_port(p1,s1); wait_port(p2,s2)
            old=request(p1,current/"enroll-ca.crt",code)
            assert unpack_response(old)["status"]==0
            new=request(p2,nxt/"enroll-ca.crt",code)
            assert new==old, "both CA-overlap listeners must resume the exact same staged bundle"
            try:
                request(p2,current/"enroll-ca.crt",code)
            except ssl.SSLCertVerificationError:
                pass
            else:
                raise AssertionError("old enrollment root unexpectedly trusted the new bridge leaf")
        finally:
            for proc in (s1,s2):
                proc.terminate()
            for proc in (s1,s2):
                try: proc.wait(timeout=3)
                except subprocess.TimeoutExpired: proc.kill(); proc.wait()
    print("PASS: old/new enrollment CAs coexist on independent TLS endpoints with one resumable invite state")

if __name__=="__main__": main()
