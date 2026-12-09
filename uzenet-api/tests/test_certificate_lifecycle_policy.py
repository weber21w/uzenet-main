#!/usr/bin/env python3
from __future__ import annotations

import os
from pathlib import Path
import sqlite3
import subprocess
import sys
import tempfile
import time

HERE = Path(__file__).resolve().parent
API = HERE.parent
sys.path.insert(0, str(API))

from account_store import AccountStore

PEPPER = "certificate-lifecycle-policy-test-pepper-32-chars"


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-cert-policy-") as temp:
        dbpath = Path(temp) / "accounts.db"
        store = AccountStore(str(dbpath), PEPPER, scrypt_n=1024)
        store.initialize()
        now = int(time.time())
        with store.connect() as db:
            cur = db.execute(
                "INSERT INTO users(display_name,password_hash,status,created_at,updated_at) VALUES(?,?,?,?,?)",
                ("LIFETEST", "!", "active", now, now),
            )
            uid = int(cur.lastrowid)
            specs = [
                ("Expired ESP", now - 10, b"E" * 32),
                ("Renew Soon", now + 30 * 86400, b"R" * 32),
                ("Long Lived", now + 400 * 86400, b"L" * 32),
            ]
            for idx, (label, expiry, pubkey) in enumerate(specs, 1):
                d = db.execute(
                    "INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) VALUES(?,?,?,?,?)",
                    (uid, label, f"{idx:064x}", f"{idx:04d}", now),
                )
                did = int(d.lastrowid)
                db.execute(
                    "INSERT INTO device_certificates(device_code_id,pubkey_sha256,certificate_serial,not_before_at,not_after_at,created_at) "
                    "VALUES(?,?,?,?,?,?)",
                    (did, pubkey, f"{idx:02X}", now - 86400, expiry, now),
                )

        rows = {row["label"]: row for row in store.list_device_codes(uid, 180)}
        assert rows["Expired ESP"]["renewal_state"] == "expired"
        assert rows["Renew Soon"]["renewal_state"] == "renew_now"
        assert rows["Long Lived"]["renewal_state"] == "ok"
        assert rows["Renew Soon"]["days_remaining"] in {29, 30}
        due = store.list_expiring_certificates(180)
        assert [row["label"] for row in due] == ["Expired ESP", "Renew Soon"]
        summary = store.certificate_lifecycle_summary(180)
        assert summary["total"] == 3 and summary["expired"] == 1
        assert summary["renew_now"] == 1 and summary["ok"] == 1 and summary["unknown"] == 0
        assert summary["next_expiry_at"] is not None
        admin = store.list_admin_users(180)
        life = next(user for user in admin if user["display_name"] == "LIFETEST")
        admin_states = {d["label"]: d["renewal_state"] for d in life["devices"]}
        assert admin_states == {"Expired ESP": "expired", "Renew Soon": "renew_now", "Long Lived": "ok"}

        env = os.environ.copy()
        env.update({"UZENET_DB_PATH": str(dbpath), "UZENET_DEVICE_PEPPER": PEPPER, "UZENET_SCRYPT_N": "1024"})
        output = subprocess.run(
            [sys.executable, str(API / "manage.py"), "cert-expiring", "--days", "180"],
            env=env, check=True, text=True, stdout=subprocess.PIPE,
        ).stdout
        assert "Expired ESP" in output and "Renew Soon" in output and "Long Lived" not in output

    print("PASS: renewal-before-expiry policy marks expired/renew-soon certificates and CLI reports them")


if __name__ == "__main__":
    main()
