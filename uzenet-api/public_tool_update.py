"""Certificate-free, server-authenticated UNTool updates on enrollment TLS.

Only the selected, published official UNTool release is exposed. This is not
a Room login, general file server, or enrollment/guest registration request.
"""
from __future__ import annotations

from contextlib import closing
import hashlib
import os
from pathlib import Path
import socket
import sqlite3
import stat
import struct
import threading
import time
import zlib

import audit_client as audit

PREFIX = "UZTOOL1 "
VERSION_PREFIX = "UZTOOLVER1 "
FILES = {"UNTOOL00": "UN_TOOL.UZE", "UNTOOLC3": "UN_TLC3.UZE"}
IDS = set(FILES)
ACTIVE = 4256768
TOTAL = ACTIVE * 2 + 512
SLOTS = threading.BoundedSemaphore(4)


def current(database: str, tool_id: str):
    if tool_id not in IDS:
        raise ValueError("unsupported tool")
    uri = Path(database).resolve().as_uri() + "?mode=ro"
    with closing(sqlite3.connect(uri, uri=True, timeout=3)) as db:
        row = db.execute(
            "SELECT build,file_name,stored_name,file_size,sha256 FROM official_roms "
            "WHERE published=1 AND room_rom_id=?", (tool_id,)
        ).fetchone()
    if not row or not 0 < row[0] <= 0xffffffff or row[1] != FILES[tool_id] or row[3] != TOTAL:
        raise ValueError("no published tool")
    return row


def open_release(root: Path, row):
    name = row[2]
    if not name or name in (".", "..") or Path(name).name != name:
        raise ValueError("invalid release path")
    fd = os.open(root / name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    image = os.fdopen(fd, "rb")
    try:
        info = os.fstat(image.fileno())
        if not stat.S_ISREG(info.st_mode) or info.st_size != TOTAL:
            raise ValueError("invalid release file")
        header = image.read(512)
        program = int.from_bytes(header[8:12], "little")
        if (header[:8] != b"UZEBOX\x01\x00" or not 0 < program <= 61440 or
                int.from_bytes(header[0x195:0x199], "little") != TOTAL - 61952):
            raise ValueError("invalid tool image")
        image.seek(0)
        sha = hashlib.sha256()
        crc = 0
        for offset in range(0, TOTAL, 4096):
            data = image.read(min(4096, TOTAL - offset))
            if not data:
                raise ValueError("truncated release")
            sha.update(data)
            crc = zlib.crc32(data, crc)
            # Official releases must never distribute an active update journal.
            if offset + len(data) > ACTIVE and any(b != 255 for b in data[max(0, ACTIVE-offset):]):
                raise ValueError("nonempty update storage")
        image.seek(512)
        if zlib.crc32(image.read(program)) != int.from_bytes(header[0x14e:0x152], "little"):
            raise ValueError("invalid program CRC")
        if sha.hexdigest() != row[4]:
            raise ValueError("release SHA mismatch")
        return image, crc
    except BaseException:
        image.close()
        raise


def exact(sock, count):
    data = bytearray()
    while len(data) < count:
        part = sock.recv(count-len(data))
        if not part:
            raise EOFError
        data.extend(part)
    return bytes(data)


def packet(sock, payload):
    sock.sendall(bytes((0xf5, len(payload))) + payload)


def serve_version(sock, line: str, database: str, root: Path) -> None:
    """One small manifest derived from the selected official release."""
    if not SLOTS.acquire(blocking=False):
        return
    try:
        tool_id = line[len(VERSION_PREFIX):]
        row = current(database, tool_id)
        image, crc = open_release(root, row)
        image.close()
        sock.sendall(b"UZVER001" + tool_id.encode("ascii") + struct.pack("<III", row[0], TOTAL, crc))
        audit.emit("tool_update.checked", tool_id=tool_id, build=row[0])
    except (OSError, ValueError, sqlite3.Error):
        pass
    finally:
        SLOTS.release()


def serve(sock, line: str, database: str, root: Path) -> None:
    tool_id = line[len(PREFIX):]
    if not SLOTS.acquire(blocking=False):
        sock.sendall(b"UZTOOL1 BUSY\n")
        return
    started = time.monotonic()
    transferred = 0
    end_offset = 0
    status = "closed"
    reason = ""
    try:
        row = current(database, tool_id)
        image, crc = open_release(root, row)
        with image:
            sock.settimeout(45)
            # Small paced frames should not acquire Nagle/delayed-ACK stalls.
            sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            sock.sendall(b"UZTOOL1 OK\n")
            audit.emit("tool_update.connected", tool_id=tool_id, build=row[0])
            deadline = time.monotonic() + 7200
            for _ in range(4096):
                if time.monotonic() >= deadline:
                    status, reason = "failed", "session deadline"
                    break
                kind = exact(sock, 1)[0]
                if kind == 0x37:
                    sock.sendall(b"\x38")
                    continue
                if kind in (0xff, 0xfe):
                    continue
                if kind != 0xf5:
                    raise ValueError("unsupported channel")
                n = exact(sock, 1)[0]
                if n not in (1, 25):
                    raise ValueError("unsupported command length")
                command = exact(sock, n)
                # Withdrawal/replacement takes effect on the next request.
                if current(database, tool_id) != row:
                    raise ValueError("release changed")
                if command == b"\x02":
                    label = b"UzeNet Tool"
                    entry = (b"E\x01\x00\x01" + tool_id.encode("ascii") +
                             struct.pack("<III", row[0], TOTAL, crc) +
                             bytes((11, len(label))) + b"UN_TOOL.UZE" + label)
                    packet(sock, entry)
                    packet(sock, b"L\x01\x00")
                elif command[0] in (3, 4) and len(command) == 25:
                    build, offset, length, rate = struct.unpack_from("<IIII", command, 9)
                    if (command[1:9] != tool_id.encode("ascii") or build != row[0] or
                            not 0 < length <= 65536 or offset >= ACTIVE or
                            length > ACTIVE-offset or not 0 < rate <= 24000):
                        raise ValueError("invalid download range")
                    chunk = 240 if command[0] == 4 else 64
                    image.seek(offset)
                    start = time.monotonic()
                    for done in range(0, length, chunk):
                        data = image.read(min(chunk, length-done))
                        if len(data) != min(chunk, length-done):
                            raise ValueError("truncated release")
                        packet(sock, b"D" + struct.pack("<I", offset+done) + bytes((len(data),)) + data)
                        transferred += len(data)
                        end_offset = offset + done + len(data)
                        delay = start + (done+len(data))/rate - time.monotonic()
                        if delay > 0:
                            time.sleep(delay)
                    packet(sock, b"W" + struct.pack("<I", offset+length))
                    audit.emit("tool_update.window", rom_id=tool_id, build=row[0],
                               bytes_out=length, operation=str(offset+length))
                    if end_offset == ACTIVE:
                        status = "sent"
                else:
                    raise ValueError("unsupported command")
    except (OSError, EOFError, ValueError, sqlite3.Error) as error:
        status = ("sent" if end_offset == ACTIVE else "closed") if isinstance(error, EOFError) else "failed"
        reason = type(error).__name__
        # A bounded protocol error, with no filesystem/database details.
        try:
            packet(sock, b"S\x01UPDATE UNAVAILABLE")
        except OSError:
            pass
    finally:
        audit.emit("tool_update.finished", rom_id=tool_id, status=status, reason=reason,
                   bytes_out=transferred, operation=str(end_offset),
                   duration_ms=int((time.monotonic()-started)*1000))
        SLOTS.release()
