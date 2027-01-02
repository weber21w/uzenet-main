#!/usr/bin/env python3
"""Admin guest-pass routes: a missing pass is a 404, not a crash.

account_store raised NotFoundError without defining it, so editing, revoking
or deleting an unknown guest pass died with NameError instead of answering.
"""
from __future__ import annotations

from pathlib import Path
import sys
import tempfile

PROJECT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PROJECT))
sys.path.insert(0, str(Path(__file__).resolve().parent))

from app import UzeNetApplication  # noqa: E402
from test_admin import request, session  # noqa: E402


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-guest-pass-test-") as temp:
        root = Path(temp)
        app = UzeNetApplication(
            {
                "UZENET_DB_PATH": str(root / "accounts.db"),
                "UZENET_DEVICE_PEPPER": "guest-pass-test-pepper-with-at-least-32-characters",
                "UZENET_SESSION_SECRET": "guest-pass-test-session-secret-with-at-least-32-chars",
                "UZENET_COOKIE_SECURE": "0",
                "UZENET_SCRYPT_N": "1024",
                "UZENET_ROM_DIR": str(root / "roms"),
                "UZENET_ROM_UPDATER_DIR": str(root / "rom-updater"),
                "UZENET_CERT_DOWNLOAD_DIR": str(root / "cert-downloads"),
            }
        )
        founder_id, _ = app.store.register("Founder_One", "founder-password-123", None)
        app.store.make_founder(founder_id)
        cookie, csrf, _ = session(app, founder_id)

        missing = "/api/admin/guest-passes/999999"
        for method, target, body in (
            ("PUT", missing, {"permissions": []}),
            ("POST", missing + "/revoke", None),
            ("DELETE", missing, None),
        ):
            status, result = request(app, method, target, body, cookie=cookie, csrf=csrf)
            assert status == 404, (method, target, status, result)
            assert result["error"] == "Guest pass not found.", result

        status, created = request(
            app, "POST", "/api/admin/guest-passes",
            {"label": "Test pass", "permissions": []}, cookie=cookie, csrf=csrf,
        )
        assert status == 201, created
        pass_id = created["pass"]["id"]
        status, result = request(
            app, "POST", f"/api/admin/guest-passes/{pass_id}/revoke", None,
            cookie=cookie, csrf=csrf,
        )
        assert status == 200 and result["pass"]["revoked_at"], result
        status, result = request(
            app, "DELETE", f"/api/admin/guest-passes/{pass_id}", None,
            cookie=cookie, csrf=csrf,
        )
        assert status == 200 and result == {"ok": True}, result

    print("PASS: admin guest-pass routes return 404 for a missing pass")


if __name__ == "__main__":
    main()
