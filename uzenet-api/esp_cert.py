#!/usr/bin/env python3
from __future__ import annotations

import argparse
import hashlib
from email.utils import parsedate_to_datetime
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

from esp_at_pki import PkiError, TYPE_CERT, TYPE_KEY, pack_cert_image, pack_key_image, require_image

DEFAULT_KEY_TYPE = "ec-p256"
DEFAULT_RSA_BITS = 2048
DEFAULT_VALID_DAYS = 7305
BUNDLE_MAGIC = b"UZP2"
BUNDLE_HEADER = struct.Struct("<4sHH")
MAX_BUNDLE_BYTES = 4096


class CertificateError(RuntimeError):
    pass


def _run(command: list[str], *, cwd: str | None = None) -> subprocess.CompletedProcess:
    try:
        return subprocess.run(
            command, cwd=cwd, check=True,
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
    except FileNotFoundError as exc:
        raise CertificateError(f"Required program not found: {command[0]}") from exc
    except subprocess.CalledProcessError as exc:
        detail = (exc.stderr or exc.stdout or "command failed").strip()
        raise CertificateError(f"{command[0]} failed: {detail}") from exc


def pack_esp_certificate(client_certificate_pem: bytes, private_key_pem: bytes) -> bytes:
    """Pack one ESP-AT v2.3 client cert/key pair for enrollment transport.

    The returned UZP2 wrapper contains complete client_cert and client_key PKI
    partition images. UNTool writes them by partition name with AT+SYSFLASH.
    """
    try:
        cert_bin = pack_cert_image(client_certificate_pem)
        key_bin = pack_key_image(private_key_pem)
    except PkiError as exc:
        raise CertificateError(str(exc)) from exc
    blob = BUNDLE_HEADER.pack(BUNDLE_MAGIC, len(cert_bin), len(key_bin)) + cert_bin + key_bin
    if len(blob) > MAX_BUNDLE_BYTES:
        raise CertificateError(
            f"ESP-AT credential bundle is {len(blob)} bytes; enrollment limit is {MAX_BUNDLE_BYTES} bytes."
        )
    return blob


def _split_bundle(blob: bytes) -> tuple[bytes, bytes]:
    if len(blob) < BUNDLE_HEADER.size:
        raise CertificateError("Truncated ESP-AT credential bundle.")
    magic, cert_len, key_len = BUNDLE_HEADER.unpack_from(blob)
    if magic != BUNDLE_MAGIC or not cert_len or not key_len:
        raise CertificateError("Invalid ESP-AT credential bundle header.")
    if BUNDLE_HEADER.size + cert_len + key_len != len(blob):
        raise CertificateError("Invalid ESP-AT credential bundle length.")
    cert_bin = blob[BUNDLE_HEADER.size:BUNDLE_HEADER.size + cert_len]
    key_bin = blob[BUNDLE_HEADER.size + cert_len:]
    try:
        cert_pem = require_image(cert_bin, TYPE_CERT)[0]
        key_pem = require_image(key_bin, TYPE_KEY)[0]
    except PkiError as exc:
        raise CertificateError(str(exc)) from exc
    return cert_pem, key_pem


def esp_certificate_partition_images(blob: bytes) -> tuple[bytes, bytes]:
    """Return validated (client_cert.bin, client_key.bin) images."""
    cert_pem, key_pem = _split_bundle(blob)
    return pack_cert_image(cert_pem), pack_key_image(key_pem)


def parse_esp_certificate(blob: bytes) -> list[tuple[str, bytes]]:
    cert_pem, key_pem = _split_bundle(blob)
    return [("certificate", cert_pem), ("private_key", key_pem)]


def _public_key_sha256(certificate_path: Path) -> str:
    with tempfile.TemporaryDirectory(prefix="uzenet-pubkey-") as temp:
        pubkey = Path(temp) / "pubkey.pem"
        result = _run(["openssl", "x509", "-in", str(certificate_path), "-pubkey", "-noout"])
        pubkey.write_text(result.stdout, encoding="ascii")
        der = subprocess.run(
            ["openssl", "pkey", "-pubin", "-in", str(pubkey), "-outform", "DER"],
            check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        ).stdout
        return hashlib.sha256(der).hexdigest()


def _certificate_metadata(certificate_path: Path) -> dict:
    result = _run([
        "openssl", "x509", "-in", str(certificate_path), "-noout",
        "-startdate", "-enddate", "-serial",
    ])
    values: dict[str, str] = {}
    for raw in result.stdout.splitlines():
        if "=" in raw:
            key, value = raw.split("=", 1)
            values[key.strip()] = value.strip()
    try:
        not_before = int(parsedate_to_datetime(values["notBefore"]).timestamp())
        not_after = int(parsedate_to_datetime(values["notAfter"]).timestamp())
        serial = values["serial"].upper()
    except (KeyError, TypeError, ValueError, OverflowError) as exc:
        raise CertificateError("Unable to read certificate validity metadata.") from exc
    if not serial or any(ch not in "0123456789ABCDEF" for ch in serial):
        raise CertificateError("Invalid certificate serial number.")
    if not_after <= not_before:
        raise CertificateError("Invalid certificate validity interval.")
    return {
        "public_key_sha256": _public_key_sha256(certificate_path),
        "certificate_serial": serial,
        "not_before_at": not_before,
        "not_after_at": not_after,
    }


def esp_certificate_metadata(blob: bytes) -> dict:
    entries = parse_esp_certificate(blob)
    with tempfile.TemporaryDirectory(prefix="uzenet-cert-meta-") as temp:
        cert_path = Path(temp) / "client.pem"
        cert_path.write_bytes(entries[0][1])
        metadata = _certificate_metadata(cert_path)
    metadata["public_key_sha256"] = bytes.fromhex(str(metadata["public_key_sha256"]))
    return metadata


def generate_esp_certificate(
    *, key_type: str = DEFAULT_KEY_TYPE,
    rsa_bits: int | None = None,
    valid_days: int = DEFAULT_VALID_DAYS,
    common_name: str = "UzeNet Device",
) -> bytes:
    if rsa_bits is not None:
        key_type = "rsa-2048"
        if rsa_bits != 2048:
            raise CertificateError("UzeNet RSA ESP certificates require RSA-2048.")
    if key_type not in ("ec-p256", "rsa-2048"):
        raise CertificateError(f"Unsupported UzeNet ESP key type: {key_type}")
    if not (1 <= valid_days <= 36525):
        raise CertificateError("Certificate validity must be between 1 and 36525 days.")
    if not common_name or len(common_name) > 64 or any(ord(ch) < 32 for ch in common_name):
        raise CertificateError("Invalid certificate common name.")
    if shutil.which("openssl") is None:
        raise CertificateError("OpenSSL is required to generate ESP certificates.")

    with tempfile.TemporaryDirectory(prefix="uzenet-cert-") as temp:
        root = Path(temp)
        key = root / "key.pem"
        traditional_key = root / "private_key.pem"
        cert = root / "client.pem"
        if key_type == "ec-p256":
            _run([
                "openssl", "ecparam", "-name", "prime256v1",
                "-genkey", "-noout", "-out", str(traditional_key),
            ])
            key_usage = "keyUsage=critical,digitalSignature"
            expected_key_header = b"BEGIN EC PRIVATE KEY"
        else:
            bits = DEFAULT_RSA_BITS if rsa_bits is None else rsa_bits
            _run([
                "openssl", "genpkey", "-algorithm", "RSA",
                "-pkeyopt", f"rsa_keygen_bits:{bits}", "-out", str(key),
            ])
            _run(["openssl", "rsa", "-in", str(key), "-traditional", "-out", str(traditional_key)])
            key_usage = "keyUsage=critical,digitalSignature,keyEncipherment"
            expected_key_header = b"BEGIN RSA PRIVATE KEY"
        _run([
            "openssl", "req", "-new", "-x509", "-key", str(traditional_key),
            "-out", str(cert), "-sha256", "-days", str(valid_days),
            "-subj", f"/O=UzeNet/OU=Uzebox/CN={common_name}",
            "-addext", "basicConstraints=critical,CA:FALSE",
            "-addext", key_usage,
            "-addext", "extendedKeyUsage=clientAuth",
        ])
        cert_pem = cert.read_bytes()
        key_pem = traditional_key.read_bytes()
        if b"BEGIN CERTIFICATE" not in cert_pem or expected_key_header not in key_pem:
            raise CertificateError("OpenSSL did not produce the expected PEM credential.")
        return pack_esp_certificate(cert_pem, key_pem)


def esp_certificate_public_key_sha256(blob: bytes) -> bytes:
    return bytes(esp_certificate_metadata(blob)["public_key_sha256"])


def inspect_esp_certificate(path: Path) -> dict:
    blob = path.read_bytes()
    entries = parse_esp_certificate(blob)
    with tempfile.TemporaryDirectory(prefix="uzenet-cert-inspect-") as temp:
        root = Path(temp)
        cert_path = root / "client.pem"
        key_path = root / "private.pem"
        cert_path.write_bytes(entries[0][1])
        key_path.write_bytes(entries[1][1])
        _run(["openssl", "x509", "-in", str(cert_path), "-noout", "-checkend", "0"])
        cert_pub = _run(["openssl", "x509", "-in", str(cert_path), "-pubkey", "-noout"]).stdout.encode("ascii")
        key_pub = _run(["openssl", "pkey", "-in", str(key_path), "-pubout"]).stdout.encode("ascii")
        if cert_pub != key_pub:
            raise CertificateError("Certificate and private key do not match.")
        metadata = _certificate_metadata(cert_path)
        cert_bin, key_bin = esp_certificate_partition_images(blob)
    return {
        "size": len(blob),
        "entries": [(name, len(payload)) for name, payload in entries],
        "client_cert_bin": len(cert_bin),
        "client_key_bin": len(key_bin),
        **metadata,
    }


def _write_private_file(path: Path, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(fd, "wb", closefd=True) as output:
        output.write(data)
        output.flush()
        os.fsync(output.fileno())


def main() -> int:
    parser = argparse.ArgumentParser(description="Generate or inspect ESP-AT v2.3 UzeNet client credentials.")
    subparsers = parser.add_subparsers(dest="command", required=True)
    generate = subparsers.add_parser("generate", help="generate a UZP2 enrollment credential bundle")
    generate.add_argument("-o", "--output", default="UZCERT.BIN")
    generate.add_argument("--days", type=int, default=DEFAULT_VALID_DAYS)
    generate.add_argument("--common-name", default="UzeNet Device")
    generate.add_argument("--key-type", choices=("ec-p256", "rsa-2048"), default=DEFAULT_KEY_TYPE)
    inspect = subparsers.add_parser("inspect", help="validate an existing credential bundle")
    inspect.add_argument("path")
    args = parser.parse_args()
    try:
        if args.command == "generate":
            output = Path(args.output)
            blob = generate_esp_certificate(
                key_type=args.key_type, valid_days=args.days, common_name=args.common_name
            )
            _write_private_file(output, blob)
            info = inspect_esp_certificate(output)
            print(f"wrote {output} ({info['size']} bytes)")
            print(f"public-key-sha256 {info['public_key_sha256']}")
            return 0
        info = inspect_esp_certificate(Path(args.path))
        print(f"size {info['size']}")
        for name, size in info["entries"]:
            print(f"{name} {size}")
        print(f"public-key-sha256 {info['public_key_sha256']}")
        return 0
    except (CertificateError, OSError, subprocess.SubprocessError) as exc:
        parser.error(str(exc))
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
