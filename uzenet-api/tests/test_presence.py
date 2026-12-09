"""Presence privacy, session expiry, native clients and HTTP authorization."""
import json
from pathlib import Path
import tempfile
import time

from test_admin_invites import request, session, UzeNetApplication


def main():
    with tempfile.TemporaryDirectory(prefix="uzenet-presence-") as temp:
        root = Path(temp)
        config = {
            "UZENET_DB_PATH": str(root / "accounts.db"),
            "UZENET_DEVICE_PEPPER": "presence-test-pepper-with-at-least-32-characters",
            "UZENET_SESSION_SECRET": "presence-test-session-with-at-least-32-characters",
            "UZENET_COOKIE_SECURE": "0", "UZENET_SCRYPT_N": "1024",
            "UZENET_CERT_DOWNLOAD_DIR": str(root / "certs"),
            "UZENET_ROM_DIR": str(root / "roms"),
            "UZENET_PREFERENCES_ROOT": str(root / "preferences"),
            "UZENET_ROOM_STATUS_PATH": str(root / "room.json"),
        }
        app = UzeNetApplication(config)
        alice, _ = app.store.register("Alice", "alice-password-123", None)
        bob, _ = app.store.register("Bob", "bob-password-123", None)
        guest, _ = app.store.register("Guest123", "guest-password-123", None)
        with app.store.connect() as db:
            db.execute("INSERT INTO user_permissions VALUES(?,?,?)", (guest, "browser.guest", int(time.time())))

        def public():
            status, data = request(app, "GET", "/api/presence")
            assert status == 200
            assert set(data) == {"count", "users", "truncated"}
            return data

        assert public()["count"] == 0
        a, csrf = session(app, alice)
        a2, csrf2 = session(app, alice)
        assert public()["users"] == ["Alice"]
        assert request(app, "POST", "/api/presence")[0] == 401
        assert request(app, "POST", "/api/presence", cookie=a, csrf="wrong")[0] == 401
        assert request(app, "POST", "/api/presence", cookie=a, csrf=csrf)[0] == 200
        route = "/api/account/presence"
        assert request(app, "PUT", route, {"hide_online_status": True}, a, "wrong")[0] == 401
        for value in ("false", 1, None, []):
            assert request(app, "PUT", route, {"hide_online_status": value}, a, csrf)[0] == 400
        assert request(app, "PUT", route, {"hide_online_status": True}, a, csrf)[0] == 200
        assert public()["count"] == 0
        assert request(app, "GET", "/api/me", cookie=a)[1]["hide_online_status"] is True
        assert UzeNetApplication(config).presence.hidden(alice)

        room = {"schema": 1, "service": "room", "generated_at": int(time.time()), "clients": [
            {"uid": alice, "ip": "192.0.2.1", "name": "PRIVATE"}, {"uid": bob},
            {"uid": bob}, {"uid": guest}, {"uid": 0}, {"uid": 65000}, {"uid": "1"}]}
        (root / "room.json").write_text(json.dumps(room))
        assert public()["users"] == ["Bob"]
        assert "PRIVATE" not in json.dumps(public())
        assert "192.0.2.1" not in json.dumps(public())
        with app.store.connect() as db:
            db.execute("UPDATE users SET status='suspended' WHERE id=?", (bob,))
        assert public()["count"] == 0
        with app.store.connect() as db:
            db.execute("UPDATE users SET status='active' WHERE id=?", (bob,))
        room["generated_at"] -= 30
        (root / "room.json").write_text(json.dumps(room))
        assert public()["count"] == 0
        (root / "room.json").write_text("invalid")
        assert public()["count"] == 0

        assert request(app, "PUT", route, {"hide_online_status": False}, a, csrf)[0] == 200
        assert public()["count"] == 1
        assert request(app, "POST", "/api/logout", cookie=a, csrf=csrf)[0] == 200
        assert public()["count"] == 1  # A second browser session is still active.
        assert request(app, "POST", "/api/logout", cookie=a2, csrf=csrf2)[0] == 200
        assert public()["count"] == 0

        b, bcsrf = session(app, bob)
        with app.store.connect() as db:
            db.execute("UPDATE account_presence_sessions SET last_seen=?", (int(time.time()) - 91,))
        assert public()["count"] == 0
        assert request(app, "POST", "/api/presence", cookie=b, csrf=bcsrf)[0] == 200
        assert public()["users"] == ["Bob"]
        with app.store.connect() as db:
            db.execute("UPDATE account_presence_sessions SET expires_at=?", (int(time.time()) - 1,))
        assert public()["count"] == 0

        login = {"display_name": "Alice", "password": "alice-password-123", "hide_online_status": True}
        assert request(app, "POST", "/api/login", login)[0] == 200
        assert app.presence.hidden(alice) and public()["count"] == 0
        login.pop("hide_online_status")
        assert request(app, "POST", "/api/login", login)[0] == 200
        assert app.presence.hidden(alice)  # Older clients preserve the preference.
        login["hide_online_status"] = "false"
        assert request(app, "POST", "/api/login", login)[0] == 400
        login["hide_online_status"] = False
        login["password"] = "wrong-password"
        assert request(app, "POST", "/api/login", login)[0] == 401
        assert app.presence.hidden(alice)
        login["password"] = "alice-password-123"
        assert request(app, "POST", "/api/login", login)[0] == 200
        assert public()["users"] == ["Alice"]
    print("PASS: presence privacy, expiry, deduplication, Room clients, login/logout and CSRF")


if __name__ == "__main__":
    main()
