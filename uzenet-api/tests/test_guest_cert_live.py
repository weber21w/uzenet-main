#!/usr/bin/env python3
"""Live end-to-end smoke test for guest SSL certificate enrollment and Room mTLS.

Run on the UzeNet host as a user that can read the CAs and clean up the test
row in accounts.db (e.g. `sudo -u uzenet python3 test_guest_cert_live.py`).
Creates one temporary guest account via `UZPAIR2 GUEST` -> `UZPAIR2 <token>`,
verifies the UZP2 client certificate/key pair authenticates to port 34567 and
answers `LINK_PING` (0x37) with `LINK_PONG` (0x38), then deletes all created
rows, bundle files, and probe rate-limit entries in `finally:`.
"""
from __future__ import annotations

import argparse
import hashlib
from pathlib import Path
import socket
import sqlite3
import ssl
import struct
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from enroll_protocol import unpack_response  # noqa: E402
from esp_at_pki import parse_items  # noqa: E402
import signup_terms  # noqa: E402


def tls_line(host: str, port: int, cafile: str, line: str) -> bytes:
    ctx = ssl.create_default_context(cafile=cafile)
    with socket.create_connection((host, port), timeout=10) as raw:
        with ctx.wrap_socket(raw, server_hostname=host) as sock:
            sock.sendall((line + "\n").encode("ascii"))
            out = bytearray()
            while len(out) < 5000:
                chunk = sock.recv(4096)
                if not chunk:
                    break
                out.extend(chunk)
            return bytes(out)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--host", default="uzenet.us")
    ap.add_argument("--enroll-port", type=int, default=34568)
    ap.add_argument("--room-port", type=int, default=34567)
    ap.add_argument("--enroll-ca", default="/etc/uzenet/enrollment/enroll-ca.crt")
    ap.add_argument("--runtime-ca", default="/etc/uzenet/runtime/runtime-ca.crt")
    ap.add_argument("--db", default="/var/lib/uzenet/accounts.db")
    ap.add_argument("--bundles", default="/var/lib/uzenet/enrollments")
    args = ap.parse_args()

    bundles = Path(args.bundles)
    con = sqlite3.connect(args.db)
    before_max_uid = con.execute("SELECT COALESCE(MAX(id),0) FROM users").fetchone()[0]
    before_users = con.execute("SELECT COUNT(*) FROM users").fetchone()[0]
    before_bundles = set(p.name for p in bundles.iterdir()) if bundles.exists() else set()
    created_uid: int | None = None
    token: str | None = None

    try:
        start = tls_line(args.host, args.enroll_port, args.enroll_ca, "UZPAIR2 GUEST")
        if start[:8] != b"UZE2\x02\x06\x08\x00" or len(start) != 61:
            raise AssertionError(f"unexpected UZPAIR2 GUEST reply: {start[:16]!r} (len={len(start)})")
        token = start[18:].decode("ascii")
        thash = hashlib.sha256(token.encode("ascii")).hexdigest()
        con.execute("UPDATE device_pairing SET next_poll=0 WHERE token_hash=?", (thash,))
        con.commit()

        payload = tls_line(
            args.host, args.enroll_port, args.enroll_ca,
            f"UZPAIR2 {token} AGREE:{signup_terms.VERSION}",
        )
        res = unpack_response(payload)
        if res["status"] != 0 or not res["display_name"].startswith("Guest"):
            raise AssertionError(f"unexpected enrollment result: {res}")
        name = res["display_name"]
        cert_blob = res["certificate"]

        row = con.execute(
            "SELECT id FROM users WHERE display_name=? AND id>?", (name, before_max_uid)
        ).fetchone()
        if not row:
            raise AssertionError(f"created guest user {name!r} not found in DB")
        created_uid = int(row[0])

        magic, clen, klen = struct.unpack_from("<4sHH", cert_blob, 0)
        if magic != b"UZP2" or 8 + clen + klen != len(cert_blob):
            raise AssertionError(f"invalid UZP2 bundle header: {(magic, clen, klen, len(cert_blob))}")
        cert_pem = parse_items(cert_blob[8:8 + clen])[0][2]
        key_pem = parse_items(cert_blob[8 + clen:])[0][2]

        with tempfile.TemporaryDirectory() as td:
            cf = Path(td) / "client.pem"
            kf = Path(td) / "client.key"
            cf.write_bytes(cert_pem)
            kf.write_bytes(key_pem)
            ctx = ssl.create_default_context(cafile=args.runtime_ca)
            ctx.load_cert_chain(certfile=str(cf), keyfile=str(kf))
            with socket.create_connection((args.host, args.room_port), timeout=10) as raw:
                with ctx.wrap_socket(raw, server_hostname=args.host) as sock:
                    sock.settimeout(5)
                    sock.sendall(b"\x37")
                    pong = sock.recv(1)
                    if pong != b"\x38":
                        raise AssertionError(f"expected LINK_PONG (0x38), got {pong!r}")
        print(f"PASS: guest cert enrolled ({name}, {len(cert_blob)} B UZP2) and Room mTLS LINK_PING/PONG succeeded")
        return 0
    finally:
        if created_uid is not None:
            dids = [r[0] for r in con.execute("SELECT id FROM device_codes WHERE user_id=?", (created_uid,))]
            for did in dids:
                con.execute("DELETE FROM device_certificates WHERE device_code_id=?", (did,))
            for table in ("account_invites", "account_agreements", "device_codes", "browser_guests"):
                con.execute(f"DELETE FROM {table} WHERE user_id=?", (created_uid,))
            con.execute("DELETE FROM users WHERE id=?", (created_uid,))
        if token is not None:
            thash = hashlib.sha256(token.encode("ascii")).hexdigest()
            con.execute("DELETE FROM device_pairing WHERE token_hash=?", (thash,))
        con.commit()
        after_users = con.execute("SELECT COUNT(*) FROM users").fetchone()[0]
        con.close()
        if bundles.exists():
            for p in list(bundles.iterdir()):
                if p.name not in before_bundles:
                    p.unlink(missing_ok=True)
        if after_users != before_users:
            raise AssertionError(f"cleanup mismatch: users {before_users} -> {after_users}")
        print(f"CLEANUP OK: users={after_users} (removed uid={created_uid})")


if __name__ == "__main__":
    raise SystemExit(main())
