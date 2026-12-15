#!/usr/bin/env python3
from __future__ import annotations
import collections
from pathlib import Path
import mido

ROOT = Path(__file__).resolve().parents[1]
ORIG = ROOT / "data/resources/mod/bump-pitchbend-original.mid"
BAKED = ROOT / "data/resources/mod/bump.mid"


def merged(path: Path):
    mf = mido.MidiFile(path)
    events = []
    for ti, tr in enumerate(mf.tracks):
        tick = 0
        for oi, msg in enumerate(tr):
            tick += msg.time
            events.append((tick, ti, oi, msg))
    events.sort(key=lambda e: (e[0], e[1], e[2]))
    return mf, events


def qbend(pitch: int) -> int:
    return int(round((pitch / 8192.0) * 12.0))


def original_states(events):
    active = [[] for _ in range(16)]
    bend = [0] * 16
    states = {}
    i = 0
    while i < len(events):
        tick = events[i][0]
        while i < len(events) and events[i][0] == tick:
            msg = events[i][3]
            if hasattr(msg, "channel"):
                ch = msg.channel
                if msg.type == "pitchwheel":
                    bend[ch] = msg.pitch
                elif msg.type == "note_on" and msg.velocity > 0:
                    active[ch].append(msg.note)
                elif msg.type == "note_off" or (msg.type == "note_on" and msg.velocity == 0):
                    if msg.note in active[ch]:
                        active[ch].remove(msg.note)
            i += 1
        states[tick] = tuple(
            tuple(sorted(note + qbend(bend[ch]) for note in active[ch]))
            for ch in range(4)
        )
    return states


def baked_states(events):
    active = [[] for _ in range(16)]
    states = {}
    i = 0
    while i < len(events):
        tick = events[i][0]
        while i < len(events) and events[i][0] == tick:
            msg = events[i][3]
            if hasattr(msg, "channel"):
                ch = msg.channel
                if msg.type == "note_on" and msg.velocity > 0:
                    active[ch].append(msg.note)
                elif msg.type == "note_off" or (msg.type == "note_on" and msg.velocity == 0):
                    if msg.note in active[ch]:
                        active[ch].remove(msg.note)
            i += 1
        states[tick] = tuple(tuple(sorted(active[ch])) for ch in range(4))
    return states, active


def main() -> int:
    omf, oe = merged(ORIG)
    bmf, be = merged(BAKED)
    assert omf.type == bmf.type == 1
    assert omf.ticks_per_beat == bmf.ticks_per_beat == 480
    assert len(omf.tracks) == len(bmf.tracks) == 12

    pitchwheel = 0
    rpn = 0
    for _, _, _, msg in be:
        if msg.type == "pitchwheel":
            pitchwheel += 1
        if msg.type == "control_change" and msg.control in (6, 38, 100, 101):
            rpn += 1
    assert pitchwheel == 0
    assert rpn == 0

    a = original_states(oe)
    b, active = baked_states(be)
    last_a = tuple(() for _ in range(4))
    last_b = last_a
    for tick in sorted(set(a) | set(b)):
        if tick in a:
            last_a = a[tick]
        if tick in b:
            last_b = b[tick]
        assert last_a == last_b, (tick, last_a, last_b)
    assert not any(active)

    print("PASS main MIDI pitch bends baked into discrete notes")
    print("PASS zero pitchwheel/RPN bend messages")
    print("PASS effective pitch timeline matches source at semitone resolution")
    print("PASS no stuck notes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
