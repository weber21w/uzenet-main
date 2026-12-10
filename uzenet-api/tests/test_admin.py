#!/usr/bin/env python3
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

from account_store import KNOWN_PERMISSIONS  # noqa: E402
from app import UzeNetApplication  # noqa: E402


def request(application, method: str, target: str, body=None, cookie="", csrf=""):
    parsed = urlparse(target)
    encoded = json.dumps(body).encode() if body is not None else b""
    environ = {
        "REQUEST_METHOD": method,
        "PATH_INFO": parsed.path,
        "QUERY_STRING": parsed.query,
        "REMOTE_ADDR": "192.0.2.91",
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

    payload = b"".join(application(environ, start_response))
    status = int(captured["status"].split()[0])
    return status, json.loads(payload or b"{}")


def session(application, user_id: int):
    cookie = application._session_cookie(user_id)[1].split(";", 1)[0]
    status, me = request(application, "GET", "/api/me", cookie=cookie)
    assert status == 200
    return cookie, me["csrf_token"], me


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-admin-test-") as temp:
        root = Path(temp)
        radio_restarts = []
        app = UzeNetApplication(
            {
                "UZENET_DB_PATH": str(root / "accounts.db"),
                "UZENET_DEVICE_PEPPER": "admin-test-pepper-with-at-least-32-characters",
                "UZENET_SESSION_SECRET": "admin-test-session-secret-with-at-least-32-characters",
                "UZENET_COOKIE_SECURE": "0",
                "UZENET_SCRYPT_N": "1024",
                "UZENET_ROM_DIR": str(root / "roms"),
                "UZENET_ROM_UPDATER_DIR": str(root / "rom-updater"),
                "UZENET_CERT_DOWNLOAD_DIR": str(root / "cert-downloads"),
                "UZENET_ROOM_STATUS_PATH": str(root / "room-status.json"),
                "UZENET_RADIO_STATUS_PATH": str(root / "radio-status.json"),
                "UZENET_ROMS_STATUS_PATH": str(root / "roms-status.json"),
                "UZENET_RADIO_HEALTH_PATH": str(root / "station-health.tsv"),
                "RADIO_CONTROL": lambda uid: radio_restarts.append(uid) or True,
            }
        )
        now = int(time.time())
        (root / "room-status.json").write_text(json.dumps({
            "schema":1, "service":"room", "generated_at":now,
            "summary":{"clients":2,"authenticated":2,"certificate_clients":1,"sidecars":3,"open_matches":1,"running_matches":1},
            "counters":{"accepted":7,"login_ok":6,"login_failed":1,"tls_failed":0},
            "clients":[{"uid":2,"rom_id":"UZRADIO1","certificate":True,"tls":True,"idle_ms":10}],
            "matches":[{"id":4,"rom_id":"GAME0001","state":"running","players":2,"slots":2,"min_players":2,"frame":99}],
        }), encoding="utf-8")
        (root / "radio-status.json").write_text(json.dumps({
            "schema":1, "service":"radio", "generated_at":now, "room_connected":True,
            "stream_workers":1, "search_workers":0,
            "sessions":[{"uid":2,"protocol":5,"protocol_ready":True,"quality_bits":3,"quality_policy":0,"stream_workers":1,"search_workers":0,"buffer_samples":32000,"buffer_capacity":128000,"underruns":0,"drops":0,"audio_age_ms":25,"station":"Test Station"}],
        }), encoding="utf-8")
        (root / "roms-status.json").write_text(json.dumps({
            "schema":1, "service":"roms", "generated_at":now, "room_connected":True,
            "checks_total":4,
            "checks":[{"uid":2,"room_rom_id":"UZRADIO1","client_build":11,"official_build":11,"result":"current","result_code":1,"checked_at":now,"age_seconds":0}],
        }), encoding="utf-8")
        with app.store.connect() as db:
            db.execute(
                "INSERT INTO official_roms(room_rom_id,build,title,version,description,file_name,stored_name,file_size,sha256,created_at,updated_at) "
                "VALUES(?,?,?,?,?,?,?,?,?,?,?)",
                ("UZRADIO1", 12, "UzeNet Radio", "v12", "", "UZRADIO.UZE", "radio-test.uze", 123, "0" * 64, now, now),
            )
        (root / "station-health.tsv").write_text(
            f"# generated_unix={now}\n1\t0\t1\t10\tmp3\tGood\n0\t0\t1\t0\t\tBad\n",
            encoding="utf-8",
        )
        founder_id, _ = app.store.register("Founder_One", "founder-password-123", None)
        admin_id, _ = app.store.register("Admin_One", "administrator-password-123", None)
        user_id, _ = app.store.register("Player_Two", "ordinary-user-password-123", None)
        app.store.make_founder(founder_id)
        with app.store.connect() as db:
            db.execute(
                "INSERT INTO user_permissions(user_id,permission,granted_at) "
                "VALUES(?,?,strftime('%s','now'))",
                (admin_id, "admin.access"),
            )
            # Founder rights must not depend on editable permission rows.
            db.execute("DELETE FROM user_permissions WHERE user_id=?", (founder_id,))

        founder_cookie, founder_csrf, founder = session(app, founder_id)
        admin_cookie, admin_csrf, admin = session(app, admin_id)
        user_cookie, user_csrf, user = session(app, user_id)
        assert founder["role"] == "founder" and founder["is_founder"] and founder["is_admin"]
        assert set(founder["permissions"]) == set(KNOWN_PERMISSIONS)
        assert admin["role"] == "admin" and admin["is_admin"] and not admin["is_founder"]
        assert user["role"] == "user" and not user["is_admin"]

        status, result = request(app, "GET", "/api/admin/users", cookie=user_cookie)
        assert status == 403 and "administrator" in result["error"].lower()

        status, result = request(app, "GET", "/api/admin/operations", cookie=user_cookie)
        assert status == 403 and "administrator" in result["error"].lower()

        status, result = request(app, "GET", "/api/admin/operations", cookie=admin_cookie)
        assert status == 200
        assert result["room"]["available"] and not result["room"]["stale"]
        assert result["room"]["summary"]["clients"] == 2
        assert result["radio"]["available"] and result["radio"]["room_connected"]
        assert result["radio"]["sessions"][0]["station"] == "Test Station"
        assert result["radio"]["sessions"][0]["rom_build"]["client_build"] == 11
        assert result["radio"]["sessions"][0]["rom_build"]["catalog_build"] == 12
        assert result["radio"]["sessions"][0]["rom_build"]["catalog_result"] == "update"
        assert result["room"]["clients"][0]["rom_build"]["catalog_result"] == "update"
        assert result["roms"]["available"] and result["roms"]["room_connected"]
        assert result["roms"]["checks"][0]["catalog_build"] == 12
        assert result["radio"]["station_health"]["healthy"] == 1
        assert result["radio"]["station_health"]["unhealthy"] == 1

        status, result = request(
            app, "POST", "/api/admin/radio/restart", {"uid": 2},
            user_cookie, user_csrf,
        )
        assert status == 403 and not radio_restarts
        status, result = request(
            app, "POST", "/api/admin/radio/restart", {"uid": 2},
            admin_cookie, admin_csrf,
        )
        assert status == 200 and result["ok"] and radio_restarts == [2]
        status, _ = request(
            app, "POST", "/api/admin/radio/restart", {"uid": 2},
            admin_cookie, "wrong-csrf",
        )
        assert status == 401 and radio_restarts == [2]
        with app.store.connect() as db:
            assert db.execute(
                "SELECT COUNT(*) FROM audit_log WHERE event='admin.radio_restart' AND detail='target_uid=2'"
            ).fetchone()[0] == 1

        status, result = request(app, "GET", "/api/admin/users", cookie=admin_cookie)
        assert status == 200
        assert set(result["permissions"]) == set(KNOWN_PERMISSIONS)
        by_name = {item["display_name"]: item for item in result["users"]}
        assert by_name["Founder_One"]["role"] == "founder"
        assert set(by_name["Founder_One"]["permissions"]) == set(KNOWN_PERMISSIONS)
        assert by_name["Player_Two"]["active_devices"] == 0
        assert by_name["Player_Two"]["ssl_devices"] == 0
        assert "last_login_at" in by_name["Player_Two"]
        assert "last_device_at" in by_name["Player_Two"]

        status, result = request(
            app,
            "POST",
            f"/api/admin/users/{user_id}/permissions",
            {"permission": "ssh.use", "enabled": True},
            admin_cookie,
            admin_csrf,
        )
        assert status == 200 and "ssh.use" in result["user"]["permissions"]

        status, result = request(
            app,
            "POST",
            f"/api/admin/users/{user_id}/permissions",
            {"permission": "admin.access", "enabled": True},
            admin_cookie,
            admin_csrf,
        )
        assert status == 200 and result["user"]["role"] == "admin"
        _, _, promoted = session(app, user_id)
        assert promoted["is_admin"]

        status, result = request(
            app,
            "POST",
            f"/api/admin/users/{founder_id}/permissions",
            {"permission": "ssh.use", "enabled": False},
            admin_cookie,
            admin_csrf,
        )
        assert status == 403 and "founder" in result["error"].lower()
        assert set(app.store.get_user(founder_id)["permissions"]) == set(KNOWN_PERMISSIONS)

        status, result = request(
            app,
            "POST",
            f"/api/admin/users/{admin_id}/permissions",
            {"permission": "admin.access", "enabled": False},
            founder_cookie,
            founder_csrf,
        )
        assert status == 200 and result["user"]["role"] == "user"
        status, _ = request(app, "GET", "/api/admin/users", cookie=admin_cookie)
        assert status == 403

        # CSRF remains mandatory for privilege changes.
        status, _ = request(
            app,
            "POST",
            f"/api/admin/users/{user_id}/permissions",
            {"permission": "ssh.use", "enabled": False},
            founder_cookie,
            "wrong-csrf",
        )
        assert status == 401

        with app.store.connect() as db:
            events = [
                row[0]
                for row in db.execute(
                    "SELECT event FROM audit_log WHERE event LIKE 'admin.permission_%'"
                )
            ]
        assert "admin.permission_granted" in events
        assert "admin.permission_revoked" in events

    print("PASS: founder/admin roles, immutable founders, privilege toggles, and audit")


if __name__ == "__main__":
    main()
