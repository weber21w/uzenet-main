#!/usr/bin/env python3
"""Verify Tower of Rubble reference mechanics assets without modifying them.

The tool performs two independent checks:

1. Reconstruct the logical Atari 2600 player-script bytes from the Uzebox C
   source and locate the exact byte sequence in an 8 KiB reference ROM.
2. Read a Commodore 64 D64 directory and optionally extract its PRG files for
   separate disassembly/emulator work.

Only Python's standard library is required.
"""

from __future__ import annotations

import argparse
import csv
import json
import re
import sys
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Iterable


SCRIPT_TABLE_MARKER = "static const u8 tor2600_script_table[] PROGMEM = {"
EXPECTED_SCRIPT_BYTES = 0xA5
EXPECTED_2600_OFFSET = 0x0C00


@dataclass(frozen=True)
class ScriptSummary:
    name: str
    start: int
    end: int
    entries: int
    cadence_frames: int
    relative_dx: int
    relative_dy: int
    facing_flips: int
    audio_triggers: int


@dataclass(frozen=True)
class D64Entry:
    name: str
    file_type: int
    start_track: int
    start_sector: int
    blocks: int
    byte_length: int


class AuditError(RuntimeError):
    pass


def _split_c_initializer(text: str) -> list[str]:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    parts: list[str] = []
    current: list[str] = []
    depth = 0
    for char in text:
        if char == "(":
            depth += 1
        elif char == ")":
            depth -= 1
        if char == "," and depth == 0:
            token = "".join(current).strip()
            if token:
                parts.append(token)
            current.clear()
        else:
            current.append(char)
    token = "".join(current).strip()
    if token:
        parts.append(token)
    return parts


def parse_uzebox_script(source_path: Path, header_path: Path | None = None) -> tuple[bytes, dict[str, int]]:
    source = source_path.read_text(encoding="utf-8")
    if header_path is None:
        inferred = source_path.with_suffix(".h")
        header_path = inferred if inferred.exists() else None
    definitions = source
    if header_path is not None:
        definitions += "\n" + header_path.read_text(encoding="utf-8")
    if SCRIPT_TABLE_MARKER not in source:
        raise AuditError(f"script table marker not found in {source_path}")

    table_text = source.split(SCRIPT_TABLE_MARKER, 1)[1].split("};", 1)[0]
    flag_values = {
        "TOR_SF_NONE": 0,
        "TOR_SF_SET_MOVE": 1,
        "TOR_SF_CLEAR_MOVE": 2,
    }

    logical = bytearray()
    for token in _split_c_initializer(table_text):
        if token == "TOR_SCRIPT_END":
            logical.append(0xFF)
            continue

        move = re.fullmatch(r"TOR_MOVE\((0x[0-9A-Fa-f]+|\d+)\)", token)
        if move:
            logical.append(int(move.group(1), 0) & 0xFF)
            continue

        sprite = re.fullmatch(
            r"TOR_SPR\((TOR_FR_2600_(\d+)),\s*(TOR_SF_[A-Z_]+)\)", token
        )
        if sprite:
            logical_frame = int(sprite.group(2), 10)
            flag_name = sprite.group(3)
            if flag_name not in flag_values:
                raise AuditError(f"unknown script flag {flag_name}")
            logical.append(((logical_frame & 0x3F) << 2) | flag_values[flag_name])
            continue

        raise AuditError(f"unrecognized script initializer token: {token}")

    starts: dict[str, int] = {}
    for name, value in re.findall(
        r"#define\s+TOR2600_SCRIPT_([A-Z_]+)\s+(0x[0-9A-Fa-f]+|\d+)", definitions
    ):
        if name == "TABLE_BYTES":
            continue
        starts[name] = int(value, 0)

    if len(logical) != EXPECTED_SCRIPT_BYTES:
        raise AuditError(
            f"logical script table is {len(logical)} bytes; expected {EXPECTED_SCRIPT_BYTES}"
        )
    if not starts:
        raise AuditError("no TOR2600_SCRIPT_* starts found")
    return bytes(logical), starts


def decode_script(logical: bytes, name: str, start: int) -> ScriptSummary:
    if start >= len(logical):
        raise AuditError(f"{name} start 0x{start:02X} is outside the table")

    position = start
    move_command = 0
    entries = 0
    cadence_frames = 0
    dx = 0
    dy = 0
    facing_flips = 0
    audio_triggers = 0

    while position < len(logical):
        raw = logical[position]
        position += 1
        if raw == 0xFF:
            return ScriptSummary(
                name=name,
                start=start,
                end=position - 1,
                entries=entries,
                cadence_frames=cadence_frames,
                relative_dx=dx,
                relative_dy=dy,
                facing_flips=facing_flips,
                audio_triggers=audio_triggers,
            )

        if raw & 0x01:
            if position >= len(logical):
                raise AuditError(f"{name} ends after a set-movement marker")
            move_command = logical[position]
            position += 1
        elif raw & 0x02:
            move_command = 0

        entries += 1
        # The 2600 interpreter installs delay 1 normally and delay 2 when
        # movement-command bit 0 is set. With the pre-decrement update loop,
        # those produce one script entry every 2 or 3 gameplay frames.
        cadence_frames += 3 if move_command & 0x01 else 2

        # Relative to the current facing direction. The Uzebox interpreter
        # intentionally handles these same bits; bit 0 controls cadence and
        # bit 6 is a 2600 audio trigger, not movement.
        if move_command & 0x02:
            dx += 1
        if move_command & 0x04:
            dx -= 1
        if move_command & 0x08:
            dy += 1
        if move_command & 0x10:
            dy += 1
        if move_command & 0x20:
            dy -= 1
        if move_command & 0x40:
            audio_triggers += 1
        if move_command & 0x80:
            facing_flips += 1

    raise AuditError(f"{name} has no 0xFF terminator")


def find_script_in_rom(rom_path: Path, logical: bytes) -> list[int]:
    rom = rom_path.read_bytes()
    if len(rom) != 8192:
        raise AuditError(f"2600 ROM is {len(rom)} bytes; expected 8192")
    matches: list[int] = []
    offset = rom.find(logical)
    while offset >= 0:
        matches.append(offset)
        offset = rom.find(logical, offset + 1)
    return matches


def d64_sector_counts() -> list[int]:
    counts = []
    for track in range(1, 36):
        if track <= 17:
            counts.append(21)
        elif track <= 24:
            counts.append(19)
        elif track <= 30:
            counts.append(18)
        else:
            counts.append(17)
    return counts


def d64_offset(track: int, sector: int) -> int:
    counts = d64_sector_counts()
    if not 1 <= track <= len(counts):
        raise AuditError(f"invalid D64 track {track}")
    if not 0 <= sector < counts[track - 1]:
        raise AuditError(f"invalid D64 sector {track}/{sector}")
    return sum(counts[: track - 1]) * 256 + sector * 256


def read_d64_file(image: bytes, track: int, sector: int) -> bytes:
    output = bytearray()
    visited: set[tuple[int, int]] = set()
    while track:
        key = (track, sector)
        if key in visited:
            raise AuditError(f"loop in D64 file chain at {track}/{sector}")
        visited.add(key)
        offset = d64_offset(track, sector)
        block = image[offset : offset + 256]
        next_track, next_sector = block[0], block[1]
        if next_track == 0:
            used = max(0, next_sector - 1)
            output.extend(block[2 : 2 + used])
        else:
            output.extend(block[2:])
        track, sector = next_track, next_sector
    return bytes(output)


def list_d64(image_path: Path, extract_dir: Path | None = None) -> list[D64Entry]:
    image = image_path.read_bytes()
    if len(image) not in (174848, 175531):
        raise AuditError(f"unsupported D64 size {len(image)}")

    entries: list[D64Entry] = []
    track, sector = 18, 1
    visited: set[tuple[int, int]] = set()
    while track:
        key = (track, sector)
        if key in visited:
            raise AuditError(f"loop in D64 directory chain at {track}/{sector}")
        visited.add(key)
        offset = d64_offset(track, sector)
        block = image[offset : offset + 256]
        next_track, next_sector = block[0], block[1]
        for index in range(8):
            entry = block[2 + index * 32 : 2 + (index + 1) * 32]
            file_type = entry[0]
            if not (file_type & 0x07):
                continue
            start_track, start_sector = entry[1], entry[2]
            name = bytes(entry[3:19]).replace(b"\xA0", b" ").decode("latin-1").rstrip()
            blocks = entry[30] | (entry[31] << 8)
            payload = read_d64_file(image, start_track, start_sector)
            entries.append(
                D64Entry(
                    name=name,
                    file_type=file_type,
                    start_track=start_track,
                    start_sector=start_sector,
                    blocks=blocks,
                    byte_length=len(payload),
                )
            )
            if extract_dir is not None:
                extract_dir.mkdir(parents=True, exist_ok=True)
                safe_name = re.sub(r"[^A-Za-z0-9._-]+", "_", name).strip("_") or "unnamed"
                (extract_dir / f"{safe_name}.prg").write_bytes(payload)
        track, sector = next_track, next_sector
    return entries


def write_timeline(path: Path, summaries: Iterable[ScriptSummary]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=list(ScriptSummary.__dataclass_fields__))
        writer.writeheader()
        for summary in summaries:
            writer.writerow(asdict(summary))


def write_report(
    path: Path,
    rom_matches: list[int],
    summaries: list[ScriptSummary],
    d64_entries: list[D64Entry],
) -> None:
    exact = rom_matches == [EXPECTED_2600_OFFSET]
    lines = [
        "# Tower of Rubble reference mechanics audit",
        "",
        "## Atari 2600 movement scripts",
        "",
        f"- Logical table length: `{EXPECTED_SCRIPT_BYTES}` bytes.",
        f"- Exact ROM matches: `{', '.join(f'0x{x:04X}' for x in rom_matches) or 'none'}`.",
        f"- Expected unique location: `0x{EXPECTED_2600_OFFSET:04X}`.",
        f"- Result: `{'PASS' if exact else 'FAIL'}`.",
        "",
        "The decoded movement-command semantics match the Uzebox interpreter:",
        "bit 0 changes script cadence; bits 1-5 move the player; bit 6 is a 2600 audio trigger; bit 7 flips facing.",
        "",
        "| Script | Start | End | Entries | Frames | Relative X | Relative Y | Flips | Audio triggers |",
        "|---|---:|---:|---:|---:|---:|---:|---:|---:|",
    ]
    for item in summaries:
        lines.append(
            f"| {item.name} | 0x{item.start:02X} | 0x{item.end:02X} | {item.entries} | "
            f"{item.cadence_frames} | {item.relative_dx} | {item.relative_dy} | "
            f"{item.facing_flips} | {item.audio_triggers} |"
        )

    lines.extend(["", "## Commodore 64 disk inventory", ""])
    if d64_entries:
        lines.extend(
            [
                "| File | Type byte | Start | Bytes |",
                "|---|---:|---:|---:|",
            ]
        )
        for entry in d64_entries:
            lines.append(
                f"| {entry.name} | 0x{entry.file_type:02X} | "
                f"{entry.start_track}/{entry.start_sector} | {entry.byte_length} |"
            )
    else:
        lines.append("No D64 was supplied.")

    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True, help="TowerOfRubble.c")
    parser.add_argument("--header", type=Path, help="TowerOfRubble.h; inferred beside --source when omitted")
    parser.add_argument("--atari-rom", type=Path, required=True, help="8 KiB Atari 2600 ROM")
    parser.add_argument("--c64-d64", type=Path, help="optional C64 D64 image")
    parser.add_argument("--out-dir", type=Path, default=Path("reference-audit"))
    parser.add_argument("--extract-c64", action="store_true", help="extract D64 files into the output directory")
    args = parser.parse_args()

    try:
        logical, starts = parse_uzebox_script(args.source, args.header)
        matches = find_script_in_rom(args.atari_rom, logical)
        summaries = [decode_script(logical, name, start) for name, start in starts.items()]
        summaries.sort(key=lambda item: item.start)

        extract_dir = args.out_dir / "c64-prg" if args.extract_c64 else None
        d64_entries = list_d64(args.c64_d64, extract_dir) if args.c64_d64 else []

        args.out_dir.mkdir(parents=True, exist_ok=True)
        write_timeline(args.out_dir / "tor2600_script_timeline.csv", summaries)
        write_report(args.out_dir / "reference_audit.md", matches, summaries, d64_entries)
        (args.out_dir / "reference_audit.json").write_text(
            json.dumps(
                {
                    "atari_script_matches": matches,
                    "atari_expected_offset": EXPECTED_2600_OFFSET,
                    "atari_script_bytes": len(logical),
                    "scripts": [asdict(item) for item in summaries],
                    "c64_entries": [asdict(item) for item in d64_entries],
                },
                indent=2,
            )
            + "\n",
            encoding="utf-8",
        )
    except (AuditError, OSError, ValueError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1

    if matches != [EXPECTED_2600_OFFSET]:
        print(f"FAIL: expected one script-table match at 0x{EXPECTED_2600_OFFSET:04X}; got {matches}")
        return 2

    print(f"PASS: {len(logical)} script bytes match the 2600 ROM at 0x{matches[0]:04X}")
    if d64_entries:
        print(f"C64 directory: {len(d64_entries)} file(s)")
    print(f"report: {args.out_dir / 'reference_audit.md'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
