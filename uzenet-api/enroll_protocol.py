from __future__ import annotations

import struct

REQUEST_PREFIX = "UZENROLL2 "
# Read-only, credential-free application acknowledgement after verified TLS.
HEALTH_REQUEST = "UZHEALTH1"
HEALTH_REPLY = b"UZHEALTH1 OK\n"
MAGIC = b"UZE2"
VERSION = 2
STATUS_OK = 0
STATUS_INVALID = 1
STATUS_EXPIRED = 2
STATUS_CONFLICT = 3
STATUS_UNAVAILABLE = 4
STATUS_SERVER = 5
# Optional UZPAIR2 extension; ordinary UZENROLL2 responses are unchanged.
STATUS_PAIR_STARTED = 6
STATUS_PAIR_PENDING = 7
HEADER = struct.Struct("<4sBBBBH")
MAX_DISPLAY = 13
MAX_RECOVERY = 32
MAX_CERT = 4096
MAX_MESSAGE = 80


def pack_success(display_name: str, recovery_code: str, certificate: bytes) -> bytes:
    name = display_name.encode("ascii")
    recovery = recovery_code.encode("ascii")
    if not (1 <= len(name) <= MAX_DISPLAY):
        raise ValueError("invalid display name length")
    if len(recovery) > MAX_RECOVERY:
        raise ValueError("invalid recovery code length")
    if not (1 <= len(certificate) <= MAX_CERT):
        raise ValueError("invalid certificate length")
    return HEADER.pack(MAGIC, VERSION, STATUS_OK, len(name), len(recovery), len(certificate)) + name + recovery + certificate


def pack_error(status: int, message: str) -> bytes:
    if status == STATUS_OK:
        raise ValueError("success status is not an error")
    raw = message.encode("ascii", "replace")[:MAX_MESSAGE]
    return HEADER.pack(MAGIC, VERSION, status, len(raw), 0, 0) + raw


def unpack_response(data: bytes) -> dict:
    if len(data) < HEADER.size:
        raise ValueError("truncated enrollment response")
    magic, version, status, name_len, recovery_len, cert_len = HEADER.unpack_from(data)
    if magic != MAGIC or version != VERSION:
        raise ValueError("invalid enrollment response")
    total = HEADER.size + name_len + recovery_len + cert_len
    if total != len(data):
        raise ValueError("invalid enrollment response length")
    offset = HEADER.size
    name = data[offset:offset+name_len].decode("ascii")
    offset += name_len
    recovery = data[offset:offset+recovery_len].decode("ascii")
    offset += recovery_len
    cert = data[offset:offset+cert_len]
    if status == STATUS_OK:
        if not name or not cert:
            raise ValueError("incomplete enrollment success response")
        return {"status": status, "display_name": name, "recovery_code": recovery, "certificate": cert}
    if recovery_len or cert_len:
        raise ValueError("invalid enrollment error response")
    return {"status": status, "message": name}
