#!/usr/bin/env python3
"""Shared match replays: upload, limits, fetching, expiry."""
from __future__ import annotations
import io, json, struct, sys, tempfile, time
from pathlib import Path

PROJECT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PROJECT))
from app import UzeNetApplication  # noqa: E402
from replays import HEADER_SIZE, ReplayStore  # noqa: E402


def replay(crc=0x69B24B1D, names=("HOSTA", "GUESTB"), version=b"v2026.12.13+1CC8F953", records=b"\x01\x03\x00\x00\x00\x00\x00\x00\x00\x00\xfe\x01\x00\x00\x00"):
    h = bytearray(HEADER_SIZE)
    h[0:8] = b"CUEXMRP\0"
    struct.pack_into("<II", h, 8, 1, HEADER_SIZE)
    h[16:16 + len(version)] = version
    struct.pack_into("<II", h, 48, crc, 65536)
    h[56:56 + 12] = b"BARBARIN.UZE"
    struct.pack_into("<III", h, 120, len(names), 1, 1765000000)
    for i, n in enumerate(names):
        h[136 + i * 16:136 + i * 16 + len(n)] = n.encode()
    return bytes(h) + records


def request(app, method, path, body=b"", ctype="application/octet-stream", cookie="", ip="192.0.2.10"):
    env = {"REQUEST_METHOD": method, "PATH_INFO": path, "QUERY_STRING": "", "REMOTE_ADDR": ip,
           "CONTENT_TYPE": ctype if body else "", "CONTENT_LENGTH": str(len(body)), "HTTP_COOKIE": cookie,
           "wsgi.input": io.BytesIO(body)}
    got = {}

    def start(status, headers):
        got["status"] = status
        got["headers"] = dict(headers)
    payload = b"".join(app(env, start))
    status = int(got["status"].split()[0])
    if got["headers"].get("Content-Type", "").startswith("application/json"):
        return status, json.loads(payload)
    return status, payload


with tempfile.TemporaryDirectory(prefix="uzenet-replays-") as td:
    root = Path(td)
    app = UzeNetApplication({
        "UZENET_DB_PATH": str(root / "accounts.db"), "UZENET_DEVICE_PEPPER": "replay-test-pepper-abcdefghijklmnopqrstuvwxyz",
        "UZENET_SESSION_SECRET": "replay-test-session-abcdefghijklmnopqrstuvwxyz", "UZENET_COOKIE_SECURE": "0",
        "UZENET_SCRYPT_N": "1024", "UZENET_ROM_DIR": str(root / "roms"), "UZENET_ROM_UPDATER_DIR": str(root / "rom-updater"),
        "UZENET_CERT_DOWNLOAD_DIR": str(root / "certs"), "UZENET_REPLAY_DIR": str(root / "replays"),
        "UZENET_REPLAY_MAX_BYTES": "65536", "UZENET_REPLAY_MAX_TOTAL_BYTES": str(40 * 1024),
        "UZENET_REPLAY_UPLOADS_PER_HOUR": "5"})

    # An anonymous upload: a link, what the header says, an expiry in 90 days.
    blob = replay()
    status, meta = request(app, "POST", "/api/replays", blob)
    assert status == 201, (status, meta)
    rid = meta["id"]
    assert ReplayStore.valid_id(rid) and meta["url"] == "/emu_lobby/?replay=" + rid
    assert (meta["rom_crc"], meta["rom_name"], meta["players"]) == ("69B24B1D", "BARBARIN.UZE", ["HOSTA", "GUESTB"])
    assert meta["emu_version"] == "v2026.12.13+1CC8F953" and meta["size"] == len(blob)
    assert 89 * 86400 < meta["expires_at"] - time.time() <= 90 * 86400
    status, got = request(app, "GET", "/api/replays/" + rid)
    assert status == 200 and got["id"] == rid and "uploader_id" not in got
    status, data = request(app, "GET", "/api/replays/" + rid + "/file")
    assert status == 200 and data == blob

    # Not found, bad ids, other paths.
    for path in ("/api/replays/aaaaaaaaaa", "/api/replays/../../etc", "/api/replays/" + rid + "/other", "/api/replays/" + rid + "/file/x"):
        assert request(app, "GET", path)[0] == 404, path

    # Only replays, only as octet-stream, only so big. (Refused uploads count
    # towards the hourly limit too, so these come from an address of their own.)
    other = "192.0.2.99"
    assert request(app, "POST", "/api/replays", blob, ctype="text/plain", ip=other)[0] == 400
    assert request(app, "POST", "/api/replays", b"not a replay" * 500, ip=other)[0] == 400
    assert request(app, "POST", "/api/replays", replay()[:HEADER_SIZE], ip=other)[0] == 400       # header only
    bad = bytearray(replay()); bad[8] = 2
    assert request(app, "POST", "/api/replays", bytes(bad), ip=other)[0] == 400                    # another format version
    assert request(app, "POST", "/api/replays", replay(names=()), ip=other)[0] == 400              # no players
    assert request(app, "POST", "/api/replays", replay() + bytes(70000), ip=other)[0] == 413

    # Five an hour from one address; others still can.
    for _ in range(4):
        assert request(app, "POST", "/api/replays", blob)[0] == 201
    status, err = request(app, "POST", "/api/replays", blob)
    assert status == 429, (status, err)
    assert request(app, "POST", "/api/replays", blob, ip="192.0.2.11")[0] == 201

    # The store is full at 40 KB (eight replays of 4.5 KB fill it): refused, 507.
    n = 0
    while True:
        status, _ = request(app, "POST", "/api/replays", blob, ip=f"198.51.100.{n}")
        n += 1
        if status != 201:
            break
    assert status == 507 and n < 10

    # Expired replays are gone, and their room is free again.
    store = app.replays
    later = time.time() + 91 * 86400
    assert store.get(rid, now=later) is None
    assert store.prune(now=later) == 0 and not list((root / "replays").iterdir())

    # Signed in: kept, no expiry.
    uid, _ = app.store.register("Replay_Fan", "replay-fan-password-123", None)
    cookie = app._session_cookie(uid)[1].split(";", 1)[0]
    status, meta = request(app, "POST", "/api/replays", blob, cookie=cookie, ip="203.0.113.5")
    assert status == 201 and meta["expires_at"] is None
    assert store.get(meta["id"], now=later) is not None

print("replay API tests: PASS")
