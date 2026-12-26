#!/usr/bin/env python3
"""Extract Tower of Rubble's Atari 2600 title jingle to MIDI.

The NTSC demo ROM stores the title sequence in bank 1 at file offset 0x18F7.
One table byte is consumed every two 60 Hz frames.  A zero silences both TIA
voices and 0xFF terminates the sequence.  Non-zero bytes are written to AUDF0
and AUDF1 while AUDC0=12 (divide-by-6 tone) and AUDC1=5 (divide-by-2 tone).

Outputs:
  * a faithful reference MIDI with note-off events;
  * an Uzebox-oriented Type-0 MIDI containing note-on events only;
  * a CSV audit of the extracted TIA sequence.

No ROM data is embedded in the generated files or project archive.
"""
from __future__ import annotations

import argparse
import csv
import math
import struct
from pathlib import Path

TABLE_OFFSET = 0x18F7
TERMINATOR = 0xFF
FRAMES_PER_STEP = 2
TICKS_PER_FRAME = 16
TICKS_PER_STEP = FRAMES_PER_STEP * TICKS_PER_FRAME
TPQ = 480
TEMPO_US = 500_000  # 120 BPM; 16 ticks = one 60 Hz frame
NTSC_CPU_HZ = 3_579_545.0 / 3.0
TIA_AUDIO_CLOCK_HZ = NTSC_CPU_HZ / 38.0

# The title driver uses these fixed tone modes and volumes.
VOICES = (
    {"channel": 0, "audc": 12, "divider": 6, "audv": 5, "velocity": 127, "program": 81},
    {"channel": 1, "audc": 5,  "divider": 2, "audv": 4, "velocity": 102, "program": 81},
)


def vlq(value: int) -> bytes:
    if value < 0:
        raise ValueError("negative MIDI delta")
    out = [value & 0x7F]
    value >>= 7
    while value:
        out.append(0x80 | (value & 0x7F))
        value >>= 7
    return bytes(reversed(out))


def midi_note_for_tia(audf: int, divider: int) -> tuple[float, int]:
    hz = TIA_AUDIO_CLOCK_HZ / (2.0 * divider * (audf + 1))
    note = round(69.0 + 12.0 * math.log2(hz / 440.0))
    return hz, max(0, min(127, note))


def extract_table(rom: bytes) -> list[int]:
    if len(rom) < TABLE_OFFSET + 2:
        raise ValueError("ROM is too small for the known title table")
    values: list[int] = []
    for value in rom[TABLE_OFFSET:]:
        if value == TERMINATOR:
            break
        if value > 0x1F:
            raise ValueError(
                f"unexpected title-table value 0x{value:02X} at "
                f"file offset 0x{TABLE_OFFSET + len(values):04X}"
            )
        values.append(value)
    else:
        raise ValueError("title-table terminator was not found")

    # This signature catches a wrong ROM revision or accidental offset drift
    # without requiring the complete copyrighted table in this script.
    if len(values) != 85 or values[:6] != [0, 0, 0, 0, 0, 0x11] or values[-3:] != [0, 0, 0]:
        raise ValueError("ROM title table does not match the supported NTSC demo layout")
    return values


def runs(values: list[int]):
    start = 0
    current = values[0]
    for index in range(1, len(values) + 1):
        value = values[index] if index < len(values) else None
        if value != current:
            yield start, index, current
            start = index
            current = value


def meta_event(delta: int, kind: int, payload: bytes) -> bytes:
    return vlq(delta) + bytes((0xFF, kind)) + vlq(len(payload)) + payload


def channel_event(delta: int, status: int, data1: int, data2: int | None = None) -> bytes:
    body = bytes((status, data1)) if data2 is None else bytes((status, data1, data2))
    return vlq(delta) + body


def write_midi(path: Path, values: list[int], *, note_offs: bool) -> None:
    events: list[tuple[int, int, bytes]] = []
    # (absolute tick, ordering, event bytes without delta)
    events.append((0, 0, bytes((0xFF, 0x03)) + vlq(len(path.stem)) + path.stem.encode("ascii")))
    events.append((0, 1, bytes((0xFF, 0x51, 0x03)) + TEMPO_US.to_bytes(3, "big")))
    for order, voice in enumerate(VOICES, start=2):
        events.append((0, order, bytes((0xC0 | voice["channel"], voice["program"]))))

    for start, end, audf in runs(values):
        if not audf:
            continue
        start_tick = start * TICKS_PER_STEP
        end_tick = end * TICKS_PER_STEP
        for voice_index, voice in enumerate(VOICES):
            _, note = midi_note_for_tia(audf, voice["divider"])
            events.append((start_tick, 20 + voice_index, bytes((0x90 | voice["channel"], note, voice["velocity"]))))
            if note_offs:
                events.append((end_tick, 10 + voice_index, bytes((0x80 | voice["channel"], note, 0))))

    end_tick = len(values) * TICKS_PER_STEP
    events.append((end_tick, 100, bytes((0xFF, 0x2F, 0x00))))
    events.sort(key=lambda item: (item[0], item[1]))

    track = bytearray()
    last_tick = 0
    for tick, _, body in events:
        track += vlq(tick - last_tick)
        track += body
        last_tick = tick

    header = b"MThd" + struct.pack(">IHHH", 6, 0, 1, TPQ)
    chunk = b"MTrk" + struct.pack(">I", len(track)) + track
    path.write_bytes(header + chunk)


def write_csv(path: Path, values: list[int]) -> None:
    with path.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.writer(handle)
        writer.writerow([
            "step", "start_frame", "duration_frames", "audf",
            "audc0", "audv0", "voice0_hz", "voice0_midi",
            "audc1", "audv1", "voice1_hz", "voice1_midi",
        ])
        for step, audf in enumerate(values):
            row = [step, step * FRAMES_PER_STEP, FRAMES_PER_STEP, audf]
            for voice in VOICES:
                if audf:
                    hz, note = midi_note_for_tia(audf, voice["divider"])
                    row.extend([voice["audc"], voice["audv"], f"{hz:.6f}", note])
                else:
                    row.extend([0, 0, "", ""])
            writer.writerow(row)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("rom", type=Path, help="Tower-of-Rubble-NTSC-demo-2022.bin")
    parser.add_argument("--output-dir", type=Path, default=Path("data/midi/2600"))
    args = parser.parse_args()

    values = extract_table(args.rom.read_bytes())
    args.output_dir.mkdir(parents=True, exist_ok=True)

    reference = args.output_dir / "tor-2600-title-reference-60hz.mid"
    uzebox = args.output_dir / "tor-2600-title-uzebox-60hz-no-note-off.mid"
    audit = args.output_dir / "tor-2600-title-sequence.csv"
    write_midi(reference, values, note_offs=True)
    write_midi(uzebox, values, note_offs=False)
    write_csv(audit, values)

    active_runs = sum(1 for _, _, value in runs(values) if value)
    print(f"extracted {len(values)} two-frame steps ({len(values) * 2} NTSC frames)")
    print(f"active note runs: {active_runs}; MIDI note-ons: {active_runs * len(VOICES)}")
    print(reference)
    print(uzebox)
    print(audit)


if __name__ == "__main__":
    main()
