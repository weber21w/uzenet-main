#!/usr/bin/env python3
from __future__ import annotations

import argparse
from datetime import datetime, timezone
import grp
import os
from pathlib import Path
import pwd
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

from enrollment_ca import (  # noqa: E402
    DEFAULT_CA_DAYS, DEFAULT_SERVER_DAYS, commit_rotation, expires_within,
    format_status, issue_server, lifecycle_snapshot, prepare_rotation, read_metadata,
    retire_previous, rollback_rotation,
)


def paths(base: Path) -> tuple[Path, Path, Path]:
    return base / "enrollment", base / "enrollment-next", base / "enrollment-previous"


def _chown(path: Path, user: str, group: str) -> None:
    try:
        uid = pwd.getpwnam(user).pw_uid
        gid = grp.getgrnam(group).gr_gid
    except KeyError:
        return
    os.chown(path, uid, gid)


def fix_permissions(root: Path) -> None:
    if not root.exists():
        return
    os.chmod(root, 0o750)
    _chown(root, "root", "uzenet")
    for name in ("enroll-ca.key",):
        path = root / name
        if path.exists():
            os.chmod(path, 0o600); _chown(path, "root", "root")
    for name in ("enroll-server.key",):
        path = root / name
        if path.exists():
            os.chmod(path, 0o640); _chown(path, "root", "uzenet")
    for name in ("enroll-ca.crt", "runtime-ca.crt", "enroll-server.crt", "UZCA.BIN", "enrollment.json"):
        path = root / name
        if path.exists():
            os.chmod(path, 0o644); _chown(path, "root", "uzenet")


def systemctl(enabled: bool, *args: str, check: bool = True) -> None:
    if not enabled:
        return
    subprocess.run(["systemctl", *args], check=check)


def active(enabled: bool, service: str) -> bool:
    if not enabled:
        return False
    return subprocess.run(
        ["systemctl", "is-active", "--quiet", service], check=False
    ).returncode == 0


def when(timestamp: int) -> str:
    return datetime.fromtimestamp(int(timestamp), tz=timezone.utc).strftime("%Y-%m-%d %H:%M UTC")


def main() -> int:
    parser = argparse.ArgumentParser(description="UzeNet enrollment certificate/CA lifecycle")
    parser.add_argument("--base", default="/etc/uzenet", help=argparse.SUPPRESS)
    parser.add_argument("--no-systemctl", action="store_true", help=argparse.SUPPRESS)
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("status", help="show current/rotation enrollment trust status")
    renew = sub.add_parser("renew-server", help="rotate enrollment TLS leaf under the existing CA")
    renew.add_argument("--days", type=int, default=DEFAULT_SERVER_DAYS)
    renew.add_argument("--if-within-days", type=int, default=-1)
    prep = sub.add_parser("prepare-ca-rotation", help="create and serve a new enrollment CA on the overlap port")
    prep.add_argument("--ca-days", type=int, default=DEFAULT_CA_DAYS)
    prep.add_argument("--server-days", type=int, default=DEFAULT_SERVER_DAYS)
    recover = sub.add_parser(
        "recover-lost-ca-key",
        help="prepare an emergency replacement root when the current enrollment CA private key is lost",
    )
    recover.add_argument("--ca-days", type=int, default=DEFAULT_CA_DAYS)
    recover.add_argument("--server-days", type=int, default=DEFAULT_SERVER_DAYS)
    sub.add_parser("commit-ca-rotation", help="promote the prepared CA to primary; keep one rollback slot")
    sub.add_parser("rollback-ca-rotation", help="restore the previous CA and serve the newer CA on the overlap port")
    sub.add_parser("retire-previous", help="delete the previous CA/key after the observation window")
    args = parser.parse_args()

    base = Path(args.base)
    current, next_root, previous = paths(base)
    use_systemctl = not args.no_systemctl

    if args.command == "status":
        snap = lifecycle_snapshot(base)
        print(f"LIFECYCLE: {snap['state'].upper()} / {snap['phase'].upper()}")
        print("CURRENT")
        print(format_status(current))
        if next_root.exists() and (next_root / "enrollment.json").exists():
            print("\nNEXT (rotation overlap on TCP 34569)")
            print(format_status(next_root))
        if previous.exists() and (previous / "enrollment.json").exists():
            print("\nPREVIOUS (rollback slot; retire after observation)")
            print(format_status(previous))
        for warning in snap.get("warnings", []):
            print(f"WARNING: {warning}")
        return 0

    if args.command == "renew-server":
        roots = [(current, "uzenet-enroll.service")]
        if next_root.exists() and (next_root / "enrollment.json").exists():
            roots.append((next_root, "uzenet-enroll-bridge.service"))
        changed = 0
        for root, service in roots:
            meta = read_metadata(root)
            threshold = int(args.if_within_days)
            if threshold >= 0 and not expires_within(int(meta["server_not_after_at"]), threshold):
                print(f"{root.name}: server certificate valid until {when(meta['server_not_after_at'])}; no rotation needed")
                continue
            new_meta = issue_server(root, days=int(args.days))
            fix_permissions(root)
            systemctl(use_systemctl, "restart", service)
            changed += 1
            print(f"{root.name}: rotated server certificate; expires {when(new_meta['server_not_after_at'])}")
        return 0 if changed or int(args.if_within_days) >= 0 else 1

    if args.command == "recover-lost-ca-key":
        if (current / "enroll-ca.key").is_file():
            raise SystemExit("current enrollment CA private key still exists; use normal prepare-ca-rotation")
        if not (current / "enroll-server.crt").is_file() or not (current / "enroll-server.key").is_file():
            raise SystemExit("current enrollment TLS leaf/key is also missing; restore a backup or distribute a new UZCA.BIN before recovery")
        if previous.exists():
            raise SystemExit("retire/resolve the previous CA rollback slot before emergency rotation")
        if next_root.exists() and any(next_root.iterdir()):
            raise SystemExit("an enrollment root rotation is already prepared")
        meta = prepare_rotation(
            current, next_root, ca_days=int(args.ca_days), server_days=int(args.server_days),
        )
        fix_permissions(next_root)
        systemctl(use_systemctl, "start", "uzenet-enroll-bridge.service")
        snap = lifecycle_snapshot(base)
        leaf_days = snap["current"].get("server_days_remaining")
        print("EMERGENCY ENROLLMENT ROOT PREPARED")
        print("The old CA private key is unavailable; do not attempt routine leaf renewal.")
        print(f"current TLS leaf days remaining: {leaf_days if leaf_days is not None else 'unknown'}")
        print(f"new CA SHA256: {meta['ca_sha256']}")
        print(f"new UZCA.BIN: {next_root / 'UZCA.BIN'}")
        print("Distribute the new UZCA.BIN/ESPSETUP media, expose TCP 34569, then commit-ca-rotation before the old TLS leaf expires.")
        return 0

    if args.command == "prepare-ca-rotation":
        if previous.exists():
            raise SystemExit("retire the previous CA rollback slot before starting another rotation")
        meta = prepare_rotation(
            current, next_root,
            ca_days=int(args.ca_days), server_days=int(args.server_days),
        )
        fix_permissions(next_root)
        systemctl(use_systemctl, "start", "uzenet-enroll-bridge.service")
        print("new enrollment CA prepared without changing the current trust anchor")
        print(f"new CA SHA256: {meta['ca_sha256']}")
        print(f"new UZCA.BIN: {next_root / 'UZCA.BIN'}")
        print("during overlap, forward TCP 34569 as well as 34568 and distribute the new UZCA.BIN")
        return 0

    if args.command == "commit-ca-rotation":
        if not next_root.exists():
            raise SystemExit("no prepared enrollment CA")
        systemctl(use_systemctl, "stop", "uzenet-enroll-bridge.service", check=False)
        systemctl(use_systemctl, "stop", "uzenet-enroll.service")
        try:
            meta = commit_rotation(current, next_root, previous)
            fix_permissions(current); fix_permissions(previous)
        except Exception:
            systemctl(use_systemctl, "start", "uzenet-enroll.service", check=False)
            raise
        systemctl(use_systemctl, "start", "uzenet-enroll.service")
        print(f"new enrollment CA is primary: {meta['ca_sha256']}")
        print("TCP 34569 may now be removed from the router/firewall")
        print("previous CA remains in the rollback slot; run retire-previous after the observation window")
        return 0

    if args.command == "rollback-ca-rotation":
        if not previous.exists():
            raise SystemExit("no previous enrollment CA rollback slot")
        systemctl(use_systemctl, "stop", "uzenet-enroll-bridge.service", check=False)
        systemctl(use_systemctl, "stop", "uzenet-enroll.service")
        try:
            meta = rollback_rotation(current, next_root, previous)
            fix_permissions(current); fix_permissions(next_root)
        except Exception:
            systemctl(use_systemctl, "start", "uzenet-enroll.service", check=False)
            raise
        systemctl(use_systemctl, "start", "uzenet-enroll.service")
        systemctl(use_systemctl, "start", "uzenet-enroll-bridge.service")
        print(f"rolled back to enrollment CA: {meta['ca_sha256']}")
        print("the newer CA remains available on TCP 34569 until the rotation is retried or aborted manually")
        return 0

    if args.command == "retire-previous":
        if not previous.exists():
            print("no previous enrollment CA")
            return 0
        retire_previous(previous)
        print("previous enrollment CA/key removed; root-CA rollback now requires a backup restore")
        return 0

    return 2


if __name__ == "__main__":
    raise SystemExit(main())
