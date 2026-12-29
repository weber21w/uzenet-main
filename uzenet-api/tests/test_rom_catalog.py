#!/usr/bin/env python3
from __future__ import annotations

import base64
import io
import json
from pathlib import Path
import tempfile
import zipfile
import zlib
from urllib.parse import urlparse
import sys

PROJECT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PROJECT))

from app import UzeNetApplication  # noqa: E402
from account_store import GUEST_GRANTABLE_PERMISSIONS, ValidationError  # noqa: E402


def request(application, method: str, target: str, body=None, cookie="", csrf="", extra_headers=None, consume: bool = True):
    parsed = urlparse(target)
    encoded = json.dumps(body).encode() if body is not None else b""
    environ = {
        "REQUEST_METHOD": method,
        "PATH_INFO": parsed.path,
        "QUERY_STRING": parsed.query,
        "REMOTE_ADDR": "192.0.2.44",
        "CONTENT_TYPE": "application/json" if body is not None else "",
        "CONTENT_LENGTH": str(len(encoded)),
        "HTTP_COOKIE": cookie,
        "HTTP_X_CSRF_TOKEN": csrf,
        "wsgi.input": io.BytesIO(encoded),
    }
    if extra_headers:
        environ.update(extra_headers)
    captured = {}

    def start_response(status, headers):
        captured["status"] = status
        captured["headers"] = {k.lower(): v for k, v in headers}

    result_iter = application(environ, start_response)
    payload = b"".join(result_iter) if consume else result_iter
    return int(captured["status"].split()[0]), captured["headers"], payload


def json_request(*args, **kwargs):
    status, headers, body = request(*args, **kwargs)
    return status, headers, json.loads(body or b"{}")


def session(application, user_id: int):
    cookie = application._session_cookie(user_id)[1].split(";", 1)[0]
    status, _, me = json_request(application, "GET", "/api/me", cookie=cookie)
    assert status == 200
    return cookie, me["csrf_token"]


def b64(data: bytes) -> str:
    return base64.b64encode(data).decode("ascii")

def make_uze(payload: bytes, room_rom_id: str | None = None, build: int | None = None, dependency: bytes = b"") -> bytes:
    if room_rom_id is not None or build is not None:
        assert room_rom_id is not None and build is not None
        payload += b"UZROMID1" + room_rom_id.encode("ascii") + int(build).to_bytes(4, "little")
    header = bytearray(512)
    header[:6] = b"UZEBOX"
    header[8:12] = len(payload).to_bytes(4, "little")
    header[334:338] = zlib.crc32(payload).to_bytes(4, "little")
    if dependency:
        header[0x195:0x199] = len(dependency).to_bytes(4, "little")
        prefix = bytes(header) + payload
        return prefix + b"\xff" * (61952 - len(prefix)) + dependency
    return bytes(header) + payload


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-rom-catalog-") as temp:
        root = Path(temp)
        app = UzeNetApplication(
            {
                "UZENET_DB_PATH": str(root / "accounts.db"),
                "UZENET_DEVICE_PEPPER": "rom-test-device-pepper-with-at-least-32-characters",
                "UZENET_SESSION_SECRET": "rom-test-session-secret-with-at-least-32-characters",
                "UZENET_COOKIE_SECURE": "0",
                "UZENET_SCRYPT_N": "1024",
                "UZENET_CERT_DOWNLOAD_DIR": str(root / "cert-downloads"),
                "UZENET_ROM_DIR": str(root / "roms"),
            }
        )
        assert app.rom_max_bytes == 256 * 1024 * 1024
        # The configured bound still applies at the exact byte boundary.
        original_limit = app.rom_max_bytes
        app.rom_max_bytes = 65536
        assert len(app._decode_rom_upload(b64(b"x" * 65536))) == 65536
        try:
            app._decode_rom_upload(b64(b"x" * 65537))
        except ValidationError:
            pass
        else:
            raise AssertionError("upload accepted one byte above the configured limit")
        app.rom_max_bytes = original_limit
        assert app.store.public_rom_downloads() is True
        assert request(app,"GET","/api/roms")[0]==200
        # Continue testing opt-out access controls with an explicit stored choice.
        with app.store.connect() as db:
            db.execute("INSERT INTO site_settings(key,value) VALUES('public_rom_downloads','0')")
        founder_id, _ = app.store.register("RomFounder", "rom-founder-password-123", None)
        user_id, _ = app.store.register("RomPlayer", "rom-player-password-123", None)
        blocked_id, _ = app.store.register("NoRoms", "blocked-rom-password-123", None)
        app.store.make_founder(founder_id)
        with app.store.connect() as db:
            db.execute("DELETE FROM user_permissions WHERE user_id=? AND permission IN ('roms.download','updater.use')", (blocked_id,))

        founder_cookie, founder_csrf = session(app, founder_id)
        user_cookie, _ = session(app, user_id)
        blocked_cookie, _ = session(app, blocked_id)

        status, _, result = json_request(app, "GET", "/api/admin/roms", cookie=user_cookie)
        assert status == 403 and "administrator" in result["error"].lower()
        status, _, result = json_request(app, "GET", "/api/roms", cookie=blocked_cookie)
        assert status == 403 and "rom" in result["error"].lower()

        invalid_uze = {
            "room_rom_id": "BADUZE01", "build": 1, "title": "Bad UZE",
            "version": "", "description": "", "file_name": "BAD.UZE",
            "file_base64": b64(b"not-a-uze"),
        }
        status, _, result = json_request(
            app, "POST", "/api/admin/roms", invalid_uze, founder_cookie, founder_csrf
        )
        assert status == 400 and ".uze" in result["error"].lower()

        # Dependency-bearing UZEs may exceed 64 KiB. Their dependency begins after
        # the fixed 60 KiB program slot and must exactly match dependencyLen.
        dep_blob = make_uze(b"dep-test", "DEPTEST1", 1, bytes(range(256)) * 40)
        assert len(dep_blob) > 65535
        app._validate_uze_blob(dep_blob)
        bad_dep = bytearray(dep_blob); bad_dep[0x195:0x199] = (123).to_bytes(4, "little")
        try:
            app._validate_uze_blob(bytes(bad_dep))
            raise AssertionError("mismatched dependency length accepted")
        except Exception as exc:
            assert "dependency length" in str(exc).lower()

        first_blob = make_uze(bytes(range(64)) + b"radio-build-one", "UZRADIO1", 10)
        wrong_marker = {
            "room_rom_id": "UZRADIO1", "build": 10, "title": "Wrong marker",
            "version": "", "description": "", "file_name": "WRONG.UZE",
            "file_base64": b64(make_uze(b"wrong", "OTHER001", 10)),
        }
        status, _, result = json_request(
            app, "POST", "/api/admin/roms", wrong_marker, founder_cookie, founder_csrf
        )
        assert status == 400 and "embedded room rom id" in result["error"].lower()

        wrong_build_marker = dict(wrong_marker)
        wrong_build_marker["file_name"] = "WRONGBLD.UZE"
        wrong_build_marker["file_base64"] = b64(make_uze(b"wrong-build", "UZRADIO1", 9))
        status, _, result = json_request(
            app, "POST", "/api/admin/roms", wrong_build_marker, founder_cookie, founder_csrf
        )
        assert status == 400 and "embedded rom build" in result["error"].lower()

        create = {
            "room_rom_id": "UZRADIO1",
            "build": 10,
            "title": "UzeNet Radio",
            "version": "v5.0",
            "description": "Official radio client",
            "release_notes": "First public Radio build",
            "file_name": "UZRADIO.UZE",
            "file_base64": b64(first_blob),
        }
        status, _, created = json_request(
            app, "POST", "/api/admin/roms", create, founder_cookie, founder_csrf
        )
        assert status == 201
        rom = created["rom"]
        rom_id = rom["id"]
        assert rom["room_rom_id"] == "UZRADIO1"
        assert rom["build"] == 10
        assert rom["room_rom_id_hex"] == "555A524144494F31"
        assert rom["file_size"] == len(first_blob)
        assert len(rom["sha256"]) == 64
        stored_before = app.store.get_official_rom(rom_id)["stored_name"]
        assert (root / "roms" / stored_before).read_bytes() == first_blob

        # Public access is opt-in, persistent, admin-only and CSRF-protected.
        settings_path = "/api/admin/settings"
        assert json_request(app, "GET", settings_path)[0] == 401
        assert json_request(app, "GET", settings_path, cookie=user_cookie)[0] == 403
        assert json_request(app, "GET", settings_path, cookie=founder_cookie)[2] == {
            "public_rom_downloads": False,
            "browser_guests": False,
            "browser_guests_registered": False,
            "browser_guest_hourly_limit": 30,
            "guest_permissions": [],
            "guest_grantable_permissions": list(GUEST_GRANTABLE_PERMISSIONS),
        }
        assert json_request(app, "PUT", settings_path, {"public_rom_downloads": True}, founder_cookie, "wrong")[0] == 401
        assert json_request(app, "PUT", settings_path, {"public_rom_downloads": "false"}, founder_cookie, founder_csrf)[0] == 400
        public_paths = ["/api/roms", "/api/roms/latest.zip", "/api/roms/by-id/555A524144494F31", f"/api/roms/{rom_id}/download"]
        for path in public_paths:
            assert request(app, "GET", path)[0] == 401, path
        assert json_request(app, "PUT", settings_path, {"public_rom_downloads": True}, founder_cookie, founder_csrf)[0] == 200
        for path in public_paths:
            assert request(app, "GET", path)[0] == 200, path
        assert request(app, "GET", public_paths[-1])[2] == first_blob
        assert request(app, "GET", "/api/admin/roms")[0] == 401
        # A new store connection sees the persisted value (no process-local cache).
        with app.store.connect() as db:
            assert db.execute("SELECT value FROM site_settings WHERE key='public_rom_downloads'").fetchone()[0] == "1"
        assert json_request(app, "POST", f"/api/admin/roms/{rom_id}/publish", {"published": False}, founder_cookie, founder_csrf)[0] == 200
        assert json_request(app, "GET", "/api/roms")[2]["roms"] == []
        for path in public_paths[2:]:
            assert request(app, "GET", path)[0] == 404
        assert json_request(app, "POST", f"/api/admin/roms/{rom_id}/publish", {"published": True}, founder_cookie, founder_csrf)[0] == 200
        assert json_request(app, "PUT", settings_path, {"public_rom_downloads": False}, founder_cookie, founder_csrf)[0] == 200
        for path in public_paths:
            assert request(app, "GET", path)[0] == 401
        with app.store.connect() as db:
            assert db.execute("SELECT COUNT(*) FROM audit_log WHERE event='admin.public_rom_downloads'").fetchone()[0] == 2

        # Exact Room identity is unique, and the 8-byte constraint is enforced.
        duplicate = dict(create)
        duplicate["file_name"] = "OTHER.UZE"
        status, _, result = json_request(
            app, "POST", "/api/admin/roms", duplicate, founder_cookie, founder_csrf
        )
        assert status == 409 and "room rom id" in result["error"].lower()
        duplicate_bytes = dict(create)
        duplicate_bytes["room_rom_id"] = "DUPBYTE1"
        duplicate_bytes["file_name"] = "DUPBYTE.UZE"
        # Legacy/unmarked duplicate payloads could otherwise waste storage; marked
        # clients normally cannot match two IDs because the marker changes the hash.
        duplicate_bytes["file_base64"] = b64(first_blob)
        status, _, result = json_request(
            app, "POST", "/api/admin/roms", duplicate_bytes, founder_cookie, founder_csrf
        )
        assert status == 400 or status == 409
        # first_blob is marked UZRADIO1, so identity validation wins before hash dedupe.
        assert "embedded room rom id" in result["error"].lower()
        bad = dict(create)
        bad["room_rom_id"] = "SHORT"
        bad["file_name"] = "SHORT.UZE"
        status, _, result = json_request(
            app, "POST", "/api/admin/roms", bad, founder_cookie, founder_csrf
        )
        assert status == 400 and "8 printable ascii" in result["error"].lower()

        rename_identity = {
            "room_rom_id": "OTHER001", "build": 10, "title": "UzeNet Radio",
            "version": "v5.0", "description": "bad identity edit", "file_name": "UZRADIO.UZE"
        }
        status, _, result = json_request(
            app, "PUT", f"/api/admin/roms/{rom_id}", rename_identity, founder_cookie, founder_csrf
        )
        assert status == 400 and "embedded room rom id" in result["error"].lower()

        # As a freshly started server: no CRC cached from the upload responses,
        # so the list itself must be able to read each file's header.
        app._rom_crc_cache.clear()
        status, _, listing = json_request(app, "GET", "/api/roms", cookie=user_cookie)
        assert status == 200 and listing["format"] == "UZENET-OFFICIAL-ROM-SET"
        assert [item["room_rom_id"] for item in listing["roms"]] == ["UZRADIO1"]
        assert "stored_name" not in listing["roms"][0]
        # The header's program CRC, as emulators name a game in the lobby.
        assert listing["roms"][0]["rom_crc"] == "%08X" % int.from_bytes(first_blob[334:338], "little")
        assert listing["roms"][0]["rom_crc"] != ""

        status, _, lookup = json_request(
            app, "GET", "/api/roms/by-id/555A524144494F31", cookie=user_cookie
        )
        assert status == 200 and lookup["rom"]["id"] == rom_id

        status, headers, downloaded = request(
            app, "GET", f"/api/roms/{rom_id}/download", cookie=user_cookie
        )
        assert status == 200 and downloaded == first_blob
        assert headers["accept-ranges"] == "bytes"
        assert 'filename="UZRADIO.UZE"' in headers["content-disposition"]

        # HEAD + HTTP Range (206 Partial Content / 416 Range Not Satisfiable)
        status, h_head, b_head = request(
            app, "HEAD", f"/api/roms/{rom_id}/download", cookie=user_cookie
        )
        assert status == 200 and b_head == b""
        assert h_head["accept-ranges"] == "bytes"
        assert int(h_head["content-length"]) == len(first_blob)

        status, h_r1, b_r1 = request(
            app, "GET", f"/api/roms/{rom_id}/download", cookie=user_cookie,
            extra_headers={"HTTP_RANGE": "bytes=0-511"},
        )
        assert status == 206 and b_r1 == first_blob[:512]
        assert h_r1["content-range"] == f"bytes 0-511/{len(first_blob)}"
        assert int(h_r1["content-length"]) == 512

        status, h_r2, b_r2 = request(
            app, "GET", f"/api/roms/{rom_id}/download", cookie=user_cookie,
            extra_headers={"HTTP_RANGE": "bytes=512-"},
        )
        assert status == 206 and b_r2 == first_blob[512:]
        assert h_r2["content-range"] == f"bytes 512-{len(first_blob) - 1}/{len(first_blob)}"

        status, h_r3, b_r3 = request(
            app, "GET", f"/api/roms/{rom_id}/download", cookie=user_cookie,
            extra_headers={"HTTP_RANGE": "bytes=-16"},
        )
        assert status == 206 and b_r3 == first_blob[-16:]
        assert h_r3["content-range"] == f"bytes {len(first_blob) - 16}-{len(first_blob) - 1}/{len(first_blob)}"

        for bad_rng in ("bytes=0-1,2-3", "bytes=-0", f"bytes={len(first_blob)}-", "bytes=20-10", "bytes=" + "9" * 30 + "-"):
            st_bad, h_bad, b_bad = request(
                app, "GET", f"/api/roms/{rom_id}/download", cookie=user_cookie,
                extra_headers={"HTTP_RANGE": bad_rng},
            )
            assert st_bad == 416 and b_bad == b"", (bad_rng, st_bad)
            assert h_bad["content-range"] == f"bytes */{len(first_blob)}"

        status, _, latest_zip = request(app, "GET", "/api/roms/latest.zip", cookie=user_cookie)
        assert status == 200
        with zipfile.ZipFile(io.BytesIO(latest_zip), "r") as archive:
            assert archive.read("UZRADIO.UZE") == first_blob
            manifest = json.loads(archive.read("MANIFEST.JSON"))
        assert manifest["format"] == "UZENET-OFFICIAL-ROM-SET"
        assert manifest["format_version"] == 3
        assert manifest["roms"][0]["room_rom_id"] == "UZRADIO1"
        assert manifest["roms"][0]["build"] == 10

        stale_blob = make_uze(bytes(reversed(range(64))) + b"radio-build-stale", "UZRADIO1", 10)
        second_blob = make_uze(bytes(reversed(range(64))) + b"radio-build-two", "UZRADIO1", 11)
        stale_update = {
            "room_rom_id": "UZRADIO1", "build": 10, "title": "UzeNet Radio",
            "version": "v5.1", "description": "Must bump build",
            "file_name": "UZRADIO.UZE", "file_base64": b64(stale_blob),
        }
        status, _, result = json_request(
            app, "PUT", f"/api/admin/roms/{rom_id}", stale_update, founder_cookie, founder_csrf
        )
        assert status == 400 and ("retained release" in result["error"].lower() or "increasing" in result["error"].lower())

        update = {
            "room_rom_id": "UZRADIO1",
            "build": 11,
            "title": "UzeNet Radio",
            "version": "v5.1",
            "description": "Updated official radio client",
            "release_notes": "Second Radio build",
            "file_name": "UZRADIO.UZE",
            "file_base64": b64(second_blob),
        }
        status, _, updated = json_request(
            app, "PUT", f"/api/admin/roms/{rom_id}", update, founder_cookie, founder_csrf
        )
        assert status == 200 and updated["rom"]["version"] == "v5.1" and updated["rom"]["build"] == 11
        stored_after = app.store.get_official_rom(rom_id)["stored_name"]
        assert stored_after != stored_before
        # Superseded verified releases are retained for admin history/rollback.
        assert (root / "roms" / stored_before).read_bytes() == first_blob
        assert (root / "roms" / stored_after).read_bytes() == second_blob

        status, _, admin_listing = json_request(app, "GET", "/api/admin/roms", cookie=founder_cookie)
        assert status == 200 and len(admin_listing["roms"]) == 1
        releases = admin_listing["roms"][0]["releases"]
        assert [release["build"] for release in releases] == [11, 10]
        release10 = next(release for release in releases if release["build"] == 10)
        release11 = next(release for release in releases if release["build"] == 11)
        status, _, old_download = request(app, "GET", release10["download_url"], cookie=founder_cookie)
        assert status == 200 and old_download == first_blob

        # Unpublished entries disappear from public lookup/download/latest-set surfaces
        # without destroying current or historical files.
        status, _, unpublished = json_request(
            app, "POST", f"/api/admin/roms/{rom_id}/publish", {"published": False}, founder_cookie, founder_csrf
        )
        assert status == 200 and unpublished["rom"]["published"] is False
        status, _, public = json_request(app, "GET", "/api/roms", cookie=user_cookie)
        assert status == 200 and public["roms"] == []
        status, _, missing = json_request(app, "GET", "/api/roms/by-id/555A524144494F31", cookie=user_cookie)
        assert status == 404
        status, _, _ = request(app, "GET", f"/api/roms/{rom_id}/download", cookie=user_cookie)
        assert status == 404
        status, _, republished = json_request(
            app, "POST", f"/api/admin/roms/{rom_id}/publish", {"published": True}, founder_cookie, founder_csrf
        )
        assert status == 200 and republished["rom"]["published"] is True

        # Explicit historical selection may move the advertised build backward.
        # This is intentionally separate from normal PUT so accidental rollback is rejected.
        status, _, rolled = json_request(
            app, "POST", f"/api/admin/roms/{rom_id}/releases/{release10['id']}/select", None, founder_cookie, founder_csrf
        )
        assert status == 200 and rolled["rom"]["build"] == 10 and rolled["rom"]["sha256"] == release10["sha256"]
        reused_build = dict(update)
        reused_build["build"] = 11
        reused_build["file_base64"] = b64(make_uze(b"different-eleven", "UZRADIO1", 11))
        status, _, result = json_request(
            app, "PUT", f"/api/admin/roms/{rom_id}", reused_build, founder_cookie, founder_csrf
        )
        assert status == 400 and "retained release 11" in result["error"].lower()
        status, _, restored = json_request(
            app, "POST", f"/api/admin/roms/{rom_id}/releases/{release11['id']}/select", None, founder_cookie, founder_csrf
        )
        assert status == 200 and restored["rom"]["build"] == 11 and restored["rom"]["sha256"] == release11["sha256"]

        # Current release cannot be pruned; a non-current retained release can.
        status, _, result = json_request(
            app, "DELETE", f"/api/admin/roms/{rom_id}/releases/{release11['id']}", cookie=founder_cookie, csrf=founder_csrf
        )
        assert status == 400 and "current official release" in result["error"].lower()
        status, _, pruned = json_request(
            app, "DELETE", f"/api/admin/roms/{rom_id}/releases/{release10['id']}", cookie=founder_cookie, csrf=founder_csrf
        )
        assert status == 200 and [item["build"] for item in pruned["rom"]["releases"]] == [11]
        assert not (root / "roms" / stored_before).exists()

        # Metadata-only update keeps the current bytes.
        update.pop("file_base64")
        update["description"] = "Metadata-only change"
        status, _, updated = json_request(
            app, "PUT", f"/api/admin/roms/{rom_id}", update, founder_cookie, founder_csrf
        )
        assert status == 200 and updated["rom"]["description"] == "Metadata-only change"
        assert app.store.get_official_rom(rom_id)["stored_name"] == stored_after
        selected_history = next(
            release for release in app.store.list_official_rom_releases(rom_id)
            if release["stored_name"] == stored_after
        )
        assert selected_history["release_notes"] == update["release_notes"]

        rollback = dict(update)
        rollback["build"] = 10
        status, _, result = json_request(
            app, "PUT", f"/api/admin/roms/{rom_id}", rollback, founder_cookie, founder_csrf
        )
        assert status == 400 and "backward" in result["error"].lower()

        # CSRF protects mutations.
        status, _, result = json_request(
            app, "DELETE", f"/api/admin/roms/{rom_id}", cookie=founder_cookie, csrf="wrong"
        )
        assert status == 401

        status, _, result = json_request(
            app, "DELETE", f"/api/admin/roms/{rom_id}", cookie=founder_cookie, csrf=founder_csrf
        )
        assert status == 200 and result["ok"] is True
        assert not (root / "roms" / stored_after).exists()
        assert not (root / "roms" / stored_before).exists()
        status, _, result = json_request(app, "GET", "/api/roms", cookie=user_cookie)
        assert status == 200 and result["roms"] == []

        assert json_request(app, "PUT", settings_path, {"public_rom_downloads": True}, founder_cookie, founder_csrf)[0] == 200
        # Appended assets must pass the former 64 MiB upload ceiling.
        large_blob = make_uze(b"large", "LARGETST", 1, b"a" * (65 * 1024 * 1024))
        status, _, created = json_request(app, "POST", "/api/admin/roms", {
            "room_rom_id": "LARGETST", "build": 1, "title": "Large assets",
            "file_name": "LARGE.UZE", "file_base64": b64(large_blob),
        }, founder_cookie, founder_csrf)
        assert status == 201, created
        large_id = created["rom"]["id"]
        # Verify bounded 64 KiB chunk streaming and multi-drop mid-sector Range resume on a 65 MiB ROM.
        status, h_lg, gen = request(app, "GET", f"/api/roms/{large_id}/download", consume=False)
        assert status == 200 and h_lg["accept-ranges"] == "bytes"
        first_chunk = next(gen)
        assert len(first_chunk) == 65536 and first_chunk == large_blob[:65536]
        gen.close()

        # Simulate 3 mid-sector TCP drops across the 65 MiB ROM and verify 206 Range resume is bit-identical.
        drop_points = [3 * 1024 * 1024 + 137, 25 * 1024 * 1024 + 291, 55 * 1024 * 1024 + 7]
        reassembled = bytearray()
        cursor = 0
        for drop_at in drop_points + [len(large_blob)]:
            hdrs = {"HTTP_RANGE": f"bytes={cursor}-"} if cursor > 0 else None
            st_p, h_p, it = request(app, "GET", f"/api/roms/{large_id}/download", extra_headers=hdrs, consume=False)
            assert st_p == (206 if cursor > 0 else 200), (cursor, st_p)
            assert int(h_p["content-length"]) == len(large_blob) - cursor
            try:
                for chunk in it:
                    need = drop_at - cursor
                    if len(chunk) >= need:
                        reassembled.extend(chunk[:need])
                        cursor += need
                        break
                    reassembled.extend(chunk)
                    cursor += len(chunk)
            finally:
                it.close()
        assert cursor == len(large_blob) and bytes(reassembled) == large_blob

        # Verify on-disk tampering invalidates the cached SHA-256 check (HTTP 503).
        large_stored = app.store.get_official_rom(large_id)["stored_name"]
        large_path = root / "roms" / large_stored
        with large_path.open("r+b") as tf:
            tf.seek(0)
            tf.write(b"X")
        st_tamper, _, _ = request(app, "GET", f"/api/roms/{large_id}/download", extra_headers={"HTTP_RANGE": "bytes=0-511"})
        assert st_tamper == 503, st_tamper

        assert json_request(app, "POST", f"/api/admin/roms/{large_id}/publish", {"published": False}, founder_cookie, founder_csrf)[0] == 200
        assert request(app, "GET", f"/api/roms/{large_id}/download")[0] == 404

        with app.store.connect() as db:
            events = [row[0] for row in db.execute("SELECT event FROM audit_log WHERE event LIKE 'admin.rom_%'")]
        assert {"admin.rom_added","admin.rom_updated","admin.rom_removed","admin.rom_unpublished","admin.rom_published","admin.rom_release_selected","admin.rom_release_deleted"}.issubset(set(events))

    print("PASS: official ROM catalog history, publish/rollback, Room-ID lookup, downloads, latest ZIP, integrity, and audit")


if __name__ == "__main__":
    main()
