#!/usr/bin/env python3
"""Identity must survive clients that hang up early or go silent.

Runs the daemon on a Unix socket, as production does. Before the fix a peer
that closed before its 6-byte reply raised SIGPIPE and killed the daemon with
no restart, and one silent peer blocked every other login indefinitely.
"""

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
CODE = b"12345678"
USER_ID = 0x1234


def build_database(path: Path) -> None:
    db = sqlite3.connect(path)
    db.executescript((REPO / "uzenet-api" / "schema.sql").read_text())
    now = int(time.time())
    db.execute(
        "INSERT INTO users(id,display_name,password_hash,status,created_at,updated_at) "
        "VALUES(?,?,?,'active',?,?)",
        (USER_ID, "ROBUST", "test-only", now, now),
    )
    db.execute(
        "INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) "
        "VALUES(?,?,?,?,?)",
        (USER_ID, "test", hmac.new(PEPPER.encode(), CODE, hashlib.sha256).hexdigest(),
         CODE[-4:].decode(), now),
    )
    db.commit()
    db.close()


def query(sock_path: Path, timeout: float) -> bytes:
    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as client:
        client.settimeout(timeout)
        client.connect(str(sock_path))
        client.sendall(CODE)
        reply = bytearray()
        while len(reply) < 6:
            chunk = client.recv(6 - len(reply))
            if not chunk:
                break
            reply.extend(chunk)
        return bytes(reply)


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-identity-robust-") as temp:
        root = Path(temp)
        database = root / "accounts.db"
        sock_path = root / "identity.sock"
        binary = root / "uzenet-identity-server"
        build_database(database)
        subprocess.run(
            [
                "gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                f'-DSOCK_PATH="{sock_path}"', f"-I{HERE / 'include'}",
                str(PROJECT / "uzenet-identity-server.c"),
                "-lcrypto", "-Wl,-l:libsqlite3.so.0", "-o", str(binary),
            ],
            check=True,
        )
        env = os.environ.copy()
        env["UZENET_DB_PATH"] = str(database)
        env["UZENET_DEVICE_PEPPER"] = PEPPER
        process = subprocess.Popen(
            [str(binary)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            text=True, env=env,
        )
        try:
            deadline = time.monotonic() + 5.0
            while not sock_path.exists():
                if process.poll() is not None or time.monotonic() > deadline:
                    raise AssertionError("identity socket was not created")
                time.sleep(0.02)

            expected = USER_ID.to_bytes(2, "big") + b"\x00\x00\x00\x00"
            assert query(sock_path, 2.0) == expected

            for _ in range(50):
                with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as hangup:
                    hangup.connect(str(sock_path))
                    hangup.sendall(CODE)
            time.sleep(0.3)
            assert process.poll() is None, (
                f"Identity exited (rc={process.returncode}) after early hang-ups"
            )
            assert query(sock_path, 2.0) == expected

            with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as silent:
                silent.connect(str(sock_path))
                silent.sendall(CODE[:4])
                started = time.monotonic()
                assert query(sock_path, 6.0) == expected
                waited = time.monotonic() - started
                assert waited < 4.0, f"silent client blocked Identity for {waited:.1f}s"
        finally:
            if process.poll() is None:
                process.terminate()
            try:
                process.communicate(timeout=3.0)
            except subprocess.TimeoutExpired:
                process.kill()
                process.communicate()

    print("PASS: Identity survives early hang-ups and silent clients")


if __name__ == "__main__":
    main()
