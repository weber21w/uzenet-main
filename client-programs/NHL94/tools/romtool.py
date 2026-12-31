#!/usr/bin/env python3
"""NHL '94 ROM intake and single-file Uzebox packaging. No game emulator."""
import argparse
import ctypes as C
import ctypes.util
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import zlib

UZE_DATA_OFFSET = 512 + 61440
EXPECTED_ROM_SHA256 = "5132e1c0d466963e6adc09e8a608ebd90619ab94f7fc908d626bbaf6a99dfa19"
MAGIC = b"NH94DATA"


def read_rom(path):
    path = Path(path)
    if path.suffix.lower() != ".rar":
        return path.read_bytes()
    lib = C.CDLL(ctypes.util.find_library("archive") or "libarchive.so.13")
    signatures = {
        "archive_read_new": ([], C.c_void_p),
        "archive_read_support_format_all": ([C.c_void_p], C.c_int),
        "archive_read_support_filter_all": ([C.c_void_p], C.c_int),
        "archive_read_open_filename": ([C.c_void_p, C.c_char_p, C.c_size_t], C.c_int),
        "archive_read_next_header": ([C.c_void_p, C.POINTER(C.c_void_p)], C.c_int),
        "archive_entry_pathname": ([C.c_void_p], C.c_char_p),
        "archive_entry_size": ([C.c_void_p], C.c_longlong),
        "archive_read_data": ([C.c_void_p, C.c_void_p, C.c_size_t], C.c_longlong),
        "archive_read_free": ([C.c_void_p], C.c_int),
    }
    for name, (args, result) in signatures.items():
        fn = getattr(lib, name)
        fn.argtypes, fn.restype = args, result
    archive = lib.archive_read_new()
    matches = []
    try:
        lib.archive_read_support_format_all(archive)
        lib.archive_read_support_filter_all(archive)
        if lib.archive_read_open_filename(archive, bytes(path.resolve()), 10240):
            raise ValueError("Cannot open RAR archive")
        entry = C.c_void_p()
        while True:
            status = lib.archive_read_next_header(archive, C.byref(entry))
            if status == 1:  # ARCHIVE_EOF
                break
            if status != 0:
                raise ValueError("Invalid or unsupported archive entry")
            name = lib.archive_entry_pathname(entry).decode("utf-8", "replace")
            if not name.lower().endswith((".smc", ".sfc")):
                continue
            size = lib.archive_entry_size(entry)
            if not 0 < size <= 8 * 1024 * 1024:
                raise ValueError("ROM entry has an invalid size")
            buffer = C.create_string_buffer(size)
            pos = 0
            while pos < size:
                count = lib.archive_read_data(archive, C.byref(buffer, pos), size - pos)
                if count <= 0:
                    raise ValueError("Truncated ROM entry")
                pos += count
            matches.append(buffer.raw)
    finally:
        lib.archive_read_free(archive)
    if len(matches) != 1:
        raise ValueError("Expected exactly one SMC/SFC ROM")
    return matches[0]


def normalize(raw):
    copier_bytes = 512 if len(raw) % 32768 == 512 else 0
    rom = raw[copier_bytes:]
    if len(rom) != 1048576:
        raise ValueError("Expected the supplied 1 MiB NHL '94 ROM")
    header = rom[0x7FC0:0x8000]
    if header[:21].rstrip() != b"NHL '94" or header[21] != 0x30:
        raise ValueError("Expected NHL '94 FastROM LoROM header")
    complement, checksum = struct.unpack_from("<HH", header, 28)
    if complement ^ checksum != 0xFFFF or sum(rom) & 0xFFFF != checksum:
        raise ValueError("SNES checksum mismatch")
    digest = hashlib.sha256(rom).hexdigest()
    if digest != EXPECTED_ROM_SHA256:
        raise ValueError("ROM differs from the supplied reference revision")
    return rom, {
        "input_bytes": len(raw), "copier_header_bytes": copier_bytes,
        "rom_bytes": len(rom), "sha256": digest,
        "title": header[:21].decode("ascii").rstrip(),
        "map_mode": "0x30", "mapping": "FastROM LoROM",
        "cartridge_type": header[22], "cartridge_ram_bytes": 0,
        "destination_code": header[25], "revision": header[27],
        "checksum": f"0x{checksum:04x}", "checksum_verified": True,
        "reset_vector": f"0x{int.from_bytes(header[60:62], 'little'):04x}",
    }


def lorom_offset(address):
    if not 0 <= address <= 0xFFFFFF:
        raise ValueError("Address is outside the 24-bit CPU space")
    bank, low = address >> 16, address & 0xFFFF
    if low < 0x8000 or bank in (0x7E, 0x7F):
        raise ValueError("Address is not in the supported LoROM upper-half window")
    # This reference cartridge has 32 banks mirrored across the ROM windows.
    return (((bank & 0x7F) << 15) | (low & 0x7FFF)) & 0xFFFFF


def make_payload(rom):
    header = struct.pack(
        "<8sHHIIIBBH32s", MAGIC, 1, 512, len(rom), 512,
        zlib.crc32(rom), 0x30, 0, int.from_bytes(rom[0x7FFC:0x7FFE], "little"),
        hashlib.sha256(rom).digest(),
    )
    return header.ljust(512, b"\0") + rom


def verify_uze(image, payload):
    if image[:6] != b"UZEBOX" or len(image) < UZE_DATA_OFFSET:
        raise ValueError("Not a padded UZE image")
    program_bytes = struct.unpack_from("<I", image, 8)[0]
    if not 1 <= program_bytes <= 61440:
        raise ValueError("Invalid AVR program size")
    if image[512 + program_bytes:UZE_DATA_OFFSET] != b"\xff" * (61440 - program_bytes):
        raise ValueError("AVR program region is not padded with 0xFF")
    if struct.unpack_from("<I", image, 0x195)[0] != len(payload):
        raise ValueError("packrom dependency length mismatch")
    if image[UZE_DATA_OFFSET:] != payload:
        raise ValueError("Appended payload differs from the requested payload")
    return {"uze_bytes": len(image), "program_bytes": program_bytes,
            "dependency_bytes": len(payload), "dependency_offset": UZE_DATA_OFFSET,
            "sha256": hashlib.sha256(image).hexdigest()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    intake = sub.add_parser("intake")
    intake.add_argument("rom", type=Path)
    intake.add_argument("--out", type=Path, required=True)
    pack = sub.add_parser("pack", help="Pack an already implemented AVR client")
    pack.add_argument("--hex", type=Path, required=True)
    pack.add_argument("--payload", type=Path, required=True)
    pack.add_argument("--packrom", type=Path, required=True)
    pack.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if args.command == "intake":
        rom, info = normalize(read_rom(args.rom))
        args.out.mkdir(parents=True, exist_ok=True)
        payload = make_payload(rom)
        (args.out / "nhl94.payload").write_bytes(payload)
        info.update(payload_bytes=len(payload), payload_header_bytes=512,
                    uze_dependency_offset=UZE_DATA_OFFSET,
                    uze_rom_offset=UZE_DATA_OFFSET + 512)
        (args.out / "rom-manifest.json").write_text(json.dumps(info, indent=2) + "\n")
        print(json.dumps(info, indent=2))
    else:
        output = args.output.resolve()
        output.parent.mkdir(parents=True, exist_ok=True)
        payload = args.payload.resolve()
        # Validate again so a stale/corrupt intermediate cannot be distributed.
        data = payload.read_bytes()
        rom, _ = normalize(data[512:])
        if data != make_payload(rom):
            raise ValueError("Invalid payload header")
        properties = output.with_suffix(".properties")
        properties.write_text(
            "name=NHL94 Port Development\nauthor=Port development\nyear=2026\n"
            "desc=Development build\nesp8266=default\n"
            f"dependency={payload}\n"
        )
        subprocess.run([str(args.packrom.resolve()), str(args.hex.resolve()),
                        str(output), str(properties)], check=True)
        validation = verify_uze(output.read_bytes(), data)
        output.with_suffix(".validation.json").write_text(json.dumps(validation, indent=2) + "\n")
        print(json.dumps(validation, indent=2))


if __name__ == "__main__":
    main()
