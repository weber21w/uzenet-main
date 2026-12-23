#!/usr/bin/env python3
"""End-to-end TLS client-certificate binding and certificate-only login test."""

from __future__ import annotations

import hashlib
import hmac
import os
from pathlib import Path
import socket
import sqlite3
import ssl
import subprocess
import sys
import tempfile
import time


ROOT = Path(__file__).resolve().parent
REPO = ROOT.parent
IDENTITY = REPO / "uzenet-identity"
API = REPO / "uzenet-api"
sys.path.insert(0, str(API))

from esp_cert import generate_esp_certificate, parse_esp_certificate  # noqa: E402

CODE = b"12345678"
ROM = b"CERTTEST"
PEPPER = "certificate-login-test-pepper-0123456789"
PROBE_MODE_TCP_GAMEPLAY = 0x20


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
    raise AssertionError("could not reserve shared TCP/UDP port")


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
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=0.1):
                return
        except OSError:
            time.sleep(0.02)
    raise AssertionError(f"timed out waiting for 127.0.0.1:{port}")


def recv_player_name(sock: ssl.SSLSocket, timeout: float = 3.0) -> tuple[int, int, bytes]:
    sock.settimeout(timeout)
    while True:
        b = sock.recv(1)
        if not b:
            raise AssertionError("socket closed waiting for player name")
        if b != b"!":
            continue
        tag = sock.recv(1)
        if tag == b"M":
            assert len(sock.recv(2)) == 2
            continue
        if tag != b"P":
            continue
        hdr = sock.recv(2)
        assert len(hdr) == 2
        slot, width = hdr
        data = b""
        while len(data) < width:
            chunk = sock.recv(width - len(data))
            assert chunk
            data += chunk
        return slot, width, data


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
    db.execute(
        "INSERT INTO users(id,display_name,display_name_10,display_name_7,display_name_4,password_hash,status,created_at,updated_at) "
        "VALUES(1,'Certificate Player','CERTPLAYER','CERTP7','CP1','test-only','active',?,?)",
        (now, now),
    )
    db.execute(
        "INSERT INTO user_permissions(user_id,permission,granted_at) "
        "VALUES(1,'room.use',?)",
        (now,),
    )
    db.execute(
        "INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) "
        "VALUES(1,'Certificate test',?,?,?)",
        (code_hash(CODE), CODE[-4:].decode(), now),
    )
    db.commit()
    db.close()


def make_cert(cert: Path, key: Path, common_name: str) -> None:
    subprocess.run(
        [
            "openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes",
            "-keyout", str(key), "-out", str(cert), "-days", "1",
            "-subj", f"/CN={common_name}",
        ],
        check=True,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )


def make_uzenet_client_cert(cert: Path, key: Path) -> None:
    entries = dict(parse_esp_certificate(generate_esp_certificate()))
    cert.write_bytes(entries["certificate"])
    key.write_bytes(entries["private_key"])

def make_expired_client_cert(cert: Path, key: Path) -> None:
    csr = cert.with_suffix(".csr")
    subprocess.run([
        "openssl", "req", "-newkey", "rsa:2048", "-nodes",
        "-keyout", str(key), "-out", str(csr), "-subj", "/CN=Expired UzeNet Device",
    ], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    subprocess.run([
        "openssl", "x509", "-req", "-in", str(csr), "-signkey", str(key),
        "-out", str(cert), "-days", "0",
    ], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(1.05)


def compile_daemons(
    tmp: Path, port: int, identity_port: int, sidecar_port: int,
    server_cert: Path, server_key: Path, support: bool = False,
) -> tuple[Path, Path]:
    identity_binary = tmp / "uzenet-identity-server"
    room_binary = tmp / "uzenet-room-server"
    subprocess.run(
        [
            "gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
            f"-DIDENTITY_TCP_PORT={identity_port}",
            f"-I{IDENTITY / 'tests' / 'include'}",
            "-o", str(identity_binary), str(IDENTITY / "uzenet-identity-server.c"),
            "-lcrypto", "-Wl,-l:libsqlite3.so.0",
        ],
        check=True,
    )
    subprocess.run(
        [
            "gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-pthread",
            f"-DPORT={port}", f"-DUDP_PORT={port}",
            f"-DIDENTITY_TCP_PORT={identity_port}",
            f"-DROOM_SVC_TCP_PORT={sidecar_port}",
            f'-DCERT_FILE="{server_cert}"', f'-DKEY_FILE="{server_key}"',
            "-o", str(room_binary), str(ROOT / "uzenet-room-server.c"), str(ROOT.parent / "uzenet-audit/native.c"),
            "-lssl", "-lcrypto",
            *(["-DUZENET_SUPPORT_ENABLED=1", "-lsqlite3"] if support else []),
        ],
        check=True,
    )
    return identity_binary, room_binary


def probe() -> bytes:
    return (
        bytes((0x20,)) + ROM
        + bytes((0x26, 0, 0, 0x35, PROBE_MODE_TCP_GAMEPLAY))
    )


def tls_connect(port: int, cert: Path | None = None, key: Path | None = None) -> ssl.SSLSocket:
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    context.check_hostname = False
    context.verify_mode = ssl.CERT_NONE
    # Keep the hardware-facing regression on TLS 1.2; ESP-AT v2.3 on ESP8266
    # must interoperate with the Room endpoint used by saved SSL passthrough.
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    context.maximum_version = ssl.TLSVersion.TLSv1_2
    if cert is not None and key is not None:
        context.load_cert_chain(str(cert), str(key))
    raw = socket.create_connection(("127.0.0.1", port), timeout=5.0)
    wrapped = context.wrap_socket(raw, server_hostname="localhost")
    wrapped.settimeout(2.0)
    return wrapped


def login(port: int, payload: bytes, cert: Path | None = None, key: Path | None = None) -> bytes:
    with tls_connect(port, cert, key) as client:
        client.sendall(payload)
        data = bytearray()
        while len(data) < 3:
            chunk = client.recv(3 - len(data))
            if not chunk:
                break
            data.extend(chunk)
        return bytes(data)



def ping_then_login(port: int, cert: Path, key: Path) -> tuple[bytes, bytes]:
    with tls_connect(port, cert, key) as client:
        client.sendall(bytes((0x37,)))
        pong = client.recv(1)
        client.sendall(probe())
        result = bytearray()
        while len(result) < 3:
            chunk = client.recv(3 - len(result))
            if not chunk: break
            result.extend(chunk)
        return pong, bytes(result)

def rejected(port: int, payload: bytes, cert: Path | None = None, key: Path | None = None) -> bool:
    try:
        return login(port, payload, cert, key) == b""
    except (ConnectionResetError, BrokenPipeError, ssl.SSLError, socket.timeout):
        return True


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uz-cert-login-") as tmp_name:
        tmp = Path(tmp_name)
        db_path = tmp / "accounts.db"
        server_cert, server_key = tmp / "server.crt", tmp / "server.key"
        client_cert, client_key = tmp / "client.crt", tmp / "client.key"
        other_cert, other_key = tmp / "other.crt", tmp / "other.key"
        expired_cert, expired_key = tmp / "expired.crt", tmp / "expired.key"
        make_cert(server_cert, server_key, "localhost")
        make_uzenet_client_cert(client_cert, client_key)
        make_uzenet_client_cert(other_cert, other_key)
        make_expired_client_cert(expired_cert, expired_key)
        create_accounts_db(db_path)

        port = choose_shared_tcp_udp_port()
        identity_port = choose_tcp_port()
        sidecar_port = choose_tcp_port()
        identity_binary, room_binary = compile_daemons(
            tmp, port, identity_port, sidecar_port, server_cert, server_key
        )

        env = os.environ.copy()
        env["UZENET_DB_PATH"] = str(db_path)
        env["UZENET_DEVICE_PEPPER"] = PEPPER
        identity = subprocess.Popen(
            [str(identity_binary)], env=env, stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True,
        )
        room: subprocess.Popen[str] | None = None
        try:
            wait_for_tcp(identity_port, identity)
            room = subprocess.Popen(
                [str(room_binary)], stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, text=True,
            )
            wait_for_tcp(port, room)

            # Existing TLS client without a certificate still uses the device code.
            assert login(port, CODE + probe()) == bytes((0x36, 0, 0xFF))

            # First authenticated use with a certificate binds key -> device code.
            assert login(port, CODE + probe(), client_cert, client_key) == bytes((0x36, 0, 0xFF))
            with sqlite3.connect(db_path) as db:
                rows = db.execute(
                    "SELECT device_code_id,length(pubkey_sha256) FROM device_certificates"
                ).fetchall()
                events = [row[0] for row in db.execute(
                    "SELECT event FROM audit_log WHERE event LIKE 'device.certificate_%'"
                )]
            assert rows == [(1, 32)]
            assert "device.certificate_associated" in events

            # Device identity is opt-in, reflects the actual authenticated TLS
            # peer, echoes the entire challenge, and leaves the login usable.
            with tls_connect(port, client_cert, client_key) as device:
                nonce=b"\x00\x39\xFFUNID!"
                assert len(nonce)==8
                device.sendall(b"\x39"+nonce[:3]); device.sendall(nonce[3:])
                data=bytearray()
                while b"UZID1" not in data or len(data)-data.index(b"UZID1")<45:
                    chunk=device.recv(256); assert chunk; data.extend(chunk)
                at=data.index(b"UZID1"); identity_reply=bytes(data[at:at+45])
                der=subprocess.check_output(["openssl","x509","-in",str(client_cert),"-pubkey","-noout"])
                spki=subprocess.run(["openssl","pkey","-pubin","-outform","DER"],input=der,stdout=subprocess.PIPE,check=True).stdout
                assert identity_reply==b"UZID1"+nonce+hashlib.sha256(spki).digest()
                device.sendall(probe()); answer=bytearray()
                while b"\x36\x00\xFF" not in answer:
                    chunk=device.recv(64); assert chunk; answer.extend(chunk)
            assert rejected(port, b"\x39abcdefgh", other_cert, other_key)
            assert rejected(port, b"\x39abcdefgh")

            # Tiny-client idle contract: after certificate authentication Room
            # advertises only the fixed four-byte ownership beacon.  Before a
            # game is identified both masks are zero; after MEGABMBR joins, the
            # network and local masks describe the connected/owned fixed slots.
            with tls_connect(port, client_cert, client_key) as mb:
                assert mb.recv(4) == b"!M\x00\x00"
                mb_probe = (bytes((0x20,)) + b"MEGABMBR" +
                            bytes((0x26,0,0,0x35,0xBB)))
                mb.sendall(mb_probe)
                own = mb.recv(4)
                assert own[:2] == b"!M" and own[2] and own[3]
                assert (own[3] & (own[3]-1)) == 0
                assert (own[3] & own[2]) == own[3]
                # Names are opt-in and individually bounded.  Room gets the
                # authenticated account display name from Identity only when asked.
                mb.sendall(bytes((0x22, 0, 13)))
                nslot, nwidth, ndata = recv_player_name(mb)
                assert nslot == 0 and nwidth == 13
                assert ndata.rstrip() == b"Certificate P"
                mb.sendall(bytes((0x22, 0, 7)))
                nslot, nwidth, ndata = recv_player_name(mb)
                assert nslot == 0 and nwidth == 7 and ndata.rstrip() == b"CERTP7"
                mb.sendall(bytes((0x22, 0, 4)))
                nslot, nwidth, ndata = recv_player_name(mb)
                assert nslot == 0 and nwidth == 4 and ndata.rstrip() == b"CP1"
                # The lobby parser also accepts fragmented identity requests.
                lobby_nonce=b"LOBBYID1"
                mb.sendall(b"\x39"+lobby_nonce[:2]); mb.sendall(lobby_nonce[2:])
                reply=bytearray()
                while len(reply)<45:
                    chunk=mb.recv(45-len(reply)); assert chunk
                    reply.extend(chunk)
                assert bytes(reply)==b"UZID1"+lobby_nonce+hashlib.sha256(spki).digest()


            # Provisioning V2 clients boot into saved mutual-TLS passthrough. A
            # one-byte LINK_PING is enough to prove the saved link before the ROM
            # sends its normal certificate-only Room probe on the same socket.
            assert ping_then_login(port, client_cert, client_key) == (bytes((0x38,)), bytes((0x36, 0, 0xFF)))

            # TLS 1.2 session resumption with client certificate must reuse the
            # session (skipping RSA/ECDSA client signing) and still authenticate
            # the pinned client public key.
            rctx = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
            rctx.minimum_version = ssl.TLSVersion.TLSv1_2
            rctx.maximum_version = ssl.TLSVersion.TLSv1_2
            rctx.check_hostname = False
            rctx.verify_mode = ssl.CERT_NONE
            rctx.load_cert_chain(certfile=str(client_cert), keyfile=str(client_key))
            with socket.create_connection(("127.0.0.1", port), timeout=5.0) as raw1:
                with rctx.wrap_socket(raw1) as s1:
                    s1.settimeout(5.0)
                    s1.sendall(bytes((0x37,)))
                    assert s1.recv(1) == bytes((0x38,))
                    saved_session = s1.session
                    assert saved_session is not None
            with socket.create_connection(("127.0.0.1", port), timeout=5.0) as raw2:
                with rctx.wrap_socket(raw2, session=saved_session) as s2:
                    s2.settimeout(5.0)
                    assert s2.session_reused, "expected TLS 1.2 session resumption on Room server"
                    s2.sendall(bytes((0x37,)) + probe())
                    reply = bytearray()
                    while len(reply) < 4:
                        chunk = s2.recv(4 - len(reply))
                        assert chunk
                        reply.extend(chunk)
                    assert bytes(reply) == bytes((0x38, 0x36, 0, 0xFF))

            # Direct certificate-only probing remains valid on an already-open link.
            assert login(port, probe(), client_cert, client_key) == bytes((0x36, 0, 0xFF))
            with sqlite3.connect(db_path) as db:
                events = [row[0] for row in db.execute(
                    "SELECT event FROM audit_log WHERE event LIKE 'device.certificate_%'"
                )]
            assert "device.certificate_login" in events

            # A certificate client that asks one control question and hangs up
            # (the Doom bot discovery poll) is a normal close, not a failed login.
            def failed_logins() -> int:
                time.sleep(0.3)
                with sqlite3.connect(db_path) as db:
                    return db.execute(
                        "SELECT count(*) FROM audit_log WHERE event='room.login_failed'"
                    ).fetchone()[0]

            before = failed_logins()
            for _ in range(3):
                with tls_connect(port, client_cert, client_key) as poll:
                    poll.sendall(b"\x7c")
                    header = bytearray()
                    while len(header) < 8:
                        chunk = poll.recv(8 - len(header)); assert chunk
                        header.extend(chunk)
                    assert bytes(header[:4]) == b"UNBT"
            assert failed_logins() == before, "bot poll counted as a failed login"
            # Real failures are still counted.
            assert rejected(port, probe(), other_cert, other_key)
            assert failed_logins() == before + 1


            # An expired self-signed certificate is no longer treated as an enrolled
            # credential even though Room deliberately ignores CA-chain trust.
            assert rejected(port, probe(), expired_cert, expired_key)

            # Guest stays guest even if the ESP has a provisioned certificate.
            assert login(port, b"00000000" + probe(), client_cert, client_key) == bytes((0x36, 0, 0xFF))

            # An unassociated key cannot skip the code or replace an existing key.
            assert rejected(port, probe(), other_cert, other_key)
            assert rejected(port, CODE + probe(), other_cert, other_key)

            # Revoking the original device code also revokes certificate-only login.
            with sqlite3.connect(db_path) as db:
                db.execute(
                    "UPDATE device_codes SET revoked_at=? WHERE id=1", (int(time.time()),)
                )
                db.commit()
            assert rejected(port, probe(), client_cert, client_key)
            assert rejected(port, CODE + probe())
        finally:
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

    print("PASS: TLS certificate bind, V2 raw-link ping/probe, legacy fallback, and revocation")


if __name__ == "__main__":
    main()
