#!/usr/bin/env python3
from __future__ import annotations

import sqlite3
from pathlib import Path
import sys
import tempfile

PROJECT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PROJECT))

from account_store import AccountStore, hash_password  # noqa: E402


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-schema-upgrade-") as temp:
        root = Path(temp)
        db_path = root / "accounts.db"
        legacy_schema = (PROJECT / "tests" / "schema_pre_cert_admin.sql").read_text()
        with sqlite3.connect(db_path) as db:
            db.executescript(legacy_schema)
            now = 1_700_000_000
            cur = db.execute(
                "INSERT INTO users(display_name,password_hash,status,created_at,updated_at) VALUES(?,?,?,?,?)",
                ("LegacyUser", hash_password("legacy-password-123", n=1024), "active", now, now),
            )
            uid = int(cur.lastrowid)
            db.execute(
                "INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at,last_used_at) "
                "VALUES(?,?,?,?,?,?)",
                (uid, "Old Uzebox", "0" * 64, "1234", now, now + 1),
            )
            # Emulate the immediately previous official-ROM schema: current release
            # only, no publish flag, release notes, or retained history table.
            db.executescript(
                """
                CREATE TABLE official_roms(
                    id INTEGER PRIMARY KEY AUTOINCREMENT,
                    room_rom_id TEXT NOT NULL UNIQUE,
                    build INTEGER NOT NULL DEFAULT 1,
                    title TEXT NOT NULL,
                    version TEXT NOT NULL DEFAULT '',
                    description TEXT NOT NULL DEFAULT '',
                    file_name TEXT NOT NULL UNIQUE,
                    stored_name TEXT NOT NULL UNIQUE,
                    file_size INTEGER NOT NULL,
                    sha256 TEXT NOT NULL,
                    uploaded_by INTEGER,
                    created_at INTEGER NOT NULL,
                    updated_at INTEGER NOT NULL
                );
                """
            )
            db.execute(
                "INSERT INTO official_roms(room_rom_id,build,title,version,description,file_name,stored_name,file_size,sha256,uploaded_by,created_at,updated_at) "
                "VALUES(?,?,?,?,?,?,?,?,?,?,?,?)",
                ("OLDROM01", 7, "Old ROM", "v7", "legacy catalog", "OLDROM.UZE",
                 "rom-old.uze", 1024, "1" * 64, uid, now, now + 2),
            )
            db.commit()

        store = AccountStore(
            str(db_path),
            "upgrade-test-device-pepper-with-at-least-32-characters",
            scrypt_n=1024,
        )
        store.initialize()

        with store.connect() as db:
            user = db.execute(
                "SELECT display_name,status FROM users WHERE id=?", (uid,)
            ).fetchone()
            device = db.execute(
                "SELECT label,code_last4,last_used_at FROM device_codes WHERE user_id=?",
                (uid,),
            ).fetchone()
            tables = {
                row[0]
                for row in db.execute(
                    "SELECT name FROM sqlite_master WHERE type='table'"
                )
            }
            assert user["display_name"] == "LegacyUser" and user["status"] == "active"
            assert tuple(device) == ("Old Uzebox", "1234", now + 1)
            assert "account_founders" in tables
            assert "device_certificates" in tables
            assert "device_certificate_downloads" in tables
            assert "official_roms" in tables and "official_rom_releases" in tables
            rom_columns = {row[1] for row in db.execute("PRAGMA table_info(official_roms)")}
            assert {"build", "published", "release_notes"}.issubset(rom_columns)
            old_rom = db.execute("SELECT room_rom_id,build,published,release_notes FROM official_roms WHERE room_rom_id='OLDROM01'").fetchone()
            assert tuple(old_rom) == ("OLDROM01", 7, 1, "")
            history = db.execute("SELECT room_rom_id,build,stored_name,sha256 FROM official_rom_releases WHERE rom_id=(SELECT id FROM official_roms WHERE room_rom_id='OLDROM01')").fetchone()
            assert tuple(history) == ("OLDROM01", 7, "rom-old.uze", "1" * 64)
            # Safe-default migrations may add permissions but must not remove the user/device.
            assert db.execute(
                "SELECT COUNT(*) FROM user_permissions WHERE user_id=?", (uid,)
            ).fetchone()[0] > 0

    print("PASS: pre-history account/ROM DB upgrades in place without losing users/devices/releases")


if __name__ == "__main__":
    main()
