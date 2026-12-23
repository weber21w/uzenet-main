#!/usr/bin/env python3
from __future__ import annotations

from pathlib import Path
import sys
import tempfile


PROJECT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PROJECT))

from esp_cert import (  # noqa: E402
    MAX_BUNDLE_BYTES,
    esp_certificate_partition_images,
    generate_esp_certificate,
    inspect_esp_certificate,
    parse_esp_certificate,
)


def main() -> None:
    first = generate_esp_certificate()
    second = generate_esp_certificate()
    assert first != second
    assert len(first) <= MAX_BUNDLE_BYTES
    assert len(second) <= MAX_BUNDLE_BYTES

    entries = parse_esp_certificate(first)
    assert [name for name, _ in entries] == ["certificate", "private_key"]
    assert b"-----BEGIN CERTIFICATE-----" in entries[0][1]
    assert b"-----BEGIN EC PRIVATE KEY-----" in entries[1][1]
    cert_bin, key_bin = esp_certificate_partition_images(first)
    assert cert_bin[:2] == b"\xf1\xf1" and len(cert_bin) % 4 == 0
    assert key_bin[:2] == b"\xf1\xf1" and len(key_bin) % 4 == 0

    rsa_bundle = generate_esp_certificate(key_type="rsa-2048")
    rsa_entries = parse_esp_certificate(rsa_bundle)
    assert b"-----BEGIN RSA PRIVATE KEY-----" in rsa_entries[1][1]

    with tempfile.TemporaryDirectory(prefix="uzenet-cert-test-") as temp:
        first_path = Path(temp) / "first.bin"
        second_path = Path(temp) / "second.bin"
        first_path.write_bytes(first)
        second_path.write_bytes(second)
        first_info = inspect_esp_certificate(first_path)
        second_info = inspect_esp_certificate(second_path)
        assert first_info["public_key_sha256"] != second_info["public_key_sha256"]
        assert first_info["entries"][0][0] == "certificate"
        assert first_info["entries"][1][0] == "private_key"
        assert first_info["not_after_at"] > first_info["not_before_at"]
        assert first_info["certificate_serial"] and all(ch in "0123456789ABCDEF" for ch in first_info["certificate_serial"])
        assert first_info["certificate_serial"] != second_info["certificate_serial"]

    print("PASS: unique ECDSA P-256 and RSA-2048 ESP-AT v2.3 UZP2 client_cert/client_key generation and validation")


if __name__ == "__main__":
    main()
