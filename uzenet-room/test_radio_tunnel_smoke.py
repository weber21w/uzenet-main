#!/usr/bin/env python3
"""Live legacy room + actual Radio command dispatcher integration test."""

from __future__ import annotations

import hashlib
from pathlib import Path
import socket
import subprocess
import tempfile
import time


ROOT = Path(__file__).resolve().parent
REPO = ROOT.parent
RADIO = REPO / "uzenet-radio"
TEST_UID = 42
RADIO_TUNNEL = 1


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


def wait_for_tcp(port: int, process: subprocess.Popen[str], timeout: float = 5.0) -> None:
    deadline = time.monotonic() + timeout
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


def send_client_frame(sock: socket.socket, payload: bytes) -> None:
    if not 0 < len(payload) <= 255:
        raise AssertionError("invalid client tunnel payload length")
    sock.sendall(bytes((0xF0 | RADIO_TUNNEL, len(payload))) + payload)


def receive_client_frame(sock: socket.socket) -> bytes:
    header = recv_exact(sock, 2)
    if header[0] != (0xF0 | RADIO_TUNNEL):
        raise AssertionError(f"unexpected tunnel header 0x{header[0]:02x}")
    return recv_exact(sock, header[1])


def expect_status(sock: socket.socket, code: int, text: str) -> None:
    assert receive_client_frame(sock) == bytes((ord("S"), code)) + text.encode()


def expect_test_stream(sock: socket.socket) -> None:
    expect_status(sock, 2, "CONNECTING")
    assert receive_client_frame(sock) == b"NTest Station 31"
    assert receive_client_frame(sock) == b"M"
    assert receive_client_frame(sock) == b"NTEST STATION"
    assert receive_client_frame(sock) == b"MTEST STREAM"
    playing = receive_client_frame(sock)
    assert playing.startswith(bytes((ord("S"), 0)) + b"PLAYING"), repr(playing)
    audio = receive_client_frame(sock)
    assert audio[0] == ord("A")
    assert audio[1] == 64
    assert 8 <= len(audio) <= 1 + 80


def compile_daemons(
    tmp: Path, tcp_port: int, udp_port: int, sidecar_port: int,
    permissions: int = 0x21,
) -> tuple[Path, Path]:
    cert = tmp / "server.crt"
    key = tmp / "server.key"
    room_binary = tmp / "uzenet-room-server"
    radio_binary = tmp / "uzenet-radio-server"
    favorites = tmp / "favorites"
    buttons = tmp / "buttons"

    subprocess.run(
        [
            "openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes",
            "-keyout", str(key), "-out", str(cert),
            "-days", "1", "-subj", "/CN=localhost",
        ],
        check=True,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )

    subprocess.run(
        [
            "gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
            "-pthread",
            f"-DPORT={tcp_port}",
            f"-DUDP_PORT={udp_port}",
            f"-DROOM_SVC_TCP_PORT={sidecar_port}",
            f"-DUZENET_TEST_IDENTITY_UID={TEST_UID}",
            f"-DUZENET_TEST_IDENTITY_PERMISSIONS={permissions}",
            "-DALLOW_PLAINTEXT=1",
            f'-DCERT_FILE="{cert}"',
            f'-DKEY_FILE="{key}"',
            "-o", str(room_binary), str(ROOT / "uzenet-room-server.c"), str(ROOT.parent / "uzenet-audit/native.c"),
            "-lssl", "-lcrypto",
        ],
        check=True,
    )

    subprocess.run(
        [
            "gcc", "-std=c11", "-D_POSIX_C_SOURCE=200809L", "-O2", "-Wall", "-Wextra", "-Werror",
            "-pthread", "-DUZENET_RADIO_TEST_MODE=1",
            f"-DROOM_SVC_TCP_PORT={sidecar_port}",
            f'-DFAVORITES_ROOT="{favorites}"',
            f'-DBUTTONS_ROOT="{buttons}"',
            "-o", str(radio_binary),
            str(RADIO / "uzenet-radio-server.c"),
            str(RADIO / "uzenet-radio-protocol.c"),
            str(RADIO / "uzenet-radio-clock.c"),
            str(RADIO / "uzenet-radio-wallclock.c"),
            str(RADIO / "uzenet-radio-search.c"),
            str(RADIO / "uzenet-radio-defaults.c"),
            str(RADIO / "uzenet-radio-favorites.c"),
            str(RADIO / "uzenet-radio-buttons.c"),
            str(RADIO / "uzenet-radio-playlist.c"),
            str(RADIO / "uzenet-radio-state.c"),
            str(RADIO / "uzenet-radio-manifest.c"),
            str(RADIO / "uzenet-radio-settings.c"),
            str(RADIO / "uzenet-radio-tracks.c"),
            str(RADIO / "uzenet-radio-metadata.c"),
            str(RADIO / "uzenet-radio-dsp.c"),
            str(RADIO / "uzenet-radio-health.c"),
            str(RADIO / "uzenet-radio-url-policy.c"),
            str(RADIO.parent / "uzenet-common" / "uzenet-preferences.c"),
            str(REPO / "uzenet-audit" / "native.c"),
            *subprocess.check_output(["pkg-config", "--libs", "icu-i18n"], text=True).split(),
        ],
        check=True,
    )
    return room_binary, radio_binary


def stop_process(process: subprocess.Popen[str]) -> str:
    if process.poll() is None:
        process.terminate()
    try:
        output, _ = process.communicate(timeout=3.0)
    except subprocess.TimeoutExpired:
        process.kill()
        output, _ = process.communicate(timeout=3.0)
    return output


def login(client: socket.socket) -> None:
    probe = (
        b"12345678"
        + bytes((0x20,)) + b"UZESPY00"
        + bytes((0x26, 0, 0, 0x35, 0))
    )
    client.sendall(probe)
    assert recv_exact(client, 10) == bytes((0x36, 0)) + bytes(8)


def verify_permission_denial() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-radio-denied-") as tmp_name:
        tmp = Path(tmp_name)
        port = choose_shared_tcp_udp_port()
        sidecar_port = choose_shared_tcp_udp_port()
        room_binary, _ = compile_daemons(
            tmp, port, port, sidecar_port, permissions=0x20
        )
        room = subprocess.Popen(
            [str(room_binary)],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )
        client = None
        try:
            wait_for_tcp(port, room)
            client = socket.create_connection(("127.0.0.1", port), timeout=5.0)
            client.settimeout(5.0)
            login(client)
            send_client_frame(client, b"Ping")
            expect_status(client, 1, "PERMISSION DENIED")
        finally:
            if client is not None:
                client.close()
            room_output = stop_process(room)
            if room.returncode not in (-15, 0):
                raise AssertionError(
                    f"permission-test room exited with {room.returncode}:\n{room_output}"
                )


def verify_room_login_denial() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-room-denied-") as tmp_name:
        tmp = Path(tmp_name)
        port = choose_shared_tcp_udp_port()
        sidecar_port = choose_shared_tcp_udp_port()
        room_binary, _ = compile_daemons(
            tmp, port, port, sidecar_port, permissions=0x01
        )
        room = subprocess.Popen(
            [str(room_binary)],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )
        client = None
        try:
            wait_for_tcp(port, room)
            client = socket.create_connection(("127.0.0.1", port), timeout=5.0)
            client.settimeout(5.0)
            probe = (
                b"12345678"
                + bytes((0x20,)) + b"UZESPY00"
                + bytes((0x26, 0, 0, 0x35, 0))
            )
            client.sendall(probe)
            try:
                denied = client.recv(10)
            except ConnectionResetError:
                denied = b""
            assert denied == b"", "login succeeded without room.use"
        finally:
            if client is not None:
                client.close()
            room_output = stop_process(room)
            if room.returncode not in (-15, 0):
                raise AssertionError(
                    f"room-login test exited with {room.returncode}:\n{room_output}"
                )


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-radio-flow-") as tmp_name:
        tmp = Path(tmp_name)
        tcp_port = choose_shared_tcp_udp_port()
        udp_port = tcp_port
        sidecar_port = choose_shared_tcp_udp_port()
        room_binary, radio_binary = compile_daemons(
            tmp, tcp_port, udp_port, sidecar_port
        )

        room = subprocess.Popen(
            [str(room_binary)],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )
        radio: subprocess.Popen[str] | None = None
        client: socket.socket | None = None
        radio_output = ""
        try:
            wait_for_tcp(sidecar_port, room)
            radio = subprocess.Popen(
                [str(radio_binary)],
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
            )

            # Radio must remain connected and idle beyond the former 200 ms
            # sidecar receive timeout before the first Uzebox command arrives.
            time.sleep(0.75)
            assert radio.poll() is None, "Radio exited while idle"

            client = socket.create_connection(("127.0.0.1", tcp_port), timeout=5.0)
            client.settimeout(5.0)
            login(client)

            # Radio protocol v5 must be negotiated through the real Room tunnel
            # before any application command is accepted.
            send_client_frame(client, b"Hello 5 03FF")
            assert receive_client_frame(client) == bytes((ord("V"), 5, 5, 144, 0xFF, 0x03, 1, 4))

            send_client_frame(client, b"Ping")
            expect_status(client, 0, "PONG")

            search_started = time.monotonic()
            send_client_frame(client, b"Search synthwave")
            expect_status(client, 2, "SEARCHING")

            digest = hashlib.sha256()
            for index in range(32):
                payload = receive_client_frame(client)
                expected = (
                    bytes((ord("R"), index))
                    + f"Test Station {index:02d}".encode()
                )
                assert payload == expected
                digest.update(payload)
            assert receive_client_frame(client) == bytes((ord("L"), 32))
            expect_status(client, 0, "SEARCH READY")
            search_elapsed = time.monotonic() - search_started
            assert search_elapsed < 2.0, (
                f"32-result search burst took {search_elapsed:.3f}s; "
                "room tunnel output is not draining promptly"
            )
            assert len(digest.digest()) == 32

            send_client_frame(client, b"FavoriteAdd 31")
            expect_status(client, 0, "FAVORITE SAVED")
            send_client_frame(client, b"Favorites")
            favorites = [receive_client_frame(client) for _ in range(8)]
            assert all(frame[:2] == bytes((ord("F"), index)) for index, frame in enumerate(favorites))
            assert favorites[-1] == b"F\x07Test Station 31"
            assert receive_client_frame(client) == b"E\x08"
            expect_status(client, 0, "FAVORITES READY")

            send_client_frame(client, b"PlayIndex 31")
            expect_test_stream(client)
            send_client_frame(client, b"Pause")
            expect_status(client, 0, "PAUSED")
            send_client_frame(client, b"Resume")
            expect_status(client, 0, "PLAYING")
            send_client_frame(client, b"Stop")
            expect_status(client, 3, "STOPPED")

            send_client_frame(client, b"PlayFavorite 7")
            expect_test_stream(client)
            send_client_frame(client, b"Stop")
            expect_status(client, 3, "STOPPED")

            send_client_frame(client, b"FavoriteDelete 7")
            expect_status(client, 0, "FAVORITE DELETED")
            remaining = [receive_client_frame(client) for _ in range(7)]
            assert all(frame[:2] == bytes((ord("F"), index)) for index, frame in enumerate(remaining))
            assert receive_client_frame(client) == b"E\x07"
            expect_status(client, 0, "FAVORITES READY")
        finally:
            if client is not None:
                client.close()
            # Mark Radio as quitting before closing room releases its blocking
            # sidecar read, so normal test teardown is not logged as a reconnect.
            if radio is not None and radio.poll() is None:
                radio.terminate()
            room_output = stop_process(room)
            if radio is not None:
                radio_output = stop_process(radio)
            if room.returncode not in (-15, 0):
                raise AssertionError(f"room exited with {room.returncode}:\n{room_output}")
            if radio is not None and radio.returncode not in (-15, -9, 0):
                raise AssertionError(
                    f"Radio exited with {radio.returncode}:\n{radio_output}"
                )

        assert "room disconnected; reconnecting" not in radio_output

    verify_permission_denial()
    verify_room_login_denial()
    print(
        "PASS: live Room+Radio flow, tunnel denial, and Room login denial"
    )


if __name__ == "__main__":
    main()
