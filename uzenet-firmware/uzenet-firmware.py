#!/usr/bin/env python3
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import tempfile
import urllib.request
import zipfile
import zlib

HEADER_BYTES = 512
SLOT_BYTES = 4 * 1024 * 1024
DEPENDENCY_BYTES = HEADER_BYTES + SLOT_BYTES
UZE_PROGRAM_REGION_BYTES = 512 + 61440
UZE_TOTAL_BYTES = 2 * (UZE_PROGRAM_REGION_BYTES + DEPENDENCY_BYTES) + 512
MAGIC = b"UZFW2\0\0\0"
FORMAT_VERSION = 2
DEFAULT_ROOT = Path(os.environ.get("UZENET_FIRMWARE_ROOT", "/var/lib/uzenet/firmware"))
DEFAULT_MANIFEST = Path(os.environ.get("UZENET_FIRMWARE_MANIFEST", "/etc/uzenet/firmware-approved.json"))
SOURCE_MANIFEST = Path(__file__).with_name("approved.json")


class FirmwareError(RuntimeError):
    pass


def load_manifest(path: Path | None = None) -> dict:
    candidate = path or (DEFAULT_MANIFEST if DEFAULT_MANIFEST.exists() else SOURCE_MANIFEST)
    data = json.loads(candidate.read_text(encoding="utf-8"))
    expected = {
        "dependency_header_bytes": HEADER_BYTES,
        "firmware_slot_bytes": SLOT_BYTES,
        "uze_program_region_bytes": UZE_PROGRAM_REGION_BYTES,
        "uze_total_bytes": UZE_TOTAL_BYTES,
    }
    for key, value in expected.items():
        if int(data.get(key, -1)) != value:
            raise FirmwareError(f"approved firmware manifest has unexpected {key}")
    if data.get("dependency_magic") != "UZFW2":
        raise FirmwareError("approved firmware manifest has unexpected dependency magic")
    return data


def version_dir(root: Path, manifest: dict) -> Path:
    return root / str(manifest["platform"]) / f"esp-at-{manifest['version']}"


def build_header(factory: bytes, manifest: dict) -> bytes:
    if not factory:
        raise FirmwareError("factory image is empty")
    if len(factory) > SLOT_BYTES:
        raise FirmwareError(f"factory image exceeds {SLOT_BYTES}-byte firmware slot")
    header = bytearray(b"\xff" * HEADER_BYTES)
    header[:8] = MAGIC
    struct.pack_into("<HHIII", header, 8, FORMAT_VERSION, HEADER_BYTES, SLOT_BYTES,
                     len(factory), zlib.crc32(factory) & 0xFFFFFFFF)
    header[24:56] = hashlib.sha256(factory).digest()
    version = str(manifest["version"]).encode("ascii")
    module = str(manifest["module"]).encode("ascii")
    if len(version) > 15 or len(module) > 31:
        raise FirmwareError("approved firmware version/module does not fit dependency header")
    header[56:56 + len(version)] = version
    header[72:72 + len(module)] = module
    return bytes(header)


def build_dependency(factory: bytes, manifest: dict) -> bytes:
    header = build_header(factory, manifest)
    return header + factory + b"\xff" * (SLOT_BYTES - len(factory))


def parse_dependency(path: Path, manifest: dict | None = None) -> dict:
    st = path.stat()
    if st.st_size != DEPENDENCY_BYTES:
        raise FirmwareError(f"dependency size is {st.st_size}, expected {DEPENDENCY_BYTES}")
    with path.open("rb") as f:
        header = f.read(HEADER_BYTES)
        if len(header) != HEADER_BYTES or header[:8] != MAGIC:
            raise FirmwareError("bad UZFW2 dependency header")
        fmt, hbytes, slot, image_len, image_crc = struct.unpack_from("<HHIII", header, 8)
        if fmt != FORMAT_VERSION or hbytes != HEADER_BYTES or slot != SLOT_BYTES:
            raise FirmwareError("unsupported UZFW2 dependency geometry")
        if image_len < 1 or image_len > SLOT_BYTES:
            raise FirmwareError("invalid UZFW2 image length")
        want_sha = header[24:56]
        version = header[56:72].split(b"\0", 1)[0].rstrip(b"\xff").decode("ascii")
        module = header[72:104].split(b"\0", 1)[0].rstrip(b"\xff").decode("ascii")
        crc = 0
        sha = hashlib.sha256()
        remaining = image_len
        while remaining:
            block = f.read(min(1024 * 1024, remaining))
            if not block:
                raise FirmwareError("truncated UZFW2 image")
            crc = zlib.crc32(block, crc)
            sha.update(block)
            remaining -= len(block)
        if (crc & 0xFFFFFFFF) != image_crc:
            raise FirmwareError("UZFW2 image CRC mismatch")
        if sha.digest() != want_sha:
            raise FirmwareError("UZFW2 image SHA-256 mismatch")
        while True:
            block = f.read(1024 * 1024)
            if not block:
                break
            if block != b"\xff" * len(block):
                raise FirmwareError("UZFW2 unused firmware slot is not 0xFF padded")
    if manifest:
        if version != str(manifest["version"]) or module != str(manifest["module"]):
            raise FirmwareError("UZFW2 does not match approved firmware version/module")
    return {
        "version": version,
        "module": module,
        "image_bytes": image_len,
        "image_crc32": f"{image_crc:08x}",
        "image_sha256": want_sha.hex(),
        "dependency_bytes": DEPENDENCY_BYTES,
        "firmware_slot_bytes": SLOT_BYTES,
        "uze_total_bytes": UZE_TOTAL_BYTES,
    }


def find_factory(archive: Path, basename: str) -> bytes:
    try:
        with zipfile.ZipFile(archive, "r") as zf:
            matches = [name for name in zf.namelist() if Path(name).name == basename and not name.endswith("/")]
            if len(matches) != 1:
                raise FirmwareError(f"archive contains {len(matches)} {basename!r} files")
            info = zf.getinfo(matches[0])
            if info.file_size < 256 * 1024 or info.file_size > SLOT_BYTES:
                raise FirmwareError(f"factory image size {info.file_size} is outside approved bounds")
            return zf.read(info)
    except zipfile.BadZipFile as exc:
        raise FirmwareError("downloaded firmware archive is not a valid ZIP") from exc


def fetch_archive(url: str, target: Path) -> None:
    if not url.startswith("https://"):
        raise FirmwareError("approved firmware URL must use HTTPS")
    request = urllib.request.Request(url, headers={"User-Agent": "UzeNet-firmware/2"})
    with urllib.request.urlopen(request, timeout=90) as response, target.open("wb") as output:
        shutil.copyfileobj(response, output, length=1024 * 1024)


def sync(manifest: dict, root: Path, force: bool, archive_override: Path | None) -> dict:
    out_dir = version_dir(root, manifest)
    dep_path = out_dir / str(manifest["dependency_name"])
    factory_path = out_dir / str(manifest["factory_copy_name"])
    meta_path = out_dir / "metadata.json"
    if not force and dep_path.is_file() and factory_path.is_file():
        try:
            info = parse_dependency(dep_path, manifest)
            if hashlib.sha256(factory_path.read_bytes()).hexdigest() == info["image_sha256"]:
                return info | {"path": str(dep_path), "cached": True}
        except (OSError, FirmwareError):
            pass

    out_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="uzenet-firmware-") as td:
        temp = Path(td)
        archive = archive_override
        if archive is None:
            archive = temp / str(manifest["archive_name"])
            fetch_archive(str(manifest["url"]), archive)
        elif not archive.is_file():
            raise FirmwareError(f"archive does not exist: {archive}")
        factory = find_factory(archive, str(manifest["factory_basename"]))
        dependency = build_dependency(factory, manifest)
        dep_tmp = temp / "dependency.tmp"
        factory_tmp = temp / "factory.tmp"
        dep_tmp.write_bytes(dependency)
        factory_tmp.write_bytes(factory)
        info = parse_dependency(dep_tmp, manifest)
        metadata = {
            "schema": 1,
            "approved": True,
            "platform": manifest["platform"],
            "module": manifest["module"],
            "version": manifest["version"],
            "source_url": manifest["url"],
            "archive_sha256": hashlib.sha256(archive.read_bytes()).hexdigest(),
            **info,
        }
        meta_tmp = temp / "metadata.tmp"
        meta_tmp.write_text(json.dumps(metadata, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        os.replace(dep_tmp, dep_path)
        os.replace(factory_tmp, factory_path)
        os.replace(meta_tmp, meta_path)
    os.chmod(dep_path, 0o644)
    os.chmod(factory_path, 0o644)
    os.chmod(meta_path, 0o644)
    return info | {"path": str(dep_path), "cached": False}


def status(manifest: dict, root: Path) -> dict:
    out_dir = version_dir(root, manifest)
    dep_path = out_dir / str(manifest["dependency_name"])
    factory_path = out_dir / str(manifest["factory_copy_name"])
    if not dep_path.is_file() or not factory_path.is_file():
        raise FirmwareError("approved ESP-AT firmware cache is missing")
    info = parse_dependency(dep_path, manifest)
    if hashlib.sha256(factory_path.read_bytes()).hexdigest() != info["image_sha256"]:
        raise FirmwareError("cached factory image does not match UZFW2 dependency")
    return info | {"path": str(dep_path), "factory_path": str(factory_path)}


def main() -> int:
    ap = argparse.ArgumentParser(description="Maintain UzeNet's approved ESP8266 ESP-AT recovery image")
    ap.add_argument("--manifest", type=Path)
    ap.add_argument("--root", type=Path, default=DEFAULT_ROOT)
    sub = ap.add_subparsers(dest="command", required=True)
    p_sync = sub.add_parser("sync", help="download/build the approved image if missing")
    p_sync.add_argument("--force", action="store_true")
    p_sync.add_argument("--archive", type=Path, help="use a local release ZIP instead of downloading")
    sub.add_parser("status", help="validate and report the cached approved image")
    sub.add_parser("path", help="print the fixed UZFW2 dependency path")
    args = ap.parse_args()
    try:
        manifest = load_manifest(args.manifest)
        if args.command == "sync":
            info = sync(manifest, args.root, args.force, args.archive)
            print(json.dumps(info, indent=2, sort_keys=True))
        elif args.command == "status":
            print(json.dumps(status(manifest, args.root), indent=2, sort_keys=True))
        else:
            print(version_dir(args.root, manifest) / str(manifest["dependency_name"]))
        return 0
    except (OSError, FirmwareError, ValueError, urllib.error.URLError) as exc:
        print(f"ERROR: {exc}", file=os.sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
