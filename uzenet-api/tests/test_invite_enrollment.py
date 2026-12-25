#!/usr/bin/env python3
from __future__ import annotations

import os
from pathlib import Path
import socket
import sqlite3
import ssl
import subprocess
import sys
import tempfile
import time

HERE = Path(__file__).resolve().parent
API = HERE.parent
REPO = API.parent
sys.path.insert(0, str(API))

from account_store import AccountStore
import signup_terms
from enroll_protocol import STATUS_CONFLICT, STATUS_INVALID, unpack_response
from enrollment_ca import create as create_ca, validate_domain
from runtime_ca import create as create_runtime
from esp_cert import esp_certificate_public_key_sha256

PEPPER = "invite-test-pepper-with-at-least-32-characters"


def reserve_port() -> int:
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return int(s.getsockname()[1])


def wait_port(port: int, proc: subprocess.Popen) -> None:
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        if proc.poll() is not None:
            raise AssertionError(proc.stdout.read() if proc.stdout else "server exited")
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=.1):
                return
        except OSError:
            time.sleep(.03)
    raise AssertionError("enrollment server did not start")


def enroll(port: int, ca: Path, code: str, agree: str | None = None) -> bytes:
    context = ssl.create_default_context(cafile=str(ca))
    context.check_hostname = True
    with socket.create_connection(("127.0.0.1", port), timeout=3) as raw:
        with context.wrap_socket(raw, server_hostname="localhost") as tls:
            tls.sendall(f"UZENROLL2 {code}{' AGREE:'+agree if agree else ''}\n".encode("ascii"))
            data = bytearray()
            while True:
                chunk = tls.recv(8192)
                if not chunk:
                    break
                data.extend(chunk)
            return bytes(data)


def wait_identity(port: int, proc: subprocess.Popen) -> None:
    deadline=time.monotonic()+5
    while time.monotonic()<deadline:
        if proc.poll() is not None:
            raise AssertionError(proc.stdout.read() if proc.stdout else "identity exited")
        try:
            with socket.create_connection(("127.0.0.1",port),timeout=.1): return
        except OSError: time.sleep(.02)
    raise AssertionError("identity did not start")


def identity_cert(port: int, pubkey: bytes) -> bytes:
    with socket.create_connection(("127.0.0.1", port), timeout=2) as s:
        s.sendall(b"UZCERT01" + pubkey)
        data=bytearray()
        while len(data)<6:
            part=s.recv(6-len(data))
            if not part: break
            data.extend(part)
        return bytes(data)


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-invite-test-") as temp:
        root=Path(temp)
        dbpath=root/"accounts.db"
        bundle_dir=root/"bundles"
        tls_dir=root/"tls"
        runtime_dir=root/"runtime"
        store=AccountStore(str(dbpath), PEPPER, scrypt_n=1024)
        store.initialize()
        invite, code=store.create_invite("TESTUSER", expires_seconds=3600, note="forum PM")
        assert code.startswith("UZEN-") and len(code)==24
        assert store.list_invites()[0]["state"] == "new"

        create_runtime(runtime_dir, "localhost", ca_days=30, server_days=30)
        create_ca(tls_dir, "localhost", days=30, runtime_ca=runtime_dir/"runtime-ca.crt")
        ca_blob=(tls_dir/"UZCA.BIN").read_bytes()
        from esp_at_pki import TYPE_CA, require_image
        roots=require_image(ca_blob, TYPE_CA, count=2)
        assert roots[0] == (tls_dir/"enroll-ca.crt").read_bytes()
        assert roots[1] == (runtime_dir/"runtime-ca.crt").read_bytes()
        assert validate_domain("UzeNet.DDNS.Net") == "uzenet.ddns.net"
        try:
            validate_domain("bad\nhost")
        except ValueError:
            pass
        else:
            raise AssertionError("unsafe enrollment hostname accepted")
        port=reserve_port()
        env=os.environ.copy()
        env.update({
            "UZENET_DB_PATH":str(dbpath),
            "UZENET_DEVICE_PEPPER":PEPPER,
            "UZENET_SCRYPT_N":"1024",
            "UZENET_ENROLL_HOST":"127.0.0.1",
            "UZENET_ENROLL_PORT":str(port),
            "UZENET_ENROLL_BUNDLE_DIR":str(bundle_dir),
            "UZENET_ENROLL_TLS_CERT":str(tls_dir/"enroll-server.crt"),
            "UZENET_ENROLL_TLS_KEY":str(tls_dir/"enroll-server.key"),
        })
        server=subprocess.Popen(
            [sys.executable, str(API/"uzenet-enroll-server.py")], env=env,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        )
        try:
            wait_port(port, server)
            # Account invitations need the service agreement before redemption.
            refused=unpack_response(enroll(port, tls_dir/"enroll-ca.crt", code))
            assert refused["status"] != 0 and "agree" in refused.get("message", str(refused)).lower(), refused
            first=enroll(port, tls_dir/"enroll-ca.crt", code, signup_terms.VERSION)
            result=unpack_response(first)
            assert result["status"] == 0
            assert result["display_name"] == "TESTUSER"
            assert result["recovery_code"].count("-") == 5
            # ECDSA P-256 UZP2 client cert+key bundles are ~990-1012 bytes due to DER signature padding.
            assert 800 < len(result["certificate"]) <= 4096
            second=enroll(port, tls_dir/"enroll-ca.crt", code)
            assert second == first, "power-loss retry must return exact same credential bundle"
            bad=unpack_response(enroll(port, tls_dir/"enroll-ca.crt", "UZEN-AAAA-BBBB-CCCC-DDDD"))
            assert bad["status"] == STATUS_INVALID

            pubkey=esp_certificate_public_key_sha256(result["certificate"])
            with sqlite3.connect(dbpath) as db:
                db.row_factory=sqlite3.Row
                row=db.execute("SELECT * FROM account_invites WHERE id=?",(invite["id"],)).fetchone()
                assert row["state"] == "enrolling" and row["bundle_file_name"]
                bundle_name=row["bundle_file_name"]
                user=db.execute("SELECT status FROM users WHERE id=?",(row["user_id"],)).fetchone()
                assert user["status"] == "pending"

            id_port=reserve_port()
            binary=root/"identity"
            subprocess.run([
                "gcc","-std=c11","-O2","-Wall","-Wextra","-Werror","-pthread",
                f"-DIDENTITY_TCP_PORT={id_port}",str(REPO/"uzenet-identity"/"uzenet-identity-server.c"),
                "-lcrypto","-lsqlite3","-o",str(binary)
            ],check=True)
            id_env=os.environ.copy(); id_env.update({"UZENET_DB_PATH":str(dbpath),"UZENET_DEVICE_PEPPER":PEPPER})
            identity=subprocess.Popen([str(binary)],env=id_env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
            try:
                wait_identity(id_port,identity)
                reply=identity_cert(id_port,pubkey)
                assert len(reply)==6 and reply[:2] != b"\xff\xff"
                with sqlite3.connect(dbpath) as db:
                    state=db.execute("SELECT state FROM account_invites WHERE id=?",(invite["id"],)).fetchone()[0]
                    status=db.execute("SELECT status FROM users WHERE display_name='TESTUSER'").fetchone()[0]
                    assert state=="active" and status=="active"
                    cert_meta=db.execute(
                        "SELECT certificate_serial,not_before_at,not_after_at FROM device_certificates c "
                        "JOIN account_invites i ON i.device_code_id=c.device_code_id WHERE i.id=?",
                        (invite["id"],),
                    ).fetchone()
                    assert cert_meta[0] and int(cert_meta[2]) > int(cert_meta[1])
                done=unpack_response(enroll(port,tls_dir/"enroll-ca.crt",code))
                assert done["status"] == STATUS_CONFLICT
                assert not (bundle_dir/bundle_name).exists(), "activated private bundle must be deleted"

                # The same account can receive a second PM code for another ESP.
                # It must add a device without changing the account recovery code.
                with store.connect() as db:
                    user_id=int(db.execute("SELECT id FROM users WHERE display_name='TESTUSER'").fetchone()[0])
                    old_recovery=db.execute("SELECT code_hash FROM account_recovery_codes WHERE user_id=?",(user_id,)).fetchone()[0]
                device_invite,device_code=store.create_device_invite(user_id,expires_seconds=3600,note="second console")
                second_device=unpack_response(enroll(port,tls_dir/"enroll-ca.crt",device_code))
                assert second_device["status"]==0 and second_device["display_name"]=="TESTUSER"
                assert second_device["recovery_code"]==""
                second_pubkey=esp_certificate_public_key_sha256(second_device["certificate"])
                reply=identity_cert(id_port,second_pubkey); assert len(reply)==6 and reply[:2] != b"\xff\xff"
                with store.connect() as db:
                    assert db.execute("SELECT state FROM account_invites WHERE id=?",(device_invite["id"],)).fetchone()[0]=="active"
                    assert db.execute("SELECT status FROM users WHERE id=?",(user_id,)).fetchone()[0]=="active"
                    assert db.execute("SELECT code_hash FROM account_recovery_codes WHERE user_id=?",(user_id,)).fetchone()[0]==old_recovery
                    assert db.execute("SELECT COUNT(*) FROM device_codes WHERE user_id=? AND revoked_at IS NULL",(user_id,)).fetchone()[0]==2
                    second_device_id=int(db.execute("SELECT device_code_id FROM account_invites WHERE id=?",(device_invite["id"],)).fetchone()[0])
                    now=int(time.time())
                    db.execute(
                        "INSERT INTO device_certificate_downloads(device_code_id,token_hash,file_name,created_at,expires_at) VALUES(?,?,?,?,?)",
                        (second_device_id,b"T"*32,"legacy-pending.bin",now,now+3600),
                    )

                # Replacement/renewal is transactional: old certificate remains valid until
                # the new certificate proves possession, then the old device is revoked in
                # the same Identity transaction that activates the replacement invite.
                replace_invite,replace_code=store.create_replacement_invite(
                    user_id,second_device_id,expires_seconds=3600,note="renew second console")
                replacement=unpack_response(enroll(port,tls_dir/"enroll-ca.crt",replace_code))
                assert replacement["status"]==0 and replacement["recovery_code"]==""
                replacement_pubkey=esp_certificate_public_key_sha256(replacement["certificate"])
                assert identity_cert(id_port,second_pubkey), "old certificate stopped before replacement proof"
                assert identity_cert(id_port,replacement_pubkey), "replacement proof failed"
                assert identity_cert(id_port,second_pubkey)==b"", "old certificate survived replacement activation"
                assert identity_cert(id_port,replacement_pubkey), "replacement certificate did not remain active"
                with store.connect() as db:
                    rr=db.execute("SELECT state,device_code_id,replaces_device_code_id FROM account_invites WHERE id=?",(replace_invite["id"],)).fetchone()
                    assert rr[0]=="active" and int(rr[2])==second_device_id
                    assert db.execute("SELECT revoked_at FROM device_codes WHERE id=?",(second_device_id,)).fetchone()[0] is not None
                    dl=db.execute("SELECT token_hash,expires_at FROM device_certificate_downloads WHERE device_code_id=?",(second_device_id,)).fetchone()
                    assert dl[0] is None and int(dl[1]) < int(time.time())
                    assert db.execute("SELECT revoked_at FROM device_codes WHERE id=?",(int(rr[1]),)).fetchone()[0] is None
                    assert db.execute("SELECT COUNT(*) FROM device_codes WHERE user_id=? AND revoked_at IS NULL",(user_id,)).fetchone()[0]==2
                    assert db.execute("SELECT code_hash FROM account_recovery_codes WHERE user_id=?",(user_id,)).fetchone()[0]==old_recovery

                # A revoked in-progress additional-device invite must never authenticate just
                # because the owning account is already active.
                doomed_invite,doomed_code=store.create_device_invite(user_id,expires_seconds=3600)
                doomed=unpack_response(enroll(port,tls_dir/"enroll-ca.crt",doomed_code))
                doomed_pubkey=esp_certificate_public_key_sha256(doomed["certificate"])
                assert store.revoke_invite(doomed_invite["id"])
                assert identity_cert(id_port,doomed_pubkey)==b""
            finally:
                identity.terminate(); identity.wait(timeout=3)
        finally:
            server.terminate(); server.wait(timeout=3)

    print("PASS: forum invite -> resumable bundle -> certificate proof -> active account")

if __name__ == "__main__":
    main()
