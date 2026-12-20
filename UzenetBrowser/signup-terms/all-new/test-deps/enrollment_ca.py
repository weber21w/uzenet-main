#!/usr/bin/env python3
from __future__ import annotations

import argparse
from datetime import datetime, timezone
from email.utils import parsedate_to_datetime
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

from esp_at_pki import PkiError, TYPE_CA, pack_ca_image, require_image

DEFAULT_CA_DAYS = 10958          # about 30 years; this is the distributed trust anchor
DEFAULT_SERVER_DAYS = 825        # leaf can rotate frequently without changing ESPSETUP media
META_FILE = "enrollment.json"


def validate_domain(domain: str) -> str:
    value = str(domain or "").strip().lower()
    if (not value or len(value) > 253 or ".." in value
            or not re.fullmatch(r"[a-z0-9](?:[a-z0-9.-]*[a-z0-9])?", value)):
        raise ValueError("invalid enrollment hostname")
    return value


def run(cmd: list[str], *, text: bool = False) -> subprocess.CompletedProcess:
    return subprocess.run(
        cmd, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        text=text,
    )


def write_private(path: Path, data: bytes, mode: int = 0o600) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, mode)
    with os.fdopen(fd, "wb") as out:
        out.write(data)
        out.flush()
        os.fsync(out.fileno())


def write_atomic(path: Path, data: bytes, mode: int) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, temp_name = tempfile.mkstemp(prefix=f".{path.name}.", dir=str(path.parent))
    try:
        os.fchmod(fd, mode)
        with os.fdopen(fd, "wb", closefd=True) as out:
            out.write(data)
            out.flush()
            os.fsync(out.fileno())
        os.replace(temp_name, path)
    except Exception:
        try:
            os.close(fd)
        except OSError:
            pass
        Path(temp_name).unlink(missing_ok=True)
        raise


def _x509_fields(path: Path) -> dict:
    result = run([
        "openssl", "x509", "-in", str(path), "-noout",
        "-startdate", "-enddate", "-fingerprint", "-sha256", "-serial",
    ], text=True)
    values: dict[str, str] = {}
    fingerprint = ""
    for line in result.stdout.splitlines():
        if line.startswith("sha256 Fingerprint=") or line.startswith("SHA256 Fingerprint="):
            fingerprint = line.split("=", 1)[1].replace(":", "").upper()
        elif "=" in line:
            key, value = line.split("=", 1)
            values[key.strip()] = value.strip()
    not_before = int(parsedate_to_datetime(values["notBefore"]).timestamp())
    not_after = int(parsedate_to_datetime(values["notAfter"]).timestamp())
    serial = values.get("serial", "").upper()
    if not fingerprint:
        # Fallback for OpenSSL variants with localized fingerprint labels.
        der = run(["openssl", "x509", "-in", str(path), "-outform", "DER"]).stdout
        fingerprint = hashlib.sha256(der).hexdigest().upper()
    return {
        "sha256": fingerprint,
        "serial": serial,
        "not_before_at": not_before,
        "not_after_at": not_after,
    }


def _verify_tree(root: Path, *, require_ca_key: bool = True) -> None:
    """Verify one enrollment trust tree.

    The CA private key is needed to issue future TLS leaves, but it is *not*
    needed to keep serving an already-issued leaf.  Disaster recovery therefore
    needs a public-only verification mode so a root whose private key was lost
    can still be rotated out without destroying its remaining service window.
    """
    required = [
        "enroll-ca.crt", "runtime-ca.crt", "enroll-server.key", "enroll-server.crt", "UZCA.BIN",
    ]
    if require_ca_key:
        required.insert(0, "enroll-ca.key")
    for name in required:
        if not (root / name).is_file() or not (root / name).stat().st_size:
            raise ValueError(f"incomplete enrollment credential set: {name}")
    run([
        "openssl", "verify", "-CAfile", str(root / "enroll-ca.crt"),
        str(root / "enroll-server.crt"),
    ])
    cert_pub = run([
        "openssl", "x509", "-in", str(root / "enroll-server.crt"), "-pubkey", "-noout"
    ]).stdout
    key_pub = run([
        "openssl", "pkey", "-in", str(root / "enroll-server.key"), "-pubout"
    ]).stdout
    if cert_pub != key_pub:
        raise ValueError("enrollment server certificate/key mismatch")
    ca_key = root / "enroll-ca.key"
    if ca_key.is_file() and ca_key.stat().st_size:
        ca_cert_pub = run([
            "openssl", "x509", "-in", str(root / "enroll-ca.crt"), "-pubkey", "-noout"
        ]).stdout
        ca_key_pub = run([
            "openssl", "pkey", "-in", str(ca_key), "-pubout"
        ]).stdout
        if ca_cert_pub != ca_key_pub:
            raise ValueError("enrollment CA certificate/key mismatch")
    ca_blob = (root / "UZCA.BIN").read_bytes()
    expected = pack_ca_image(
        (root / "enroll-ca.crt").read_bytes(),
        (root / "runtime-ca.crt").read_bytes(),
    )
    if ca_blob != expected:
        raise ValueError("UZCA.BIN does not match enrollment/runtime CA set")
    try:
        roots = require_image(ca_blob, TYPE_CA, count=2)
    except PkiError as exc:
        raise ValueError("invalid ESP-AT v2.3 client_ca image") from exc
    if roots[0] != (root / "enroll-ca.crt").read_bytes() or roots[1] != (root / "runtime-ca.crt").read_bytes():
        raise ValueError("ESP-AT CA indices do not match enrollment/runtime roots")


def _metadata(root: Path, domain: str, *, created_at: int | None = None) -> dict:
    domain = validate_domain(domain)
    ca = _x509_fields(root / "enroll-ca.crt")
    server = _x509_fields(root / "enroll-server.crt")
    old: dict = {}
    try:
        old = json.loads((root / META_FILE).read_text(encoding="utf-8"))
    except (OSError, ValueError, TypeError):
        pass
    return {
        "format": 1,
        "domain": domain,
        "created_at": int(created_at if created_at is not None else old.get("created_at", time.time())),
        "updated_at": int(time.time()),
        "ca_sha256": ca["sha256"],
        "ca_serial": ca["serial"],
        "ca_not_before_at": ca["not_before_at"],
        "ca_not_after_at": ca["not_after_at"],
        "server_sha256": server["sha256"],
        "server_serial": server["serial"],
        "server_not_before_at": server["not_before_at"],
        "server_not_after_at": server["not_after_at"],
    }


def write_metadata(root: Path, domain: str, *, created_at: int | None = None) -> dict:
    data = _metadata(root, domain, created_at=created_at)
    write_atomic(
        root / META_FILE,
        (json.dumps(data, indent=2, sort_keys=True) + "\n").encode("utf-8"),
        0o644,
    )
    return data


def read_metadata(root: Path) -> dict:
    try:
        value = json.loads((root / META_FILE).read_text(encoding="utf-8"))
    except (OSError, ValueError, TypeError) as exc:
        raise ValueError(f"missing or invalid {root / META_FILE}") from exc
    value["domain"] = validate_domain(str(value.get("domain", "")))
    return value


def _issue_server_files(root: Path, domain: str, days: int) -> tuple[bytes, bytes]:
    domain = validate_domain(domain)
    if days < 1 or days > 36500:
        raise ValueError("invalid server certificate lifetime")
    if shutil.which("openssl") is None:
        raise SystemExit("openssl is required")
    with tempfile.TemporaryDirectory(prefix="uzenet-enroll-leaf-") as temp:
        t = Path(temp)
        key = t / "server.key"
        csr = t / "server.csr"
        crt = t / "server.crt"
        ext = t / "server.ext"
        ext.write_text(
            "basicConstraints=critical,CA:FALSE\n"
            "keyUsage=critical,digitalSignature,keyEncipherment\n"
            "extendedKeyUsage=serverAuth\n"
            f"subjectAltName=DNS:{domain}\n",
            encoding="ascii",
        )
        run(["openssl", "genpkey", "-algorithm", "RSA", "-pkeyopt", "rsa_keygen_bits:2048", "-out", str(key)])
        run(["openssl", "req", "-new", "-key", str(key), "-subj", f"/O=UzeNet/OU=Enrollment/CN={domain}", "-out", str(csr)])
        # -CAcreateserial is deliberately avoided so leaf rotation does not leave
        # mutable serial-state beside the offline-ish root. OpenSSL chooses a
        # random serial when -CAserial is absent on current supported releases.
        run([
            "openssl", "x509", "-req", "-in", str(csr),
            "-CA", str(root / "enroll-ca.crt"), "-CAkey", str(root / "enroll-ca.key"),
            "-set_serial", "0x" + os.urandom(16).hex(),
            "-days", str(days), "-sha256", "-extfile", str(ext), "-out", str(crt),
        ])
        run(["openssl", "verify", "-CAfile", str(root / "enroll-ca.crt"), str(crt)])
        return key.read_bytes(), crt.read_bytes()


def issue_server(root: Path, domain: str | None = None, days: int = DEFAULT_SERVER_DAYS) -> dict:
    root = Path(root)
    if domain is None:
        domain = str(read_metadata(root)["domain"])
    domain = validate_domain(domain)
    if not (root / "enroll-ca.crt").is_file():
        raise ValueError("enrollment CA certificate is missing")
    if not (root / "enroll-ca.key").is_file():
        raise ValueError(
            "enrollment CA private key is missing; restore it from backup or perform emergency root rotation"
        )
    key, crt = _issue_server_files(root, domain, days)
    # Replace both only after the complete candidate verifies.
    write_atomic(root / "enroll-server.key", key, 0o600)
    write_atomic(root / "enroll-server.crt", crt, 0o644)
    _verify_tree(root)
    return write_metadata(root, domain)


def create(
    root: Path, domain: str, days: int | None = None, *,
    ca_days: int | None = None, server_days: int | None = None,
    runtime_ca: Path | None = None,
) -> None:
    """Create one enrollment trust-anchor/server set.

    `days` is retained for old callers/tests and applies to both CA and leaf.
    New production callers should use the longer CA lifetime and shorter leaf.
    """
    domain = validate_domain(domain)
    if days is not None:
        ca_days = server_days = int(days)
    ca_days = DEFAULT_CA_DAYS if ca_days is None else int(ca_days)
    server_days = DEFAULT_SERVER_DAYS if server_days is None else int(server_days)
    if not (1 <= ca_days <= 36500 and 1 <= server_days <= 36500):
        raise ValueError("invalid certificate lifetime")
    if shutil.which("openssl") is None:
        raise SystemExit("openssl is required")
    root = Path(root)
    root.mkdir(parents=True, exist_ok=True)
    if any(root.iterdir()):
        raise ValueError("enrollment output directory must be empty")
    runtime_ca = Path(runtime_ca) if runtime_ca is not None else root.parent / "runtime" / "runtime-ca.crt"
    if not runtime_ca.is_file() or not runtime_ca.stat().st_size:
        raise ValueError("runtime CA certificate is required to build ESP-AT client_ca")
    created_at = int(time.time())
    ca_key = root / "enroll-ca.key"
    ca_crt = root / "enroll-ca.crt"
    run(["openssl", "genpkey", "-algorithm", "RSA", "-pkeyopt", "rsa_keygen_bits:2048", "-out", str(ca_key)])
    run([
        "openssl", "req", "-new", "-x509", "-key", str(ca_key), "-sha256",
        "-days", str(ca_days), "-subj", "/O=UzeNet/OU=Enrollment/CN=UzeNet Enrollment Root",
        "-addext", "basicConstraints=critical,CA:TRUE,pathlen:0",
        "-addext", "keyUsage=critical,keyCertSign,cRLSign", "-out", str(ca_crt),
    ])
    os.chmod(ca_key, 0o600)
    os.chmod(ca_crt, 0o644)
    # ESP-AT v2.3 client_ca contains both trust anchors. Index 0 is the
    # rotatable enrollment root; index 1 is the long-lived Room/runtime root.
    write_atomic(root / "runtime-ca.crt", runtime_ca.read_bytes(), 0o644)
    write_atomic(
        root / "UZCA.BIN",
        pack_ca_image(ca_crt.read_bytes(), (root / "runtime-ca.crt").read_bytes()),
        0o644,
    )
    issue_server(root, domain, server_days)
    write_metadata(root, domain, created_at=created_at)
    _verify_tree(root)



def refresh_client_ca(root: Path, runtime_ca: Path, domain: str) -> dict:
    """Upgrade/rebuild the distributed ESP-AT client_ca without replacing keys.

    This is intentionally non-destructive: an existing enrollment root and TLS
    leaf are cryptographically checked first, then runtime CA index 1 and the
    V2 UZCA.BIN image are written atomically.
    """
    root=Path(root); runtime_ca=Path(runtime_ca); domain=validate_domain(domain)
    # Upgrading the public client_ca image must remain possible in the degraded
    # lost-CA-key state. The existing leaf can still be authenticated from the
    # public root and its own private key; the CA signing key is needed only for
    # issuing a future leaf, not for distributing trust anchors.
    for name in ("enroll-ca.crt","enroll-server.crt","enroll-server.key"):
        q=root/name
        if not q.is_file() or not q.stat().st_size:
            raise ValueError(f"incomplete enrollment credential set: {name}")
    if not runtime_ca.is_file() or not runtime_ca.stat().st_size:
        raise ValueError("runtime CA certificate is required")
    run(["openssl","verify","-CAfile",str(root/"enroll-ca.crt"),str(root/"enroll-server.crt")])
    cert_pub=run(["openssl","x509","-in",str(root/"enroll-server.crt"),"-pubkey","-noout"]).stdout
    key_pub=run(["openssl","pkey","-in",str(root/"enroll-server.key"),"-pubout"]).stdout
    if cert_pub != key_pub: raise ValueError("enrollment server certificate/key mismatch")
    ca_key=root/"enroll-ca.key"
    if ca_key.is_file() and ca_key.stat().st_size:
        ca_pub=run(["openssl","x509","-in",str(root/"enroll-ca.crt"),"-pubkey","-noout"]).stdout
        ca_key_pub=run(["openssl","pkey","-in",str(ca_key),"-pubout"]).stdout
        if ca_pub != ca_key_pub: raise ValueError("enrollment CA certificate/key mismatch")
    runtime_blob=runtime_ca.read_bytes()
    write_atomic(root/"runtime-ca.crt",runtime_blob,0o644)
    write_atomic(root/"UZCA.BIN",pack_ca_image((root/"enroll-ca.crt").read_bytes(),runtime_blob),0o644)
    _verify_tree(root, require_ca_key=False)
    return write_metadata(root,domain)

def ensure_metadata(root: Path, domain: str) -> dict:
    root = Path(root)
    _verify_tree(root)
    try:
        data = read_metadata(root)
        if data["domain"] != validate_domain(domain):
            raise ValueError("enrollment metadata hostname does not match configured domain")
        return data
    except ValueError:
        return write_metadata(root, domain)


def expires_within(timestamp: int, days: int, *, now: int | None = None) -> bool:
    if days < 0:
        raise ValueError("days must be non-negative")
    current = int(time.time()) if now is None else int(now)
    return int(timestamp) <= current + int(days) * 86400


def prepare_rotation(
    current: Path, next_root: Path, *, domain: str | None = None,
    ca_days: int = DEFAULT_CA_DAYS, server_days: int = DEFAULT_SERVER_DAYS,
) -> dict:
    current = Path(current); next_root = Path(next_root)
    current_meta = read_metadata(current)
    wanted_domain = validate_domain(domain or str(current_meta["domain"]))
    if next_root.exists() and any(next_root.iterdir()):
        raise ValueError("next enrollment CA already exists")
    next_root.mkdir(parents=True, exist_ok=True)
    create(
        next_root, wanted_domain, ca_days=ca_days, server_days=server_days,
        runtime_ca=current / "runtime-ca.crt",
    )
    next_meta = read_metadata(next_root)
    if next_meta["ca_sha256"] == current_meta["ca_sha256"]:
        raise ValueError("replacement enrollment CA unexpectedly reused current identity")
    return next_meta


def commit_rotation(current: Path, next_root: Path, previous: Path) -> dict:
    current = Path(current); next_root = Path(next_root); previous = Path(previous)
    _verify_tree(current, require_ca_key=False); _verify_tree(next_root)
    if previous.exists():
        if any(previous.iterdir()):
            raise ValueError("previous enrollment CA slot is not empty; retire or roll it back first")
        previous.rmdir()
    current_parent = current.parent
    if next_root.parent != current_parent or previous.parent != current_parent:
        raise ValueError("rotation directories must share a parent for atomic rename")
    os.replace(current, previous)
    try:
        os.replace(next_root, current)
    except Exception:
        os.replace(previous, current)
        raise
    return read_metadata(current)


def rollback_rotation(current: Path, next_root: Path, previous: Path) -> dict:
    current = Path(current); next_root = Path(next_root); previous = Path(previous)
    _verify_tree(current); _verify_tree(previous, require_ca_key=False)
    if next_root.exists():
        if any(next_root.iterdir()):
            raise ValueError("next enrollment CA slot is not empty")
        next_root.rmdir()
    os.replace(current, next_root)
    try:
        os.replace(previous, current)
    except Exception:
        os.replace(next_root, current)
        raise
    return read_metadata(current)


def retire_previous(previous: Path) -> None:
    previous = Path(previous)
    if not previous.exists():
        return
    _verify_tree(previous, require_ca_key=False)
    shutil.rmtree(previous)


def lifecycle_tree_status(
    root: Path, *, now: int | None = None, leaf_warn_days: int = 60,
    ca_warn_days: int = 365,
) -> dict:
    """Return a cheap, JSON-safe operational view without reading private keys.

    This deliberately relies on the signed certificate metadata written when the
    tree is created/rotated plus file-presence checks.  The operator CLI/tests do
    the expensive OpenSSL cryptographic verification; the web dashboard can poll
    this function without spawning OpenSSL every few seconds.
    """
    root = Path(root)
    current = int(time.time()) if now is None else int(now)
    result = {
        "present": root.is_dir(), "path": str(root), "state": "missing",
        "ca_key_present": False, "can_renew_leaf": False,
        "server_key_present": False, "warnings": [],
    }
    if not root.is_dir():
        return result
    try:
        meta = read_metadata(root)
    except ValueError as exc:
        result.update({"state": "critical", "error": str(exc)})
        result["warnings"].append("Enrollment metadata is missing or invalid.")
        return result
    for key in (
        "domain", "ca_sha256", "ca_serial", "ca_not_before_at", "ca_not_after_at",
        "server_sha256", "server_serial", "server_not_before_at", "server_not_after_at",
    ):
        result[key] = meta.get(key)
    def nonempty(name: str) -> bool:
        path = root / name
        try:
            return path.is_file() and path.stat().st_size > 0
        except OSError:
            return False
    result["ca_key_present"] = nonempty("enroll-ca.key")
    result["server_key_present"] = nonempty("enroll-server.key")
    public_required = ("enroll-ca.crt", "runtime-ca.crt", "enroll-server.crt", "enroll-server.key", "UZCA.BIN")
    missing = [name for name in public_required if not nonempty(name)]
    if missing:
        result["state"] = "critical"
        result["warnings"].append("Missing enrollment files: " + ", ".join(missing))
        return result
    result["can_renew_leaf"] = bool(result["ca_key_present"])
    try:
        leaf_left = int(meta["server_not_after_at"]) - current
        ca_left = int(meta["ca_not_after_at"]) - current
    except (KeyError, TypeError, ValueError):
        result["state"] = "critical"
        result["warnings"].append("Enrollment metadata contains invalid certificate expiry fields.")
        return result
    result["server_days_remaining"] = leaf_left // 86400
    result["ca_days_remaining"] = ca_left // 86400
    state = "healthy"
    if leaf_left <= 0:
        state = "critical"
        result["warnings"].append("Enrollment TLS server certificate is expired.")
    elif leaf_left <= int(leaf_warn_days) * 86400:
        state = "warning"
        result["warnings"].append(f"Enrollment TLS server certificate expires within {leaf_warn_days} days.")
    if ca_left <= 0:
        state = "critical"
        result["warnings"].append("Enrollment root CA is expired.")
    elif ca_left <= int(ca_warn_days) * 86400 and state != "critical":
        state = "warning"
        result["warnings"].append(f"Enrollment root CA expires within {ca_warn_days} days.")
    if not result["ca_key_present"]:
        if state != "critical":
            state = "degraded"
        result["warnings"].append(
            "Enrollment CA private key is missing: current TLS can continue, but leaf renewal is impossible; restore the key or perform emergency root rotation."
        )
    result["state"] = state
    return result


def lifecycle_snapshot(
    base: Path, *, now: int | None = None, leaf_warn_days: int = 60,
    ca_warn_days: int = 365,
) -> dict:
    base = Path(base)
    current = lifecycle_tree_status(base / "enrollment", now=now, leaf_warn_days=leaf_warn_days, ca_warn_days=ca_warn_days)
    next_tree = lifecycle_tree_status(base / "enrollment-next", now=now, leaf_warn_days=leaf_warn_days, ca_warn_days=ca_warn_days)
    previous = lifecycle_tree_status(base / "enrollment-previous", now=now, leaf_warn_days=leaf_warn_days, ca_warn_days=ca_warn_days)
    if next_tree["present"] and previous["present"]:
        phase = "invalid"
    elif next_tree["present"]:
        phase = "overlap"
    elif previous["present"]:
        phase = "rollback_window"
    else:
        phase = "normal"
    warnings = list(current.get("warnings", []))
    if next_tree["present"]:
        warnings.extend("NEXT ROOT: " + item for item in next_tree.get("warnings", []))
    if previous["present"]:
        warnings.extend("PREVIOUS ROOT: " + item for item in previous.get("warnings", []))
    if phase == "invalid":
        warnings.append("Both next and previous CA slots exist; inspect lifecycle state manually.")
    elif phase == "overlap":
        warnings.append("Enrollment root rotation overlap is active; TCP 34569 must remain reachable until cutover/rollback.")
    elif phase == "rollback_window":
        warnings.append("A previous enrollment root is retained for rollback; retire it after the observation window.")
    severity_order = {"healthy": 1, "warning": 2, "degraded": 3, "critical": 4, "missing": 4}
    overall = current.get("state", "missing")
    if next_tree["present"] and severity_order.get(next_tree.get("state", "critical"), 4) > severity_order.get(overall, 4):
        overall = next_tree.get("state", "critical")
    if phase == "invalid":
        overall = "critical"
    elif phase != "normal" and severity_order.get(overall, 4) < severity_order["warning"]:
        overall = "warning"
    return {
        "schema": 1, "phase": phase, "state": overall, "warnings": warnings,
        "current": current, "next": next_tree, "previous": previous,
    }


def format_status(root: Path) -> str:
    meta = read_metadata(Path(root))
    def when(value: int) -> str:
        return datetime.fromtimestamp(int(value), tz=timezone.utc).strftime("%Y-%m-%d %H:%M UTC")
    key_state = "present" if (Path(root) / "enroll-ca.key").is_file() else "MISSING (leaf renewal unavailable)"
    return (
        f"domain: {meta['domain']}\n"
        f"CA SHA256: {meta['ca_sha256']}\n"
        f"CA expires: {when(meta['ca_not_after_at'])}\n"
        f"CA private key: {key_state}\n"
        f"server SHA256: {meta['server_sha256']}\n"
        f"server expires: {when(meta['server_not_after_at'])}"
    )


def main() -> int:
    parser = argparse.ArgumentParser(description="Manage UzeNet enrollment TLS CA/server credentials")
    sub = parser.add_subparsers(dest="command")
    create_p = sub.add_parser("create")
    create_p.add_argument("--output", required=True)
    create_p.add_argument("--domain", required=True)
    create_p.add_argument("--ca-days", type=int, default=DEFAULT_CA_DAYS)
    create_p.add_argument("--server-days", type=int, default=DEFAULT_SERVER_DAYS)
    create_p.add_argument("--runtime-ca", default="/etc/uzenet/runtime/runtime-ca.crt")
    rotate_p = sub.add_parser("rotate-server")
    rotate_p.add_argument("--output", required=True)
    rotate_p.add_argument("--domain")
    rotate_p.add_argument("--days", type=int, default=DEFAULT_SERVER_DAYS)
    meta_p = sub.add_parser("metadata")
    meta_p.add_argument("--output", required=True)
    meta_p.add_argument("--domain", required=True)
    refresh_p = sub.add_parser("refresh-client-ca")
    refresh_p.add_argument("--output", required=True)
    refresh_p.add_argument("--domain", required=True)
    refresh_p.add_argument("--runtime-ca", default="/etc/uzenet/runtime/runtime-ca.crt")
    status_p = sub.add_parser("status")
    status_p.add_argument("--output", required=True)

    # Backward-compatible old invocation: --output X --domain Y --days N.
    parser.add_argument("--output")
    parser.add_argument("--domain")
    parser.add_argument("--days", type=int)
    args = parser.parse_args()
    if args.command == "create":
        create(Path(args.output), args.domain, ca_days=args.ca_days, server_days=args.server_days, runtime_ca=Path(args.runtime_ca))
        print(f"created enrollment credentials and UZCA.BIN in {args.output}")
    elif args.command == "rotate-server":
        issue_server(Path(args.output), args.domain, args.days)
        print(f"rotated enrollment server certificate in {args.output}")
    elif args.command == "metadata":
        ensure_metadata(Path(args.output), args.domain)
        print(f"verified enrollment metadata in {args.output}")
    elif args.command == "refresh-client-ca":
        refresh_client_ca(Path(args.output), Path(args.runtime_ca), args.domain)
        print(f"refreshed ESP-AT V2 client_ca image in {args.output}")
    elif args.command == "status":
        print(format_status(Path(args.output)))
    elif args.output and args.domain:
        create(Path(args.output), args.domain, days=args.days, runtime_ca=Path("/etc/uzenet/runtime/runtime-ca.crt"))
        print(f"created enrollment credentials and UZCA.BIN in {args.output}")
    else:
        parser.print_help()
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
