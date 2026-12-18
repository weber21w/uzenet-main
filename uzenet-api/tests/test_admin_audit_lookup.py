#!/usr/bin/env python3
"""Last-login lookups stay bounded after upgrading a large audit database."""
from pathlib import Path
import sys
import tempfile

PROJECT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PROJECT))
from account_store import AccountStore


def main():
    with tempfile.TemporaryDirectory(prefix="uzenet-admin-audit-") as temp:
        root = Path(temp)
        schema = PROJECT / "schema.sql"
        old_schema = root / "old-schema.sql"
        old_schema.write_text(schema.read_text().replace(
            "CREATE INDEX IF NOT EXISTS audit_log_user_event_created\n"
            "\tON audit_log(user_id,event,created_at DESC);", ""
        ))
        store = AccountStore(str(root / "accounts.db"), "test-only-pepper-" * 3,
                             schema_path=str(old_schema))
        store.initialize()
        with store.connect() as db:
            db.executemany(
                "INSERT INTO users(display_name,password_hash,created_at,updated_at) "
                "VALUES(?,'test-only',0,0)", [(f"Test{i}",) for i in range(4)]
            )
            db.executemany("INSERT INTO audit_log(user_id,event,created_at) VALUES(?,?,?)", [
                (1, "account.login_succeeded", 10),
                (1, "account.login_succeeded", 20),
                (1, "account.login_failed", 30),
                (2, "account.login_succeeded", 15),
                (3, "account.login_failed", 40),
            ])
            db.executemany(
                "INSERT INTO audit_log(event,created_at) VALUES('test.unrelated',?)",
                ((i,) for i in range(100, 20100))
            )
        # Existing databases run the schema on startup too. Repeated upgrades
        # must preserve all events and install the lookup index idempotently.
        store.schema_path = schema
        store.initialize()
        store.initialize()
        connect = store.connect
        steps = 0

        def count_step():
            nonlocal steps
            steps += 1
            return 0

        def measured_connect():
            db = connect()
            db.set_progress_handler(count_step, 1)
            return db

        store.connect = measured_connect
        rows = store.list_admin_users()
        assert [r["last_login_at"] for r in rows] == [20, 15, None, None]
        # Count SQLite VM instructions, not wall time: a scan of unrelated
        # history fails regardless of machine speed or filesystem caching.
        assert steps < 3000, f"Last-login queries scanned audit history: {steps} steps"
        with connect() as db:
            # The one-time browser.use default migration adds its own audit row.
            assert db.execute("SELECT COUNT(*) FROM audit_log WHERE event!='account.browser_defaults_migrated'").fetchone()[0] == 20005
        print(f"PASS: existing-schema upgrade; correct last logins; {steps} VM steps")


if __name__ == "__main__":
    main()
