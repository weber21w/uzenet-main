#!/usr/bin/env python3
"""Tests for UzeNet Phone shared VoIP.ms trunk, BYO SIP, quotas, and guest denial."""
from __future__ import annotations

import io
import json
from pathlib import Path
import sys
import tempfile
import time
from urllib.parse import urlparse


PROJECT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PROJECT))

from account_store import DEFAULT_PHONE_BLOCKED_PREFIXES, AccountStore, decrypt_phone_secret  # noqa: E402
from app import UzeNetApplication  # noqa: E402


def req(
    app: UzeNetApplication,
    method: str,
    target: str,
    body: dict | None = None,
    cookie: str = "",
    csrf: str = "",
) -> tuple[int, dict[str, str], dict]:
    parsed = urlparse(target)
    encoded = json.dumps(body).encode() if body is not None else b""
    environ = {
        "REQUEST_METHOD": method,
        "PATH_INFO": parsed.path,
        "QUERY_STRING": parsed.query,
        "REMOTE_ADDR": "198.51.100.10",
        "CONTENT_TYPE": "application/json" if body is not None else "",
        "CONTENT_LENGTH": str(len(encoded)),
        "wsgi.input": io.BytesIO(encoded),
        "wsgi.errors": io.StringIO(),
    }
    if cookie:
        environ["HTTP_COOKIE"] = cookie
    if csrf:
        environ["HTTP_X_CSRF_TOKEN"] = csrf
    captured: list[tuple[int, dict[str, str]]] = []

    def start_response(status_line: str, headers: list[tuple[str, str]]):
        captured.append((int(status_line.split()[0]), dict(headers)))

    raw = b"".join(app(environ, start_response))
    status, headers = captured[0]
    return status, headers, json.loads(raw.decode())


def session(app: UzeNetApplication, user_id: int) -> tuple[str, str]:
    cookie = app._session_cookie(user_id)[1].split(";", 1)[0]
    status, _, data = req(app, "GET", "/api/me", cookie=cookie)
    assert status == 200, (status, data)
    return cookie, data["csrf_token"]


def main() -> None:
    secret = "test-phone-session-secret-0123456789abcdef"
    with tempfile.TemporaryDirectory(prefix="uzenet-phone-api-") as tmp:
        db_path = Path(tmp) / "accounts.db"
        app = UzeNetApplication(
            {
                "UZENET_DB_PATH": str(db_path),
                "UZENET_CERT_DOWNLOAD_DIR": str(Path(tmp) / "cert-downloads"),
                "UZENET_ROM_DIR": str(Path(tmp) / "roms"),
                "UZENET_DEVICE_PEPPER": "pepper-0123456789abcdef0123456789abcdef",
                "UZENET_SESSION_SECRET": secret,
                "UZENET_SCRYPT_N": "1024",
                "UZENET_COOKIE_SECURE": "0",
            }
        )
        # Create founder admin + regular registered user + guest user
        admin_id, _ = app.store.register("PhoneAdmin", "admin-password-1234", None)
        app.store.make_founder(admin_id)
        alice_id, _ = app.store.register("PhoneAlice", "alice-password-1234", None)
        guest_id, _ = app.store.register("GuestUser", "guest-password-1234", None)
        with app.store.connect() as db:
            db.execute(
                "INSERT OR IGNORE INTO user_permissions(user_id,permission,granted_at) VALUES(?,?,?)",
                (guest_id, "browser.guest", int(time.time())),
            )
            db.execute(
                "DELETE FROM user_permissions WHERE user_id=? AND permission='phone.use'",
                (guest_id,),
            )

        assert "phone.use" in app.store.get_user(alice_id)["permissions"]
        assert "phone.use" not in app.store.get_user(guest_id)["permissions"]

        admin_cookie, admin_csrf = session(app, admin_id)
        alice_cookie, alice_csrf = session(app, alice_id)
        guest_cookie, guest_csrf = session(app, guest_id)

        # 1. Non-admin cannot touch /api/admin/phone
        st, _, _ = req(app, "GET", "/api/admin/phone", cookie=alice_cookie)
        assert st == 403, st

        # 2. Admin cannot enable shared trunk without credentials
        st, _, err = req(
            app,
            "PUT",
            "/api/admin/phone",
            {"enabled": True, "sip_host": "chicago1.voip.ms", "sip_username": "100001_uze"},
            cookie=admin_cookie,
            csrf=admin_csrf,
        )
        assert st == 400, (st, err)

        # 3. Admin configures shared VoIP.ms trunk; password is encrypted & never returned
        st, _, res = req(
            app,
            "PUT",
            "/api/admin/phone",
            {
                "enabled": True,
                "provider_label": "VoIP.ms Shared",
                "sip_host": "chicago1.voip.ms",
                "sip_port": 5060,
                "sip_username": "100001_uzenet",
                "sip_password": "super-secret-voipms-pass",
                "caller_id": "13125550199",
                "daily_limit_sec": 300,
                "max_call_sec": 180,
                "max_concurrent": 2,
                "allowed_prefixes": "1",
                "blocked_prefixes": "911,1900,1976",
            },
            cookie=admin_cookie,
            csrf=admin_csrf,
        )
        assert st == 200 and res["ok"] is True, (st, res)
        assert res["trunk"]["enabled"] is True
        assert res["trunk"]["has_password"] is True
        assert "password_ciphertext" not in res["trunk"]
        assert "super-secret-voipms-pass" not in json.dumps(res)

        raw_trunk = app.store.get_phone_shared_trunk(include_password=True)
        assert decrypt_phone_secret(raw_trunk["password_ciphertext"], secret) == "super-secret-voipms-pass"

        # Updating daily limit without re-sending password preserves existing password
        st, _, res = req(
            app,
            "PUT",
            "/api/admin/phone",
            {
                "enabled": True,
                "provider_label": "VoIP.ms Shared",
                "sip_host": "chicago1.voip.ms",
                "sip_port": 5060,
                "sip_username": "100001_uzenet",
                "caller_id": "13125550199",
                "daily_limit_sec": 420,
                "max_call_sec": 180,
                "max_concurrent": 2,
                "allowed_prefixes": "1",
                "blocked_prefixes": "911,1900,1976",
            },
            cookie=admin_cookie,
            csrf=admin_csrf,
        )
        assert st == 200 and res["trunk"]["daily_limit_sec"] == 420
        raw_trunk = app.store.get_phone_shared_trunk(include_password=True)
        assert decrypt_phone_secret(raw_trunk["password_ciphertext"], secret) == "super-secret-voipms-pass"

        # A save that omits the dial-policy fields keeps them instead of clearing the
        # toll-fraud block list, and an empty allow list is stored as NANP-only ("1").
        partial = {
            "enabled": True,
            "provider_label": "VoIP.ms Shared",
            "sip_host": "chicago1.voip.ms",
            "sip_port": 5060,
            "sip_username": "100001_uzenet",
            "caller_id": "13125550199",
            "daily_limit_sec": 420,
            "max_call_sec": 180,
            "max_concurrent": 2,
        }
        st, _, res = req(app, "PUT", "/api/admin/phone", partial, cookie=admin_cookie, csrf=admin_csrf)
        assert st == 200, (st, res)
        assert res["trunk"]["allowed_prefixes"] == "1", res["trunk"]
        assert res["trunk"]["blocked_prefixes"] == "911,1900,1976", res["trunk"]
        st, _, res = req(
            app, "PUT", "/api/admin/phone", {**partial, "allowed_prefixes": " , "},
            cookie=admin_cookie, csrf=admin_csrf,
        )
        assert st == 200 and res["trunk"]["allowed_prefixes"] == "1", res["trunk"]
        defaults = DEFAULT_PHONE_BLOCKED_PREFIXES.split(",")
        for npa in ("1264", "1658", "1721", "1876", "1809",
                    "1500", "1521", "1529", "1533", "1600", "1700", "1710", "1880", "1882", "1456",
                    "1670", "1671", "1684"):
            assert npa in defaults, npa
        with app.store.connect() as db:
            schema_default = db.execute(
                "SELECT dflt_value FROM pragma_table_info('phone_shared_trunk') WHERE name='blocked_prefixes'"
            ).fetchone()[0]
        assert schema_default.strip("'") == DEFAULT_PHONE_BLOCKED_PREFIXES, "schema.sql default drifted"

        # 4. Registered user sees shared VoIP.ms trunk & daily allowance
        st, _, info = req(app, "GET", "/api/phone", cookie=alice_cookie)
        assert st == 200
        assert info["allowed"] is True
        assert info["is_guest"] is False
        assert info["shared_available"] is True
        assert info["daily_limit_sec"] == 420
        assert info["remaining_today_sec"] == 420
        assert info["connected"] is False

        # Simulate 95 seconds of usage today
        with app.store.connect() as db:
            db.execute(
                "INSERT INTO phone_daily_usage(user_id,usage_date,used_seconds,call_count,last_call_at) "
                "VALUES(?,?,?,?,?)",
                (alice_id, info["usage_date"], 95, 2, int(time.time())),
            )
        st, _, info = req(app, "GET", "/api/phone", cookie=alice_cookie)
        assert info["used_today_sec"] == 95 and info["remaining_today_sec"] == 325

        # 5. Registered user saves personal BYO SIP details (encrypted, never leaked)
        st, _, saved = req(
            app,
            "POST",
            "/api/phone/sip",
            {
                "provider_label": "My VoIP.ms",
                "sip_host": "atlanta1.voip.ms",
                "sip_port": 5060,
                "sip_username": "222333_alice",
                "sip_password": "alice-sip-secret-pw",
                "caller_id": "14045550100",
            },
            cookie=alice_cookie,
            csrf=alice_csrf,
        )
        assert st == 201 and saved["connected"] is True, (st, saved)
        assert "password_ciphertext" not in saved["personal_sip"]
        assert "alice-sip-secret-pw" not in json.dumps(saved)
        raw_personal = app.store.get_phone_sip_account(alice_id, include_password=True)
        assert decrypt_phone_secret(raw_personal["password_ciphertext"], secret) == "alice-sip-secret-pw"

        # Host injection / CRLF rejected
        st, _, _ = req(
            app,
            "POST",
            "/api/phone/sip",
            {
                "sip_host": "bad host;evil=1",
                "sip_port": 5060,
                "sip_username": "alice",
                "sip_password": "pw",
            },
            cookie=alice_cookie,
            csrf=alice_csrf,
        )
        assert st == 400, st

        # Personal SIP servers must be public: the gateway sits inside UzeNet's
        # network, so loopback, private, link-local and numeric shorthand for
        # them are refused (the gateway re-checks DNS names when it dials).
        for bad_host in ("127.0.0.1", "127.1", "2130706433", "0x7f.1", "10.0.0.5", "172.20.1.1",
                         "192.168.1.10", "169.254.169.254", "100.64.0.1", "0.0.0.0",
                         "localhost", "pbx.localhost", "pbx.local", "voip.internal", "router.home.arpa"):
            st, _, err = req(
                app, "POST", "/api/phone/sip",
                {"sip_host": bad_host, "sip_port": 5060, "sip_username": "222333_alice",
                 "sip_password": "pw"},
                cookie=alice_cookie, csrf=alice_csrf,
            )
            assert st == 400, (bad_host, st, err)
        for good_host in ("8.8.8.8", "atlanta1.voip.ms"):
            st, _, _ = req(
                app, "POST", "/api/phone/sip",
                {"sip_host": good_host, "sip_port": 5060, "sip_username": "222333_alice",
                 "sip_password": "alice-sip-secret-pw", "caller_id": "14045550100"},
                cookie=alice_cookie, csrf=alice_csrf,
            )
            assert st in (200, 201), (good_host, st)
        # Local tests may still point the store at 127.0.0.1 explicitly.
        app.store.set_phone_sip_account(alice_id, "127.0.0.1", 5060, "222333_alice", None, "", "", secret,
                                        allow_private_host=True)

        # 6. Guest is strictly denied from PSTN phone & BYO SIP
        st, _, ginfo = req(app, "GET", "/api/phone", cookie=guest_cookie)
        assert st == 200 and ginfo["allowed"] is False and ginfo["is_guest"] is True
        assert ginfo["shared_available"] is False
        st, _, _ = req(
            app,
            "POST",
            "/api/phone/sip",
            {
                "sip_host": "atlanta1.voip.ms",
                "sip_port": 5060,
                "sip_username": "guest",
                "sip_password": "pw",
            },
            cookie=guest_cookie,
            csrf=guest_csrf,
        )
        assert st == 403, st

        # 7. Disconnect personal SIP falls back cleanly to shared trunk
        st, _, _ = req(app, "DELETE", "/api/phone/sip", cookie=alice_cookie, csrf=alice_csrf)
        assert st == 200
        st, _, info = req(app, "GET", "/api/phone", cookie=alice_cookie)
        assert info["connected"] is False and info["shared_available"] is True

        # 8. Admin summary reflects usage
        st, _, admin_view = req(app, "GET", "/api/admin/phone", cookie=admin_cookie)
        assert st == 200 and admin_view["summary"]["total_seconds_today"] == 95
        assert admin_view["summary"]["total_calls_today"] == 2

    print("PASS: phone API shared VoIP.ms trunk, BYO SIP encryption, daily quotas, and guest denial")


if __name__ == "__main__":
    main()
