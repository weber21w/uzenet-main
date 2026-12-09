#!/usr/bin/env python3
from __future__ import annotations
import hashlib
import importlib.util
import io
import json
import os
from pathlib import Path
import sqlite3
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("uzenet_maintenance", ROOT / "uzenet-maintenance.py")
mod = importlib.util.module_from_spec(spec)
assert spec.loader
spec.loader.exec_module(mod)


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def prepare(root: Path):
    dbp = root / "var/lib/uzenet/accounts.db"
    romdir = root / "var/lib/uzenet/roms"
    romdir.mkdir(parents=True)
    dbp.parent.mkdir(parents=True, exist_ok=True)
    old = b"UZEBOX-old-release"
    new = b"UZEBOX-new-release"
    (romdir / "old.uze").write_bytes(old)
    (romdir / "new.uze").write_bytes(new)
    (romdir / "orphan.bin").write_bytes(b"orphan")
    with sqlite3.connect(dbp) as db:
        db.executescript("""
        PRAGMA foreign_keys=ON;
        CREATE TABLE users(id INTEGER PRIMARY KEY,status TEXT NOT NULL,display_name TEXT NOT NULL);
        INSERT INTO users VALUES(1,'active','ScoreUser');
        CREATE TABLE highscore_boards(
          room_rom_id TEXT NOT NULL,board_id INTEGER NOT NULL,enabled INTEGER NOT NULL,sort_order TEXT NOT NULL,
          name TEXT NOT NULL,unit TEXT NOT NULL,created_at INTEGER NOT NULL,updated_at INTEGER NOT NULL,
          PRIMARY KEY(room_rom_id,board_id));
        CREATE TABLE highscores(
          id INTEGER PRIMARY KEY,room_rom_id TEXT NOT NULL,board_id INTEGER NOT NULL,user_id INTEGER NOT NULL REFERENCES users(id),
          score INTEGER NOT NULL,created_at INTEGER NOT NULL,UNIQUE(room_rom_id,board_id,user_id,score));
        INSERT INTO highscore_boards VALUES('TESTROM1',0,1,'high','High Scores','points',1,1);
        INSERT INTO highscores VALUES(1,'TESTROM1',0,1,4242,1);
        CREATE TABLE official_roms(
          id INTEGER PRIMARY KEY,room_rom_id TEXT NOT NULL,build INTEGER NOT NULL,title TEXT NOT NULL,
          version TEXT NOT NULL,description TEXT NOT NULL DEFAULT '',release_notes TEXT NOT NULL DEFAULT '',
          file_name TEXT NOT NULL,stored_name TEXT NOT NULL,file_size INTEGER NOT NULL,sha256 TEXT NOT NULL,
          uploaded_by INTEGER,published INTEGER NOT NULL DEFAULT 1,created_at INTEGER NOT NULL,updated_at INTEGER NOT NULL);
        CREATE TABLE official_rom_releases(
          id INTEGER PRIMARY KEY,rom_id INTEGER NOT NULL REFERENCES official_roms(id) ON DELETE CASCADE,
          room_rom_id TEXT NOT NULL,build INTEGER NOT NULL,version TEXT NOT NULL,release_notes TEXT NOT NULL DEFAULT '',
          file_name TEXT NOT NULL,stored_name TEXT NOT NULL,file_size INTEGER NOT NULL,sha256 TEXT NOT NULL,
          uploaded_by INTEGER,created_at INTEGER NOT NULL);
        """)
        db.execute("INSERT INTO official_roms VALUES(1,'TESTROM1',2,'Test','2','','','TEST.UZE','new.uze',?,?,?,1,1,2)",
                   (len(new), sha(new), None))
        db.execute("INSERT INTO official_rom_releases VALUES(1,1,'TESTROM1',1,'1','','TEST.UZE','old.uze',?,?,NULL,1)",
                   (len(old), sha(old)))
        db.execute("INSERT INTO official_rom_releases VALUES(2,1,'TESTROM1',2,'2','','TEST.UZE','new.uze',?,?,NULL,2)",
                   (len(new), sha(new)))
    prefs = root / "var/lib/uzenet/preferences"
    prefs.mkdir(parents=True)
    (prefs / "00001.prefs").write_text("radio.volume=80\n")
    radio = root / "var/lib/uzenet-radio/favorites"
    radio.mkdir(parents=True)
    (radio / "00001.tsv").write_text("station\n")
    etc = root / "etc/uzenet"
    etc.mkdir(parents=True)
    (etc / "api.env").write_text("UZENET_SESSION_SECRET=secret\n")
    (etc / "server.key").write_text("PRIVATE\n")
    (etc / "server.crt").write_text("CERT\n")
    enroll_etc = etc / "enrollment"
    enroll_etc.mkdir()
    (enroll_etc / "enroll-ca.key").write_text("ENROLL-CA-PRIVATE\n")
    (enroll_etc / "UZCA.BIN").write_bytes(b"public-enrollment-ca")
    # Root-CA rotation has one prepared slot and one rollback slot. They are
    # normally not populated at the same time, but backup must preserve either.
    runtime_etc = etc / "runtime"; runtime_etc.mkdir()
    (runtime_etc / "runtime-ca.key").write_text("RUNTIME-CA-PRIVATE\n")
    (runtime_etc / "runtime-ca.crt").write_text("RUNTIME-CA-PUBLIC\n")
    (runtime_etc / "room-server.key").write_text("ROOM-LEAF-PRIVATE\n")
    (runtime_etc / "room-server.crt").write_text("ROOM-LEAF-PUBLIC\n")
    (runtime_etc / "runtime.json").write_text("{}\n")
    enroll_next = etc / "enrollment-next"; enroll_next.mkdir()
    (enroll_next / "enroll-ca.key").write_text("NEXT-ENROLL-CA-PRIVATE\n")
    enroll_previous = etc / "enrollment-previous"; enroll_previous.mkdir()
    (enroll_previous / "enroll-ca.key").write_text("PREVIOUS-ENROLL-CA-PRIVATE\n")
    enroll_pending = root / "var/lib/uzenet/enrollments"
    enroll_pending.mkdir(parents=True)
    (enroll_pending / "enroll-pending.bin").write_bytes(b"pending-private-client-key")
    certdl = root / "var/lib/uzenet/cert-downloads"
    certdl.mkdir(parents=True)
    (certdl / "private-once.bin").write_bytes(b"do-not-back-up")
    stations = root / "etc/uzenet-radio"
    stations.mkdir(parents=True)
    (stations / "stations.tsv").write_text("genre\tstation\thttps://example.invalid\n")
    return old, new


def main():
    with tempfile.TemporaryDirectory() as td:
        base = Path(td)
        live = base / "live"
        old, new = prepare(live)
        report = mod.rom_integrity(live / "var/lib/uzenet/accounts.db", live / "var/lib/uzenet/roms")
        assert not report["errors"], report
        assert report["orphans"] == ["orphan.bin"]

        # Restore must remember which services were actually active so it does
        # not turn intentionally stopped core services on afterward.
        real_run = mod.subprocess.run
        states = {"svc-a": 0, "svc-b": 3, "svc-c": 0}
        calls = []
        class Result:
            def __init__(self, returncode):
                self.returncode = returncode
        def fake_run(argv, **kwargs):
            calls.append(tuple(argv))
            if argv[:3] == ["systemctl", "is-active", "--quiet"]:
                return Result(states[argv[3]])
            return Result(0)
        mod.subprocess.run = fake_run
        try:
            assert mod.active_services(("svc-a", "svc-b", "svc-c")) == ("svc-a", "svc-c")
        finally:
            mod.subprocess.run = real_run
        assert ("systemctl", "is-active", "--quiet", "svc-b") in calls

        quarantine = base / "quarantine"
        mod.quarantine_orphans(live / "var/lib/uzenet/roms", report["orphans"], quarantine)
        assert (quarantine / "orphan.bin").read_bytes() == b"orphan"

        archive = base / "backup.tar.gz"
        mod.create_backup(live, archive)
        assert archive.stat().st_mode & 0o777 == 0o600
        try:
            mod.create_backup(live, archive)
        except RuntimeError as exc:
            assert "already exists" in str(exc)
        else:
            raise AssertionError("backup unexpectedly overwrote an existing archive")
        verified = mod.verify_backup(archive)
        assert verified["integrity"]["releases"] == 2

        # A ROM changing after the snapshot/preflight check but before its copy
        # must abort the backup rather than publishing a DB/ROM-incoherent archive.
        race_archive = base / "race.tar.gz"
        real_copy_regular = mod.copy_regular
        raced = False
        def racing_copy(src: Path, dst: Path):
            nonlocal raced
            if not raced and src.name == "old.uze":
                raced = True
                src.write_bytes(b"UZEBOX-raced-release")
            return real_copy_regular(src, dst)
        mod.copy_regular = racing_copy
        try:
            try:
                mod.create_backup(live, race_archive)
            except RuntimeError as exc:
                assert "source changed during backup" in str(exc), exc
            else:
                raise AssertionError("ROM race produced an incoherent backup")
        finally:
            mod.copy_regular = real_copy_regular
            (live / "var/lib/uzenet/roms/old.uze").write_bytes(old)
        assert not race_archive.exists()

        with tarfile.open(archive, "r:gz") as tf:
            names = set(tf.getnames())
        assert "var/lib/uzenet/roms/old.uze" in names
        assert "var/lib/uzenet/roms/new.uze" in names
        assert "var/lib/uzenet/roms/orphan.bin" not in names
        assert not any("cert-downloads" in n for n in names)
        assert "etc/uzenet/server.key" in names
        assert "etc/uzenet/enrollment/enroll-ca.key" in names
        assert "etc/uzenet/enrollment/UZCA.BIN" in names
        assert "etc/uzenet/runtime/runtime-ca.key" in names
        assert "etc/uzenet/runtime/room-server.key" in names
        assert "etc/uzenet/enrollment-next/enroll-ca.key" in names
        assert "etc/uzenet/enrollment-previous/enroll-ca.key" in names
        assert "var/lib/uzenet/enrollments/enroll-pending.bin" in names

        # Damage live state, then restore into the same synthetic root.
        (live / "var/lib/uzenet/roms/new.uze").write_bytes(b"damaged")
        (live / "var/lib/uzenet/preferences/00001.prefs").write_text("bad\n")
        (live / "var/lib/uzenet/enrollments/enroll-pending.bin").write_bytes(b"damaged")
        with sqlite3.connect(live / "var/lib/uzenet/accounts.db") as db:
            db.execute("UPDATE highscores SET score=9999 WHERE id=1")
        (live / "etc/uzenet/enrollment/enroll-ca.key").write_text("wrong\n")
        (live / "etc/uzenet/runtime/runtime-ca.key").write_text("wrong-runtime\n")
        (live / "etc/uzenet/enrollment-next/enroll-ca.key").write_text("wrong-next\n")
        mod.restore_backup(archive, live, True, None)
        assert (live / "var/lib/uzenet/roms/new.uze").read_bytes() == new
        assert (live / "var/lib/uzenet/preferences/00001.prefs").read_text() == "radio.volume=80\n"
        assert (live / "var/lib/uzenet/enrollments/enroll-pending.bin").read_bytes() == b"pending-private-client-key"
        assert (live / "etc/uzenet/enrollment/enroll-ca.key").read_text() == "ENROLL-CA-PRIVATE\n"
        assert (live / "etc/uzenet/runtime/runtime-ca.key").read_text() == "RUNTIME-CA-PRIVATE\n"
        assert (live / "etc/uzenet/enrollment-next/enroll-ca.key").read_text() == "NEXT-ENROLL-CA-PRIVATE\n"
        assert (live / "etc/uzenet/enrollment-previous/enroll-ca.key").read_text() == "PREVIOUS-ENROLL-CA-PRIVATE\n"
        with sqlite3.connect(live / "var/lib/uzenet/accounts.db") as db:
            assert db.execute("SELECT score FROM highscores WHERE id=1").fetchone()[0] == 4242
        restored = mod.rom_integrity(live / "var/lib/uzenet/accounts.db", live / "var/lib/uzenet/roms")
        assert not restored["errors"], restored

        # A failed post-swap integrity check rolls the entire restore transaction back.
        (live / "var/lib/uzenet/preferences/00001.prefs").write_text("keep-live\n")
        with tempfile.TemporaryDirectory() as stage_td:
            stage = Path(stage_td)
            mod.extract_safe(archive, stage)
            checked = mod.verify_extracted(stage)
            real_integrity = mod.rom_integrity
            mod.rom_integrity = lambda *_args, **_kwargs: {
                "errors": ["forced post-restore failure"], "warnings": [], "releases": 0,
                "current": 0, "referenced_files": [], "orphans": []}
            try:
                try:
                    mod.apply_restore_transaction(stage, live, checked["manifest"])
                except RuntimeError as exc:
                    assert "forced post-restore failure" in str(exc)
                else:
                    raise AssertionError("failed post-restore integrity did not abort")
            finally:
                mod.rom_integrity = real_integrity
        assert (live / "var/lib/uzenet/preferences/00001.prefs").read_text() == "keep-live\n"

        # A missing referenced ROM makes a normal backup fail.
        (live / "var/lib/uzenet/roms/old.uze").unlink()
        try:
            mod.create_backup(live, base / "bad.tar.gz")
        except RuntimeError as exc:
            assert "missing old.uze" in str(exc)
        else:
            raise AssertionError("damaged ROM store was backed up without --allow-damaged")

        # Tar traversal is rejected before extraction.
        evil = base / "evil.tar.gz"
        with tarfile.open(evil, "w:gz") as tf:
            info = tarfile.TarInfo("../escape")
            payload = b"x"
            info.size = 1
            tf.addfile(info, io.BytesIO(payload))
        try:
            mod.verify_backup(evil)
        except RuntimeError as exc:
            assert "unsafe archive member" in str(exc)
        else:
            raise AssertionError("unsafe archive member accepted")
    print("PASS: coherent backup, ROM integrity/orphan handling, safe restore, and traversal rejection")


if __name__ == "__main__":
    main()
