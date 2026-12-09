#!/usr/bin/env python3
"""End-to-end EEPROM device-code + Identity + compact matchmaking test."""

from __future__ import annotations

import hashlib
import json
import hmac
from pathlib import Path
import socket
import sqlite3
import subprocess
import tempfile
import time
import os


ROOT = Path(__file__).resolve().parent
REPO = ROOT.parent
IDENTITY = REPO / "uzenet-identity"
API = REPO / "uzenet-api"

CODE_ONE = b"12345678"
CODE_TWO = b"87654321"
ROM = b"EEPROM01"
PEPPER = "eeprom-matchmaking-test-pepper-0123456789"
PROBE_MODE_JOIN_ANY_DEFAULT = 0xAB


def recv_exact(sock: socket.socket, size: int) -> bytes:
    data = bytearray()
    while len(data) < size:
        chunk = sock.recv(size - len(data))
        if not chunk:
            raise AssertionError(f"unexpected EOF after {len(data)}/{size} bytes")
        data.extend(chunk)
    return bytes(data)


def choose_shared_tcp_udp_port() -> int:
    for _ in range(100):
        tcp = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        tcp.bind(("127.0.0.1", 0))
        port = tcp.getsockname()[1]
        tcp.close()
        udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            udp.bind(("127.0.0.1", port))
        except OSError:
            udp.close()
            continue
        udp.close()
        return port
    raise AssertionError("could not reserve one shared TCP/UDP port number")


def choose_tcp_port() -> int:
    listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    listener.bind(("127.0.0.1", 0))
    port = listener.getsockname()[1]
    listener.close()
    return port


def wait_for_tcp(port: int, process: subprocess.Popen[str]) -> None:
    deadline = time.monotonic() + 5.0
    while time.monotonic() < deadline:
        if process.poll() is not None:
            output = process.stdout.read() if process.stdout else ""
            raise AssertionError(f"process exited during startup:\n{output}")
        probe = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        try:
            probe.connect(("127.0.0.1", port))
            probe.close()
            return
        except ConnectionRefusedError:
            probe.close()
            time.sleep(0.01)
    raise AssertionError(f"timed out waiting for 127.0.0.1:{port}")


def stop_process(process: subprocess.Popen[str]) -> str:
    if process.poll() is None:
        process.terminate()
    try:
        output, _ = process.communicate(timeout=3.0)
    except subprocess.TimeoutExpired:
        process.kill()
        output, _ = process.communicate(timeout=3.0)
    return output


def code_hash(code: bytes) -> str:
    return hmac.new(PEPPER.encode(), code, hashlib.sha256).hexdigest()


def create_accounts_db(path: Path) -> None:
    db = sqlite3.connect(path)
    db.executescript((API / "schema.sql").read_text())
    now = int(time.time())
    for user_id, name, code in (
        (1, "EEPROM Player One", CODE_ONE),
        (2, "EEPROM Player Two", CODE_TWO),
    ):
        db.execute(
            "INSERT INTO users(id,display_name,password_hash,status,created_at,updated_at) "
            "VALUES(?,?,?,'active',?,?)",
            (user_id, name, "test-only", now, now),
        )
        for permission in ("room.use", "matchmaking.use", "gameplay.use"):
            db.execute(
                "INSERT INTO user_permissions(user_id,permission,granted_at) "
                "VALUES(?,?,?)",
                (user_id, permission, now),
            )
        db.execute(
            "INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) "
            "VALUES(?,?,?,?,?)",
            (user_id, "EEPROM test", code_hash(code), code[-4:].decode(), now),
        )
    db.commit()
    db.close()


def compile_daemons(
    tmp: Path, port: int, identity_port: int, sidecar_port: int
) -> tuple[Path, Path]:
    identity_binary = tmp / "uzenet-identity-server"
    room_binary = tmp / "uzenet-room-server"
    cert = tmp / "server.crt"
    key = tmp / "server.key"

    subprocess.run(
        [
            "openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes",
            "-keyout", str(key), "-out", str(cert), "-days", "1",
            "-subj", "/CN=localhost",
        ],
        check=True,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    subprocess.run(
        [
            "gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
            f"-DIDENTITY_TCP_PORT={identity_port}",
            f"-I{IDENTITY / 'tests' / 'include'}",
            "-o", str(identity_binary),
            str(IDENTITY / "uzenet-identity-server.c"),
            "-lcrypto", "-Wl,-l:libsqlite3.so.0",
        ],
        check=True,
    )
    subprocess.run(
        [
            "gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
            "-pthread", f"-DPORT={port}", f"-DUDP_PORT={port}",
            "-DALLOW_PLAINTEXT=1",
            f"-DIDENTITY_TCP_PORT={identity_port}",
            f"-DROOM_SVC_TCP_PORT={sidecar_port}",
            f'-DCERT_FILE="{cert}"', f'-DKEY_FILE="{key}"',
            f'-DROOM_STATUS_PATH="{tmp / "room-status.json"}"',
            "-o", str(room_binary), str(ROOT / "uzenet-room-server.c"), str(ROOT.parent / "uzenet-audit/native.c"),
            "-lssl", "-lcrypto",
        ],
        check=True,
    )
    return identity_binary, room_binary


def login(port: int, code_from_eeprom: bytes) -> tuple[socket.socket, bytes]:
    assert len(code_from_eeprom) == 8
    client = socket.create_connection(("127.0.0.1", port), timeout=5.0)
    client.settimeout(5.0)
    probe = (
        code_from_eeprom
        + bytes((0x20,)) + ROM
        + bytes((0x26, 0, 0, 0x35, PROBE_MODE_JOIN_ANY_DEFAULT))
    )
    client.sendall(probe)
    return client, recv_exact(client, 3)


def wait_for_audits(db_path: Path) -> None:
    deadline = time.monotonic() + 3.0
    while time.monotonic() < deadline:
        db = sqlite3.connect(db_path)
        used = db.execute(
            "SELECT count(*) FROM device_codes WHERE last_used_at IS NOT NULL"
        ).fetchone()[0]
        audited = db.execute(
            "SELECT count(*) FROM audit_log WHERE event='room.login_succeeded'"
        ).fetchone()[0]
        db.close()
        if used == 2 and audited >= 2:
            return
        time.sleep(0.02)
    raise AssertionError("Identity usage/audit writes did not reach SQLite")


def wait_for_room_status(path: Path, minimum_clients: int, running: bool) -> dict:
    deadline = time.monotonic() + 3.0
    while time.monotonic() < deadline:
        try:
            value = json.loads(path.read_text())
        except (OSError, json.JSONDecodeError):
            time.sleep(0.03)
            continue
        if value.get("summary", {}).get("clients", 0) >= minimum_clients:
            if not running or value.get("summary", {}).get("running_matches", 0) >= 1:
                return value
        time.sleep(0.03)
    raise AssertionError("Room dashboard status snapshot did not update")


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uz-ee-mm-") as tmp_name:
        tmp = Path(tmp_name)
        db_path = tmp / "accounts.db"
        port = choose_shared_tcp_udp_port()
        identity_port = choose_tcp_port()
        sidecar_port = choose_tcp_port()
        create_accounts_db(db_path)
        identity_binary, room_binary = compile_daemons(
            tmp, port, identity_port, sidecar_port
        )

        env = os.environ.copy()
        env["UZENET_DB_PATH"] = str(db_path)
        env["UZENET_DEVICE_PEPPER"] = PEPPER
        identity = subprocess.Popen(
            [str(identity_binary)], env=env, stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True,
        )
        room: subprocess.Popen[str] | None = None
        first: socket.socket | None = None
        second: socket.socket | None = None
        try:
            wait_for_tcp(identity_port, identity)
            room = subprocess.Popen(
                [str(room_binary)], stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, text=True,
            )
            wait_for_tcp(port, room)

            first, first_rsvp = login(port, CODE_ONE)
            second, second_rsvp = login(port, CODE_TWO)
            assert first_rsvp[0] == 0x36 and first_rsvp[1] != 0
            assert first_rsvp == bytes((0x36, first_rsvp[1], 0))
            assert second_rsvp == bytes((0x36, first_rsvp[1], 1))

            first.sendall(bytes((0x27, 3, 5)))
            second.sendall(bytes((0x27, 9, 7)))
            first_start = recv_exact(first, 6)
            second_start = recv_exact(second, 6)
            assert first_start == bytes((0x41, 2, 0, 1, 3, 5))
            assert second_start == bytes((0x41, 2, 1, 1, 3, 5))

            dashboard = wait_for_room_status(tmp / "room-status.json", 2, True)
            assert dashboard["service"] == "room" and dashboard["schema"] == 1
            assert dashboard["summary"]["authenticated"] >= 2
            assert any(item["rom_id"] == "EEPROM01" for item in dashboard["clients"])
            assert any(item["state"] == "running" and item["players"] == 2 for item in dashboard["matches"])

            wait_for_audits(db_path)
        finally:
            if first is not None:
                first.close()
            if second is not None:
                second.close()
            room_output = stop_process(room) if room is not None else ""
            identity_output = stop_process(identity)
            if room is not None and room.returncode not in (-15, 0):
                raise AssertionError(
                    f"Room exited with {room.returncode}:\n{room_output}"
                )
            if identity.returncode not in (-15, 0):
                raise AssertionError(
                    f"Identity exited with {identity.returncode}:\n{identity_output}"
                )

    print(
        "PASS: real SQLite device codes auto-create, auto-join, and start a match"
    )


if __name__ == "__main__":
    main()
