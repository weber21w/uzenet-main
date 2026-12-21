#!/usr/bin/env python3
"""Validate the generated SMF-0 files and Uzebox patch streams."""

from __future__ import annotations

import re
import struct
import sys
from collections import deque
from pathlib import Path


def read_vlq(data: bytes, position: int) -> tuple[int, int]:
    value = 0
    for _ in range(4):
        byte = data[position]
        position += 1
        value = (value << 7) | (byte & 0x7F)
        if not byte & 0x80:
            return value, position
    raise ValueError("invalid MIDI variable-length quantity")


def verify_midi(path: Path, expected_channels=(0, 1, 2, 3)) -> dict:
    data = path.read_bytes()
    assert data[:4] == b"MThd" and struct.unpack(">I", data[4:8])[0] == 6
    midi_format, track_count, division = struct.unpack(">HHH", data[8:14])
    assert (midi_format, track_count, division) == (0, 1, 480)
    assert data[14:18] == b"MTrk"
    track_length = struct.unpack(">I", data[18:22])[0]
    track = data[22:22 + track_length]
    assert len(track) == track_length and 22 + track_length == len(data)

    position = 0
    running_status = None
    notes = set()
    bends = 0
    end_of_track = False
    while position < len(track):
        _delta, position = read_vlq(track, position)
        status = track[position]
        if status < 0x80:
            assert running_status is not None
            status = running_status
        else:
            position += 1
            if status < 0xF0:
                running_status = status
        if status == 0xFF:
            meta_type = track[position]
            position += 1
            length, position = read_vlq(track, position)
            position += length
            end_of_track |= meta_type == 0x2F
        elif status in (0xF0, 0xF7):
            length, position = read_vlq(track, position)
            position += length
        else:
            kind = status & 0xF0
            channel = status & 0x0F
            length = 1 if kind in (0xC0, 0xD0) else 2
            payload = track[position:position + length]
            position += length
            if kind == 0x90 and payload[1]:
                notes.add(channel)
            if kind == 0xE0:
                bends += 1
    assert position == len(track) and end_of_track
    assert set(expected_channels).issubset(notes)
    assert bends > 0
    return {"bytes": len(data), "bendEvents": bends, "noteChannels": sorted(notes)}


def verify_patches(path: Path) -> int:
    text = path.read_text(encoding="utf-8")
    arrays = re.findall(
        r"static const char (mm_patch_[a-z0-9_]+)\[\] PROGMEM = \{(.*?)\n\};",
        text, re.S)
    assert arrays
    command_names = {
        "PC_ENV_SPEED", "PC_NOISE_PARAMS", "PC_WAVE", "PC_NOTE_UP",
        "PC_NOTE_DOWN", "PC_NOTE_CUT", "PC_NOTE_HOLD", "PC_ENV_VOL",
        "PC_PITCH", "PC_TREMOLO_LEVEL", "PC_TREMOLO_RATE", "PC_SLIDE",
        "PC_SLIDE_SPEED", "PC_LOOP_START", "PC_LOOP_END",
    }
    for name, body in arrays:
        tokens = [token.strip() for token in body.replace("\n", " ").split(",")]
        position = 0
        ended = False
        while position < len(tokens):
            delta = int(tokens[position])
            assert 0 <= delta <= 255
            position += 1
            command = tokens[position]
            position += 1
            if command == "PATCH_END":
                ended = True
                break
            assert command in command_names, (name, command)
            parameter = int(tokens[position])
            assert 0 <= parameter <= 255
            position += 1
        assert ended and position == len(tokens), name
    table = re.search(r"mole_audio_patches\[\].*?= \{(.*?)\n\};", text, re.S)
    assert table
    assert table.group(1).count("{") == len(arrays)
    return len(arrays)


def verify_stream_song(track: bytes, name: str) -> dict:
    position = 0
    note_channels = set()
    noise_patches = {36, 38, 40, 42, 44, 46}
    event_count = 0
    loop_data_offset = None
    loop_end_offset = None
    while position < len(track):
        command = track[position]
        position += 1
        command_type = command & 0xE0
        if command_type < 0xA0:
            channel = command >> 5
            assert channel <= 3
            assert position < len(track)
            packed_note = track[position]
            position += 1
            note = packed_note & 0x7F
            volume = ((command & 0x1F) | ((packed_note & 0x80) >> 2)) << 2
            if volume:
                note_channels.add(channel)
                if channel == 3:
                    assert note in noise_patches
        elif command_type == 0xA0:
            channel = command & 7
            assert channel <= 2 and position < len(track)
            patch = track[position]
            position += 1
            assert patch <= 3
        elif command_type == 0xC0:
            marker = command & 3
            if marker == 0:
                loop_end_offset = position
                break
            if marker == 1:
                assert loop_data_offset is None
                loop_data_offset = position
            elif marker == 2:
                break
            else:
                delay = ((command & 0x1C) >> 2) + 1
                if delay == 8:
                    assert position < len(track) and track[position] > 0
                    position += 1
        elif command_type == 0xE0:
            assert (command & 7) <= 3 and position < len(track)
            assert track[position] <= 127
            position += 1
        else:
            raise AssertionError((name, position - 1, command))
        event_count += 1

    assert loop_data_offset is not None and loop_end_offset is not None
    loop_body = track[loop_data_offset:loop_end_offset - 1]
    tail = track[loop_end_offset:]
    assert len(tail) == 64
    assert tail == (loop_body * ((64 + len(loop_body) - 1) // len(loop_body)))[:64]
    assert note_channels == {0, 1, 2, 3}
    playback = verify_stream_buffer(track)
    return {
        "bytes": len(track),
        "events": event_count,
        "loopDataOffset": loop_data_offset,
        "loopEndOffset": loop_end_offset,
        "simulatedLoops": playback["loops"],
        "simulatedFrames": playback["frames"],
    }


def verify_stream_buffer(track: bytes) -> dict:
    """Exercise the kernel/demo rollover algorithm for ten emulated minutes."""
    buffer = deque()
    source_position = 0
    song_position = 0
    loop_start = 0
    loop_end = 0
    next_delay = 0
    loop_count = 0
    frame_count = 36_000

    def fill(limit: int):
        nonlocal source_position
        written = 0
        while len(buffer) < 48 and written < limit:
            assert source_position < len(track)
            buffer.append(track[source_position])
            source_position += 1
            written += 1

    def read_byte() -> int:
        nonlocal song_position
        assert buffer
        song_position += 1
        return buffer.popleft()

    fill(48)
    for _frame in range(frame_count):
        if next_delay:
            next_delay -= 1
        while not next_delay:
            assert len(buffer) >= 2
            command = read_byte()
            command_type = command & 0xE0
            if command_type < 0xA0 or command_type in (0xA0, 0xE0):
                read_byte()
            elif command_type == 0xC0:
                marker = command & 3
                if marker == 0:
                    loop_end = song_position
                    song_position = loop_start
                    loop_count += 1
                elif marker == 1:
                    loop_start = song_position
                elif marker == 2:
                    raise AssertionError("looping stream ended")
                else:
                    next_delay = ((command & 0x1C) >> 2) + 1
                    if next_delay == 8:
                        next_delay = read_byte()
            else:
                raise AssertionError(command)

        if loop_end:
            source_position = (source_position - loop_end) + loop_start
            loop_end = 0
        fill(16)

    assert loop_count > 0
    return {"frames": frame_count, "loops": loop_count}


def verify_native_music(include_path: Path) -> dict:
    text = include_path.read_text(encoding="utf-8")
    names = ("mm_song_frontend", "mm_song_opening_story", "mm_song_level1")
    results = {}
    for name in names:
        match = re.search(
            rf"(?:static\s+)?const char\s+{name}\[\]\s+PROGMEM\s*=\s*\{{(.*?)\}};",
            text, re.S)
        assert match, name
        stream = bytes(int(value, 16) for value in
                       re.findall(r"0x([0-9a-fA-F]{2})", match.group(1)))
        assert 0xC1 in stream and 0xC0 in stream
        results[name] = {"bytes": len(stream)}
    assert sum(item["bytes"] for item in results.values()) <= 7600
    return results


def main() -> int:
    root = Path(sys.argv[1]) if len(sys.argv) == 2 else Path(".")
    midi_files = sorted((root / "audio" / "midi").glob("*.mid"))
    assert {p.stem for p in midi_files} >= {"mode_select","file_select","opening_story","level1","vs"}
    for midi_file in midi_files:
        result = verify_midi(midi_file, (0,1,2) if midi_file.stem=='vs' else (0,1,2,3))
        print(midi_file.name, result)
    patch_count = verify_patches(root / "data" / "mole_audio_patches.inc")
    native_music = verify_native_music(
        root / "data" / "mole_music_arrays.inc")
    print("native music", native_music)
    print("validated", len(midi_files), "SMF-0 files,", patch_count,
          "patch streams, and", len(native_music), "native songs")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
