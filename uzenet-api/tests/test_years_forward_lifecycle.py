#!/usr/bin/env python3
from __future__ import annotations

from pathlib import Path
import sys
import tempfile

HERE = Path(__file__).resolve().parent
API = HERE.parent
sys.path.insert(0, str(API))

from account_store import AccountStore
from enrollment_ca import create, lifecycle_snapshot, read_metadata
from runtime_ca import create as create_runtime


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-years-forward-") as temp:
        base = Path(temp)
        current = base / "enrollment"
        runtime = base / "runtime"
        create_runtime(runtime, "localhost", ca_days=10000, server_days=825)
        create(current, "localhost", ca_days=10000, server_days=825, runtime_ca=runtime/"runtime-ca.crt")
        meta = read_metadata(current)

        # Simulate the scheduler advancing toward the enrollment TLS leaf expiry
        # without changing the host clock.  This catches off-by-one/day-window
        # mistakes that ordinary tests on today's date do not exercise.
        leaf_expiry = int(meta["server_not_after_at"])
        healthy = lifecycle_snapshot(base, now=leaf_expiry - 61 * 86400)
        warn = lifecycle_snapshot(base, now=leaf_expiry - 59 * 86400)
        expired = lifecycle_snapshot(base, now=leaf_expiry + 1)
        assert healthy["state"] == "healthy" and healthy["current"]["server_days_remaining"] == 61
        assert warn["state"] == "warning" and warn["current"]["server_days_remaining"] == 59
        assert expired["state"] == "critical" and expired["current"]["server_days_remaining"] < 0

        # A 20-year client certificate should remain quiet for most of its life,
        # enter the 180-day replacement window, and finally become expired.
        issued = leaf_expiry - 365 * 86400
        client_expiry = issued + 7305 * 86400
        far = AccountStore._certificate_renewal_fields(client_expiry, issued + 18 * 365 * 86400, 180)
        due = AccountStore._certificate_renewal_fields(client_expiry, client_expiry - 179 * 86400, 180)
        gone = AccountStore._certificate_renewal_fields(client_expiry, client_expiry + 1, 180)
        assert far["renewal_state"] == "ok"
        assert due["renewal_state"] == "renew_now" and due["days_remaining"] == 179
        assert gone["renewal_state"] == "expired"

        # Losing the root private key years before leaf expiry is degraded, not
        # immediately offline: the current leaf remains usable for its lifetime.
        (current / "enroll-ca.key").unlink()
        degraded = lifecycle_snapshot(base, now=leaf_expiry - 400 * 86400)
        assert degraded["state"] == "degraded"
        assert degraded["current"]["server_days_remaining"] == 400
        assert not degraded["current"]["can_renew_leaf"]

    print("PASS: years-forward leaf/client-expiry timeline and lost-root-key policy")


if __name__ == "__main__":
    main()
