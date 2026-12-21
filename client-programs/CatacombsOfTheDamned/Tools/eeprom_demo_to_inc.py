#!/usr/bin/env python3
"""Convert Catacombs demo-recorder EEPROM files into DemoData.inc.h."""

from __future__ import annotations

import argparse
import math
import sys
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

DEMO_EEPROM_SIZE = 2048
DEMO_EEPROM_MAGIC = 0xD3
DEMO_EEPROM_MAGIC_ADDR = 0
DEMO_EEPROM_FLAGS = 1
DEMO_EEPROM_SEED_LO = 2
DEMO_EEPROM_SEED_HI = 3
DEMO_EEPROM_DATA = 4

DEMO_FLAG_MULTIPLAYER = 0x01
DEMO_FLAG_TURN_VALUES = 0x02
DEMO_FLAG_TRUNCATED = 0x80
DEMO_KNOWN_FLAGS = (
    DEMO_FLAG_MULTIPLAYER | DEMO_FLAG_TURN_VALUES | DEMO_FLAG_TRUNCATED
)

# Flash playback packing for single-player pad-only demos:
#   bits 7..5: one of seven common input bytes, or 7 for a raw-byte escape
#   bits 4..0: run length 1..31
#   token 0: end of demo
PACKED_INPUT_COUNT = 7
PACKED_INPUT_ESCAPE = 7
PACKED_RUN_MAX = 31


@dataclass(frozen=True)
class Demo:
    source: Path
    flags: int
    seed: int
    payload: bytes
    frames: int

    @property
    def raw_playback_bytes(self) -> bytes:
        return bytes((self.flags, self.seed & 0xFF, self.seed >> 8)) + self.payload


def demo_record_size(flags: int) -> int:
    size = 1 + 1 + (1 if flags & DEMO_FLAG_TURN_VALUES else 0)
    if flags & DEMO_FLAG_MULTIPLAYER:
        size += 1 + (1 if flags & DEMO_FLAG_TURN_VALUES else 0)
    return size


def trim_demo(demo: Demo, trim_frames: int, trim_tail_neutral: bool) -> tuple[Demo, int]:
    record_size = demo_record_size(demo.flags)
    records: list[bytearray] = []
    position = 0

    while position < len(demo.payload):
        run = demo.payload[position]
        if run == 0:
            break
        end = position + record_size
        if end > len(demo.payload):
            raise ValueError(f"{demo.source}: malformed payload while trimming")
        records.append(bytearray(demo.payload[position:end]))
        position = end

    removed = 0
    if trim_tail_neutral:
        while records and all(value == 0 for value in records[-1][1:]):
            removed += records[-1][0]
            records.pop()

    remaining = trim_frames
    while remaining:
        if not records:
            raise ValueError(
                f"{demo.source}: cannot trim {trim_frames} frames from a "
                f"{demo.frames}-frame demo"
            )
        run = records[-1][0]
        if run <= remaining:
            remaining -= run
            removed += run
            records.pop()
        else:
            records[-1][0] = run - remaining
            removed += remaining
            remaining = 0

    payload = b"".join(bytes(record) for record in records) + b"\x00"
    return Demo(demo.source, demo.flags, demo.seed, payload, demo.frames - removed), removed


def strip_turn_values(demo: Demo) -> Demo:
    """Drop signed mouse turns and re-RLE records using pad input only."""
    if not demo.flags & DEMO_FLAG_TURN_VALUES:
        return demo

    multiplayer = bool(demo.flags & DEMO_FLAG_MULTIPLAYER)
    source_size = demo_record_size(demo.flags)
    position = 0
    compact: list[list[int]] = []

    while position < len(demo.payload):
        run = demo.payload[position]
        if run == 0:
            break
        end = position + source_size
        if end > len(demo.payload):
            raise ValueError(f"{demo.source}: malformed payload while removing turns")

        input0 = demo.payload[position + 1]
        input1 = demo.payload[position + 3] if multiplayer else 0
        pad_data = [input0] + ([input1] if multiplayer else [])

        while run:
            if compact and compact[-1][1:] == pad_data and compact[-1][0] < 255:
                amount = min(run, 255 - compact[-1][0])
                compact[-1][0] += amount
                run -= amount
            else:
                amount = min(run, 255)
                compact.append([amount] + pad_data)
                run -= amount

        position = end

    payload = b"".join(bytes(record) for record in compact) + b"\x00"
    return Demo(
        demo.source,
        demo.flags & ~DEMO_FLAG_TURN_VALUES,
        demo.seed,
        payload,
        demo.frames,
    )


def iter_single_pad_runs(demo: Demo):
    if demo.flags & (DEMO_FLAG_MULTIPLAYER | DEMO_FLAG_TURN_VALUES):
        raise ValueError(f"{demo.source}: packed playback requires single-player pad-only data")
    position = 0
    while position < len(demo.payload):
        run = demo.payload[position]
        if run == 0:
            return
        if position + 1 >= len(demo.payload):
            raise ValueError(f"{demo.source}: malformed pad-only payload")
        yield run, demo.payload[position + 1]
        position += 2
    raise ValueError(f"{demo.source}: demo terminator is missing")


def choose_input_dictionary(demos: list[Demo]) -> tuple[int, ...]:
    weights: Counter[int] = Counter()
    for demo in demos:
        for run, input_byte in iter_single_pad_runs(demo):
            weights[input_byte] += math.ceil(run / PACKED_RUN_MAX)
    common = [value for value, _ in weights.most_common(PACKED_INPUT_COUNT)]
    for value in range(256):
        if len(common) >= PACKED_INPUT_COUNT:
            break
        if value not in common:
            common.append(value)
    return tuple(common)


def pack_single_pad_demo(demo: Demo, dictionary: tuple[int, ...]) -> bytes:
    code_for = {value: index for index, value in enumerate(dictionary)}
    output = bytearray()
    for run, input_byte in iter_single_pad_runs(demo):
        while run:
            chunk = min(run, PACKED_RUN_MAX)
            code = code_for.get(input_byte, PACKED_INPUT_ESCAPE)
            output.append((code << 5) | chunk)
            if code == PACKED_INPUT_ESCAPE:
                output.append(input_byte)
            run -= chunk
    output.append(0)
    return bytes(output)


def parse_intel_hex(text: str, source: Path) -> bytes:
    memory: dict[int, int] = {}
    base = 0
    saw_eof = False

    for line_number, raw_line in enumerate(text.splitlines(), 1):
        line = raw_line.strip()
        if not line:
            continue
        if not line.startswith(":"):
            raise ValueError(f"{source}:{line_number}: invalid Intel HEX line")
        try:
            record = bytes.fromhex(line[1:])
        except ValueError as exc:
            raise ValueError(f"{source}:{line_number}: invalid hexadecimal data") from exc
        if len(record) < 5 or record[0] + 5 != len(record):
            raise ValueError(f"{source}:{line_number}: invalid Intel HEX length")
        if sum(record) & 0xFF:
            raise ValueError(f"{source}:{line_number}: Intel HEX checksum mismatch")

        count = record[0]
        address = (record[1] << 8) | record[2]
        record_type = record[3]
        data = record[4 : 4 + count]

        if record_type == 0x00:
            absolute = base + address
            for offset, value in enumerate(data):
                memory[absolute + offset] = value
        elif record_type == 0x01:
            saw_eof = True
            break
        elif record_type == 0x02:
            if count != 2:
                raise ValueError(f"{source}:{line_number}: invalid type-02 record")
            base = ((data[0] << 8) | data[1]) << 4
        elif record_type == 0x04:
            if count != 2:
                raise ValueError(f"{source}:{line_number}: invalid type-04 record")
            base = ((data[0] << 8) | data[1]) << 16
        elif record_type in (0x03, 0x05):
            continue
        else:
            raise ValueError(
                f"{source}:{line_number}: unsupported Intel HEX record type {record_type}"
            )

    if not saw_eof:
        raise ValueError(f"{source}: Intel HEX EOF record is missing")
    if not memory:
        return b""

    highest = max(memory)
    image = bytearray([0xFF]) * (highest + 1)
    for address, value in memory.items():
        image[address] = value
    return bytes(image)


def read_eeprom(path: Path) -> bytes:
    raw = path.read_bytes()
    if raw.lstrip().startswith(b":"):
        try:
            text = raw.decode("ascii")
        except UnicodeDecodeError as exc:
            raise ValueError(f"{path}: Intel HEX input is not ASCII") from exc
        raw = parse_intel_hex(text, path)

    if len(raw) < DEMO_EEPROM_DATA + 1:
        raise ValueError(f"{path}: EEPROM image is too short ({len(raw)} bytes)")
    if len(raw) > DEMO_EEPROM_SIZE:
        print(
            f"warning: {path}: using the first {DEMO_EEPROM_SIZE} bytes of a "
            f"{len(raw)}-byte file",
            file=sys.stderr,
        )
        raw = raw[:DEMO_EEPROM_SIZE]
    return raw


def parse_demo(path: Path) -> Demo:
    raw = read_eeprom(path)
    if raw[DEMO_EEPROM_MAGIC_ADDR] != DEMO_EEPROM_MAGIC:
        raise ValueError(
            f"{path}: no committed Catacombs demo (expected EEPROM magic "
            f"0x{DEMO_EEPROM_MAGIC:02x})"
        )

    flags = raw[DEMO_EEPROM_FLAGS]
    unknown = flags & ~DEMO_KNOWN_FLAGS
    if unknown:
        raise ValueError(f"{path}: unknown demo flag bits 0x{unknown:02x}")

    seed = raw[DEMO_EEPROM_SEED_LO] | (raw[DEMO_EEPROM_SEED_HI] << 8)
    if seed == 0:
        raise ValueError(f"{path}: recorded seed is zero")

    record_size = demo_record_size(flags)
    position = DEMO_EEPROM_DATA
    frames = 0
    payload = bytearray()
    while position < len(raw):
        run = raw[position]
        payload.append(run)
        position += 1
        if run == 0:
            break
        remaining = record_size - 1
        if position + remaining > len(raw):
            raise ValueError(f"{path}: demo record extends past the EEPROM image")
        payload.extend(raw[position : position + remaining])
        position += remaining
        frames += run
    else:
        raise ValueError(f"{path}: demo terminator is missing")

    if flags & DEMO_FLAG_TRUNCATED:
        print(
            f"warning: {path}: recording filled EEPROM and is truncated",
            file=sys.stderr,
        )

    return Demo(path, flags, seed, bytes(payload), frames)


def format_bytes(data: bytes, indent: str = "\t", width: int = 12) -> list[str]:
    lines: list[str] = []
    for start in range(0, len(data), width):
        chunk = data[start : start + width]
        lines.append(indent + ", ".join(f"0x{value:02x}" for value in chunk) + ",")
    return lines


def make_header(demos: list[Demo]) -> tuple[str, list[int]]:
    packed_pad = bool(demos) and all(
        not demo.flags & (DEMO_FLAG_MULTIPLAYER | DEMO_FLAG_TURN_VALUES)
        for demo in demos
    )
    dictionary: tuple[int, ...] = ()
    if packed_pad:
        dictionary = choose_input_dictionary(demos)

    lines = [
        "#ifndef DEMO_DATA_INC_H",
        "#define DEMO_DATA_INC_H",
        "",
        "// Generated by Tools/eeprom_demo_to_inc.py. No runtime format/version byte.",
        "",
        f"#define DEMO_DATA_HAS_TURN_VALUES {int(any(demo.flags & DEMO_FLAG_TURN_VALUES for demo in demos))}",
        f"#define DEMO_DATA_PACKED_PAD {int(packed_pad)}",
        f"#define DEMO_DATA_OMIT_FLAGS {int(packed_pad)}",
        "",
    ]

    if packed_pad:
        lines.append("const uint8_t Demo_inputDictionary[7] PROGMEM = {")
        lines.extend(format_bytes(bytes(dictionary)))
        lines.extend(["};", ""])

    playback_sizes: list[int] = []
    for index, demo in enumerate(demos):
        if packed_pad:
            data = bytes((demo.seed & 0xFF, demo.seed >> 8)) + pack_single_pad_demo(
                demo, dictionary
            )
        else:
            data = demo.raw_playback_bytes
        playback_sizes.append(len(data))
        lines.append(
            f"// demo{index}: {demo.source.name}, seed 0x{demo.seed:04x}, "
            f"{demo.frames} frames"
        )
        lines.append(f"const uint8_t demo{index}[] PROGMEM = {{")
        lines.extend(format_bytes(data))
        lines.extend(["};", ""])

    lines.append("const uint8_t * const Demo_list[] PROGMEM = {")
    for index in range(len(demos)):
        lines.append(f"\tdemo{index},")
    lines.extend(
        [
            "};",
            "",
            f"#define DEMO_COUNT {len(demos)}",
            "",
            "#endif",
            "",
        ]
    )
    return "\n".join(lines), playback_sizes


def main() -> int:
    parser = argparse.ArgumentParser(
        description=(
            "Convert one or more Catacombs recording-build EEPROM files into "
            "Generated/DemoData.inc.h"
        )
    )
    parser.add_argument("inputs", nargs="+", type=Path, help="raw or Intel HEX EEPROM files")
    parser.add_argument(
        "-o",
        "--output",
        type=Path,
        default=Path("../Generated/DemoData.inc.h"),
        help="output header (default: ../Generated/DemoData.inc.h)",
    )
    parser.add_argument(
        "--keep-turn-values",
        action="store_true",
        help=(
            "preserve signed Super Mouse turns; by default output is compact "
            "pad-only data"
        ),
    )
    parser.add_argument(
        "--trim-tail-neutral",
        action="store_true",
        help="remove trailing runs where all recorded inputs and turns are zero",
    )
    parser.add_argument(
        "--trim-frames",
        type=int,
        default=0,
        metavar="N",
        help="remove exactly N additional frames from the end of every demo",
    )
    args = parser.parse_args()
    if args.trim_frames < 0:
        parser.error("--trim-frames must not be negative")

    try:
        demos = []
        removed_counts = []
        source_sizes = []
        turn_savings = []
        for path in args.inputs:
            demo, removed = trim_demo(
                parse_demo(path), args.trim_frames, args.trim_tail_neutral
            )
            source_size = len(demo.raw_playback_bytes)
            if not args.keep_turn_values:
                demo = strip_turn_values(demo)
            demos.append(demo)
            removed_counts.append(removed)
            source_sizes.append(source_size)
            turn_savings.append(source_size - len(demo.raw_playback_bytes))
        header, playback_sizes = make_header(demos)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(header, encoding="utf-8")
    for index, demo in enumerate(demos):
        mode = "two-player" if demo.flags & DEMO_FLAG_MULTIPLAYER else "single-player"
        input_format = (
            "pad+turn" if demo.flags & DEMO_FLAG_TURN_VALUES else "pad-only"
        )
        trimmed = (
            f", trimmed={removed_counts[index]}" if removed_counts[index] else ""
        )
        saved = source_sizes[index] - playback_sizes[index]
        print(
            f"demo{index}: {mode}, {input_format}, seed=0x{demo.seed:04x}, "
            f"frames={demo.frames}, flash_bytes={playback_sizes[index]}"
            f"{trimmed}, saved={saved}"
        )
    print(f"wrote {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
