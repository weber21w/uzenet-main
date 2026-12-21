#!/usr/bin/env python3
"""UzeNet supported-core backup, restore, and ROM-integrity utility."""
from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import os
import shutil
import sqlite3
import stat
import subprocess
import sys
import tarfile
import tempfile
from pathlib import Path, PurePosixPath
from typing import Iterable

FORMAT_VERSION = 1
MAX_ARCHIVE_MEMBERS = 100000
MAX_EXTRACTED_BYTES = 2 * 1024 * 1024 * 1024
MANAGED_PATHS = (
    "var/lib/uzenet/accounts.db",
    "var/lib/uzenet/roms",
    "var/lib/uzenet/preferences",
    "var/lib/uzenet/enrollments",
    "var/lib/uzenet-radio",
    "etc/uzenet/api.env",
    "etc/uzenet/phone.env",
    "etc/uzenet/server.crt",
    "etc/uzenet/server.key",
    "etc/uzenet/enrollment",
    "etc/uzenet/runtime",
    "etc/uzenet/enrollment-next",
    "etc/uzenet/enrollment-previous",
    "etc/uzenet-radio/stations.tsv",
)
CORE_SERVICES = (
    "uzenet-api.service",
    "uzenet-enroll.service",
    "uzenet-enroll-bridge.service",
    "uzenet-enrollment-cert-renew.timer",
    "uzenet-runtime-cert-renew.timer",
    "uzenet-lichess.service",
    "uzenet-phone.service",
    "uzenet-radio.service",
    "uzenet-score.service",
    "uzenet-roms.service",
    "uzenet-room.service",
    "uzenet-identity.service",
)


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for block in iter(lambda: fh.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def safe_name(name: str) -> bool:
    return bool(name) and name == Path(name).name and name not in {".", ".."} and "\x00" not in name


def db_checks(db_path: Path) -> list[str]:
    errors: list[str] = []
    if db_path.is_symlink():
        return [f"database must not be a symlink: {db_path}"]
    if not db_path.is_file():
        return [f"database missing: {db_path}"]
    try:
        with sqlite3.connect(f"file:{db_path}?mode=ro", uri=True) as db:
            row = db.execute("PRAGMA integrity_check").fetchone()
            if not row or str(row[0]).lower() != "ok":
                errors.append(f"SQLite integrity_check: {row[0] if row else 'no result'}")
            fk = db.execute("PRAGMA foreign_key_check").fetchall()
            for item in fk:
                errors.append(f"SQLite foreign_key_check: table={item[0]} rowid={item[1]} parent={item[2]}")
    except sqlite3.Error as exc:
        errors.append(f"SQLite check failed: {exc}")
    return errors


def rom_integrity(db_path: Path, rom_dir: Path) -> dict:
    report = {
        "errors": [],
        "warnings": [],
        "releases": 0,
        "current": 0,
        "referenced_files": [],
        "orphans": [],
    }
    errors: list[str] = report["errors"]
    warnings: list[str] = report["warnings"]
    errors.extend(db_checks(db_path))
    if rom_dir.is_symlink():
        errors.append(f"ROM directory must not be a symlink: {rom_dir}")
    if errors:
        return report
    try:
        with sqlite3.connect(f"file:{db_path}?mode=ro", uri=True) as db:
            db.row_factory = sqlite3.Row
            tables = {r[0] for r in db.execute("SELECT name FROM sqlite_master WHERE type='table'")}
            if "official_roms" not in tables:
                warnings.append("official_roms table is absent; no ROM catalog to check")
                return report
            release_table = "official_rom_releases" in tables
            if release_table:
                rows = db.execute(
                    "SELECT id,rom_id,room_rom_id,build,file_name,stored_name,file_size,sha256 "
                    "FROM official_rom_releases ORDER BY id"
                ).fetchall()
            else:
                rows = db.execute(
                    "SELECT id AS id,id AS rom_id,room_rom_id,COALESCE(build,1) AS build,file_name,stored_name,file_size,sha256 "
                    "FROM official_roms ORDER BY id"
                ).fetchall()
                warnings.append("official_rom_releases table is absent; checking current ROMs only")
            report["releases"] = len(rows)
            refs: dict[str, sqlite3.Row] = {}
            for row in rows:
                stored = str(row["stored_name"] or "")
                if not safe_name(stored):
                    errors.append(f"release {row['id']}: unsafe stored_name {stored!r}")
                    continue
                if stored in refs:
                    other = refs[stored]
                    if str(other["sha256"]).lower() != str(row["sha256"]).lower():
                        errors.append(f"stored file {stored} is referenced with different SHA-256 values")
                else:
                    refs[stored] = row
                path = rom_dir / stored
                if path.is_symlink():
                    errors.append(f"release {row['id']} {stored}: referenced ROM must not be a symlink")
                    continue
                if not path.is_file():
                    errors.append(f"release {row['id']} build {row['build']}: missing {stored}")
                    continue
                expected_size = int(row["file_size"])
                size = path.stat().st_size
                if size != expected_size:
                    errors.append(f"release {row['id']} {stored}: size {size} != DB {expected_size}")
                    continue
                digest = sha256_file(path)
                if digest.lower() != str(row["sha256"]).lower():
                    errors.append(f"release {row['id']} {stored}: SHA-256 mismatch")
            report["referenced_files"] = sorted(refs)

            current = db.execute(
                "SELECT id,room_rom_id,build,stored_name,file_size,sha256 FROM official_roms ORDER BY id"
            ).fetchall()
            report["current"] = len(current)
            if release_table:
                for row in current:
                    match = db.execute(
                        "SELECT id,room_rom_id,build,file_size,sha256 FROM official_rom_releases "
                        "WHERE rom_id=? AND stored_name=?",
                        (int(row["id"]), str(row["stored_name"])),
                    ).fetchone()
                    if not match:
                        errors.append(f"current ROM {row['id']} {row['room_rom_id']}: selected file is absent from release history")
                        continue
                    for field in ("room_rom_id", "build", "file_size", "sha256"):
                        if str(match[field]) != str(row[field]):
                            errors.append(f"current ROM {row['id']}: {field} disagrees with selected release {match['id']}")

            if rom_dir.exists():
                for item in rom_dir.iterdir():
                    if item.is_symlink():
                        warnings.append(f"symlink in ROM directory ignored: {item.name}")
                    elif item.is_file() and item.name not in refs:
                        report["orphans"].append(item.name)
                    elif item.is_dir():
                        warnings.append(f"unexpected directory in ROM store: {item.name}")
            elif refs:
                errors.append(f"ROM directory missing: {rom_dir}")
    except sqlite3.Error as exc:
        errors.append(f"ROM catalog query failed: {exc}")
    report["orphans"].sort()
    return report


def preserve_owner(src: Path, dst: Path) -> None:
    if os.geteuid() == 0:
        st = src.stat(follow_symlinks=False)
        os.chown(dst, st.st_uid, st.st_gid, follow_symlinks=False)


def copy_regular(src: Path, dst: Path) -> None:
    if src.is_symlink():
        raise RuntimeError(f"refusing symlink in backup source: {src}")
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst, follow_symlinks=False)
    preserve_owner(src, dst)


def copy_tree_no_symlinks(src: Path, dst: Path) -> None:
    if not src.exists():
        return
    if src.is_symlink() or not src.is_dir():
        raise RuntimeError(f"expected real directory: {src}")
    dst.mkdir(parents=True, exist_ok=True)
    shutil.copystat(src, dst, follow_symlinks=False)
    preserve_owner(src, dst)
    for item in src.iterdir():
        target = dst / item.name
        if item.is_symlink():
            raise RuntimeError(f"refusing symlink in backup source: {item}")
        if item.is_dir():
            copy_tree_no_symlinks(item, target)
        elif item.is_file():
            copy_regular(item, target)
        else:
            raise RuntimeError(f"refusing special file in backup source: {item}")


def snapshot_sqlite(src: Path, dst: Path) -> None:
    dst.parent.mkdir(parents=True, exist_ok=True)
    with sqlite3.connect(f"file:{src}?mode=ro", uri=True) as source, sqlite3.connect(dst) as target:
        source.backup(target)
    os.chmod(dst, stat.S_IMODE(src.stat().st_mode))
    preserve_owner(src, dst)


def add_manifest_entry(root: Path, path: Path) -> dict:
    st = path.stat(follow_symlinks=False)
    rel = path.relative_to(root).as_posix()
    if path.is_dir():
        return {"path": rel, "type": "dir", "mode": stat.S_IMODE(st.st_mode), "uid": st.st_uid, "gid": st.st_gid}
    if not path.is_file() or path.is_symlink():
        raise RuntimeError(f"unsupported staged object: {path}")
    return {
        "path": rel,
        "type": "file",
        "size": st.st_size,
        "sha256": sha256_file(path),
        "mode": stat.S_IMODE(st.st_mode),
        "uid": st.st_uid,
        "gid": st.st_gid,
    }


def build_manifest(stage: Path, source_root: Path, integrity: dict, managed_presence: dict[str, bool]) -> dict:
    entries = []
    for path in sorted(stage.rglob("*"), key=lambda p: (len(p.parts), p.as_posix())):
        if path.name == "MANIFEST.json":
            continue
        entries.append(add_manifest_entry(stage, path))
    return {
        "format": FORMAT_VERSION,
        "created_at": dt.datetime.now(dt.timezone.utc).replace(microsecond=0).isoformat(),
        "source_root": str(source_root),
        "scope": "supported-core",
        "managed_paths": managed_presence,
        "notes": [
            "Includes server secrets; protect this archive as mode 0600.",
            "Excludes /var/lib/uzenet/cert-downloads and /run/uzenet because they are ephemeral.",
        ],
        "rom_integrity": {
            "releases": integrity["releases"],
            "current": integrity["current"],
            "referenced_files": len(integrity["referenced_files"]),
        },
        "entries": entries,
    }


def root_path(root: Path, absolute: str) -> Path:
    return root / absolute.lstrip("/")


def backup_sources(root: Path) -> tuple[Path, Path]:
    return root_path(root, "/var/lib/uzenet/accounts.db"), root_path(root, "/var/lib/uzenet/roms")


def create_backup(root: Path, output: Path, allow_damaged: bool = False, overwrite: bool = False) -> Path:
    db_path, rom_dir = backup_sources(root)
    if not db_path.is_file():
        raise RuntimeError(f"database not found: {db_path}")
    output.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
    if output.exists() and not overwrite:
        raise RuntimeError(f"backup destination already exists: {output}")
    with tempfile.TemporaryDirectory(prefix="uzenet-backup-") as td:
        stage = Path(td) / "archive"
        stage.mkdir()
        managed_presence = {rel: (root / rel).exists() for rel in MANAGED_PATHS}
        # Database and ROM directory are required for a supported-core backup.
        managed_presence["var/lib/uzenet/accounts.db"] = True
        managed_presence["var/lib/uzenet/roms"] = True
        snap = stage / "var/lib/uzenet/accounts.db"
        snapshot_sqlite(db_path, snap)
        integrity = rom_integrity(snap, rom_dir)
        if integrity["errors"] and not allow_damaged:
            raise RuntimeError("integrity check failed; backup aborted:\n  " + "\n  ".join(integrity["errors"]))

        staged_roms = stage / "var/lib/uzenet/roms"
        staged_roms.mkdir(parents=True, exist_ok=True)
        if rom_dir.exists():
            shutil.copystat(rom_dir, staged_roms, follow_symlinks=False)
            preserve_owner(rom_dir, staged_roms)
        for stored in integrity["referenced_files"]:
            src = rom_dir / stored
            if src.is_file():
                copy_regular(src, staged_roms / stored)

        # The live ROM store can change after the database snapshot and initial
        # integrity pass. Re-check the bytes we actually staged against that
        # exact database snapshot before an ordinary backup is allowed to leave
        # the machine. This closes the upload/rollback race between checking a
        # live ROM and copying it into the archive. Forensic --allow-damaged
        # captures remain intentionally non-restorable and may preserve errors.
        staged_integrity = rom_integrity(snap, staged_roms)
        if staged_integrity["errors"] and not allow_damaged:
            raise RuntimeError(
                "staged backup integrity failed; source changed during backup:\n  "
                + "\n  ".join(staged_integrity["errors"])
            )

        # Supported-core persistent state. Missing optional paths are fine.
        for abs_dir in (
            "/var/lib/uzenet/preferences",
            "/var/lib/uzenet/enrollments",
            "/var/lib/uzenet-radio",
            "/etc/uzenet/enrollment",
            "/etc/uzenet/runtime",
            "/etc/uzenet/enrollment-next",
            "/etc/uzenet/enrollment-previous",
        ):
            src = root_path(root, abs_dir)
            if src.exists():
                copy_tree_no_symlinks(src, stage / abs_dir.lstrip("/"))
        for abs_file in (
            "/etc/uzenet/api.env",
            "/etc/uzenet/server.crt",
            "/etc/uzenet/server.key",
            "/etc/uzenet-radio/stations.tsv",
        ):
            src = root_path(root, abs_file)
            if src.is_file():
                copy_regular(src, stage / abs_file.lstrip("/"))

        manifest = build_manifest(stage, root, integrity, managed_presence)
        (stage / "MANIFEST.json").write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        os.chmod(stage / "MANIFEST.json", 0o600)

        tmp_out = output.with_name(output.name + ".tmp")
        if tmp_out.exists():
            tmp_out.unlink()
        with tarfile.open(tmp_out, "w:gz", format=tarfile.PAX_FORMAT) as tf:
            for path in sorted(stage.rglob("*")):
                tf.add(path, arcname=path.relative_to(stage).as_posix(), recursive=False)
        os.chmod(tmp_out, 0o600)
        os.replace(tmp_out, output)
    return output


def validate_member_name(name: str) -> None:
    p = PurePosixPath(name)
    if not name or p.is_absolute() or ".." in p.parts or "." in p.parts:
        raise RuntimeError(f"unsafe archive member: {name!r}")


def extract_safe(archive: Path, dst: Path) -> None:
    with tarfile.open(archive, "r:gz") as tf:
        members = tf.getmembers()
        if len(members) > MAX_ARCHIVE_MEMBERS:
            raise RuntimeError(f"archive has too many members: {len(members)}")
        total = sum(int(m.size) for m in members if m.isfile())
        if total > MAX_EXTRACTED_BYTES:
            raise RuntimeError(f"archive expands beyond safety limit: {total} bytes")
        for member in members:
            validate_member_name(member.name)
            if member.issym() or member.islnk() or member.isdev() or member.isfifo():
                raise RuntimeError(f"unsupported archive member type: {member.name}")
        for member in members:
            target = dst / member.name
            if member.isdir():
                target.mkdir(parents=True, exist_ok=True)
            elif member.isfile():
                target.parent.mkdir(parents=True, exist_ok=True)
                src = tf.extractfile(member)
                if src is None:
                    raise RuntimeError(f"cannot read archive member: {member.name}")
                with target.open("wb") as out:
                    shutil.copyfileobj(src, out)
                os.chmod(target, member.mode & 0o7777)
            else:
                raise RuntimeError(f"unsupported archive member: {member.name}")


def verify_extracted(stage: Path) -> dict:
    manifest_path = stage / "MANIFEST.json"
    if not manifest_path.is_file():
        raise RuntimeError("MANIFEST.json is missing")
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    if manifest.get("format") != FORMAT_VERSION:
        raise RuntimeError(f"unsupported backup format {manifest.get('format')!r}")
    expected = {str(e["path"]): e for e in manifest.get("entries", [])}
    actual = {p.relative_to(stage).as_posix() for p in stage.rglob("*") if p.name != "MANIFEST.json"}
    if actual != set(expected):
        missing = sorted(set(expected) - actual)
        extra = sorted(actual - set(expected))
        raise RuntimeError(f"archive/manifest entry mismatch; missing={missing[:5]} extra={extra[:5]}")
    for rel, entry in expected.items():
        validate_member_name(rel)
        path = stage / rel
        if entry["type"] == "dir":
            if not path.is_dir() or path.is_symlink():
                raise RuntimeError(f"missing directory: {rel}")
        elif entry["type"] == "file":
            if not path.is_file() or path.is_symlink():
                raise RuntimeError(f"missing file: {rel}")
            if path.stat().st_size != int(entry["size"]):
                raise RuntimeError(f"size mismatch: {rel}")
            if sha256_file(path).lower() != str(entry["sha256"]).lower():
                raise RuntimeError(f"SHA-256 mismatch: {rel}")
        else:
            raise RuntimeError(f"unsupported manifest type for {rel}")
    db = stage / "var/lib/uzenet/accounts.db"
    roms = stage / "var/lib/uzenet/roms"
    integrity = rom_integrity(db, roms)
    if integrity["errors"]:
        raise RuntimeError("backup content integrity failed:\n  " + "\n  ".join(integrity["errors"]))
    return {"manifest": manifest, "integrity": integrity}


def verify_backup(archive: Path) -> dict:
    with tempfile.TemporaryDirectory(prefix="uzenet-verify-") as td:
        stage = Path(td)
        extract_safe(archive, stage)
        return verify_extracted(stage)


def set_metadata(path: Path, entry: dict, root_is_live: bool) -> None:
    os.chmod(path, int(entry.get("mode", 0o600)))
    if root_is_live and os.geteuid() == 0:
        os.chown(path, int(entry.get("uid", 0)), int(entry.get("gid", 0)), follow_symlinks=False)


def replace_path(src: Path, dst: Path, entries: dict[str, dict], stage: Path, root: Path) -> None:
    rel = src.relative_to(stage).as_posix()
    if src.is_dir():
        temp = dst.with_name(dst.name + ".uzenet-restore-new")
        old = dst.with_name(dst.name + ".uzenet-restore-old")
        shutil.rmtree(temp, ignore_errors=True)
        shutil.rmtree(old, ignore_errors=True)
        shutil.copytree(src, temp, symlinks=False, copy_function=shutil.copy2)
        for item in [temp, *temp.rglob("*")]:
            irel = (src / item.relative_to(temp)).relative_to(stage).as_posix()
            if irel in entries:
                set_metadata(item, entries[irel], root == Path("/"))
        dst.parent.mkdir(parents=True, exist_ok=True)
        if dst.exists():
            os.replace(dst, old)
        os.replace(temp, dst)
        shutil.rmtree(old, ignore_errors=True)
    else:
        dst.parent.mkdir(parents=True, exist_ok=True)
        temp = dst.with_name(dst.name + ".uzenet-restore-new")
        copy_regular(src, temp)
        if rel in entries:
            set_metadata(temp, entries[rel], root == Path("/"))
        os.replace(temp, dst)




def remove_real_path(path: Path) -> None:
    if not path.exists():
        return
    if path.is_symlink():
        raise RuntimeError(f"refusing restore operation on symlink: {path}")
    if path.is_dir():
        shutil.rmtree(path)
    elif path.is_file():
        path.unlink()
    else:
        raise RuntimeError(f"refusing restore operation on special file: {path}")


def prepare_restore_item(src: Path, dst: Path, entries: dict[str, dict], stage: Path, root: Path, token: str) -> Path:
    dst.parent.mkdir(parents=True, exist_ok=True)
    temp = dst.with_name(dst.name + token + ".new")
    if temp.exists():
        raise RuntimeError(f"stale restore staging path exists: {temp}")
    if src.is_dir():
        shutil.copytree(src, temp, symlinks=False, copy_function=shutil.copy2)
        for item in [temp, *temp.rglob("*")]:
            irel = (src / item.relative_to(temp)).relative_to(stage).as_posix()
            if irel in entries:
                set_metadata(item, entries[irel], root == Path("/"))
    else:
        copy_regular(src, temp)
        rel = src.relative_to(stage).as_posix()
        if rel in entries:
            set_metadata(temp, entries[rel], root == Path("/"))
    return temp


def apply_restore_transaction(stage: Path, root: Path, manifest: dict) -> None:
    entries = {str(e["path"]): e for e in manifest["entries"]}
    managed = manifest.get("managed_paths", {})
    token = f".uzenet-restore-{os.getpid()}"
    ops = []
    for rel in MANAGED_PATHS:
        src = stage / rel
        dst = root / rel
        desired_present = src.exists()
        if not desired_present and managed.get(rel) is not False:
            continue
        old = dst.with_name(dst.name + token + ".old")
        if old.exists():
            raise RuntimeError(f"stale restore rollback path exists: {old}")
        new = prepare_restore_item(src, dst, entries, stage, root, token) if desired_present else None
        ops.append({"rel": rel, "dst": dst, "new": new, "old": old, "had_old": False, "committed": False})

    try:
        for op in ops:
            dst = op["dst"]
            old = op["old"]
            if dst.exists():
                if dst.is_symlink():
                    raise RuntimeError(f"refusing to replace symlink restore target: {dst}")
                os.replace(dst, old)
                op["had_old"] = True
            if op["new"] is not None:
                os.replace(op["new"], dst)
            op["committed"] = True

        final = rom_integrity(root / "var/lib/uzenet/accounts.db", root / "var/lib/uzenet/roms")
        if final["errors"]:
            raise RuntimeError("post-restore integrity failed:\n  " + "\n  ".join(final["errors"]))
    except Exception:
        for op in reversed(ops):
            dst = op["dst"]
            old = op["old"]
            new = op["new"]
            if op["committed"]:
                if dst.exists():
                    remove_real_path(dst)
                if op["had_old"] and old.exists():
                    os.replace(old, dst)
            if new is not None and new.exists():
                remove_real_path(new)
        raise
    else:
        for op in ops:
            if op["old"].exists():
                remove_real_path(op["old"])
            if op["new"] is not None and op["new"].exists():
                remove_real_path(op["new"])


def systemctl(action: str, services: Iterable[str]) -> None:
    names = tuple(services)
    if names:
        subprocess.run(["systemctl", action, *names], check=True)


def active_services(services: Iterable[str]) -> tuple[str, ...]:
    """Return only services that are active before maintenance begins."""
    active = []
    for service in services:
        result = subprocess.run(
            ["systemctl", "is-active", "--quiet", service],
            check=False,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        if result.returncode == 0:
            active.append(service)
    return tuple(active)


def restore_backup(archive: Path, root: Path, apply: bool, prebackup_dir: Path | None) -> dict:
    with tempfile.TemporaryDirectory(prefix="uzenet-restore-") as td:
        stage = Path(td)
        extract_safe(archive, stage)
        verified = verify_extracted(stage)
        if not apply:
            return verified

        live = root == Path("/")
        if live and os.geteuid() != 0:
            raise RuntimeError("live restore requires root")
        if live and prebackup_dir is not None:
            stamp = dt.datetime.now().strftime("%Y%m%d-%H%M%S")
            pre = prebackup_dir / f"uzenet-pre-restore-{stamp}-{os.getpid()}.tar.gz"
            create_backup(root, pre)
            print(f"Pre-restore backup: {pre}")
        active_before = active_services(CORE_SERVICES) if live else ()
        if live:
            systemctl("stop", active_before)
        try:
            apply_restore_transaction(stage, root, verified["manifest"])
        finally:
            if live:
                # Preserve the administrator's pre-restore service state: a core
                # service that was intentionally inactive must remain inactive.
                systemctl("start", reversed(active_before))
        return verified


def quarantine_orphans(rom_dir: Path, names: list[str], destination: Path) -> None:
    destination.mkdir(parents=True, exist_ok=True)
    for name in names:
        src = rom_dir / name
        if not src.is_file() or src.is_symlink():
            continue
        dst = destination / name
        if dst.exists():
            raise RuntimeError(f"quarantine target already exists: {dst}")
        os.replace(src, dst)


def print_integrity(report: dict) -> None:
    print(f"SQLite/ROM releases: {report['releases']}; current ROMs: {report['current']}; referenced files: {len(report['referenced_files'])}")
    if report["orphans"]:
        print(f"Orphaned ROM files ({len(report['orphans'])}):")
        for name in report["orphans"]:
            print(f"  {name}")
    for warning in report["warnings"]:
        print(f"WARNING: {warning}")
    for error in report["errors"]:
        print(f"ERROR: {error}", file=sys.stderr)
    if not report["errors"]:
        print("PASS: SQLite and referenced ROM storage are internally consistent")


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    ap = argparse.ArgumentParser(description=__doc__)
    sub = ap.add_subparsers(dest="command", required=True)

    p = sub.add_parser("check", help="verify SQLite and official-ROM storage")
    p.add_argument("--root", type=Path, default=Path("/"))
    p.add_argument("--quarantine-orphans", type=Path)

    p = sub.add_parser("backup", help="create a coherent supported-core backup")
    p.add_argument("output", nargs="?", type=Path)
    p.add_argument("--root", type=Path, default=Path("/"))
    p.add_argument("--allow-damaged", action="store_true")
    p.add_argument("--overwrite", action="store_true", help="replace an existing archive path")

    p = sub.add_parser("verify", help="verify a backup archive without restoring")
    p.add_argument("archive", type=Path)

    p = sub.add_parser("restore", help="verify or restore a backup archive")
    p.add_argument("archive", type=Path)
    p.add_argument("--root", type=Path, default=Path("/"))
    p.add_argument("--apply", action="store_true", help="actually replace persistent state; otherwise verify only")
    p.add_argument("--prebackup-dir", type=Path, default=Path("/var/backups/uzenet"))
    p.add_argument("--no-pre-backup", action="store_true")
    return ap.parse_args(argv)


def main() -> int:
    argv = sys.argv[1:]
    alias = Path(sys.argv[0]).name
    alias_commands = {
        "uzenet-backup": "backup",
        "uzenet-restore": "restore",
        "uzenet-integrity": "check",
    }
    if alias in alias_commands:
        argv = [alias_commands[alias], *argv]
    args = parse_args(argv)
    try:
        if args.command == "check":
            db, roms = backup_sources(args.root)
            report = rom_integrity(db, roms)
            print_integrity(report)
            if args.quarantine_orphans and report["orphans"]:
                quarantine_orphans(roms, report["orphans"], args.quarantine_orphans)
                print(f"Moved {len(report['orphans'])} orphan(s) to {args.quarantine_orphans}")
            return 1 if report["errors"] else 0
        if args.command == "backup":
            output = args.output
            if output is None:
                stamp = dt.datetime.now().strftime("%Y%m%d-%H%M%S")
                base = Path("/var/backups/uzenet") if args.root == Path("/") else Path.cwd()
                output = base / f"uzenet-backup-{stamp}.tar.gz"
            out = create_backup(args.root, output, args.allow_damaged, args.overwrite)
            print(f"Backup created: {out}")
            return 0
        if args.command == "verify":
            result = verify_backup(args.archive)
            print(f"PASS: backup format {result['manifest']['format']} verified; {result['integrity']['releases']} ROM release(s)")
            return 0
        if args.command == "restore":
            pre = None if args.no_pre_backup else args.prebackup_dir
            result = restore_backup(args.archive, args.root, args.apply, pre)
            if args.apply:
                print(f"PASS: restored backup from {result['manifest']['created_at']}")
            else:
                print("PASS: restore dry-run verified; rerun with --apply to replace persistent state")
            return 0
    except (OSError, RuntimeError, ValueError, json.JSONDecodeError, tarfile.TarError, sqlite3.Error, subprocess.CalledProcessError) as exc:
        print(f"uzenet-maintenance: {exc}", file=sys.stderr)
        return 1
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
