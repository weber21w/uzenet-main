#!/usr/bin/env python3
"""Daily compressed backup of the UzeNet accounts database.

Takes an online SQLite snapshot (UzeNet stays up), checks it, compresses it,
reads the compressed file back, and only then removes the oldest daily
backups beyond --keep. It never touches files it did not name itself.

This covers accounts.db only. `uzenet-backup` makes the full archive (ROMs,
settings, TLS keys). Both are described in BACKUP_RESTORE.md.
"""
from __future__ import annotations

import argparse
import datetime as dt
import fcntl
import gzip
import hashlib
import os
from pathlib import Path
import re
import shutil
import sqlite3
import sys

DATABASE = Path("/var/lib/uzenet/accounts.db")
DIRECTORY = Path("/var/backups/uzenet/daily")
KEEP = 7
# Room that must be left over while the uncompressed snapshot exists.
RESERVE_BYTES = 1024 ** 3
NAME = re.compile(r"accounts-\d{8}T\d{6}Z\.db\.gz")
BLOCK = 1024 * 1024


class BackupError(RuntimeError):
    pass


def backups(directory: Path) -> list[Path]:
    """This tool's finished backups, oldest first."""
    return sorted(p for p in directory.iterdir()
                  if NAME.fullmatch(p.name) and p.is_file() and not p.is_symlink())


def check_space(database: Path, directory: Path, reserve: int) -> None:
    size = database.stat().st_size
    wal = database.with_name(database.name + "-wal")
    if wal.exists():
        size += wal.stat().st_size
    # The snapshot plus, at worst, a compressed copy just as large.
    need = size * 2 + reserve
    free = shutil.disk_usage(directory).free
    if free < need:
        raise BackupError(
            f"not enough free space in {directory}: {free / 1e9:.1f} GB free, {need / 1e9:.1f} GB needed")


def snapshot(database: Path, target: Path) -> None:
    source = sqlite3.connect(f"{database.resolve().as_uri()}?mode=ro", uri=True, timeout=60)
    try:
        copy = sqlite3.connect(target)
        try:
            source.backup(copy)
            # A single self-contained file, whatever mode the live one uses.
            copy.execute("PRAGMA journal_mode=DELETE").fetchone()
            result = copy.execute("PRAGMA integrity_check").fetchone()
        finally:
            copy.close()
    finally:
        source.close()
    if not result or str(result[0]).lower() != "ok":
        raise BackupError(f"the snapshot failed its integrity check: {result[0] if result else 'no result'}")


def compress(source: Path, target: Path) -> None:
    """Compress, flush to disk, then read back and compare."""
    before = hashlib.sha256()
    with source.open("rb") as reader, target.open("wb") as raw:
        with gzip.GzipFile(filename="", mode="wb", fileobj=raw, compresslevel=6) as packed:
            for block in iter(lambda: reader.read(BLOCK), b""):
                before.update(block)
                packed.write(block)
        raw.flush()
        os.fsync(raw.fileno())
    after = hashlib.sha256()
    with gzip.open(target, "rb") as packed:
        for block in iter(lambda: packed.read(BLOCK), b""):
            after.update(block)
    if before.digest() != after.digest():
        raise BackupError("the compressed backup does not match the snapshot")


def run(database: Path, directory: Path, keep: int, reserve: int = RESERVE_BYTES,
        now: dt.datetime | None = None) -> tuple[Path, list[Path]]:
    if keep < 1:
        raise BackupError("--keep must be at least 1")
    if database.is_symlink() or not database.is_file():
        raise BackupError(f"database missing or not a plain file: {database}")
    directory.mkdir(mode=0o700, parents=True, exist_ok=True)

    with (directory / ".lock").open("w") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise BackupError("another backup is already running") from None

        raw = directory / ".snapshot.db"
        part = directory / ".snapshot.db.gz"
        leftovers = [raw, part, *(raw.with_name(raw.name + s) for s in ("-journal", "-wal", "-shm"))]
        # A run that was killed leaves these behind; the lock says none is live.
        for path in leftovers:
            path.unlink(missing_ok=True)
        check_space(database, directory, reserve)

        stamp = (now or dt.datetime.now(dt.timezone.utc)).strftime("%Y%m%dT%H%M%SZ")
        final = directory / f"accounts-{stamp}.db.gz"
        if final.exists():
            raise BackupError(f"already exists: {final}")
        try:
            snapshot(database, raw)
            compress(raw, part)
            os.replace(part, final)
            fd = os.open(directory, os.O_RDONLY)
            try:
                os.fsync(fd)
            finally:
                os.close(fd)
        finally:
            for path in leftovers:
                path.unlink(missing_ok=True)

        # Reached only with a checked new backup in place. The new one is never
        # pruned, even if the clock once ran ahead and older names sort later.
        old = [p for p in backups(directory) if p != final]
        removed = old[:max(0, len(old) - (keep - 1))]
        for path in removed:
            path.unlink()
        return final, removed


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--database", type=Path, default=DATABASE)
    parser.add_argument("--directory", type=Path, default=DIRECTORY)
    parser.add_argument("--keep", type=int, default=KEEP, help="daily backups to keep (default %(default)s)")
    args = parser.parse_args(argv)
    os.umask(0o077)
    try:
        final, removed = run(args.database, args.directory, args.keep)
    except (BackupError, OSError, EOFError, sqlite3.Error) as exc:
        print(f"uzenet-db-backup: FAILED: {exc}", file=sys.stderr)
        return 1
    print(f"uzenet-db-backup: {final} ({final.stat().st_size / 1e6:.1f} MB), "
          f"{len(backups(args.directory))} kept, {len(removed)} old removed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
