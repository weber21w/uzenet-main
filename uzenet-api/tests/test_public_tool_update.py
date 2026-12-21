"""Real verified TLS without accounts, plus bounded public-update requests."""
import hashlib
import importlib.util
import os
from pathlib import Path
import socket
import sqlite3
import ssl
import struct
import sys
import tempfile
import threading
from unittest.mock import patch
import zlib

API = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(API))
from account_store import AccountStore
from enrollment_ca import create
from runtime_ca import create as create_runtime
import public_tool_update as update
from enroll_protocol import HEALTH_REQUEST, HEALTH_REPLY


def run(root, enroll_server=API / "uzenet-enroll-server.py", ipv6=False):
    database = root / "accounts.db"
    store = AccountStore(str(database), "public-tool-test-pepper-with-32-characters", scrypt_n=1024)
    store.initialize()
    roms = root / "roms"
    roms.mkdir()
    image = bytearray(b"\xff" * update.TOTAL)
    image[:8] = b"UZEBOX\x01\x00"
    image[8:12] = (256).to_bytes(4, "little")
    image[0x195:0x199] = (update.TOTAL-61952).to_bytes(4, "little")
    image[0x14e:0x152] = zlib.crc32(image[512:768]).to_bytes(4, "little")
    (roms / "tool.uze").write_bytes(image)
    sha = hashlib.sha256(image).hexdigest()
    with store.connect() as db:
        db.execute("INSERT INTO official_roms(room_rom_id,build,title,file_name,stored_name,file_size,sha256,created_at,updated_at) VALUES(?,?,?,?,?,?,?,?,?)",
                   ("UNTOOL00", 7, "UzeNet Tool", "UN_TOOL.UZE", "tool.uze", len(image), sha, 0, 0))
        # A different published title must never enter this public endpoint.
        db.execute("INSERT INTO official_roms(room_rom_id,build,title,file_name,stored_name,file_size,sha256,created_at,updated_at) VALUES(?,?,?,?,?,?,?,?,?)",
                   ("OTHERROM", 1, "Other", "OTHER.UZE", "other.uze", len(image), sha, 0, 0))
        # Deliberately exhausted signup limits must not block tool downloads.
        db.execute("INSERT INTO rate_limits VALUES('enroll-ip','127.0.0.1',strftime('%s','now'),900)")
        before = {table: db.execute(f"SELECT * FROM {table}").fetchall() for table in
                  ("users", "device_certificates", "account_invites", "rate_limits")}
    tls = root / "tls"
    runtime = root / "runtime"
    create_runtime(runtime, "localhost", ca_days=30, server_days=30)
    create(tls, "localhost", days=30, runtime_ca=runtime / "runtime-ca.crt")
    env = {"UZENET_DB_PATH": str(database), "UZENET_ROM_DIR": str(roms),
           "UZENET_DEVICE_PEPPER": "public-tool-test-pepper-with-32-characters", "UZENET_SCRYPT_N": "1024",
           "UZENET_GUEST_REGISTRATION": "0"}
    spec = importlib.util.spec_from_file_location("public_update_enroll_test", enroll_server)
    with patch.dict(os.environ, env):
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        module.STORE = store
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(tls / "enroll-server.crt", tls / "enroll-server.key")
        server_class = module.TLSServer
        if ipv6:
            class IPv6Server(module.TLSServer):
                address_family = socket.AF_INET6
            server_class = IPv6Server
        server = server_class(("::1" if ipv6 else "127.0.0.1", 0), module.Handler, context)
        worker = threading.Thread(target=server.serve_forever, daemon=True)
        worker.start()
        client = ssl.create_default_context(cafile=str(tls / "enroll-ca.crt"))
        # No client key/certificate is loaded.
        def connect(tool="UNTOOL00", ready=True):
            sock = client.wrap_socket(socket.create_connection(server.server_address[:2], timeout=3), server_hostname="localhost")
            sock.sendall(f"UZTOOL1 {tool}\n".encode())
            if ready:
                assert update.exact(sock, 11) == b"UZTOOL1 OK\n"
            return sock
        def request(sock, payload):
            update.packet(sock, payload)
        def response(sock):
            kind, n = update.exact(sock, 2)
            assert kind == 0xf5
            return update.exact(sock, n)
        def manifest(tool="UNTOOL00"):
            with client.wrap_socket(socket.create_connection(server.server_address[:2], timeout=3), server_hostname="localhost") as sock:
                sock.sendall(f"UZTOOLVER1 {tool}\n".encode())
                data = bytearray()
                while True:
                    part = sock.recv(64)
                    if not part:return bytes(data)
                    data.extend(part)
        try:
            with client.wrap_socket(socket.create_connection(server.server_address[:2], timeout=3), server_hostname="localhost") as sock:
                sock.sendall((HEALTH_REQUEST+'\n').encode('ascii'))
                assert update.exact(sock,len(HEALTH_REPLY))==HEALTH_REPLY
                assert sock.recv(1)==b''
            with store.connect() as db:
                for table,rows in before.items():
                    assert db.execute(f"SELECT * FROM {table}").fetchall()==rows,table
            assert manifest() == b"UZVER001UNTOOL00" + struct.pack("<III",7,len(image),zlib.crc32(image))
            assert not manifest("OTHERROM")
            with connect() as sock:
                sock.sendall(b"\x37")
                assert update.exact(sock, 1) == b"\x38"
                request(sock, b"\x02")
                entry = response(sock)
                assert entry[4:12] == b"UNTOOL00"
                assert struct.unpack_from("<III", entry, 12) == (7, len(image), zlib.crc32(image))
                assert response(sock) == b"L\x01\x00"
                # Normal windows, end boundary and pacing contract.
                sleeps = []
                with patch.object(update.time, "sleep", sleeps.append):
                    for offset, count in ((0, 16384), (update.ACTIVE-512, 512)):
                        request(sock, b"\x03UNTOOL00" + struct.pack("<IIII", 7, offset, count, 6000))
                        received = bytearray()
                        while True:
                            frame = response(sock)
                            if frame[:1] == b"W":
                                assert struct.unpack_from("<I", frame, 1)[0] == offset+count
                                break
                            assert frame[:1] == b"D" and len(frame) == frame[5]+6
                            assert struct.unpack_from("<I", frame, 1)[0] == offset+len(received)
                            received.extend(frame[6:])
                        assert received == image[offset:offset+count]
                assert sleeps and all(delay > 0 for delay in sleeps)
                # Fast cmd=4: 32 KiB window, 240-byte chunks, 18000 B/s.
                sleeps.clear()
                with patch.object(update.time, "sleep", sleeps.append):
                    request(sock, b"\x04UNTOOL00" + struct.pack("<IIII", 7, 0, 32768, 18000))
                    received = bytearray()
                    max_chunk = 0
                    while True:
                        frame = response(sock)
                        if frame[:1] == b"W":
                            assert struct.unpack_from("<I", frame, 1)[0] == 32768
                            break
                        assert frame[:1] == b"D" and len(frame) == frame[5]+6 and 0 < frame[5] <= 240
                        max_chunk = max(max_chunk, frame[5])
                        assert struct.unpack_from("<I", frame, 1)[0] == len(received)
                        received.extend(frame[6:])
                    assert received == image[:32768] and max_chunk == 240
                assert sleeps and all(delay > 0 for delay in sleeps)
                with store.connect() as db:
                    db.execute("UPDATE official_roms SET published=0 WHERE room_rom_id='UNTOOL00'")
                assert not manifest()
                request(sock, b"\x02")
                assert response(sock).startswith(b"S\x01")
            with store.connect() as db:
                db.execute("UPDATE official_roms SET published=1 WHERE room_rom_id='UNTOOL00'")
            for tool in ("OTHERROM", "../tool", "UNTOOL00 extra"):
                with connect(tool, ready=False) as sock:
                    assert response(sock).startswith(b"S\x01")
            bad = [b"\x03OTHERROM"+struct.pack("<IIII", 7, 0, 64, 6000),
                   b"\x03UNTOOL00"+struct.pack("<IIII", 8, 0, 64, 6000),
                   b"\x03UNTOOL00"+struct.pack("<IIII", 7, update.ACTIVE, 64, 6000),
                   b"\x03UNTOOL00"+struct.pack("<IIII", 7, update.ACTIVE-1, 64, 6000),
                   b"\x03UNTOOL00"+struct.pack("<IIII", 7, 0, 65537, 6000),
                   b"\x03UNTOOL00"+struct.pack("<IIII", 7, 0, 64, 24001), b"\x01"]
            for command in bad:
                with connect() as sock:
                    request(sock, command)
                    assert response(sock).startswith(b"S\x01")
            # Corruption, symlinks and journals cannot be published accidentally.
            (roms / "tool.uze").write_bytes(image[:-1] + b"\x00")
            with connect(ready=False) as sock:
                assert response(sock).startswith(b"S\x01")
            (roms / "tool.uze").unlink()
            (roms / "tool.uze").symlink_to(root / "outside.uze")
            (root / "outside.uze").write_bytes(image)
            with connect(ready=False) as sock:
                assert response(sock).startswith(b"S\x01")
            with store.connect() as db:
                for table, rows in before.items():
                    assert db.execute(f"SELECT * FROM {table}").fetchall() == rows, table
        finally:
            server.shutdown()
            server.server_close()
            worker.join(3)


if __name__ == "__main__":
    events = []
    with patch.object(update.audit, "emit", side_effect=lambda event, **fields: events.append((event, fields))):
        with tempfile.TemporaryDirectory(prefix="uzenet-public-tool-") as temp:
            run(Path(temp))
        with tempfile.TemporaryDirectory(prefix="uzenet-public-tool-v6-") as temp:
            run(Path(temp), ipv6=True)
    assert any(event == "tool_update.window" and fields["bytes_out"] > 0 for event, fields in events)
    assert any(event == "tool_update.finished" and fields["status"] == "failed" for event, fields in events)
    assert all("duration_ms" in fields and "operation" in fields for event, fields in events if event == "tool_update.finished")
    print("PASS: verified TLS without a client certificate; official tool only; ranges, pacing, withdrawal and signup limits")
