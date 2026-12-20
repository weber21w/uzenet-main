#!/usr/bin/env python3
"""Pairing authorization, expiry, CSRF and real TLS credential delivery."""
import json
import os
from pathlib import Path
import socket
import ssl
import sys
import tempfile
import threading
import time
sys.path[:0] = [str(Path(__file__).resolve().parents[1]), str(Path(__file__).resolve().parent)]
from test_enrollment_ca_overlap_e2e import create, create_runtime, start, wait_port, reserve_port, PEPPER
from test_registration import json_request
from app import UzeNetApplication
from device_pairing import PairingStore
from account_store import ValidationError, AuthenticationError, ConflictError
import signup_terms
from enroll_protocol import unpack_response


def tls_request(port, ca, line):
    ctx=ssl.create_default_context(cafile=str(ca))
    with socket.create_connection(("127.0.0.1",port),timeout=5) as raw:
        with ctx.wrap_socket(raw,server_hostname="localhost") as sock:
            sock.sendall(line.encode()+b"\n"); data=bytearray()
            while True:
                chunk=sock.recv(8192)
                if not chunk: return bytes(data)
                data.extend(chunk)


def run(out):
    try: import qrcode  # noqa: F401  (the enroll server builds the pairing QR with it)
    except ImportError: raise SystemExit("FAIL: qrcode is missing; install uzenet-api/requirements.txt")
    out.mkdir(parents=True,exist_ok=False)
    app=UzeNetApplication({"UZENET_EMAIL_VERIFICATION_REQUIRED": "0", "UZENET_DB_PATH":str(out/"accounts.db"),"UZENET_DEVICE_PEPPER":PEPPER,
        "UZENET_SESSION_SECRET":"pairing-test-session-secret-at-least-32-characters","UZENET_SCRYPT_N":"1024",
        "UZENET_CERT_DOWNLOAD_DIR":str(out/"downloads"),"UZENET_ROM_DIR":str(out/"roms"),"UZENET_COOKIE_SECURE":"0","UZENET_TURNSTILE_SITEKEY":"test","TURNSTILE_VERIFIER":lambda *_:True})
    status,headers,_=json_request(app,"POST","/api/register",{"display_name":"PAIRTEST","password":"Strong-test-password-492!","turnstile_token":"human","terms_accepted":True,"terms_version":signup_terms.VERSION})
    assert status==201, status
    cookie=headers["set-cookie"].split(";",1)[0]
    status,_,me=json_request(app,"GET","/api/me",cookie=cookie); assert status==200
    pairs=PairingStore(app.store)
    runtime=out/"runtime"; enroll=out/"enrollment"
    create_runtime(runtime,"localhost",ca_days=30,server_days=30)
    create(enroll,"localhost",days=30,runtime_ca=runtime/"runtime-ca.crt")
    previous=os.environ.get("UZENET_PAIR_URL"); os.environ["UZENET_PAIR_URL"]="https://localhost/pair.html"
    previous_hold=os.environ.get("UZENET_PAIR_HOLD_SECONDS"); os.environ["UZENET_PAIR_HOLD_SECONDS"]="3"
    port=reserve_port(); proc=start(port,enroll,out/"accounts.db",out/"bundles")
    try:
        wait_port(port,proc)
        response=tls_request(port,enroll/"enroll-ca.crt","UZPAIR2 START")
        assert response[:6]==b"UZE2\x02\x06" and len(response)==298
        code=response[10:18].decode(); token=response[18:61].decode()
        from device_pairing import PAIR_ALPHABET
        assert all(c in PAIR_ALPHABET for c in code) and not set("0O1IFQ")&set(PAIR_ALPHABET) and len(PAIR_ALPHABET)==30
        assert token.encode() not in response[61:]
        (out/"pair-start.bin").write_bytes(response)
        held=time.monotonic()
        pending=tls_request(port,enroll/"enroll-ca.crt","UZPAIR2 "+token); assert pending[5]==7
        assert 2.5<=time.monotonic()-held<6, "pending poll was not held open"
        try: pairs.poll(token); raise AssertionError("fast poll accepted")
        except ValidationError: pass
        body={"code":code,"confirm":True}
        assert json_request(app,"POST","/api/device-pairing/approve",body)[0]==401
        assert json_request(app,"POST","/api/device-pairing/approve",body,cookie=cookie)[0] in (401,403)
        assert json_request(app,"POST","/api/device-pairing/approve",{"code":code},cookie=cookie,csrf=me["csrf_token"])[0]==400
        assert json_request(app,"POST","/api/device-pairing/approve",body,cookie=cookie,csrf=me["csrf_token"])[0]==200
        assert json_request(app,"POST","/api/device-pairing/approve",body,cookie=cookie,csrf=me["csrf_token"])[0]==400
        with app.store.connect() as db:
            db.execute("UPDATE device_pairing SET next_poll=0")
            row=db.execute("SELECT * FROM device_pairing WHERE user_code=?",(code,)).fetchone()
            assert token not in str(tuple(row))
        credential=tls_request(port,enroll/"enroll-ca.crt","UZPAIR2 "+token)
        assert unpack_response(credential)["status"]==0
        (out/"response.bin").write_bytes(credential)
        with app.store.connect() as db: db.execute("UPDATE device_pairing SET next_poll=0")
        assert tls_request(port,enroll/"enroll-ca.crt","UZPAIR2 "+token)==credential
        bad=tls_request(port,enroll/"enroll-ca.crt","UZPAIR2 "+"x"*43); assert bad[5]!=0
        with app.store.connect() as db: db.execute("UPDATE device_pairing SET expires_at=0")
        assert tls_request(port,enroll/"enroll-ca.crt","UZPAIR2 "+token)[5]!=0
        # A held poll answers as soon as the browser approves, not at its end.
        status,headers2,_=json_request(app,"POST","/api/register",{"display_name":"PAIRHOLD","password":"Strong-test-password-493!","turnstile_token":"human","terms_accepted":True,"terms_version":signup_terms.VERSION})
        assert status==201, status
        cookie2=headers2["set-cookie"].split(";",1)[0]; me2=json_request(app,"GET","/api/me",cookie=cookie2)[2]
        started=tls_request(port,enroll/"enroll-ca.crt","UZPAIR2 START")
        code3=started[10:18].decode(); token3=started[18:61].decode(); reply={}
        def held_poll():
            reply["data"]=tls_request(port,enroll/"enroll-ca.crt","UZPAIR2 "+token3); reply["at"]=time.monotonic()
        waiter=threading.Thread(target=held_poll); waiter.start(); time.sleep(1.0)
        approved=time.monotonic()
        assert json_request(app,"POST","/api/device-pairing/approve",{"code":code3,"confirm":True},cookie=cookie2,csrf=me2["csrf_token"])[0]==200
        waiter.join(10); assert not waiter.is_alive()
        assert unpack_response(reply["data"])["status"]==0, "held poll did not deliver the credential"
        assert reply["at"]-approved<1.0, "held poll answered %.2f s after approval" % (reply["at"]-approved)
        tok,code2=pairs.start("192.0.2.9"); pairs.approve(code2,me["id"],"192.0.2.9",deny=True)
        try: pairs.poll(tok); raise AssertionError("denied pairing accepted")
        except ConflictError: pass
        for _ in range(12): pairs.start("192.0.2.10")
        try: pairs.start("192.0.2.10"); raise AssertionError("start limit missing")
        except ValidationError: pass
    finally:
        proc.terminate(); proc.wait(timeout=10)
        if previous is None: os.environ.pop("UZENET_PAIR_URL",None)
        else: os.environ["UZENET_PAIR_URL"]=previous
        if previous_hold is None: os.environ.pop("UZENET_PAIR_HOLD_SECONDS",None)
        else: os.environ["UZENET_PAIR_HOLD_SECONDS"]=previous_hold
    print("PASS: TLS pairing, held polls answer on approval, browser authentication/CSRF/confirmation, expiry, retry, denial and rate limits")

if __name__=="__main__":
    if len(sys.argv)>1: run(Path(sys.argv[1]))
    else:
        with tempfile.TemporaryDirectory() as tmp: run(Path(tmp)/"test")
