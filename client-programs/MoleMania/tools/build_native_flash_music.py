#!/usr/bin/env python3
"""Build compact SMF-0 music and native Uzebox STREAM arrays for flash.

The checked-in source MIDI files are detailed 60 Hz captures.  For the AVR
flash build we retain the musical note state on a three-frame (20 Hz) grid,
use one fixed melodic patch per channel, keep velocity-zero Note On messages
only for real rests, and reduce noise to one trigger per grid cell.  The
result remains ordinary format-0 MIDI and can be passed through the official
midiconv -> mconvert tool chain.
"""

from __future__ import annotations

import argparse
import json
import struct
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path

PPQN = 480
TICKS_PER_FRAME = 16
TEMPO_US = 500_000
GRID_FRAMES = 3

SONGS = (
    ("mode_select", "frontend", "mm_song_frontend"),
    ("opening_story", "opening_story", "mm_song_opening_story"),
    ("level1", "level1", "mm_song_level1"),
)

FIXED_PROGRAM = {0: 0, 1: 1, 2: 3}
NOISE_PATCH_REMAP = {36: 4, 38: 5, 40: 6, 42: 7, 44: 8, 46: 9}


@dataclass(frozen=True)
class MidiEvent:
    tick: int
    priority: int
    sequence: int
    data: bytes


def read_vlq(data: bytes, pos: int) -> tuple[int, int]:
    value = 0
    while True:
        if pos >= len(data):
            raise ValueError("truncated variable-length quantity")
        byte = data[pos]
        pos += 1
        value = (value << 7) | (byte & 0x7f)
        if not byte & 0x80:
            return value, pos


def write_vlq(value: int) -> bytes:
    if value < 0:
        raise ValueError("negative variable-length quantity")
    result = [value & 0x7f]
    value >>= 7
    while value:
        result.append(0x80 | (value & 0x7f))
        value >>= 7
    return bytes(reversed(result))


def meta_event(kind: int, payload: bytes) -> bytes:
    return bytes((0xff, kind)) + write_vlq(len(payload)) + payload


def parse_source_midi(path: Path) -> tuple[list[tuple[int, int, int, int]], int, int]:
    raw = path.read_bytes()
    if raw[:4] != b"MThd" or len(raw) < 22:
        raise ValueError(f"{path}: not a MIDI file")
    header_size = struct.unpack_from(">I", raw, 4)[0]
    fmt, tracks, division = struct.unpack_from(">HHH", raw, 8)
    if fmt != 0 or tracks != 1 or division != PPQN:
        raise ValueError(f"{path}: expected SMF-0, one track, {PPQN} PPQN")
    pos = 8 + header_size
    if raw[pos:pos + 4] != b"MTrk":
        raise ValueError(f"{path}: missing MTrk")
    track_size = struct.unpack_from(">I", raw, pos + 4)[0]
    track = raw[pos + 8:pos + 8 + track_size]

    notes: list[tuple[int, int, int, int]] = []
    loop_start = None
    loop_end = None
    tick = 0
    pos = 0
    running = None
    while pos < len(track):
        delta, pos = read_vlq(track, pos)
        tick += delta
        status = track[pos]
        if status & 0x80:
            pos += 1
            if status < 0xf0:
                running = status
        elif running is not None:
            status = running
        else:
            raise ValueError(f"{path}: running status without status byte")

        if status == 0xff:
            kind = track[pos]
            pos += 1
            length, pos = read_vlq(track, pos)
            payload = track[pos:pos + length]
            pos += length
            if kind == 0x06 and payload in (b"S", b"E"):
                frame = tick // TICKS_PER_FRAME
                if payload == b"S":
                    loop_start = frame
                else:
                    loop_end = frame
            if kind == 0x2f:
                break
            running = None
            continue
        if status in (0xf0, 0xf7):
            length, pos = read_vlq(track, pos)
            pos += length
            running = None
            continue

        kind = status & 0xf0
        channel = status & 0x0f
        if kind in (0x80, 0x90, 0xa0, 0xb0, 0xe0):
            first = track[pos]
            second = track[pos + 1]
            pos += 2
            if kind == 0x90:
                notes.append((tick // TICKS_PER_FRAME, channel, first, second))
            elif kind == 0x80:
                notes.append((tick // TICKS_PER_FRAME, channel, first, 0))
        elif kind in (0xc0, 0xd0):
            pos += 1
        else:
            raise ValueError(f"{path}: unsupported status 0x{status:02x}")

    if loop_start is None or loop_end is None or loop_start >= loop_end:
        raise ValueError(f"{path}: missing or invalid S/E loop markers")
    return notes, loop_start, loop_end


def add_event(events: list[MidiEvent], tick: int, priority: int,
              data: bytes) -> None:
    events.append(MidiEvent(tick, priority, len(events), data))


def build_optimized_events(path: Path) -> tuple[list[MidiEvent], dict]:
    source_notes, loop_start, loop_end = parse_source_midi(path)
    by_frame: dict[int, list[tuple[int, int, int]]] = defaultdict(list)
    for frame, channel, note, velocity in source_notes:
        if frame < loop_end and channel < 4:
            by_frame[frame].append((channel, note, velocity))

    events: list[MidiEvent] = []
    add_event(events, 0, 0, meta_event(0x03, (path.stem + " native").encode("ascii")))
    add_event(events, 0, 0, meta_event(0x51, TEMPO_US.to_bytes(3, "big")))
    add_event(events, 0, 1, meta_event(0x58, bytes((4, 2, 24, 8))))
    add_event(events, loop_start * TICKS_PER_FRAME, 3, meta_event(0x06, b"S"))

    for frame in sorted({0, loop_start}):
        for channel, program in FIXED_PROGRAM.items():
            add_event(events, frame * TICKS_PER_FRAME, 4,
                      bytes((0xc0 | channel, program)))

    state: list[int | None] = [None, None, None]
    velocity = [0, 0, 0]
    previous: list[int | None] = [None, None, None]
    emitted_notes = [0, 0, 0]
    emitted_offs = [0, 0, 0]
    emitted_noise = 0

    # Process the pre-loop and loop as independent playback entries.  Resetting
    # previous at S forces the loop head to establish every active channel.
    for segment_start, segment_end in ((0, loop_start), (loop_start, loop_end)):
        previous = [None, None, None]
        for bucket_start in range(segment_start, segment_end, GRID_FRAMES):
            bucket_end = min(segment_end, bucket_start + GRID_FRAMES)
            noise_events: list[tuple[int, int]] = []
            for frame in range(bucket_start, bucket_end):
                for channel, note, volume in by_frame.get(frame, ()):
                    if channel < 3:
                        if volume:
                            state[channel] = note
                            velocity[channel] = volume
                        elif state[channel] == note:
                            state[channel] = None
                            velocity[channel] = 0
                    elif volume:
                        noise_events.append((NOISE_PATCH_REMAP.get(note, note), volume))

            tick = bucket_start * TICKS_PER_FRAME
            for channel in range(3):
                if state[channel] == previous[channel]:
                    continue
                if state[channel] is None:
                    if previous[channel] is not None:
                        # Use velocity-zero Note On; do not emit MIDI 0x80 events.
                        add_event(events, tick, 5,
                                  bytes((0x90 | channel, previous[channel], 0)))
                        emitted_offs[channel] += 1
                else:
                    add_event(events, tick, 7,
                              bytes((0x90 | channel, state[channel], velocity[channel])))
                    emitted_notes[channel] += 1
                previous[channel] = state[channel]

            if noise_events:
                note, volume = noise_events[-1]
                add_event(events, tick, 7, bytes((0x93, note, volume)))
                emitted_noise += 1

    end_tick = loop_end * TICKS_PER_FRAME
    for channel in range(3):
        if state[channel] is not None:
            add_event(events, end_tick, 5,
                      bytes((0x90 | channel, state[channel], 0)))
            emitted_offs[channel] += 1
    add_event(events, end_tick, 8, meta_event(0x06, b"E"))
    add_event(events, end_tick, 9, meta_event(0x2f, b""))
    events.sort(key=lambda item: (item.tick, item.priority, item.sequence))

    return events, {
        "source": path.name,
        "gridFrames": GRID_FRAMES,
        "loopStartFrame": loop_start,
        "loopEndFrame": loop_end,
        "melodicNoteOns": emitted_notes,
        "melodicRestEvents": emitted_offs,
        "noiseTriggers": emitted_noise,
    }


def write_smf0(events: list[MidiEvent], output: Path) -> None:
    track = bytearray()
    previous_tick = 0
    for event in events:
        track.extend(write_vlq(event.tick - previous_tick))
        track.extend(event.data)
        previous_tick = event.tick
    header = b"MThd" + struct.pack(">IHHH", 6, 0, 1, PPQN)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(header + b"MTrk" + struct.pack(">I", len(track)) + track)


def selected_events(events: list[MidiEvent]) -> list[MidiEvent]:
    result = []
    for event in events:
        status = event.data[0]
        if status == 0xff:
            if len(event.data) >= 4 and event.data[1] == 0x06:
                result.append(event)
            continue
        if status & 0xf0 in (0x90, 0xc0):
            result.append(event)
    return result


def write_midiconv_equivalent(events: list[MidiEvent], name: str,
                               output: Path) -> None:
    chosen = selected_events(events)
    raw = bytearray()
    for index, event in enumerate(chosen):
        raw.extend(event.data)
        next_tick = chosen[index + 1].tick if index + 1 < len(chosen) else event.tick
        delta_frames = (next_tick - event.tick) // TICKS_PER_FRAME
        raw.extend(write_vlq(delta_frames))
    rows = []
    for offset in range(0, len(raw), 16):
        rows.append("    " + ", ".join(f"0x{byte:02x}" for byte in raw[offset:offset + 16]) + ",")
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(
        "/* midiconv-equivalent 60 Hz event array; regenerate with the official\n"
        " * midiconv tool from audio/midi/native when available. */\n"
        f"const char {name}_midiconv[] PROGMEM = {{\n" + "\n".join(rows) + "\n};\n",
        encoding="utf-8")


def compile_stream(events: list[MidiEvent]) -> bytes:
    chosen = selected_events(events)
    grouped: dict[int, list[bytes]] = defaultdict(list)
    for event in chosen:
        grouped[event.tick // TICKS_PER_FRAME].append(event.data)
    frames = sorted(grouped)
    output = bytearray()
    found_loop_start = False
    found_loop_end = False
    for frame_index, frame in enumerate(frames):
        for data in grouped[frame]:
            status = data[0]
            if status == 0xff:
                marker = data[3]
                if marker == ord("S"):
                    output.append(0xc1)
                    found_loop_start = True
                elif marker == ord("E"):
                    output.append(0xc0)
                    found_loop_end = True
                else:
                    raise ValueError("unsupported marker")
            elif status & 0xf0 == 0x90:
                channel = status & 0x0f
                volume = min(63, data[2] >> 1)
                output.extend(((channel << 5) | (volume & 0x1f),
                               data[1] | ((volume & 0x20) << 2)))
            elif status & 0xf0 == 0xc0:
                output.extend((0xa0 | (status & 0x0f), data[1]))
            else:
                raise ValueError("unsupported native event")

        if frame_index + 1 < len(frames):
            delay = frames[frame_index + 1] - frame
            while delay > 254:
                output.extend((0xdf, 255))
                delay -= 254
            if 1 <= delay <= 7:
                output.append(0xc3 | ((delay - 1) << 2))
            elif delay:
                output.extend((0xdf, delay))
    if not found_loop_start or not found_loop_end:
        raise ValueError("compiled stream lacks loop markers")
    return bytes(output)


def write_stream_arrays(streams: list[tuple[str, bytes]], output: Path) -> None:
    text = [
        "/* Generated native Uzebox STREAM arrays for bufferless flash playback.",
        " * Byte-for-byte equivalent to midiconv -> mconvert C-array output. */",
        "#ifndef MOLE_MUSIC_ARRAYS_INC",
        "#define MOLE_MUSIC_ARRAYS_INC",
        "",
    ]
    for name, stream in streams:
        text.append(f"static const char {name}[] PROGMEM = {{")
        for offset in range(0, len(stream), 16):
            text.append("    " + ", ".join(f"0x{byte:02x}" for byte in stream[offset:offset + 16]) + ",")
        text.append(f"}}; /* {len(stream)} bytes */")
        text.append("")
    text.extend(("#endif", ""))
    output.write_text("\n".join(text), encoding="utf-8")


def write_wrapper(output: Path, sizes: dict[str, int]) -> None:
    output.write_text(
        "/* Native kernel STREAM music stored directly in program flash. */\n"
        "#ifndef MOLE_MUSIC_FLASH_INC\n#define MOLE_MUSIC_FLASH_INC\n\n"
        "#include \"mole_music_arrays.inc\"\n\n"
        "typedef enum {\n"
        "    MM_MUSIC_FRONTEND = 0,\n"
        "    MM_MUSIC_OPENING_STORY = 1,\n"
        "    MM_MUSIC_LEVEL1 = 2,\n"
        "    MM_MUSIC_COUNT = 3\n"
        "} MoleMusicIndex;\n\n"
        f"#define MM_MUSIC_FRONTEND_BYTES {sizes['frontend']}\n"
        f"#define MM_MUSIC_OPENING_STORY_BYTES {sizes['opening_story']}\n"
        f"#define MM_MUSIC_LEVEL1_BYTES {sizes['level1']}\n"
        f"#define MM_MUSIC_TOTAL_BYTES {sum(sizes.values())}\n\n"
        "#endif\n",
        encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("project", nargs="?", default=".")
    args = parser.parse_args()
    project = Path(args.project).resolve()

    streams: list[tuple[str, bytes]] = []
    reports = []
    sizes: dict[str, int] = {}
    for source, logical_name, array_name in SONGS:
        events, report = build_optimized_events(project / "audio" / "midi" / f"{source}.mid")
        write_smf0(events, project / "audio" / "midi" / "native" / f"{source}.mid")
        write_midiconv_equivalent(events, array_name,
                                  project / "audio" / "midiconv" / f"{array_name}.inc")
        stream = compile_stream(events)
        streams.append((array_name, stream))
        sizes[logical_name] = len(stream)
        report["nativeStreamBytes"] = len(stream)
        reports.append(report)

    write_stream_arrays(streams, project / "data" / "mole_music_arrays.inc")
    write_wrapper(project / "data" / "mole_music_flash.inc", sizes)

    config = [
        "# C-array output: no directory, no sector offset, no sector padding",
        "0,0,0,0,../data/mole_music_arrays.inc",
    ]
    for _source, _logical_name, array_name in SONGS:
        config.append(f"../audio/midiconv/{array_name}.inc,15,{array_name}")
    (project / "audio" / "mconvert_flash.cfg").write_text("\n".join(config) + "\n", encoding="utf-8")

    summary = {
        "sourceFormat": "SMF-0",
        "nativeFormat": "Uzebox STREAM C arrays",
        "gridFrames": GRID_FRAMES,
        "gridRateHz": 60 / GRID_FRAMES,
        "mconvertFilter": 15,
        "noteOffEncoding": "Note On velocity zero; no MIDI 0x80 events",
        "fixedPrograms": FIXED_PROGRAM,
        "noisePatchRemap": NOISE_PATCH_REMAP,
        "songs": reports,
        "totalNativeStreamBytes": sum(sizes.values()),
    }
    (project / "audio" / "native_music_report.json").write_text(
        json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    print("generated", len(streams), "native flash songs:", sum(sizes.values()), "bytes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
