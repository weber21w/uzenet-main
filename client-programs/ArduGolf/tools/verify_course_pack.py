#!/usr/bin/env python3
import argparse
import pathlib
import struct
import sys
import zlib

PACK_HEADER_SIZE = 32
COURSE_HEADER_SIZE = 256
HOLE_SLOT_SIZE = 1024
HOLE_WIRE_SIZE = 901
EXT_SIZE = 21
EXT_OFFSET = HOLE_WIRE_SIZE - EXT_SIZE
MAX_VERTS = 100
MAX_FACES = 100
MAX_BOXES = 32
UZE_DEPENDENCY_OFFSET = 61440 + 512


def crc16_ccitt(data: bytes) -> int:
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def verify_pack(path: pathlib.Path) -> bytes:
    data = path.read_bytes()
    if len(data) < PACK_HEADER_SIZE or data[:4] != b"AGPK" or data[4] != 2:
        raise ValueError("bad AGPK v2 header")
    if not 1 <= data[5] <= 3:
        raise ValueError("course count outside 1..3")
    header_size, total_size, expected_crc = struct.unpack_from("<HHH", data, 6)
    if header_size != PACK_HEADER_SIZE or total_size != len(data) or total_size >= 65536:
        raise ValueError("invalid pack size")
    actual_crc = crc16_ccitt(data[:10] + b"\0\0" + data[12:])
    if actual_crc != expected_crc:
        raise ValueError("pack CRC mismatch (including directory)")
    end, ids = PACK_HEADER_SIZE, set()
    records, frame_transfers = [], []
    for c in range(data[5]):
        offset = struct.unpack_from("<H", data, 12 + 2*c)[0]
        if offset != end or offset + COURSE_HEADER_SIZE > len(data):
            raise ValueError("overlapping, unordered or invalid course directory")
        holes, course_id = data[offset], data[offset + 19]
        if not 1 <= holes <= 18 or course_id >= 3 or course_id in ids:
            raise ValueError("invalid hole count or duplicate/invalid stable save ID")
        ids.add(course_id)
        raw_name = data[offset + 20:offset + 52]
        if b"\0" not in raw_name:
            raise ValueError("unterminated course name")
        name = raw_name.split(b"\0", 1)[0].decode("ascii")
        end = offset + COURSE_HEADER_SIZE + holes * HOLE_SLOT_SIZE
        if end > len(data):
            raise ValueError("course slots exceed pack length")
        for hole in range(holes):
            slot = offset + COURSE_HEADER_SIZE + hole * HOLE_SLOT_SIZE
            ext = data[slot + EXT_OFFSET:slot + EXT_OFFSET + EXT_SIZE]
            nv, nf, nb, par = ext[0], ext[6], ext[7], ext[20]
            if not 1 <= nv <= 92 or nf > 96 or nb > MAX_BOXES or not par:
                raise ValueError("hole geometry exceeds renderer limits")
            if data[offset + 1 + hole] != par:
                raise ValueError("par directory mismatch")
            faces = data[slot + 324:slot + 324 + nf * 3]
            if any(i >= nv for i in faces):
                raise ValueError("face references a missing vertex")
            geometry = nv * 3 + nf * 3 + nb * 8
            records.append(EXT_SIZE + geometry)
            frame_transfers.append(geometry)
        print(f"PASS course {c+1}: {name}, save ID {course_id}, {holes} holes")
    if end != len(data):
        raise ValueError("trailing unclaimed course data")
    print(f"PASS course pack: {len(data)} bytes, {data[5]} courses, CRC {actual_crc:04X}")
    print(f"PASS frame cache: {min(frame_transfers)}..{max(frame_transfers)} bytes/frame, one sequential seek")
    return data


def verify_uze(path: pathlib.Path, pack: bytes) -> None:
    data = path.read_bytes()
    if len(data) < 512 or data[:6] != b"UZEBOX":
        raise ValueError("bad UZE header")
    dependency_len = struct.unpack_from("<I", data, 0x195)[0]
    spi_banks = data[0x199]
    if spi_banks < 2:
        raise ValueError("UZE does not declare the required 128K SPI RAM")
    program_size = struct.unpack_from("<I", data, 8)[0]
    program_crc = struct.unpack_from("<I", data, 334)[0]
    if not 0 < program_size <= 61440 or zlib.crc32(data[512:512+program_size]) != program_crc:
        raise ValueError("UZE program area exceeds 60 KiB or has an invalid CRC")
    if data[512+program_size:UZE_DEPENDENCY_OFFSET] != b"\xff" * (61440-program_size):
        raise ValueError("UZE program area is not padded to 60 KiB")
    end = UZE_DEPENDENCY_OFFSET + dependency_len
    if len(data) != end:
        raise ValueError(f"UZE size {len(data)} != expected {end}")
    dep = data[UZE_DEPENDENCY_OFFSET:end]
    if dep[:8] == b"UZFILES1":
        count, _flags, fname, dat_len = struct.unpack_from("<HH12sI", dep, 8)
        if count != 1 or fname != b"ARDUGOLF.DAT" or 28 + dat_len != len(dep):
            raise ValueError("bad UZFILES1 trailer for ARDUGOLF.DAT")
        dat = dep[28:]
        if dat[:8] != b"AGCPPAK1":
            raise ValueError("bad AGCPPAK1 magic inside ARDUGOLF.DAT")
        _ver, mcnt, cofs, csz = struct.unpack_from("<HHII", dat, 8)
        if csz != len(pack) or dat[cofs:cofs+csz] != pack:
            raise ValueError("embedded AGPK course pack inside ARDUGOLF.DAT does not match")
        print(f"PASS UZE UZFILES1 bundle: ARDUGOLF.DAT ({dat_len} B, {mcnt} music tracks, courses={csz} B), SPI RAM banks={spi_banks}")
    else:
        if dependency_len != len(pack) or dep != pack:
            raise ValueError("UZE appended dependency does not match course pack")
        print(f"PASS UZE dependency: {dependency_len} bytes at offset {UZE_DEPENDENCY_OFFSET}, SPI RAM banks={spi_banks}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--pack", required=True, type=pathlib.Path)
    parser.add_argument("--uze", type=pathlib.Path)
    args = parser.parse_args()
    try:
        pack = verify_pack(args.pack)
        if args.uze:
            verify_uze(args.uze, pack)
    except (OSError, ValueError) as exc:
        print(f"FAIL: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
