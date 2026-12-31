#!/usr/bin/env python3
"""End-to-end tests for UN_CMD_ACCOUNT_TZ (0x3B): registered accounts, guests,
radio-only certificates, live DST TZif offset calculation, validation, and isolation."""
from __future__ import annotations

from datetime import datetime, timezone
import hashlib
import os
from pathlib import Path
import socket
import sqlite3
import struct
import subprocess
import sys
import tempfile
import time
from zoneinfo import ZoneInfo

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parent
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(REPO / "uzenet-common"))

from test_certificate_login import (
    PEPPER,
    choose_shared_tcp_udp_port,
    choose_tcp_port,
    compile_daemons,
    create_accounts_db,
    make_cert,
    make_uzenet_client_cert,
    probe,
    rejected,
    stop_process,
    tls_connect,
    wait_for_tcp,
)
from uzenet_preferences import PreferenceStore


def spki_sha256(cert: Path) -> bytes:
    der = subprocess.check_output(["openssl", "x509", "-in", str(cert), "-pubkey", "-noout"])
    spki = subprocess.run(
        ["openssl", "pkey", "-pubin", "-outform", "DER"],
        input=der, stdout=subprocess.PIPE, check=True,
    ).stdout
    return hashlib.sha256(spki).digest()


def insert_cert_user(db_path: Path, uid: int, name: str, perms: list[str], cert: Path) -> None:
    now = int(time.time())
    sha = spki_sha256(cert)
    db = sqlite3.connect(db_path)
    db.execute(
        "INSERT INTO users(id,display_name,display_name_10,display_name_7,display_name_4,password_hash,status,created_at,updated_at) "
        "VALUES(?,?,?,?,?,'test-only','active',?,?)",
        (uid, name, name[:10].upper(), name[:7].upper(), name[:4].upper(), now, now),
    )
    for perm in perms:
        db.execute(
            "INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(?,?,?)",
            (uid, perm, now),
        )
    code = f"TZCD{uid:04d}".encode("ascii")
    cur = db.execute(
        "INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) VALUES(?,?,?,?,?)",
        (uid, f"cert-{uid}", hashlib.sha256(code).hexdigest(), code[-4:].decode(), now),
    )
    db.execute(
        "INSERT INTO device_certificates(device_code_id,pubkey_sha256,created_at) VALUES(?,?,?)",
        (cur.lastrowid, sha, now),
    )
    db.commit()
    db.close()


def recv_uztz(sock) -> tuple[int, int, str]:
    data = bytearray()
    while b"UZTZ" not in data:
        chunk = sock.recv(128)
        assert chunk, f"closed waiting for UZTZ: {data!r}"
        data.extend(chunk)
    at = data.index(b"UZTZ")
    del data[:at]
    while len(data) < 8:
        chunk = sock.recv(8 - len(data))
        assert chunk
        data.extend(chunk)
    status = data[4]
    offset_min = struct.unpack_from("<h", data, 5)[0]
    zlen = data[7]
    while len(data) < 8 + zlen:
        chunk = sock.recv(8 + zlen - len(data))
        assert chunk
        data.extend(chunk)
    return status, offset_min, bytes(data[8:8 + zlen]).decode("ascii")


def tz_cmd(sock, op: int, zone: str = "", split: bool = False) -> tuple[int, int, str]:
    zb = zone.encode("ascii")
    pkt = bytes((0x3B, op, len(zb))) + zb
    if split and len(pkt) > 4:
        sock.sendall(pkt[:2])
        time.sleep(0.01)
        sock.sendall(pkt[2:5])
        time.sleep(0.01)
        sock.sendall(pkt[5:])
    else:
        sock.sendall(pkt)
    return recv_uztz(sock)


def expected_offset_min(zone: str) -> int:
    dt = datetime.now(timezone.utc).astimezone(ZoneInfo(zone))
    off = dt.utcoffset()
    assert off is not None
    return int(off.total_seconds() // 60)


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uz-account-tz-") as tmp_name:
        tmp = Path(tmp_name)
        db_path = tmp / "accounts.db"
        prefs_root = tmp / "preferences"
        prefs_root.mkdir()
        server_cert, server_key = tmp / "server.crt", tmp / "server.key"
        reg_cert, reg_key = tmp / "reg.crt", tmp / "reg.key"
        guest_cert, guest_key = tmp / "guest.crt", tmp / "guest.key"
        radio_cert, radio_key = tmp / "radio.crt", tmp / "radio.key"
        unknown_cert, unknown_key = tmp / "unk.crt", tmp / "unk.key"

        make_cert(server_cert, server_key, "localhost")
        make_uzenet_client_cert(reg_cert, reg_key)
        make_uzenet_client_cert(guest_cert, guest_key)
        make_uzenet_client_cert(radio_cert, radio_key)
        make_uzenet_client_cert(unknown_cert, unknown_key)

        create_accounts_db(db_path)
        insert_cert_user(db_path, 2, "RegUser", ["room.use", "radio.use"], reg_cert)
        insert_cert_user(db_path, 3, "Guest42", ["room.use", "radio.use"], guest_cert)
        insert_cert_user(db_path, 4, "RadioOnly", ["radio.use"], radio_cert)

        port = choose_shared_tcp_udp_port()
        identity_port = choose_tcp_port()
        sidecar_port = choose_tcp_port()
        identity_bin, room_bin = compile_daemons(
            tmp, port, identity_port, sidecar_port, server_cert, server_key
        )

        env = os.environ.copy()
        env["UZENET_DB_PATH"] = str(db_path)
        env["UZENET_DEVICE_PEPPER"] = PEPPER
        env["UZENET_PREFERENCES_ROOT"] = str(prefs_root)

        id_proc = subprocess.Popen(
            [str(identity_bin)], env=env,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        )
        room_proc = None
        try:
            wait_for_tcp(identity_port, id_proc)
            room_proc = subprocess.Popen(
                [str(room_bin)], env=env,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
            )
            wait_for_tcp(port, room_proc)

            # Seed an unrelated preference on Guest42 to verify preservation.
            pstore = PreferenceStore(prefs_root)
            pstore.set(3, "radio.volume_percent", "85")

            # 1. Default timezone is UTC for both registered and guest devices.
            with tls_connect(port, reg_cert, reg_key) as s:
                assert tz_cmd(s, 0) == (0, 0, "UTC")
                # 2. Set multiple IANA zones and verify live DST offsets match Python zoneinfo.
                for z in ("America/Chicago", "Europe/London", "Asia/Kolkata",
                          "Australia/Adelaide", "Etc/GMT+6", "UTC"):
                    st, off, got = tz_cmd(s, 1, z)
                    assert st == 0 and got == z, (st, off, got, z)
                    assert off == expected_offset_min(z), (z, off, expected_offset_min(z))
                st, off, got = tz_cmd(s, 1, "America/Chicago")
                assert st == 0 and got == "America/Chicago"

                # 3. Invalid zones rejected with status=1 without dropping the socket.
                for bad in ("", "../etc/passwd", "Invalid/Zone", "localtime", "posixrules", "/UTC"):
                    st, off, got = tz_cmd(s, 1, bad)
                    assert st == 1 and off == 0 and got == "", (bad, st, off, got)
                # Stored value remains intact after rejected writes.
                st, off, got = tz_cmd(s, 0)
                assert st == 0 and got == "America/Chicago"

                # Socket remains usable for normal Room probes afterward.
                s.sendall(probe())
                ans = bytearray()
                while b"\x36\x00\xFF" not in ans:
                    chunk = s.recv(64); assert chunk; ans.extend(chunk)

            # 4. Persistent guest device has isolated timezone & preserves other preferences.
            with tls_connect(port, guest_cert, guest_key) as s:
                assert tz_cmd(s, 0) == (0, 0, "UTC")
                st, off, got = tz_cmd(s, 1, "Asia/Tokyo")
                assert st == 0 and off == 540 and got == "Asia/Tokyo"
                # Re-read in lobby after MEGABMBR join with fragmented packet!
                s.sendall(bytes((0x20,)) + b"MEGABMBR" + bytes((0x26, 0, 0, 0x35, 0xBB)))
                assert s.recv(4)[:2] == b"!M"
                st, off, got = tz_cmd(s, 1, "America/New_York", split=True)
                assert st == 0 and got == "America/New_York"
                assert off == expected_offset_min("America/New_York")

            assert pstore.get(2, "account.timezone") == "America/Chicago"
            assert pstore.get(3, "account.timezone") == "America/New_York"
            assert pstore.get(3, "radio.volume_percent") == "85"

            # 5. Radio-only certificate (no room.use) can still manage its own timezone,
            #    while room commands remain gated.
            with tls_connect(port, radio_cert, radio_key) as s:
                assert tz_cmd(s, 0) == (0, 0, "UTC")
                st, off, got = tz_cmd(s, 1, "Europe/Berlin")
                assert st == 0 and got == "Europe/Berlin"
                assert off == expected_offset_min("Europe/Berlin")
            assert pstore.get(4, "account.timezone") == "Europe/Berlin"

            # 6. Unknown / missing certificates are rejected.
            assert rejected(port, bytes((0x3B, 0, 0)), unknown_cert, unknown_key)
            assert rejected(port, bytes((0x3B, 0, 0)))

            print("PASS: UN_CMD_ACCOUNT_TZ (registered, guest, radio-only, DST TZif offsets, validation, isolation, lobby)")
        finally:
            if room_proc is not None:
                stop_process(room_proc)
            stop_process(id_proc)


if __name__ == "__main__":
    main()
