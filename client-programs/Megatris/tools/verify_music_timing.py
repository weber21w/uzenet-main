#!/usr/bin/env python3
"""Verify Megatris recovered MIDI uses stock midiconv timing exactly."""
from __future__ import annotations
import importlib.util
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RECOVER_PATH = ROOT / "tools" / "recover_music_midi0.py"
spec = importlib.util.spec_from_file_location("recover_music_midi0", RECOVER_PATH)
recover = importlib.util.module_from_spec(spec)
assert spec.loader is not None
spec.loader.exec_module(recover)

DEFAULT_FACTOR = 30
EXPECTED_PPQ = 120
EXPECTED_TEMPO_US = 250000
EXPECTED_BPM = 240
EXPECTED_TICKS_PER_FRAME = 8

CASES = [
    (ROOT / "data" / "testrisnt.inc", ROOT / "data" / "music" / "source" / "testrisnt.mid", None),
    (ROOT / "data" / "Korobeiniki-3tracks.inc", ROOT / "data" / "music" / "source" / "korobeiniki.mid", None),
    (ROOT / "data" / "ending.inc", ROOT / "data" / "music" / "source" / "ending.mid", None),
    (ROOT / "data" / "testrisnt_fast.inc", ROOT / "data" / "music" / "source" / "testrisnt_fast.mid", None),
]


def read_vlq(data: bytes, pos: int) -> tuple[int, int]:
    value = 0
    while True:
        if pos >= len(data):
            raise AssertionError("truncated MIDI VLQ")
        c = data[pos]
        pos += 1
        value = (value << 7) | (c & 0x7f)
        if not (c & 0x80):
            return value, pos


def parse_midi(path: Path):
    data = path.read_bytes()
    if data[:4] != b"MThd" or struct.unpack_from(">I", data, 4)[0] != 6:
        raise AssertionError(f"{path.name}: invalid SMF header")
    fmt, tracks, ppq = struct.unpack_from(">HHH", data, 8)
    if fmt != 0 or tracks != 1:
        raise AssertionError(f"{path.name}: expected SMF0/one track")
    pos = 14
    if data[pos:pos+4] != b"MTrk":
        raise AssertionError(f"{path.name}: missing MTrk")
    length = struct.unpack_from(">I", data, pos+4)[0]
    track = data[pos+8:pos+8+length]
    pos = 0
    tick = 0
    running = 0
    tempo = None
    event_ticks = []
    eot_tick = None
    while pos < len(track):
        delta, pos = read_vlq(track, pos)
        tick += delta
        status = track[pos]
        pos += 1
        if status < 0x80:
            if not running:
                raise AssertionError(f"{path.name}: bad running status")
            pos -= 1
            status = running
        else:
            if status < 0xf0:
                running = status
        if status == 0xff:
            typ = track[pos]
            pos += 1
            n, pos = read_vlq(track, pos)
            payload = track[pos:pos+n]
            pos += n
            if typ == 0x51:
                tempo = int.from_bytes(payload, "big")
                if tick != 0:
                    raise AssertionError(f"{path.name}: tempo change after tick 0")
            elif typ == 0x2f:
                eot_tick = tick
                break
            elif typ == 0x06:
                event_ticks.append(tick)
            continue
        group = status & 0xf0
        if group in (0x80, 0x90, 0xa0, 0xb0, 0xe0):
            pos += 2
        elif group in (0xc0, 0xd0):
            pos += 1
        else:
            raise AssertionError(f"{path.name}: unsupported MIDI status {status:#x}")
        event_ticks.append(tick)
    return ppq, tempo, event_ticks, eot_tick


def main() -> int:
    if EXPECTED_TICKS_PER_FRAME * DEFAULT_FACTOR != EXPECTED_BPM:
        raise AssertionError("timing constants do not map one source frame to one output tick")
    for inc, midi, array in CASES:
        _, raw = recover.extract_array(inc.read_text(errors="replace"), array)
        legacy = recover.parse_raw_midiconv(raw)
        end_frame = next(e[0] for e in reversed(legacy) if e[1] == "eot")
        ppq, tempo, ticks, eot_tick = parse_midi(midi)
        if ppq != EXPECTED_PPQ:
            raise AssertionError(f"{midi.name}: PPQ {ppq}, expected {EXPECTED_PPQ}")
        if tempo != EXPECTED_TEMPO_US:
            raise AssertionError(f"{midi.name}: tempo {tempo}, expected {EXPECTED_TEMPO_US}")
        if eot_tick != end_frame * EXPECTED_TICKS_PER_FRAME:
            raise AssertionError(
                f"{midi.name}: EOT {eot_tick} ticks != legacy {end_frame} frames * {EXPECTED_TICKS_PER_FRAME}"
            )
        bad = [t for t in ticks if t % EXPECTED_TICKS_PER_FRAME]
        if bad:
            raise AssertionError(f"{midi.name}: event tick is not on a 60 Hz boundary: {bad[0]}")
        converted_eot = (eot_tick * DEFAULT_FACTOR) // EXPECTED_BPM
        if converted_eot != end_frame:
            raise AssertionError(f"{midi.name}: default midiconv mapping gives {converted_eot}, expected {end_frame}")
        print(f"{midi.name}: {end_frame} legacy ticks -> {eot_tick} MIDI ticks -> {converted_eot} default-midiconv ticks")
    print("Music timing verification: PASS (120 PPQ, 240 BPM, default midiconv factor 30, exact 60 Hz mapping)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
