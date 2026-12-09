#!/usr/bin/env python3
"""Fresh-user software-only path: forum invite -> cert enrollment -> Room -> Radio defaults -> play."""
from __future__ import annotations

import os
import socket
import sqlite3
import ssl
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
API = ROOT / "uzenet-api"
IDENTITY = ROOT / "uzenet-identity"
ROOM = ROOT / "uzenet-room"
RADIO = ROOT / "uzenet-radio"
sys.path.insert(0, str(API))

from account_store import AccountStore  # noqa: E402
from enroll_protocol import unpack_response  # noqa: E402
from enrollment_ca import create as create_enrollment_ca  # noqa: E402
from runtime_ca import create as create_runtime_ca  # noqa: E402
from esp_cert import parse_esp_certificate  # noqa: E402

PEPPER = "first-run-e2e-device-pepper-0123456789abcdef"
ROM_ID = b"UZRADIO1"
TUNNEL_RADIO = 1


def tcp_port() -> int:
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return int(sock.getsockname()[1])


def shared_port() -> int:
    for _ in range(100):
        port = tcp_port()
        udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            udp.bind(("127.0.0.1", port))
        except OSError:
            udp.close()
            continue
        udp.close()
        return port
    raise RuntimeError("no shared TCP/UDP port")


def wait_tcp(port: int, proc: subprocess.Popen, timeout: float = 6.0) -> None:
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if proc.poll() is not None:
            raise RuntimeError(proc.stdout.read() if proc.stdout else "process died")
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=.1):
                return
        except OSError:
            time.sleep(.02)
    raise TimeoutError(port)


def wait_path(path: Path, proc: subprocess.Popen, timeout: float = 6.0) -> None:
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if proc.poll() is not None:
            raise RuntimeError(proc.stdout.read() if proc.stdout else "process died")
        if path.exists():
            return
        time.sleep(.02)
    raise TimeoutError(path)


def stop(proc: subprocess.Popen | None) -> str:
    if proc is None:
        return ""
    if proc.poll() is None:
        proc.terminate()
    try:
        return proc.communicate(timeout=3)[0] or ""
    except subprocess.TimeoutExpired:
        proc.kill()
        return proc.communicate(timeout=3)[0] or ""


def make_server_cert(cert: Path, key: Path) -> None:
    subprocess.run(
        ["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes",
         "-keyout", str(key), "-out", str(cert), "-days", "1", "-subj", "/CN=localhost"],
        check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
    )


def compile_services(tmp: Path, room_port: int, identity_port: int,
                     room_sock: Path, server_cert: Path, server_key: Path):
    identity = tmp / "identity"
    room = tmp / "room"
    radio = tmp / "radio"
    subprocess.run([
        "gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
        f"-DIDENTITY_TCP_PORT={identity_port}", f"-I{IDENTITY/'tests/include'}",
        "-o", str(identity), str(IDENTITY / "uzenet-identity-server.c"),
        "-lcrypto", "-Wl,-l:libsqlite3.so.0",
    ], check=True)
    subprocess.run([
        "gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-pthread",
        f"-DPORT={room_port}", f"-DUDP_PORT={room_port}",
        f"-DIDENTITY_TCP_PORT={identity_port}", f'-DROOM_SVC_SOCK_PATH="{room_sock}"',
        f'-DCERT_FILE="{server_cert}"', f'-DKEY_FILE="{server_key}"',
        "-o", str(room), str(ROOM / "uzenet-room-server.c"), "-lssl", "-lcrypto",
    ], check=True)
    subprocess.run([
        "gcc", "-std=c11", "-D_POSIX_C_SOURCE=200809L", "-O2", "-Wall", "-Wextra", "-Werror", "-pthread",
        "-DUZENET_RADIO_TEST_MODE=1", f'-DROOM_SOCKET_PATH="{room_sock}"',
        f'-DRADIO_STATUS_PATH="{tmp/"radio-status.json"}"',
        f'-DFAVORITES_ROOT="{tmp/"favorites"}"', f'-DBUTTONS_ROOT="{tmp/"buttons"}"',
        f'-DSTATE_ROOT="{tmp/"state"}"', f'-DPREFERENCES_ROOT="{tmp/"prefs"}"',
        f'-DLEGACY_SETTINGS_ROOT="{tmp/"legacy"}"', f'-DTRACKS_ROOT="{tmp/"tracks"}"',
        f'-DHEALTH_PATH="{tmp/"health.tsv"}"',
        "-o", str(radio),
        str(RADIO / "uzenet-radio-server.c"), str(RADIO / "uzenet-radio-protocol.c"),
        str(RADIO / "uzenet-radio-clock.c"), str(RADIO / "uzenet-radio-search.c"),
        str(RADIO / "uzenet-radio-defaults.c"), str(RADIO / "uzenet-radio-favorites.c"),
        str(RADIO / "uzenet-radio-buttons.c"), str(RADIO / "uzenet-radio-playlist.c"),
        str(RADIO / "uzenet-radio-state.c"), str(RADIO / "uzenet-radio-manifest.c"),
        str(RADIO / "uzenet-radio-settings.c"), str(RADIO / "uzenet-radio-tracks.c"),
        str(RADIO / "uzenet-radio-metadata.c"), str(RADIO / "uzenet-radio-dsp.c"),
        str(RADIO / "uzenet-radio-health.c"), str(RADIO / "uzenet-radio-url-policy.c"),
        str(ROOT / "uzenet-common/uzenet-preferences.c"),
    ], check=True)
    return identity, room, radio


def enroll(port: int, ca: Path, code: str) -> bytes:
    context = ssl.create_default_context(cafile=str(ca))
    context.check_hostname = True
    with socket.create_connection(("127.0.0.1", port), timeout=4) as raw:
        with context.wrap_socket(raw, server_hostname="localhost") as tls:
            tls.sendall(f"UZENROLL2 {code}\n".encode("ascii"))
            out = bytearray()
            while True:
                chunk = tls.recv(8192)
                if not chunk:
                    return bytes(out)
                out.extend(chunk)


def tls_connect(port: int, cert: Path, key: Path):
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    context.check_hostname = False
    context.verify_mode = ssl.CERT_NONE
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    context.maximum_version = ssl.TLSVersion.TLSv1_2
    context.load_cert_chain(str(cert), str(key))
    raw = socket.create_connection(("127.0.0.1", port), timeout=5)
    sock = context.wrap_socket(raw, server_hostname="localhost")
    sock.settimeout(5)
    return sock


def probe() -> bytes:
    return bytes((0x20,)) + ROM_ID + bytes((0x26, 0, 0, 0x35, 0))


def recv_exact(sock, count: int) -> bytes:
    out = bytearray()
    while len(out) < count:
        chunk = sock.recv(count - len(out))
        if not chunk:
            raise EOFError
        out.extend(chunk)
    return bytes(out)


def login(sock) -> None:
    # Provisioning V2 games first prove the already-saved raw TLS pipe, then
    # send the normal ROM identity on the same stream.
    sock.sendall(bytes((0x37,)))
    assert recv_exact(sock, 1) == bytes((0x38,))
    sock.sendall(probe())
    reply = recv_exact(sock, 10)
    assert reply == bytes((0x36, 0)) + bytes(8), reply


def send_radio(sock, payload: bytes) -> None:
    assert len(payload) <= 255
    sock.sendall(bytes((0xF0 | TUNNEL_RADIO, len(payload))) + payload)


def recv_radio(sock) -> bytes:
    while True:
        tag, length = recv_exact(sock, 2)
        payload = recv_exact(sock, length)
        if (tag & 0x0f) == TUNNEL_RADIO:
            return payload


def negotiate_radio(sock) -> None:
    send_radio(sock, b"Hello 5 03FF")
    deadline = time.monotonic() + 3
    while time.monotonic() < deadline:
        payload = recv_radio(sock)
        if payload[:1] == b"V":
            assert payload == bytes((ord("V"), 5, 5, 80, 0xff, 0x03, 1, 4)), payload
            return
        if payload[:2] == b"S\x01":
            raise AssertionError(payload)
    raise AssertionError("no Radio v5 capabilities")


def read_factory_favorites(sock) -> list[bytes]:
    send_radio(sock, b"Favorites")
    rows: list[bytes] = []
    while True:
        payload = recv_radio(sock)
        if payload[:1] == b"F":
            rows.append(payload)
        elif payload[:1] == b"E":
            break
        else:
            raise AssertionError(payload)
    status = recv_radio(sock)
    assert status == b"S\x00FAVORITES READY", status
    return rows


def play_first_favorite(sock) -> None:
    send_radio(sock, b"PlayFavorite 0")
    saw_connecting = saw_station = saw_metadata = saw_playing = saw_audio = False
    deadline = time.monotonic() + 5
    while time.monotonic() < deadline:
        payload = recv_radio(sock)
        if payload == b"S\x02CONNECTING":
            saw_connecting = True
        elif payload[:1] == b"N":
            # First the configured favorite identity is announced, then test-mode
            # replaces it with a deterministic in-process station identity.
            if payload == b"NTEST STATION":
                saw_station = True
        elif payload == b"MTEST STREAM":
            saw_metadata = True
        elif payload == b"S\x00PLAYING 1-BIT BALANCED":
            saw_playing = True
        elif payload[:1] == b"A":
            saw_audio = True
        if saw_connecting and saw_station and saw_metadata and saw_playing and saw_audio:
            return
    raise AssertionError(
        f"incomplete Radio start connecting={saw_connecting} station={saw_station} "
        f"metadata={saw_metadata} playing={saw_playing} audio={saw_audio}"
    )


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-first-run-") as td:
        tmp = Path(td)
        dbpath = tmp / "accounts.db"
        bundle_dir = tmp / "enrollments"
        enroll_tls = tmp / "enrollment-tls"
        room_sock = tmp / "room.sock"
        store = AccountStore(str(dbpath), PEPPER, scrypt_n=1024)
        store.initialize()
        invite, code = store.create_invite("FIRSTUSER", expires_seconds=3600, note="forum PM")

        runtime_tls = tmp / "runtime-tls"
        create_runtime_ca(runtime_tls, "localhost", ca_days=30, server_days=30)
        create_enrollment_ca(enroll_tls, "localhost", ca_days=30, server_days=30,
                             runtime_ca=runtime_tls / "runtime-ca.crt")
        enroll_port = tcp_port()
        enroll_env = os.environ.copy()
        enroll_env.update({
            "UZENET_DB_PATH": str(dbpath), "UZENET_DEVICE_PEPPER": PEPPER,
            "UZENET_SCRYPT_N": "1024", "UZENET_ENROLL_HOST": "127.0.0.1",
            "UZENET_ENROLL_PORT": str(enroll_port), "UZENET_ENROLL_BUNDLE_DIR": str(bundle_dir),
            "UZENET_ENROLL_TLS_CERT": str(enroll_tls / "enroll-server.crt"),
            "UZENET_ENROLL_TLS_KEY": str(enroll_tls / "enroll-server.key"),
        })
        enroll_proc = subprocess.Popen(
            [sys.executable, str(API / "uzenet-enroll-server.py")], env=enroll_env,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        )
        identity = room = radio = None
        try:
            wait_tcp(enroll_port, enroll_proc)
            response = unpack_response(enroll(enroll_port, enroll_tls / "enroll-ca.crt", code))
            assert response["status"] == 0 and response["display_name"] == "FIRSTUSER"
            assert response["recovery_code"]
            entries = dict(parse_esp_certificate(response["certificate"]))
            client_cert = tmp / "client.crt"
            client_key = tmp / "client.key"
            client_cert.write_bytes(entries["certificate"])
            client_key.write_bytes(entries["private_key"])

            with sqlite3.connect(dbpath) as db:
                state, user_id = db.execute(
                    "SELECT state,user_id FROM account_invites WHERE id=?", (invite["id"],)
                ).fetchone()
                status = db.execute("SELECT status FROM users WHERE id=?", (user_id,)).fetchone()[0]
                assert state == "enrolling" and status == "pending"

            room_cert, room_key = tmp / "room.crt", tmp / "room.key"
            make_server_cert(room_cert, room_key)
            room_port = shared_port()
            identity_port = tcp_port()
            bins = compile_services(tmp, room_port, identity_port, room_sock, room_cert, room_key)
            service_env = os.environ.copy()
            service_env.update({"UZENET_DB_PATH": str(dbpath), "UZENET_DEVICE_PEPPER": PEPPER})
            identity = subprocess.Popen([str(bins[0])], env=service_env,
                                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            wait_tcp(identity_port, identity)
            room = subprocess.Popen([str(bins[1])], stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True)
            wait_tcp(room_port, room)
            wait_path(room_sock, room)
            radio = subprocess.Popen([str(bins[2])], stdout=subprocess.PIPE,
                                     stderr=subprocess.STDOUT, text=True)
            time.sleep(.12)

            # The very first Room connection with the freshly installed client
            # certificate is the proof-of-possession event that activates the account.
            with tls_connect(room_port, client_cert, client_key) as sock:
                login(sock)
                with sqlite3.connect(dbpath) as db:
                    status = db.execute("SELECT status FROM users WHERE id=?", (user_id,)).fetchone()[0]
                    state = db.execute("SELECT state FROM account_invites WHERE id=?", (invite["id"],)).fetchone()[0]
                    assert status == "active" and state == "active"
                negotiate_radio(sock)
                favorites = read_factory_favorites(sock)
                assert len(favorites) == 7, favorites
                assert favorites[0].startswith(b"F\x00ZZAP"), favorites[0]
                assert favorites[1].startswith(b"F\x01CRASH"), favorites[1]
                play_first_favorite(sock)

            # A clean reconnect proves that activation was durable and the PM code
            # is no longer part of normal authentication.
            with tls_connect(room_port, client_cert, client_key) as sock:
                login(sock)
                negotiate_radio(sock)
                send_radio(sock, b"Ping")
                deadline = time.monotonic() + 3
                while time.monotonic() < deadline:
                    payload = recv_radio(sock)
                    if payload[:2] == b"S\x00" and b"PONG" in payload:
                        break
                else:
                    raise AssertionError("no Radio PONG after certificate-only reconnect")
        finally:
            had_error = sys.exc_info()[0] is not None
            outputs = [stop(proc) for proc in (radio, room, identity, enroll_proc)]
            if had_error:
                for label, output in zip(("radio", "room", "identity", "enroll"), outputs):
                    if output:
                        print(f"--- {label} ---\n{output}", file=sys.stderr)
            for proc, output in zip((radio, room, identity, enroll_proc), outputs):
                if proc is not None and proc.returncode not in (-15, -9, -13, 0):
                    raise RuntimeError(f"daemon rc={proc.returncode}\n{output}")

    print("PASS: forum invite -> enrollment TLS -> certificate activation -> Radio defaults -> ZZAP play -> cert-only reconnect")


if __name__ == "__main__":
    main()
