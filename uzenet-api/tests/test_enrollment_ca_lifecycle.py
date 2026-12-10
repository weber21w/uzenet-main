#!/usr/bin/env python3
from __future__ import annotations

from pathlib import Path
from contextlib import redirect_stdout
import io
import subprocess
import sys
import tempfile
import time
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
API = HERE.parent
sys.path.insert(0, str(API))

from enrollment_ca import (
    commit_rotation, create, expires_within, issue_server, lifecycle_snapshot,
    prepare_rotation, read_metadata, refresh_client_ca, retire_previous, rollback_rotation,
)
from runtime_ca import create as create_runtime
import enrollment_manage


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-ca-life-") as temp:
        base = Path(temp)
        current = base / "enrollment"
        next_root = base / "enrollment-next"
        previous = base / "enrollment-previous"
        runtime = base / "runtime"
        create_runtime(runtime, "localhost", ca_days=30, server_days=30)

        create(current, "localhost", ca_days=30, server_days=2, runtime_ca=runtime/"runtime-ca.crt")
        before = read_metadata(current)
        old_ca = before["ca_sha256"]
        old_leaf = before["server_sha256"]
        old_bin = (current / "UZCA.BIN").read_bytes()
        assert expires_within(before["server_not_after_at"], 3)
        assert not expires_within(before["ca_not_after_at"], 3)

        # Routine leaf rotation must never change the trust anchor or UZCA.BIN.
        rotated = issue_server(current, days=5)
        assert rotated["ca_sha256"] == old_ca
        assert rotated["server_sha256"] != old_leaf
        assert (current / "UZCA.BIN").read_bytes() == old_bin
        subprocess.run([
            "openssl", "verify", "-CAfile", str(current / "enroll-ca.crt"),
            str(current / "enroll-server.crt"),
        ], check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)

        # Root rotation is intentionally non-destructive while it is prepared.
        next_meta = prepare_rotation(current, next_root, ca_days=30, server_days=5)
        assert next_meta["ca_sha256"] != old_ca
        assert read_metadata(current)["ca_sha256"] == old_ca
        assert (next_root / "UZCA.BIN").read_bytes() != old_bin

        # Commit is an atomic directory promotion and retains exactly one rollback slot.
        committed = commit_rotation(current, next_root, previous)
        assert committed["ca_sha256"] == next_meta["ca_sha256"]
        assert read_metadata(previous)["ca_sha256"] == old_ca
        assert not next_root.exists()

        # Rollback restores the old primary and keeps the newer trust tree in the
        # overlap slot, so the newer UZCA media can still use TCP 34569.
        rolled = rollback_rotation(current, next_root, previous)
        assert rolled["ca_sha256"] == old_ca
        assert read_metadata(next_root)["ca_sha256"] == next_meta["ca_sha256"]
        assert not previous.exists()

        # A retried commit promotes the exact same new root, not a third identity.
        committed2 = commit_rotation(current, next_root, previous)
        assert committed2["ca_sha256"] == next_meta["ca_sha256"]
        assert read_metadata(previous)["ca_sha256"] == old_ca
        retire_previous(previous)
        assert not previous.exists()

        # Exercise the operator wrapper without systemd/root dependencies.
        tool = API / "enrollment_manage.py"
        status = subprocess.run([
            sys.executable, str(tool), "--base", str(base), "--no-systemctl", "status"
        ], check=True, text=True, stdout=subprocess.PIPE).stdout
        assert "CURRENT" in status and committed2["ca_sha256"] in status
        proc = subprocess.run([
            sys.executable, str(tool), "--base", str(base), "--no-systemctl",
            "renew-server", "--if-within-days", "1"
        ], check=True, text=True, stdout=subprocess.PIPE)
        assert "no rotation needed" in proc.stdout

        # Disaster drill: losing only the CA private key must not destroy the
        # already-issued TLS leaf.  Prepare a replacement root, promote it while
        # preserving the degraded old root as rollback, and prove rollback/retry
        # remain possible without the old CA private key.
        lost = base / "lost"
        lost_current = lost / "enrollment"
        lost_next = lost / "enrollment-next"
        lost_previous = lost / "enrollment-previous"
        lost_runtime = lost / "runtime"
        create_runtime(lost_runtime, "localhost", ca_days=30, server_days=30)
        create(lost_current, "localhost", ca_days=30, server_days=7, runtime_ca=lost_runtime/"runtime-ca.crt")
        old_lost_ca = read_metadata(lost_current)["ca_sha256"]
        (lost_current / "enroll-ca.key").unlink()
        # A V1->V2/public-trust refresh must not require the missing CA signing
        # key. Rebuild the distributed two-root image from public CA material and
        # the still-valid enrollment leaf/key.
        (lost_current / "runtime-ca.crt").unlink()
        (lost_current / "UZCA.BIN").unlink()
        refresh_client_ca(lost_current, lost_runtime / "runtime-ca.crt", "localhost")
        assert (lost_current / "UZCA.BIN").is_file() and not (lost_current / "enroll-ca.key").exists()
        snap = lifecycle_snapshot(lost)
        assert snap["state"] == "degraded" and not snap["current"]["can_renew_leaf"]
        try:
            issue_server(lost_current, days=5)
            raise AssertionError("leaf renewal unexpectedly succeeded without CA private key")
        except ValueError as exc:
            assert "private key is missing" in str(exc)

        ownership = []
        def fixture_chown(path, user, group):
            # Only simulate privileged ownership inside this temporary fixture;
            # the real CLI still enforces root ownership in production.
            assert Path(path).resolve().is_relative_to(lost.resolve())
            assert user == "root" and group in {"root", "uzenet"}
            ownership.append((Path(path).name, user, group))

        recovery_output = io.StringIO()
        with patch.object(sys, "argv", [
            str(tool), "--base", str(lost), "--no-systemctl",
            "recover-lost-ca-key", "--ca-days", "30", "--server-days", "5"
        ]), patch.object(enrollment_manage, "_chown", fixture_chown), redirect_stdout(recovery_output):
            assert enrollment_manage.main() == 0
        recovery = recovery_output.getvalue()
        assert ("enroll-ca.key", "root", "root") in ownership
        assert ("enroll-server.key", "root", "uzenet") in ownership
        assert (lost_next / "enroll-ca.key").stat().st_mode & 0o777 == 0o600
        assert (lost_next / "enroll-server.key").stat().st_mode & 0o777 == 0o640
        assert lost_next.stat().st_mode & 0o777 == 0o750
        assert "EMERGENCY ENROLLMENT ROOT PREPARED" in recovery
        assert read_metadata(lost_next)["ca_sha256"] != old_lost_ca
        promoted = commit_rotation(lost_current, lost_next, lost_previous)
        assert promoted["ca_sha256"] != old_lost_ca
        assert not (lost_previous / "enroll-ca.key").exists()
        rolled_back = rollback_rotation(lost_current, lost_next, lost_previous)
        assert rolled_back["ca_sha256"] == old_lost_ca
        promoted_again = commit_rotation(lost_current, lost_next, lost_previous)
        assert promoted_again["ca_sha256"] == promoted["ca_sha256"]
        retire_previous(lost_previous)

    print("PASS: enrollment TLS leaf renewal + root rotation + lost-CA-key disaster recovery")


if __name__ == "__main__":
    main()
