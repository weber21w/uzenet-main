#!/usr/bin/env python3
from __future__ import annotations

import datetime as dt
import fcntl
import gzip
import importlib.util
from pathlib import Path
import sqlite3
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("uzenet_db_backup", ROOT / "uzenet-db-backup/uzenet-db-backup.py")
mod = importlib.util.module_from_spec(spec)
assert spec.loader
spec.loader.exec_module(mod)

DAY = dt.datetime(2026, 12, 1, 9, 0, tzinfo=dt.timezone.utc)


class DbBackupTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.db = self.root / "accounts.db"
        self.dir = self.root / "daily"
        self.live = sqlite3.connect(self.db)
        self.addCleanup(self.live.close)
        self.live.execute("PRAGMA journal_mode=WAL")
        self.live.execute("CREATE TABLE users(id INTEGER PRIMARY KEY, name TEXT)")
        self.live.execute("INSERT INTO users(name) VALUES('first')")
        self.live.commit()

    def backup(self, day=0, keep=7, reserve=0):
        return mod.run(self.db, self.dir, keep, reserve, DAY + dt.timedelta(days=day))

    def unpack(self, path):
        out = self.root / "restored.db"
        out.write_bytes(gzip.decompress(path.read_bytes()))
        db = sqlite3.connect(out)
        try:
            return [r[0] for r in db.execute("SELECT name FROM users ORDER BY id")]
        finally:
            db.close()

    def only_finished(self):
        """No snapshot or half-written file is left behind."""
        self.assertEqual([p.name for p in self.dir.iterdir() if p.name.startswith(".snapshot")], [])

    def test_snapshot_while_the_database_is_in_use(self):
        # Committed rows still in the WAL are included; an open write is not.
        self.live.execute("INSERT INTO users(name) VALUES('in the wal')")
        self.live.commit()
        self.live.execute("INSERT INTO users(name) VALUES('not committed')")
        final, _ = self.backup()
        self.assertEqual(self.unpack(final), ["first", "in the wal"])
        self.live.commit()
        self.assertEqual(self.dir.stat().st_mode & 0o777, 0o700)
        self.only_finished()

    def test_keeps_the_newest_and_only_its_own_files(self):
        self.dir.mkdir()
        others = ["accounts-20261216-0855.db.gz", "accounts.db", "notes.txt", "accounts-20200101T000000Z.db.gz.bak"]
        for name in others:
            (self.dir / name).write_text("not ours")
        for day in range(5):
            final, removed = self.backup(day, keep=3)
        self.assertEqual([p.name for p in mod.backups(self.dir)],
                         [f"accounts-202612{d:02d}T090000Z.db.gz" for d in (3, 4, 5)])
        self.assertEqual(len(removed), 1)
        for name in others:
            self.assertTrue((self.dir / name).exists(), name)

    def test_new_backup_survives_a_clock_that_ran_ahead(self):
        self.backup(400, keep=1)
        final, _ = self.backup(0, keep=1)
        self.assertEqual(mod.backups(self.dir), [final])

    def test_failures_remove_nothing(self):
        for day in range(2):
            self.backup(day)
        before = mod.backups(self.dir)
        with mock.patch.object(mod, "compress", side_effect=mod.BackupError("bad")):
            with self.assertRaises(mod.BackupError):
                self.backup(2, keep=1)
        with self.assertRaisesRegex(mod.BackupError, "not enough free space"):
            self.backup(3, keep=1, reserve=1 << 60)
        self.assertEqual(mod.backups(self.dir), before)
        self.only_finished()

    def test_damaged_database_is_refused(self):
        self.backup(0)
        bad = self.root / "bad.db"
        bad.write_bytes(b"this is not a database" * 500)
        with self.assertRaises((mod.BackupError, sqlite3.Error)):
            mod.run(bad, self.dir, 1, 0, DAY + dt.timedelta(days=1))
        self.assertEqual(len(mod.backups(self.dir)), 1)
        self.only_finished()

    def test_one_at_a_time_and_leftovers_cleared(self):
        self.dir.mkdir()
        (self.dir / ".snapshot.db").write_text("left by a killed run")
        with (self.dir / ".lock").open("w") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            with self.assertRaisesRegex(mod.BackupError, "already running"):
                self.backup()
        final, _ = self.backup()
        self.assertEqual(self.unpack(final), ["first"])
        self.only_finished()

    def test_command_reports_failure(self):
        with mock.patch("sys.stderr"):
            self.assertEqual(mod.main(["--database", str(self.root / "none.db"), "--directory", str(self.dir)]), 1)


if __name__ == "__main__":
    unittest.main()
