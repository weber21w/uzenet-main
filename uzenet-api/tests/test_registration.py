#!/usr/bin/env python3
from __future__ import annotations

import io
import json
import os
from pathlib import Path
import socket
import sqlite3
import subprocess
import sys
import tempfile
import time
from urllib.parse import urlparse


PROJECT = Path(__file__).resolve().parent.parent
REPO = PROJECT.parent
sys.path.insert(0, str(PROJECT))

from app import UzeNetApplication  # noqa: E402
from account_store import AccountStore, GUEST_GRANTABLE_PERMISSIONS, decrypt_token  # noqa: E402
import signup_terms  # noqa: E402
from geoip_enrich import enrich_pending  # noqa: E402
from esp_cert import parse_esp_certificate  # noqa: E402


SAFE_DEFAULTS = {
    "room.use",
    "radio.use",
    "chat.use",
    "gameplay.use",
    "matchmaking.use",
    "sideload.use",
    "updater.use",
    "lichess.use",
    "roms.download",
    "scores.submit",
    "phone.use",
    "browser.use",
}
UNSAFE_DEFAULTS = {
    "external.proxy",
    "ssh.use",
    "developer.upload",
    "admin.access",
}


def request(
    application,
    method: str,
    target: str,
    body: dict | None = None,
    cookie: str = "",
    csrf: str = "",
) -> tuple[int, dict[str, str], bytes]:
    parsed = urlparse(target)
    encoded = json.dumps(body).encode() if body is not None else b""
    environ = {
        "REQUEST_METHOD": method,
        "PATH_INFO": parsed.path,
        "QUERY_STRING": parsed.query,
        "REMOTE_ADDR": "192.0.2.25",
        "CONTENT_TYPE": "application/json" if body is not None else "",
        "CONTENT_LENGTH": str(len(encoded)),
        "HTTP_COOKIE": cookie,
        "HTTP_X_CSRF_TOKEN": csrf,
        "wsgi.input": io.BytesIO(encoded),
    }
    captured = {}

    def start_response(status, headers):
        captured["status"] = status
        captured["headers"] = headers

    response = b"".join(application(environ, start_response))
    headers = {key.lower(): value for key, value in captured["headers"]}
    return int(captured["status"].split()[0]), headers, response


def json_request(*args, **kwargs):
    status, headers, body = request(*args, **kwargs)
    return status, headers, json.loads(body or b"{}")


def reserve_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
        listener.bind(("127.0.0.1", 0))
        return int(listener.getsockname()[1])


def identity_query(port: int, code: str) -> bytes:
    with socket.create_connection(("127.0.0.1", port), timeout=2) as client:
        client.sendall(code.encode("ascii"))
        result = bytearray()
        while len(result) < 6:
            chunk = client.recv(6 - len(result))
            if not chunk:
                break
            result.extend(chunk)
        return bytes(result)


def valid_recovery_code(code: str) -> bool:
    groups = code.split("-")
    return len(groups) == 6 and all(len(group) == 4 for group in groups)


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-registration-test-") as temp:
        root = Path(temp)
        database = root / "accounts.db"
        pepper = "registration-test-pepper-with-at-least-32-characters"

        legacy_database = root / "legacy-accounts.db"
        with sqlite3.connect(legacy_database) as legacy:
            legacy.execute(
                "CREATE TABLE audit_log("
                "id INTEGER PRIMARY KEY AUTOINCREMENT,user_id INTEGER,event TEXT,"
                "remote_ip TEXT,detail TEXT,created_at INTEGER)"
            )
        legacy_store = AccountStore(
            str(legacy_database), pepper, scrypt_n=1024
        )
        legacy_store.initialize()
        with legacy_store.connect() as db:
            migrated_columns = {
                row["name"] for row in db.execute("PRAGMA table_info(audit_log)")
            }
        assert {"geo_status", "country_code", "city", "asn"} <= migrated_columns

        test_lichess_token = "lip_test_token_which_can_be_long"

        def fake_lichess(method, url, data, token):
            if method == "TEST":
                supplied = data["token"]
                return 200, {
                    supplied: {
                        "userId": "testplayer",
                        "scopes": (
                            "board:play" if supplied == test_lichess_token else "email:read"
                        ),
                    }
                }
            assert token == test_lichess_token and url.endswith("/api/account")
            return 200, {"id": "testplayer", "username": "TestPlayer"}

        application = UzeNetApplication(
            {
                "UZENET_EMAIL_VERIFICATION_REQUIRED": "0", "UZENET_DB_PATH": str(database),
                "UZENET_DEVICE_PEPPER": pepper,
                "UZENET_SESSION_SECRET": "test-session-secret-with-at-least-32-characters",
                "UZENET_TURNSTILE_SITEKEY": "test-site-key",
                "UZENET_COOKIE_SECURE": "0",
                "UZENET_SCRYPT_N": "1024",
                "UZENET_ROM_DIR": str(root / "roms"),
                "UZENET_ROM_UPDATER_DIR": str(root / "rom-updater"),
                "UZENET_CERT_DOWNLOAD_DIR": str(root / "cert-downloads"),
                "UZENET_CERT_DOWNLOAD_TTL_SECONDS": "600",
                "TURNSTILE_VERIFIER": lambda token, remote: token == "human",
                "LICHESS_HTTP": fake_lichess,
            }
        )

        status, _, config = json_request(application, "GET", "/api/config")
        assert status == 200
        assert config == {
            "browser_guests": False,
            "browser_guests_registered": False,
            "browser_guest_hourly_limit": 30,
            "guest_permissions": [],
            "guest_grantable_permissions": list(GUEST_GRANTABLE_PERMISSIONS),
            "registration_available": True,
            "registration_mode": "open",
            "email_verification_required": False,
            "recovery_available": True,
            "turnstile_sitekey": "test-site-key",
        }

        invite_only = UzeNetApplication(
            {
                "UZENET_EMAIL_VERIFICATION_REQUIRED": "0", "UZENET_DB_PATH": str(root / "invite-only.db"),
                "UZENET_DEVICE_PEPPER": pepper,
                "UZENET_SESSION_SECRET": "test-session-secret-with-at-least-32-characters",
                "UZENET_TURNSTILE_SITEKEY": "test-site-key",
                "UZENET_REGISTRATION_MODE": "invite",
                "UZENET_COOKIE_SECURE": "0",
                "UZENET_SCRYPT_N": "1024",
                "UZENET_ROM_DIR": str(root / "roms"),
                "UZENET_ROM_UPDATER_DIR": str(root / "rom-updater"),
                "UZENET_CERT_DOWNLOAD_DIR": str(root / "invite-cert-downloads"),
                "TURNSTILE_VERIFIER": lambda token, remote: token == "human",
            }
        )
        status, _, invite_cfg = json_request(invite_only, "GET", "/api/config")
        assert status == 200 and not invite_cfg["registration_available"]
        assert invite_cfg["registration_mode"] == "invite"
        assert invite_cfg["recovery_available"]
        status, _, denied = json_request(invite_only, "POST", "/api/register", {
            "display_name":"Blocked", "password":"a-long-test-password", "turnstile_token":"human"
        })
        assert status == 503 and "registration" in denied["error"].lower()

        # Production invite mode also disables the former authenticated web
        # device-code/UZCERT provisioning path. Existing users may still list
        # and revoke enrolled devices, but new console credentials come only
        # from the forum-invite UNTool flow.
        invite_only.store.register("ExistingUser", "a-long-test-password", "192.0.2.25")
        status, headers, login = json_request(
            invite_only, "POST", "/api/login",
            {"display_name": "ExistingUser", "password": "a-long-test-password"},
        )
        assert status == 200
        invite_cookie = headers["set-cookie"].split(";", 1)[0]
        status, _, invite_me = json_request(
            invite_only, "GET", "/api/me", cookie=invite_cookie
        )
        assert status == 200
        status, _, denied_device = json_request(
            invite_only, "POST", "/api/device-codes",
            {"label": "Should not mint"}, cookie=invite_cookie,
            csrf=invite_me["csrf_token"],
        )
        assert status == 403 and "untool invitation" in denied_device["error"].lower()

        registration = {
            "display_name": "Player_One",
            "display_name_10": "PlayerOne",
            "display_name_7": "PlyrOne",
            "display_name_4": "PONE",
            "password": "a-long-test-password",
            "turnstile_token": "wrong",
            "terms_accepted": True, "terms_version": signup_terms.VERSION,
        }
        status, _, result = json_request(
            application, "POST", "/api/register", registration
        )
        assert status == 400 and "verification" in result["error"].lower()

        registration["turnstile_token"] = "human"
        status, headers, created = json_request(
            application, "POST", "/api/register", registration
        )
        assert status == 201 and created["ok"] is True
        recovery_code = created["recovery_code"]
        assert valid_recovery_code(recovery_code)
        cookie = headers["set-cookie"].split(";", 1)[0]

        with application.store.connect() as db:
            db.executemany(
                "INSERT INTO audit_log(event,remote_ip,created_at) VALUES(?,?,?)",
                (
                    ("room.login_failed", "192.0.2.25", 1_700_000_001),
                    ("room.login_failed", "192.0.2.25", 1_700_000_002),
                ),
            )
        assert application.store.pending_geoip_addresses(25) == ["192.0.2.25"]
        lookup_calls = []

        def fake_geoip(remote_ip, endpoint):
            lookup_calls.append(remote_ip)
            assert remote_ip == "192.0.2.25"
            assert endpoint == "test://{ip}"
            return {
                "status": "ok",
                "country_code": "US",
                "country": "United States",
                "region": "Minnesota",
                "city": "Minneapolis",
                "latitude": 44.9778,
                "longitude": -93.265,
                "timezone": "America/Chicago",
                "asn": 64500,
                "organization": "Test Network",
                "checked_at": int(time.time()),
            }

        completed, failed = enrich_pending(
            application.store,
            limit=25,
            endpoint="test://{ip}",
            lookup=fake_geoip,
        )
        assert (completed, failed) == (1, 0)
        assert lookup_calls == ["192.0.2.25"]
        assert application.store.pending_geoip_addresses(25) == []
        with application.store.connect() as db:
            signup_audit = db.execute(
                "SELECT remote_ip,city,country_code,asn FROM audit_log "
                "WHERE event='account.registered'"
            ).fetchone()
        assert dict(signup_audit) == {
            "remote_ip": "192.0.2.25",
            "city": "Minneapolis",
            "country_code": "US",
            "asn": 64500,
        }
        with application.store.connect() as db:
            db.execute(
                "INSERT INTO audit_log(event,remote_ip,created_at) VALUES(?,?,?)",
                ("room.login_failed", "192.0.2.25", 1_700_000_003),
            )

        def unexpected_lookup(remote_ip, endpoint):
            raise AssertionError(f"cached IP was looked up again: {remote_ip}")

        assert enrich_pending(
            application.store,
            limit=25,
            endpoint="test://{ip}",
            lookup=unexpected_lookup,
        ) == (0, 0)
        with application.store.connect() as db:
            cached_room_event = db.execute(
                "SELECT city,asn FROM audit_log WHERE event='room.login_failed' "
                "ORDER BY id DESC LIMIT 1"
            ).fetchone()
        assert dict(cached_room_event) == {"city": "Minneapolis", "asn": 64500}

        with application.store.connect() as db:
            db.execute(
                "UPDATE geoip_cache SET checked_at=? WHERE remote_ip=?",
                (int(time.time()) - 86401, "192.0.2.25"),
            )
            db.execute(
                "INSERT INTO audit_log(event,remote_ip,created_at) VALUES(?,?,?)",
                ("room.login_failed", "192.0.2.25", int(time.time())),
            )
        assert application.store.backfill_cached_geoip() == 0
        assert application.store.pending_geoip_addresses(25) == ["192.0.2.25"]
        refreshed, refresh_failed = enrich_pending(
            application.store,
            limit=25,
            endpoint="test://{ip}",
            lookup=fake_geoip,
        )
        assert (refreshed, refresh_failed) == (1, 0)
        assert lookup_calls == ["192.0.2.25", "192.0.2.25"]

        with application.store.connect() as db:
            db.execute(
                "INSERT INTO audit_log(event,remote_ip,created_at) VALUES(?,?,?)",
                ("test.geoip_failure", "198.51.100.50", int(time.time())),
            )
        application.store.cache_geoip(
            "198.51.100.50",
            {
                "status": "error",
                "error": "temporary provider failure",
                "checked_at": int(time.time()),
            },
        )
        assert application.store.pending_geoip_addresses(25) == []
        with application.store.connect() as db:
            db.execute(
                "UPDATE geoip_cache SET checked_at=? WHERE remote_ip=?",
                (int(time.time()) - 86401, "198.51.100.50"),
            )
        assert application.store.pending_geoip_addresses(25) == ["198.51.100.50"]
        application.store.cache_geoip(
            "198.51.100.50",
            {"status": "private", "checked_at": int(time.time())},
        )

        status, _, me = json_request(application, "GET", "/api/me", cookie=cookie)
        assert status == 200
        assert me["display_name"] == "Player_One"
        assert me["display_name_10"] == "PlayerOne"
        assert me["display_name_7"] == "PlyrOne"
        assert me["display_name_4"] == "PONE"
        assert "email" not in me and "email_verified_at" not in me
        assert set(me["permissions"]) == SAFE_DEFAULTS
        assert not (set(me["permissions"]) & UNSAFE_DEFAULTS)
        csrf = me["csrf_token"]
        status, _, renamed = json_request(
            application, "PUT", "/api/account/names",
            {"display_name_10":"PLAYERONE", "display_name_7":"PLAYER1", "display_name_4":"PLR1"},
            cookie=cookie, csrf=csrf,
        )
        assert status == 200 and renamed["display_name_4"] == "PLR1"
        status, _, me2 = json_request(application, "GET", "/api/me", cookie=cookie)
        assert me2["display_name_10"] == "PLAYERONE"
        assert me2["display_name_7"] == "PLAYER1"
        assert me2["display_name_4"] == "PLR1"
        default_token = "lip_shared_fallback_token"
        application.store.set_default_lichess_account(
            "sharedplayer",
            "SharedPlayer",
            default_token,
            ["board:play"],
            application.session_secret,
        )
        status, _, lichess = json_request(
            application, "GET", "/api/lichess", cookie=cookie
        )
        assert status == 200 and not lichess["connected"]
        assert lichess["default_available"]
        assert lichess["default_username"] == "SharedPlayer"
        with application.store.connect() as db:
            default_encrypted = db.execute(
                "SELECT token_ciphertext FROM lichess_default_account WHERE id=1"
            ).fetchone()[0]
        assert default_token not in default_encrypted
        assert (
            decrypt_token(default_encrypted, application.session_secret)
            == default_token
        )

        status, _, rejected = json_request(
            application,
            "POST",
            "/api/lichess",
            {"token": "lip_token_without_board_scope"},
            cookie=cookie,
            csrf=csrf,
        )
        assert status == 400 and "board:play" in rejected["error"]

        status, _, connected = json_request(
            application,
            "POST",
            "/api/lichess",
            {"token": test_lichess_token},
            cookie=cookie,
            csrf=csrf,
        )
        assert status == 201 and connected["connected"]
        status, _, lichess = json_request(
            application, "GET", "/api/lichess", cookie=cookie
        )
        assert status == 200 and lichess["connected"]
        assert lichess["account"]["lichess_username"] == "TestPlayer"
        assert lichess["default_available"]
        assert lichess["default_username"] == "SharedPlayer"
        with application.store.connect() as db:
            encrypted = db.execute(
                "SELECT token_ciphertext FROM lichess_accounts WHERE user_id=?",
                (me["id"],),
            ).fetchone()[0]
        assert "lip_test_token" not in encrypted
        assert decrypt_token(encrypted, application.session_secret).startswith(
            "lip_test_token"
        )

        status, _, duplicate = json_request(
            application, "POST", "/api/register", registration
        )
        assert status == 409 and "display name" in duplicate["error"].lower()

        status, _, device = json_request(
            application,
            "POST",
            "/api/device-codes",
            {"label": "Living-room Uzebox"},
            cookie=cookie,
            csrf=csrf,
        )
        assert status == 201
        code = device["code"]
        device_id = device["id"]
        assert len(code) == 8 and code.isdigit() and code != "00000000"
        assert device["device"] == {
            "id": device_id,
            "label": "Living-room Uzebox",
            "code_last4": code[-4:],
            "created_at": device["device"]["created_at"],
            "last_used_at": None,
            "ssl_associated": False,
            "certificate_issued": True,
            "certificate_downloaded_at": None,
            "certificate_expires_at": device["device"]["certificate_expires_at"],
            "certificate_status": "ready_to_download",
        }
        assert device["certificate"]["filename"] == "UZCERT.BIN"
        assert device["certificate"]["expires_at"] > int(time.time())
        certificate_token = device["certificate"]["download_token"]
        pending_files = list((root / "cert-downloads").iterdir())
        assert len(pending_files) == 1
        assert pending_files[0].stat().st_mode & 0o777 == 0o600

        status, cert_headers, cert_blob = request(
            application,
            "POST",
            f"/api/device-codes/{device_id}/certificate",
            {"token": certificate_token},
            cookie=cookie,
            csrf=csrf,
        )
        assert status == 200
        assert cert_headers["content-type"] == "application/octet-stream"
        assert "UZCERT.BIN" in cert_headers["content-disposition"]
        entries = parse_esp_certificate(cert_blob)
        assert [name for name, _ in entries] == ["certificate", "private_key"]
        assert b"BEGIN CERTIFICATE" in entries[0][1]
        assert b"BEGIN EC PRIVATE KEY" in entries[1][1] or b"BEGIN RSA PRIVATE KEY" in entries[1][1]
        assert len(cert_blob) <= 4096
        assert not list((root / "cert-downloads").iterdir())

        status, _, repeated = json_request(
            application,
            "POST",
            f"/api/device-codes/{device_id}/certificate",
            {"token": certificate_token},
            cookie=cookie,
            csrf=csrf,
        )
        assert status == 404 and "unavailable" in repeated["error"].lower()

        status, _, listed = json_request(
            application, "GET", "/api/device-codes", cookie=cookie
        )
        assert status == 200 and len(listed["devices"]) == 1
        assert listed["devices"][0]["certificate_issued"] is True
        assert listed["devices"][0]["certificate_downloaded_at"] is not None
        assert listed["devices"][0]["ssl_associated"] is False
        assert listed["devices"][0]["certificate_status"] == "awaiting_association"

        port = reserve_port()
        binary = root / "uzenet-identity-server"
        compiler = subprocess.run(
            [
                "gcc",
                "-std=c11",
                "-O2",
                "-Wall",
                "-Wextra",
                "-Werror",
                f"-DIDENTITY_TCP_PORT={port}",
                f"-I{REPO / 'uzenet-identity' / 'tests' / 'include'}",
                str(REPO / "uzenet-identity" / "uzenet-identity-server.c"),
                "-lcrypto",
                "-Wl,-l:libsqlite3.so.0",
                "-o",
                str(binary),
            ],
            capture_output=True,
            text=True,
        )
        if compiler.returncode:
            raise AssertionError(compiler.stderr)
        environment = os.environ.copy()
        environment["UZENET_DB_PATH"] = str(database)
        environment["UZENET_DEVICE_PEPPER"] = pepper
        process = subprocess.Popen([str(binary)], env=environment)
        try:
            deadline = time.monotonic() + 5
            while True:
                try:
                    reply = identity_query(port, code)
                    break
                except OSError:
                    if time.monotonic() > deadline:
                        raise
                    time.sleep(0.02)
            assert reply[0:2] == me["id"].to_bytes(2, "big")
            # Defaults include phone.use (0x0200) and browser.use (0x8000).
            assert int.from_bytes(reply[2:6], "big") == 0x000093FF

            status, _, revoked = json_request(
                application,
                "DELETE",
                f"/api/device-codes/{device_id}",
                cookie=cookie,
                csrf=csrf,
            )
            assert status == 200 and revoked["ok"] is True
            assert identity_query(port, code) == b""
        finally:
            process.terminate()
            process.wait(timeout=2)

        # Compromise response can invalidate every remaining console credential
        # in one CSRF-protected operation.
        for label in ("Spare Uzebox", "Development Uzebox"):
            status, _, created = json_request(
                application, "POST", "/api/device-codes", {"label": label},
                cookie=cookie, csrf=csrf,
            )
            assert status == 201 and created["id"] > 0
        status, _, all_revoked = json_request(
            application, "DELETE", "/api/device-codes", cookie=cookie, csrf=csrf
        )
        assert status == 200 and all_revoked["revoked"] == 2
        status, _, listed = json_request(application, "GET", "/api/device-codes", cookie=cookie)
        assert status == 200 and listed["devices"] == []
        status, _, wrong_csrf = json_request(
            application, "DELETE", "/api/device-codes", cookie=cookie, csrf="wrong"
        )
        assert status == 401

        status, _, failed = json_request(
            application,
            "POST",
            "/api/recover-account",
            {
                "display_name": "Player_One",
                "recovery_code": "AAAA-BBBB-CCCC-DDDD-EEEE-FFFF",
                "password": "a-different-long-password",
                "turnstile_token": "human",
            },
        )
        assert status == 401 and "recovery code" in failed["error"].lower()

        new_password = "a-different-long-password"
        status, headers, recovered = json_request(
            application,
            "POST",
            "/api/recover-account",
            {
                "display_name": "Player_One",
                "recovery_code": recovery_code,
                "password": new_password,
                "turnstile_token": "human",
            },
        )
        assert status == 200 and recovered["ok"] is True
        replacement_code = recovered["recovery_code"]
        assert valid_recovery_code(replacement_code)
        assert replacement_code != recovery_code
        recovery_cookie = headers["set-cookie"].split(";", 1)[0]

        status, _, _ = json_request(
            application,
            "POST",
            "/api/login",
            {
                "display_name": registration["display_name"],
                "password": registration["password"],
            },
        )
        assert status == 401
        status, _, logged_in = json_request(
            application,
            "POST",
            "/api/login",
            {"display_name": registration["display_name"], "password": new_password},
        )
        assert status == 200 and logged_in["display_name"] == "Player_One"
        status, _, _ = json_request(
            application,
            "POST",
            "/api/login",
            {"display_name": "Missing_User", "password": new_password},
        )
        assert status == 401
        with application.store.connect() as db:
            login_audit = [
                dict(row)
                for row in db.execute(
                    "SELECT event,detail,city,organization FROM audit_log "
                    "WHERE event LIKE 'account.login_%' ORDER BY id"
                )
            ]
        assert [row["event"] for row in login_audit] == [
            "account.login_failed",
            "account.login_succeeded",
            "account.login_failed",
        ]
        assert login_audit[-1]["detail"] == "Missing_User"
        assert all(row["city"] == "Minneapolis" for row in login_audit)
        assert all(row["organization"] == "Test Network" for row in login_audit)
        management_environment = os.environ.copy()
        management_environment.update(
            {
                "UZENET_EMAIL_VERIFICATION_REQUIRED": "0", "UZENET_DB_PATH": str(database),
                "UZENET_DEVICE_PEPPER": pepper,
            }
        )
        history = subprocess.run(
            [
                sys.executable,
                str(PROJECT / "manage.py"),
                "logins",
                "--limit",
                "10",
                "--json",
            ],
            env=management_environment,
            capture_output=True,
            text=True,
            check=True,
        )
        history_rows = json.loads(history.stdout)
        assert len(history_rows) == 7
        assert history_rows[0]["detail"] == "Missing_User"
        assert history_rows[0]["country_code"] == "US"
        assert sum(row["event"] == "room.login_failed" for row in history_rows) == 4

        status, _, current = json_request(
            application, "GET", "/api/me", cookie=recovery_cookie
        )
        assert status == 200
        status, _, rotated = json_request(
            application,
            "POST",
            "/api/recovery-code",
            cookie=recovery_cookie,
            csrf=current["csrf_token"],
        )
        assert status == 201 and valid_recovery_code(rotated["recovery_code"])
        assert rotated["recovery_code"] != replacement_code

        # An upgrade grants newly introduced safe defaults exactly once. Later
        # administrator revocations remain revoked across restarts.
        with application.store.connect() as db:
            db.execute(
                "DELETE FROM user_permissions WHERE user_id=? AND permission='room.use'",
                (me["id"],),
            )
            db.execute("DELETE FROM schema_meta WHERE key='safe_defaults_v2'")
        application.store.initialize()
        assert "room.use" in application.store.get_user(me["id"])["permissions"]
        with application.store.connect() as db:
            db.execute(
                "DELETE FROM user_permissions WHERE user_id=? AND permission='room.use'",
                (me["id"],),
            )
        application.store.initialize()
        assert "room.use" not in application.store.get_user(me["id"])["permissions"]

        # The v3 migration adds only the new Lichess default and therefore
        # cannot resurrect an administrator's older permission revocations.
        with application.store.connect() as db:
            db.execute(
                "DELETE FROM user_permissions WHERE user_id=? AND permission='lichess.use'",
                (me["id"],),
            )
            db.execute("DELETE FROM schema_meta WHERE key='safe_defaults_v3'")
        application.store.initialize()
        assert "lichess.use" in application.store.get_user(me["id"])["permissions"]
        with application.store.connect() as db:
            db.execute(
                "DELETE FROM user_permissions WHERE user_id=? AND permission='lichess.use'",
                (me["id"],),
            )
        application.store.initialize()
        assert "lichess.use" not in application.store.get_user(me["id"])["permissions"]

    print(
        "PASS: signup, safe defaults/migration, encrypted Lichess fallback, "
        "permanent audit/GeoIP, recovery, Identity, and revocation"
    )


if __name__ == "__main__":
    main()
