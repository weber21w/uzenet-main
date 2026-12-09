#!/usr/bin/env python3
from __future__ import annotations

import binascii
import json
import os
from pathlib import Path
import socket
import sqlite3
import struct
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
TUNNEL = 5
UID = 37
PADDED = 61952
DEPENDENCY = 8192
TRANSFER = PADDED + DEPENDENCY


def make_uze(program: bytes, dependency: bytes = b"") -> bytes:
    header = bytearray(512)
    header[:6] = b"UZEBOX"
    struct.pack_into("<I", header, 8, len(program))
    if dependency:
        struct.pack_into("<I", header, 0x195, len(dependency))
        prefix = bytes(header) + program
        return prefix + b"\xff" * (PADDED - len(prefix)) + dependency
    return bytes(header) + program


def svc_send(sock: socket.socket, payload: bytes, tunnel: int = TUNNEL) -> None:
    sock.sendall(struct.pack("!HBH", UID, tunnel, len(payload)) + payload)


def recv_exact(sock: socket.socket, count: int) -> bytes:
    data = bytearray()
    while len(data) < count:
        chunk = sock.recv(count - len(data))
        if not chunk:
            raise RuntimeError("sidecar disconnected")
        data.extend(chunk)
    return bytes(data)


def svc_recv(sock: socket.socket) -> tuple[int, int, bytes]:
    uid, tunnel, length = struct.unpack("!HBH", recv_exact(sock, 5))
    return uid, tunnel, recv_exact(sock, length)


def wait_status(path: Path, predicate, timeout: float = 4.0):
    deadline = time.time() + timeout
    while time.time() < deadline:
        try:
            value = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            time.sleep(0.05)
            continue
        if predicate(value):
            return value
        time.sleep(0.05)
    raise AssertionError(f"timed out waiting for updater status {path}")


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-rom-sidecar-") as temp_name:
        temp = Path(temp_name)
        db_path = temp / "accounts.db"
        rom_dir = temp / "roms"
        rom_dir.mkdir()
        sock_path = temp / "room.sock"
        status_path = temp / "roms-status.json"

        program = bytes((i * 17 + 3) & 0xFF for i in range(12345))
        dependency = bytes((i * 29 + 11) & 0xFF for i in range(DEPENDENCY))
        short_uze = make_uze(program, dependency)
        stored = "rom-radio.uze"
        (rom_dir / stored).write_bytes(short_uze)
        padded = short_uze
        assert len(padded) == TRANSFER and TRANSFER > 0xFFFF
        padded_crc = binascii.crc32(padded) & 0xFFFFFFFF

        (rom_dir / "web-only.hex").write_text(":00000001FF\n", encoding="ascii")
        (rom_dir / "hidden.uze").write_bytes(short_uze)
        with sqlite3.connect(db_path) as db:
            db.executescript(
                """
                CREATE TABLE official_roms(
                    id INTEGER PRIMARY KEY,
                    room_rom_id TEXT NOT NULL UNIQUE,
                    build INTEGER NOT NULL,
                    title TEXT NOT NULL,
                    version TEXT NOT NULL,
                    description TEXT NOT NULL,
                    file_name TEXT NOT NULL,
                    stored_name TEXT NOT NULL,
                    file_size INTEGER NOT NULL,
                    sha256 TEXT NOT NULL,
                    published INTEGER NOT NULL DEFAULT 1,
                    updated_at INTEGER NOT NULL
                );
                """
            )
            db.execute(
                "INSERT INTO official_roms VALUES(1,?,?,?,?,?,?,?,?,?,?,?)",
                (
                    "UZRADIO1", 42, "R" * 32, "", "", "UZRADIO1.UZE",
                    stored, len(short_uze), "0" * 64, 1, 1,
                ),
            )
            db.execute(
                "INSERT INTO official_roms VALUES(2,?,?,?,?,?,?,?,?,?,?,?)",
                (
                    "WEBONLY1", 9, "Web only", "v9", "", "WEBONLY.HEX",
                    "web-only.hex", len(":00000001FF\n"), "0" * 64, 1, 1,
                ),
            )
            db.execute(
                "INSERT INTO official_roms VALUES(3,?,?,?,?,?,?,?,?,?,?,?)",
                (
                    "HIDDEN01", 99, "Hidden", "v99", "", "HIDDEN.UZE",
                    "hidden.uze", len(short_uze), "0" * 64, 0, 1,
                ),
            )

        listener = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        listener.bind(str(sock_path))
        listener.listen(1)
        listener.settimeout(5)
        env = os.environ.copy()
        env.update(
            UZENET_ROOM_SOCKET=str(sock_path),
            UZENET_DB_PATH=str(db_path),
            UZENET_ROM_DIR=str(rom_dir),
            UZENET_ROMS_STATUS_PATH=str(status_path),
            UZENET_ROMS_CHUNK_DELAY_NS="0",
        )
        process = subprocess.Popen(
            [str(ROOT / "uzenet-roms-server")], env=env,
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        try:
            conn, _ = listener.accept()
            conn.settimeout(5)

            # Compact running-ROM check uses the same exact 8-byte Room identity.
            svc_send(conn, bytes((1,)) + b"UZRADIO1" + struct.pack("<I", 41))
            uid, tunnel, payload = svc_recv(conn)
            assert (uid, tunnel) == (UID, TUNNEL)
            assert payload == b"C\x02" + struct.pack("<I", 42)

            svc_send(conn, bytes((1,)) + b"UZRADIO1" + struct.pack("<I", 42))
            assert svc_recv(conn)[2] == b"C\x01" + struct.pack("<I", 42)

            svc_send(conn, bytes((1,)) + b"UZRADIO1" + struct.pack("<I", 43))
            assert svc_recv(conn)[2] == b"C\x03" + struct.pack("<I", 42)

            svc_send(conn, bytes((1,)) + b"MISSING1" + struct.pack("<I", 1))
            assert svc_recv(conn)[2] == b"C\x00\x00\x00\x00\x00"

            # Unpublished UZE releases are intentionally invisible to running clients.
            svc_send(conn, bytes((1,)) + b"HIDDEN01" + struct.pack("<I", 1))
            assert svc_recv(conn)[2] == b"C\x00\x00\x00\x00\x00"

            status = wait_status(
                status_path,
                lambda value: value.get("service") == "roms" and
                value.get("room_connected") is True and
                len(value.get("checks", [])) >= 2,
            )
            assert status["schema"] == 1
            by_id = {item["room_rom_id"]: item for item in status["checks"]}
            assert by_id["UZRADIO1"]["client_build"] == 43
            assert by_id["UZRADIO1"]["official_build"] == 42
            assert by_id["UZRADIO1"]["result"] == "local_newer"
            assert by_id["MISSING1"]["official_build"] == 0
            assert by_id["MISSING1"]["result"] == "missing"
            assert status["checks_total"] >= 4

            # Compact one-byte catalog command is the preferred UzeSpy path.
            # Catalog comes directly from official_roms; web-only HEX/BIN entries
            # are deliberately omitted from the bootloader-compatible updater.
            svc_send(conn, b"\x02")
            entries = []
            while True:
                payload = svc_recv(conn)[2]
                if payload[:1] == b"L":
                    assert payload == b"L\x01\x00"
                    break
                assert payload[:1] == b"E"
                entries.append(payload)
            assert len(entries) == 1
            entry = entries[0]
            # V2 added two size bytes: maximum E payload is 25+12+32=69,
            # exceeding the old 67-byte stack buffer.
            assert len(entry) == 70 and entry[24:26] == bytes((12, 32))
            assert entry[26:] == b"UZRADIO1.UZE" + b"R" * 32
            assert entry[4:12] == b"UZRADIO1"
            assert struct.unpack_from("<I", entry, 12)[0] == 42
            assert struct.unpack_from("<I", entry, 16)[0] == TRANSFER
            assert struct.unpack_from("<I", entry, 20)[0] == padded_crc
            assert entry[3] & 0x02  # dependency-bearing transfer

            # Compact binary GET avoids decimal formatting and command strings on AVR.
            # Its image comes from the web/admin-owned file and is padded on the fly.
            svc_send(conn, b"\x03UZRADIO1" + struct.pack("<IIII", 42, 0, 65536, 40000))
            rebuilt = bytearray(TRANSFER)
            saw_info = False
            done = None
            while done is None:
                payload = svc_recv(conn)[2]
                if payload[:1] == b"S":
                    assert payload[1] == 0
                    saw_info = True
                elif payload[:1] == b"D":
                    off = struct.unpack_from("<I", payload, 1)[0]
                    n = payload[5]
                    assert len(payload) == 6 + n
                    rebuilt[off:off+n] = payload[6:]
                elif payload[:1] == b"W":
                    next_offset = struct.unpack_from("<I", payload, 1)[0]
                    svc_send(conn, b"\x03UZRADIO1" + struct.pack("<IIII", 42, next_offset, 65536, 40000))
                elif payload[:1] == b"Z":
                    done = payload
                else:
                    raise AssertionError(f"unexpected updater payload {payload[:8]!r}")
            assert saw_info
            assert bytes(rebuilt) == padded
            assert struct.unpack_from("<I", done, 1)[0] == TRANSFER
            assert struct.unpack_from("<I", done, 5)[0] == padded_crc

            # A receiver can commit slow SD writes between bounded requests.
            ranged=bytearray()
            for start in range(0,TRANSFER,65536):
                svc_send(conn,b"\x03UZRADIO1"+struct.pack("<IIII",42,start,65536,40000))
                next_offset=start
                while True:
                    payload=svc_recv(conn)[2]
                    if payload[:1]==b'S': assert payload[1]==0
                    elif payload[:1]==b'D':
                        assert struct.unpack_from('<I',payload,1)[0]==next_offset
                        assert 0<payload[5]<=64 and len(payload)==payload[5]+6
                        ranged.extend(payload[6:]);next_offset+=payload[5]
                    elif payload[:1]==b'W':
                        assert len(payload)==5 and next_offset==start+65536
                        assert struct.unpack_from('<I',payload,1)[0]==next_offset
                        break
                    elif payload[:1]==b'Z':
                        assert next_offset==TRANSFER
                        assert struct.unpack_from('<II',payload,1)==(TRANSFER,padded_crc)
                        break
                    else: raise AssertionError(payload)
            assert bytes(ranged)==padded
            for offset,length in ((0,0),(0,65537),(TRANSFER,1),(0xffffffff,2)):
                svc_send(conn,b"\x03UZRADIO1"+struct.pack('<IIII',42,offset,length,40000))
                payload=svc_recv(conn)[2]
                assert payload[:2]==b'S\x01',payload

            # The receiver grants exactly one window; the server must stop there.
            begin = time.monotonic()
            svc_send(conn,b"\x03UZRADIO1"+struct.pack('<IIII',42,0,1024,1000))
            received = bytearray()
            while True:
                payload = svc_recv(conn)[2]
                if payload[:1] == b'S': assert payload[1] == 0
                elif payload[:1] == b'D':
                    assert struct.unpack_from('<I',payload,1)[0] == len(received)
                    received.extend(payload[6:])
                else:
                    assert payload == b'W' + struct.pack('<I',1024)
                    break
            assert received == padded[:1024]
            assert time.monotonic() - begin >= 1.0
            conn.settimeout(0.1)
            try:
                svc_recv(conn)
                raise AssertionError('server exceeded granted window')
            except socket.timeout:
                pass
            finally:
                conn.settimeout(5)
            # Zero uses the simple-client default in the same request format.
            svc_send(conn,b"\x03UZRADIO1"+struct.pack('<IIII',42,0,64,0))
            assert svc_recv(conn)[2][:2] == b'S\x00'
            assert svc_recv(conn)[2] == b'D'+struct.pack('<I',0)+bytes([64])+padded[:64]
            assert svc_recv(conn)[2] == b'W'+struct.pack('<I',64)
            for rate in (999,40001,0xffffffff):
                svc_send(conn,b"\x03UZRADIO1"+struct.pack('<IIII',42,0,1024,rate))
                assert svc_recv(conn)[2][:2] == b'S\x01'
            for request in (b"\x03UZRADIO1"+struct.pack('<I',42),
                            b"\x03UZRADIO1"+struct.pack('<III',42,0,1024)):
                svc_send(conn,request)
                assert svc_recv(conn)[2][:2] == b'S\x01'

            # 16-bit catalog indices, companion bytes, and explicit overflow.
            asset=b'asset data'*7
            (rom_dir/'asset.dat').write_bytes(asset)
            with sqlite3.connect(db_path) as db:
                db.execute('CREATE TABLE rom_files(id TEXT,build INTEGER,title TEXT,file_name TEXT,stored_name TEXT,file_size INTEGER,crc32 INTEGER)')
                db.executemany('INSERT INTO rom_files VALUES(?,?,?,?,?,?,?)',
                    [(f'F{i:07d}',1,f'File {i:04d}',f'F{i:07d}.DAT','asset.dat',len(asset),binascii.crc32(asset)) for i in range(511)])
            svc_send(conn,b'\x02')
            for index in range(512):
                payload=svc_recv(conn)[2]
                assert payload[:1]==b'E' and struct.unpack_from('<H',payload,1)[0]==index
            assert svc_recv(conn)[2]==b'L'+struct.pack('<H',512)
            svc_send(conn,b'\x03F0000510'+struct.pack('<IIII',1,0,65536,40000))
            got=bytearray()
            while True:
                payload=svc_recv(conn)[2]
                if payload[:1]==b'S':assert payload[1]==0
                elif payload[:1]==b'D':got.extend(payload[6:])
                else:
                    assert payload==b'Z'+struct.pack('<II',len(asset),binascii.crc32(asset))
                    break
            assert bytes(got)==asset
            with sqlite3.connect(db_path) as db:
                db.execute('INSERT INTO rom_files VALUES(?,?,?,?,?,?,?)',('OVERFLOW',1,'Overflow','OVERFLOW.DAT','asset.dat',len(asset),binascii.crc32(asset)))
            svc_send(conn,b'\x02');assert svc_recv(conn)[2][:2]==b'S\x01'

            print("PASS: official SQLite ROM catalog, 32-bit dependency-aware tunnel-5 updater, and fixed transfer")
        finally:
            process.terminate()
            try:
                process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                process.kill(); process.wait(timeout=3)
            listener.close()


if __name__ == "__main__":
    main()
