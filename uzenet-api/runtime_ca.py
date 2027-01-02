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

DEFAULT_CA_DAYS = 10958
DEFAULT_SERVER_DAYS = 825
META_FILE = "runtime.json"


def validate_domain(domain: str) -> str:
    value = str(domain or "").strip().lower()
    if (not value or len(value) > 253 or ".." in value
            or not re.fullmatch(r"[a-z0-9](?:[a-z0-9.-]*[a-z0-9])?", value)):
        raise ValueError("invalid runtime hostname")
    return value


def run(cmd: list[str], *, text: bool = False) -> subprocess.CompletedProcess:
    return subprocess.run(cmd, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=text)


def write_atomic(path: Path, data: bytes, mode: int) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, temp_name = tempfile.mkstemp(prefix=f".{path.name}.", dir=str(path.parent))
    try:
        os.fchmod(fd, mode)
        with os.fdopen(fd, "wb", closefd=True) as out:
            out.write(data); out.flush(); os.fsync(out.fileno())
        os.replace(temp_name, path)
    except Exception:
        try: os.close(fd)
        except OSError: pass
        Path(temp_name).unlink(missing_ok=True)
        raise


def _x509_fields(path: Path) -> dict:
    result = run([
        "openssl", "x509", "-in", str(path), "-noout",
        "-startdate", "-enddate", "-fingerprint", "-sha256", "-serial",
    ], text=True)
    values: dict[str, str] = {}; fingerprint = ""
    for line in result.stdout.splitlines():
        if line.lower().startswith("sha256 fingerprint="):
            fingerprint = line.split("=", 1)[1].replace(":", "").upper()
        elif "=" in line:
            key, value = line.split("=", 1); values[key.strip()] = value.strip()
    not_before = int(parsedate_to_datetime(values["notBefore"]).timestamp())
    not_after = int(parsedate_to_datetime(values["notAfter"]).timestamp())
    if not fingerprint:
        der = run(["openssl", "x509", "-in", str(path), "-outform", "DER"]).stdout
        fingerprint = hashlib.sha256(der).hexdigest().upper()
    return {
        "sha256": fingerprint, "serial": values.get("serial", "").upper(),
        "not_before_at": not_before, "not_after_at": not_after,
    }


def _verify(root: Path, *, require_ca_key: bool = True) -> None:
    root = Path(root)
    required = ["runtime-ca.crt", "room-server.key", "room-server.crt"]
    if require_ca_key: required.insert(0, "runtime-ca.key")
    for name in required:
        p = root / name
        if not p.is_file() or not p.stat().st_size:
            raise ValueError(f"incomplete runtime credential set: {name}")
    run(["openssl", "verify", "-CAfile", str(root / "runtime-ca.crt"), str(root / "room-server.crt")])
    cert_pub = run(["openssl", "x509", "-in", str(root / "room-server.crt"), "-pubkey", "-noout"]).stdout
    key_pub = run(["openssl", "pkey", "-in", str(root / "room-server.key"), "-pubout"]).stdout
    if cert_pub != key_pub: raise ValueError("Room runtime certificate/key mismatch")
    ca_key = root / "runtime-ca.key"
    if ca_key.is_file() and ca_key.stat().st_size:
        cert_pub = run(["openssl", "x509", "-in", str(root / "runtime-ca.crt"), "-pubkey", "-noout"]).stdout
        key_pub = run(["openssl", "pkey", "-in", str(ca_key), "-pubout"]).stdout
        if cert_pub != key_pub: raise ValueError("runtime CA certificate/key mismatch")


def _metadata(root: Path, domain: str, created_at: int | None = None) -> dict:
    ca = _x509_fields(root / "runtime-ca.crt"); server = _x509_fields(root / "room-server.crt")
    old = {}
    try: old = json.loads((root / META_FILE).read_text(encoding="utf-8"))
    except (OSError, ValueError, TypeError): pass
    return {
        "format": 1, "domain": validate_domain(domain),
        "created_at": int(created_at if created_at is not None else old.get("created_at", time.time())),
        "updated_at": int(time.time()),
        "ca_sha256": ca["sha256"], "ca_serial": ca["serial"],
        "ca_not_before_at": ca["not_before_at"], "ca_not_after_at": ca["not_after_at"],
        "server_sha256": server["sha256"], "server_serial": server["serial"],
        "server_not_before_at": server["not_before_at"], "server_not_after_at": server["not_after_at"],
    }


def write_metadata(root: Path, domain: str, created_at: int | None = None) -> dict:
    data = _metadata(root, domain, created_at)
    write_atomic(root / META_FILE, (json.dumps(data, indent=2, sort_keys=True) + "\n").encode(), 0o644)
    return data


def read_metadata(root: Path) -> dict:
    try: value = json.loads((Path(root) / META_FILE).read_text(encoding="utf-8"))
    except (OSError, ValueError, TypeError) as exc: raise ValueError("missing/invalid runtime metadata") from exc
    value["domain"] = validate_domain(value.get("domain", "")); return value


def _issue_files(root: Path, domain: str, days: int) -> tuple[bytes, bytes]:
    if not (1 <= days <= 36500): raise ValueError("invalid Room certificate lifetime")
    with tempfile.TemporaryDirectory(prefix="uzenet-room-leaf-") as temp:
        t=Path(temp); key=t/"server.key"; csr=t/"server.csr"; crt=t/"server.crt"; ext=t/"server.ext"
        ext.write_text(
            "basicConstraints=critical,CA:FALSE\n"
            "keyUsage=critical,digitalSignature,keyEncipherment\n"
            "extendedKeyUsage=serverAuth\n"
            f"subjectAltName=DNS:{validate_domain(domain)}\n", encoding="ascii")
        run(["openssl","genpkey","-algorithm","RSA","-pkeyopt","rsa_keygen_bits:2048","-out",str(key)])
        run(["openssl","req","-new","-key",str(key),"-subj",f"/O=UzeNet/OU=Runtime/CN={domain}","-out",str(csr)])
        run(["openssl","x509","-req","-in",str(csr),"-CA",str(root/"runtime-ca.crt"),"-CAkey",str(root/"runtime-ca.key"),
             "-set_serial","0x"+os.urandom(16).hex(),"-days",str(days),"-sha256","-extfile",str(ext),"-out",str(crt)])
        run(["openssl","verify","-CAfile",str(root/"runtime-ca.crt"),str(crt)])
        return key.read_bytes(), crt.read_bytes()


def issue_server(root: Path, domain: str | None = None, days: int = DEFAULT_SERVER_DAYS) -> dict:
    root=Path(root); domain=validate_domain(domain or read_metadata(root)["domain"])
    if not (root/"runtime-ca.key").is_file(): raise ValueError("runtime CA private key is missing")
    key,crt=_issue_files(root,domain,days)
    write_atomic(root/"room-server.key",key,0o600); write_atomic(root/"room-server.crt",crt,0o644)
    _verify(root); return write_metadata(root,domain)


def create(root: Path, domain: str, *, ca_days: int = DEFAULT_CA_DAYS, server_days: int = DEFAULT_SERVER_DAYS) -> dict:
    domain=validate_domain(domain); root=Path(root)
    if not (1 <= ca_days <= 36500 and 1 <= server_days <= 36500): raise ValueError("invalid certificate lifetime")
    if shutil.which("openssl") is None: raise SystemExit("openssl is required")
    root.mkdir(parents=True, exist_ok=True)
    if any(root.iterdir()): raise ValueError("runtime output directory must be empty")
    created=int(time.time()); key=root/"runtime-ca.key"; crt=root/"runtime-ca.crt"
    run(["openssl","genpkey","-algorithm","RSA","-pkeyopt","rsa_keygen_bits:2048","-out",str(key)])
    run(["openssl","req","-new","-x509","-key",str(key),"-sha256","-days",str(ca_days),
         "-subj","/O=UzeNet/OU=Runtime/CN=UzeNet Runtime Root",
         "-addext","basicConstraints=critical,CA:TRUE,pathlen:0",
         "-addext","keyUsage=critical,keyCertSign,cRLSign","-out",str(crt)])
    os.chmod(key,0o600); os.chmod(crt,0o644)
    issue_server(root,domain,server_days); _verify(root)
    return write_metadata(root,domain,created)


def expires_within(timestamp: int, days: int, now: int | None = None) -> bool:
    current=int(time.time()) if now is None else int(now)
    return int(timestamp) <= current + int(days)*86400


def format_status(root: Path) -> str:
    meta=read_metadata(root)
    def when(v): return datetime.fromtimestamp(int(v),tz=timezone.utc).strftime("%Y-%m-%d %H:%M UTC")
    return (f"domain: {meta['domain']}\nCA SHA256: {meta['ca_sha256']}\nCA expires: {when(meta['ca_not_after_at'])}\n"
            f"Room server SHA256: {meta['server_sha256']}\nRoom server expires: {when(meta['server_not_after_at'])}")


def main() -> int:
    p=argparse.ArgumentParser(description="Manage UzeNet runtime TLS root and Room leaf")
    p.add_argument("--base", default="/etc/uzenet/runtime")
    sub=p.add_subparsers(dest="command",required=True)
    c=sub.add_parser("create"); c.add_argument("--domain",required=True); c.add_argument("--ca-days",type=int,default=DEFAULT_CA_DAYS); c.add_argument("--server-days",type=int,default=DEFAULT_SERVER_DAYS)
    r=sub.add_parser("renew-server"); r.add_argument("--domain"); r.add_argument("--days",type=int,default=DEFAULT_SERVER_DAYS); r.add_argument("--if-within-days",type=int,default=-1); r.add_argument("--restart-service")
    sub.add_parser("status")
    a=p.parse_args(); root=Path(a.base)
    if a.command=="create": create(root,a.domain,ca_days=a.ca_days,server_days=a.server_days); print(format_status(root)); return 0
    if a.command=="status": print(format_status(root)); return 0
    if a.if_within_days >= 0:
        meta=read_metadata(root)
        if not expires_within(meta["server_not_after_at"],a.if_within_days):
            print("Room runtime certificate renewal not needed"); return 0
    issue_server(root,domain=a.domain,days=a.days)
    if a.restart_service:
        if not re.fullmatch(r"[A-Za-z0-9_.@-]+",a.restart_service): raise ValueError("invalid service name")
        subprocess.run(["systemctl","try-restart",a.restart_service],check=True)
    print(format_status(root)); return 0


if __name__ == "__main__": raise SystemExit(main())
