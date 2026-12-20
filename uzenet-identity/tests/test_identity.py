#!/usr/bin/env python3
from __future__ import annotations

import hashlib
import hmac
import os
from pathlib import Path
import socket
import sqlite3
import subprocess
import tempfile
import time


HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent
REPO = PROJECT.parent
PEPPER = "identity-test-pepper-with-at-least-32-characters"


def reserve_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
        listener.bind(("127.0.0.1", 0))
        return int(listener.getsockname()[1])


def wait_for_tcp(port: int, process: subprocess.Popen[str]) -> None:
    deadline = time.monotonic() + 5.0
    while time.monotonic() < deadline:
        if process.poll() is not None:
            output = process.stdout.read() if process.stdout else ""
            raise AssertionError(f"identity daemon exited early:\n{output}")
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=0.1):
                return
        except OSError:
            pass
        time.sleep(0.02)
    raise AssertionError(f"identity test listener was not created: {port}")


def query(port: int, code: bytes) -> bytes:
    with socket.create_connection(("127.0.0.1", port), timeout=2.0) as client:
        client.sendall(code)
        chunks = bytearray()
        while len(chunks) < 6:
            data = client.recv(6 - len(chunks))
            if not data:
                break
            chunks.extend(data)
        return bytes(chunks)


def query_name(port: int, user_id: int, width: int) -> str:
    request = b"UZNAME02" + user_id.to_bytes(2, "big") + bytes((width,))
    with socket.create_connection(("127.0.0.1", port), timeout=2.0) as client:
        client.sendall(request)
        data = bytearray()
        while len(data) < 14:
            chunk = client.recv(14 - len(data))
            if not chunk:
                break
            data.extend(chunk)
    assert len(data) == 14
    return bytes(data[1:1 + data[0]]).decode("ascii")


def audit_room_login(port: int, succeeded: bool, user_id: int, remote_ip: str) -> None:
    encoded_ip = remote_ip.encode("ascii")
    request = (
        b"UZLOG001"
        + bytes((1 if succeeded else 0,))
        + user_id.to_bytes(2, "big")
        + bytes((len(encoded_ip),))
        + encoded_ip
    )
    with socket.create_connection(("127.0.0.1", port), timeout=2.0) as client:
        client.sendall(request)


def digest(code: str) -> str:
    return hmac.new(PEPPER.encode(), code.encode("ascii"), hashlib.sha256).hexdigest()


def add_user(db: sqlite3.Connection, user_id: int, code: str, active: bool) -> None:
    now = int(time.time())
    db.execute(
        "INSERT INTO users(id,email,display_name,password_hash,status,"
        "email_verified_at,created_at,updated_at) VALUES(?,?,?,?,?,?,?,?)",
        (
            user_id,
            f"user{user_id}@example.test",
            f"USER{user_id}",
            "unused",
            "active" if active else "pending",
            None,
            now,
            now,
        ),
    )
    db.execute(
        "INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at)"
        " VALUES(?,?,?,?,?)",
        (user_id, "test", digest(code), code[-4:], now),
    )
    db.execute(
        "INSERT INTO user_permissions(user_id,permission,granted_at)"
        " VALUES(?,?,?)",
        (user_id, "radio.use", now),
    )


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-identity-test-") as temp:
        root = Path(temp)
        database = root / "accounts.db"
        binary = root / "uzenet-identity-server"
        port = reserve_port()

        db = sqlite3.connect(database)
        db.executescript((REPO / "uzenet-api" / "schema.sql").read_text())
        add_user(db, 0x1234, "12345678", True)
        db.execute(
            "UPDATE users SET display_name='CUNNINGFELLOW',display_name_10='CUNNINGFEL',"
            "display_name_7='CUNNING',display_name_4='CNFW' WHERE id=?", (0x1234,)
        )
        add_user(db, 0x2222, "22223333", True)
        add_user(db, 0x4321, "87654321", False)
        db.execute(
            "INSERT INTO account_founders(user_id,granted_at) VALUES(?,?)",
            (0x2222, int(time.time())),
        )
        db.execute("DELETE FROM user_permissions WHERE user_id=?", (0x2222,))
        db.commit()
        db.close()

        subprocess.run(
            [
                "gcc",
                "-std=c11",
                "-O2",
                "-Wall",
                "-Wextra",
                "-Werror",
                "-pthread",
                f"-DIDENTITY_TCP_PORT={port}",
                f"-I{HERE / 'include'}",
                str(PROJECT / "uzenet-identity-server.c"),
                "-lcrypto",
                "-Wl,-l:libsqlite3.so.0",
                "-o",
                str(binary),
            ],
            check=True,
        )

        environment = os.environ.copy()
        environment["UZENET_DB_PATH"] = str(database)
        environment["UZENET_DEVICE_PEPPER"] = PEPPER
        process = subprocess.Popen(
            [str(binary)],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            env=environment,
        )
        try:
            wait_for_tcp(port, process)
            assert query(port, b"00000000") == b"\xff\xff\x00\x00\x00\x00"
            assert query(port, b"12345678") == b"\x12\x34\x00\x00\x00\x01"
            assert query_name(port, 0x1234, 13) == "CUNNINGFELLOW"
            assert query_name(port, 0x1234, 10) == "CUNNINGFEL"
            assert query_name(port, 0x1234, 9) == "CUNNING"
            assert query_name(port, 0x1234, 7) == "CUNNING"
            assert query_name(port, 0x1234, 4) == "CNFW"
            assert query_name(port, 0x1234, 3) == "CNF"
            with sqlite3.connect(database) as names_db:
                names_db.execute("UPDATE users SET fujinet_name='AtariFan' WHERE id=?", (0x1234,))
            with socket.create_connection(("127.0.0.1", port), timeout=2) as client:
                client.sendall(b"UZFNAM01\x12\x34")
                reply = bytearray()
                while len(reply) < 9:
                    part = client.recv(9 - len(reply))
                    if not part: break
                    reply.extend(part)
                assert reply == b"\x08AtariFan", reply

            # The all-permissions mask includes browser.use (0x8000).
            assert query(port, b"22223333") == b"\x22\x22\x40\x01\x9f\xff"
            assert query(port, b"87654321") == b""
            assert query(port, b"11111111") == b""
            audit_room_login(port, True, 0x1234, "203.0.113.44")
            audit_room_login(port, False, 0, "203.0.113.45")
            deadline = time.monotonic() + 2
            while True:
                with sqlite3.connect(database) as db:
                    audit_rows = db.execute(
                        "SELECT user_id,event,remote_ip FROM audit_log ORDER BY id"
                    ).fetchall()
                if len(audit_rows) == 2:
                    break
                if time.monotonic() >= deadline:
                    raise AssertionError("Room login audit events were not recorded")
                time.sleep(0.01)
            assert audit_rows == [
                (0x1234, "room.login_succeeded", "203.0.113.44"),
                (None, "room.login_failed", "203.0.113.45"),
            ]

            with sqlite3.connect(database) as db:
                db.execute(
                    "DELETE FROM user_permissions "
                    "WHERE user_id=? AND permission='radio.use'",
                    (0x1234,),
                )
            assert query(port, b"12345678") == b"\x12\x34\x00\x00\x00\x00"

            with sqlite3.connect(database) as db:
                db.execute(
                    "UPDATE device_codes SET revoked_at=? WHERE code_hash=?",
                    (int(time.time()), digest("12345678")),
                )
            assert query(port, b"12345678") == b""
        finally:
            process.terminate()
            try:
                process.wait(timeout=2.0)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait(timeout=2.0)

    print("PASS: SQLite Identity guest, active-state, founder, permission, and revocation")


if __name__ == "__main__":
    main()
