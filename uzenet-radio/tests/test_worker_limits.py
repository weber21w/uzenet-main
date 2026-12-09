#!/usr/bin/env python3
"""Bound concurrent stream/search workers before FFmpeg or catalog exhaustion."""

from pathlib import Path
import socket
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TUNNEL = 1


def recv_exact(sock: socket.socket, size: int) -> bytes:
    data = bytearray()
    while len(data) < size:
        part = sock.recv(size - len(data))
        if not part:
            raise AssertionError("unexpected Radio EOF")
        data.extend(part)
    return bytes(data)


def send(sock: socket.socket, uid: int, payload: bytes) -> None:
    sock.sendall(struct.pack("!HBH", uid, TUNNEL, len(payload)) + payload)


def receive(sock: socket.socket) -> tuple[int, bytes]:
    uid, tunnel, size = struct.unpack("!HBH", recv_exact(sock, 5))
    assert tunnel == TUNNEL
    return uid, recv_exact(sock, size)


def expect_status(sock: socket.socket, uid: int, code: int, text: bytes) -> None:
    got_uid, payload = receive(sock)
    assert got_uid == uid, (got_uid, uid, payload)
    assert payload == bytes((ord("S"), code)) + text, payload


def negotiate(sock: socket.socket, uid: int) -> None:
    send(sock, uid, b"Hello 5 03FF")
    got_uid, payload = receive(sock)
    assert got_uid == uid
    assert payload == bytes((ord("V"), 5, 5, 144, 0xFF, 0x03, 1, 4)), payload


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-radio-workers-") as tmp_name:
        tmp = Path(tmp_name)
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        port = listener.getsockname()[1]
        binary = tmp / "radio"
        sources = [
            "uzenet-radio-server.c", "uzenet-radio-protocol.c", "uzenet-radio-wallclock.c",
            "uzenet-radio-search.c", "uzenet-radio-defaults.c", "uzenet-radio-favorites.c", "uzenet-radio-buttons.c",
            "uzenet-radio-playlist.c", "uzenet-radio-state.c",
            "uzenet-radio-manifest.c", "uzenet-radio-settings.c",
            "uzenet-radio-tracks.c", "uzenet-radio-metadata.c",
            "uzenet-radio-dsp.c", "uzenet-radio-health.c",
            "uzenet-radio-url-policy.c", "../uzenet-common/uzenet-preferences.c", "../uzenet-audit/native.c",
        ]
        subprocess.run([
            "gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-pthread",
            "-DUZENET_RADIO_TEST_MODE=1", f"-DROOM_SVC_TCP_PORT={port}",
            "-DMAX_STREAM_WORKERS=2", "-DMAX_STREAM_WORKERS_PER_UID=1",
            "-DMAX_SEARCH_WORKERS=1", "-DMAX_SEARCH_WORKERS_PER_UID=1",
            "-DUZENET_RADIO_TEST_STREAM_HOLD_MS=1000",
            "-DUZENET_RADIO_TEST_SEARCH_HOLD_MS=1000",
            f'-DFAVORITES_ROOT="{tmp / "favorites"}"', f'-DBUTTONS_ROOT="{tmp / "buttons"}"',
            f'-DSTATE_ROOT="{tmp / "state"}"',
            f'-DPREFERENCES_ROOT="{tmp / "preferences"}"',
            f'-DLEGACY_SETTINGS_ROOT="{tmp / "legacy"}"',
            f'-DTRACKS_ROOT="{tmp / "tracks"}"',
            "-o", str(binary), *[str(ROOT / source) for source in sources], "-licui18n", "-licuuc", "-licudata"
        ], check=True)

        proc = subprocess.Popen([str(binary)], stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True)
        listener.settimeout(5)
        conn, _ = listener.accept()
        conn.settimeout(5)
        try:
            for uid in range(1, 6):
                negotiate(conn, uid)

            send(conn, 1, b"Stream https://one.invalid/live")
            expect_status(conn, 1, 2, b"CONNECTING")
            # Station and metadata are sent by start_session before the worker.
            assert receive(conn)[1][0] == ord("N")
            assert receive(conn)[1][0] == ord("M")

            send(conn, 2, b"Stream https://two.invalid/live")
            expect_status(conn, 2, 2, b"CONNECTING")
            assert receive(conn)[1][0] == ord("N")
            assert receive(conn)[1][0] == ord("M")

            send(conn, 3, b"Stream https://three.invalid/live")
            expect_status(conn, 3, 1, b"SERVER STREAM LIMIT")

            send(conn, 4, b"Search chipmusic")
            expect_status(conn, 4, 2, b"SEARCHING")
            send(conn, 5, b"Search demoscene")
            expect_status(conn, 5, 1, b"SERVER SEARCH LIMIT")
        finally:
            proc.terminate()
            conn.close()
            listener.close()
            proc.communicate(timeout=3)

    print("PASS: global/per-user stream and search worker limits")


if __name__ == "__main__":
    main()
