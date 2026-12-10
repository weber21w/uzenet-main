#!/usr/bin/env python3
from __future__ import annotations

import json
import os
from pathlib import Path
import socket
import sqlite3
import subprocess
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


HERE = Path(__file__).resolve().parent
API = HERE.parent / "uzenet-api"
sys.path.insert(0, str(API))
from account_store import AccountStore  # noqa: E402

TUNNEL = 6
UID = 42
SECOND_UID = 43
TOKEN = "lip_sidecar_test_token"


class FakeLichess(BaseHTTPRequestHandler):
    seek_started = threading.Event()
    event_open = threading.Event()

    def log_message(self, format, *args):
        pass

    def do_GET(self):
        if self.path == "/api/stream/event":
            self.send_response(200)
            self.send_header("Content-Type", "application/x-ndjson")
            self.end_headers()
            self.__class__.event_open.set()
            if not self.__class__.seek_started.wait(3):
                return
            self.wfile.write(
                b'{"type":"gameStart","game":{"id":"game1234","color":"white"}}\n'
            )
            self.wfile.flush()
            return
        if self.path == "/api/board/game/stream/game1234":
            self.send_response(200)
            self.send_header("Content-Type", "application/x-ndjson")
            self.end_headers()
            lines = (
                '{"type":"gameFull","state":{"type":"gameState","moves":"",'
                '"wtime":600000,"btime":600000,"status":"started"}}\n',
                '{"type":"gameState","moves":"e2e4","wtime":599000,'
                '"btime":600000,"status":"started"}\n',
                '{"type":"gameState","moves":"e2e4 e7e5","wtime":599000,'
                '"btime":598000,"status":"started"}\n',
                '{"type":"gameState","moves":"e2e4 e7e5","wtime":599000,'
                '"btime":598000,"status":"mate","winner":"white"}\n',
            )
            for line in lines:
                self.wfile.write(line.encode())
                self.wfile.flush()
                time.sleep(0.03)
            return
        self.send_error(404)

    def do_POST(self):
        if self.path == "/api/board/seek":
            assert self.__class__.event_open.wait(2)
            length = int(self.headers.get("Content-Length", "0"))
            form = self.rfile.read(length).decode()
            assert "time=10" in form and "increment=5" in form
            assert "rated=false" in form
            self.__class__.seek_started.set()
            time.sleep(0.1)
            self.send_response(200)
            self.send_header("Content-Type", "application/x-ndjson")
            self.end_headers()
            return
        self.send_response(200)
        self.end_headers()


def send_frame(sock: socket.socket, payload: bytes, uid: int = UID) -> None:
    sock.sendall(
        uid.to_bytes(2, "big")
        + bytes((TUNNEL,))
        + len(payload).to_bytes(2, "big")
        + payload
    )


def recv_exact(sock: socket.socket, length: int) -> bytes:
    data = bytearray()
    while len(data) < length:
        chunk = sock.recv(length - len(data))
        if not chunk:
            raise EOFError
        data.extend(chunk)
    return bytes(data)


def recv_frame(sock: socket.socket) -> tuple[int, bytes]:
    header = recv_exact(sock, 5)
    uid = int.from_bytes(header[:2], "big")
    assert header[2] == TUNNEL
    return uid, recv_exact(sock, int.from_bytes(header[3:5], "big"))


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-lichess-test-") as temp:
        root = Path(temp)
        database = root / "accounts.db"
        secret = "lichess-test-session-secret-with-at-least-32-characters"
        pepper = "lichess-test-device-pepper-with-at-least-32-characters"
        store = AccountStore(str(database), pepper, scrypt_n=1024)
        store.initialize()
        now = int(time.time())
        with store.connect() as db:
            db.execute(
                "INSERT INTO users(id,display_name,password_hash,status,created_at,updated_at)"
                " VALUES(?,?,?,?,?,?)",
                (UID, "ChessUser", "unused", "active", now, now),
            )
            db.execute(
                "INSERT INTO users(id,display_name,password_hash,status,created_at,updated_at)"
                " VALUES(?,?,?,?,?,?)",
                (SECOND_UID, "ChessUserTwo", "unused", "active", now, now),
            )
        store.set_default_lichess_account(
            "sharedchess", "SharedChess", TOKEN, ["board:play"], secret
        )

        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        room_port = listener.getsockname()[1]
        httpd = ThreadingHTTPServer(("127.0.0.1", 0), FakeLichess)
        http_thread = threading.Thread(target=httpd.serve_forever, daemon=True)
        http_thread.start()

        binary = root / "uzenet-lichess-test"
        compiler = subprocess.run(
            [
                "gcc", "-O1", "-Wall", "-Wextra", "-pthread",
                f"-DROOM_SVC_TCP_PORT={room_port}",
                "-I", str(HERE.parent / "uzenet-identity" / "tests" / "include"),
                str(HERE / "uzenet-lichess.c"),
                str(HERE.parent / "uzenet-audit" / "native.c"),
                "-lcurl", "-l:libsqlite3.so.0", "-lcrypto", "-o", str(binary),
            ],
            text=True,
            capture_output=True,
        )
        if compiler.returncode:
            raise AssertionError(compiler.stderr)
        env = os.environ.copy()
        env.update(
            {
                "UZENET_DB_PATH": str(database),
                "UZENET_SESSION_SECRET": secret,
                "LICHESS_API_BASE": f"http://127.0.0.1:{httpd.server_port}",
            }
        )
        process = subprocess.Popen([str(binary)], env=env)
        connection, _ = listener.accept()
        connection.settimeout(6)
        try:
            send_frame(connection, bytes((0x01, 1, 0, 0)))
            assert recv_frame(connection) == (UID, bytes((0x81, 1, 1, 0)))

            # Request rated play; the shared fallback must force it to casual.
            send_frame(connection, bytes((0x02, 1, 10, 5)))
            send_frame(connection, bytes((0x01, 1, 0, 0)), SECOND_UID)
            send_frame(connection, bytes((0x02, 1, 10, 5)), SECOND_UID)
            messages: list[tuple[int, bytes]] = []
            deadline = time.monotonic() + 6
            while time.monotonic() < deadline:
                envelope = recv_frame(connection)
                messages.append(envelope)
                first_done = any(
                    uid == UID and message and message[0] == 0x84
                    for uid, message in messages
                )
                second_busy = any(
                    uid == SECOND_UID
                    and message == bytes((0x85, 8, 0, 0))
                    for uid, message in messages
                )
                if first_done and second_busy:
                    break

            first_messages = [
                message for uid, message in messages if uid == UID
            ]
            second_messages = [
                message for uid, message in messages if uid == SECOND_UID
            ]
            assert bytes((0x81, 1, 1, 0)) in second_messages
            assert bytes((0x85, 8, 0, 0)) in second_messages
            seeking = next(
                message for message in first_messages if message[0] == 0x8A
            )
            assert seeking[1] == 0
            start = next(
                message for message in first_messages if message[0] == 0x82
            )
            assert start[1] == 0
            assert start[4] == 0 and start[5] == 8 and start[6:14] == b"game1234"
            assert any(message[0] == 0x88 for message in first_messages)
            assert any(message[0] == 0x83 for message in first_messages)
            end = next(
                message for message in first_messages if message[0] == 0x84
            )
            assert end[1] == 1  # win from the connected player's point of view
        finally:
            connection.close()
            process.terminate()
            process.wait(timeout=5)
            httpd.shutdown()
            listener.close()

    print(
        "PASS: encrypted shared token, casual fallback, busy lock, "
        "tunnel 6, real seek/event streams, game feed"
    )


if __name__ == "__main__":
    main()
