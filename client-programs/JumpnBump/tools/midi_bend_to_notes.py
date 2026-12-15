#!/usr/bin/env python3
"""Bake MIDI pitch bends into discrete semitone note sweeps.

The output preserves the source SMF track layout (important for MOD-derived
MIDIs where tracks represent samples/instruments), but removes pitch-wheel and
pitch-bend-sensitivity RPN messages.  Each active note is retriggered whenever
its quantized bent pitch crosses to another MIDI semitone.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
from pathlib import Path
import mido


@dataclass
class ActiveNote:
    base_note: int
    out_note: int
    velocity: int
    source_track: int
    serial: int


def clamp_note(note: int) -> int:
    return 0 if note < 0 else 127 if note > 127 else note


def quantized_offset(pitch: int, semitones: int, cents: int = 0) -> int:
    # MIDI pitch wheel is -8192..8191.  The source Jump 'n Bump MIDI uses
    # RPN 0,0 = 12 semitones; round to the nearest playable MIDI note.
    bend_range = semitones + cents / 100.0
    return int(round((pitch / 8192.0) * bend_range))


def convert(src: Path, dst: Path) -> dict[str, int]:
    midi = mido.MidiFile(src)

    # Flatten only for state/order analysis.  Generated events are placed back
    # into the track that owns the active note, preserving instrument grouping.
    merged = []
    serial = 0
    for track_index, track in enumerate(midi.tracks):
        tick = 0
        for event_index, msg in enumerate(track):
            tick += msg.time
            merged.append((tick, track_index, event_index, serial, msg))
            serial += 1
    merged.sort(key=lambda e: (e[0], e[1], e[2]))

    out_events: list[list[tuple[int, int, mido.Message]]] = [list() for _ in midi.tracks]
    active: list[list[ActiveNote]] = [list() for _ in range(16)]
    bend_pitch = [0] * 16
    bend_semitones = [2] * 16
    bend_cents = [0] * 16
    rpn_msb = [127] * 16
    rpn_lsb = [127] * 16

    stats = {
        "pitchwheel_removed": 0,
        "rpn_removed": 0,
        "sweep_note_changes": 0,
        "notes_transformed": 0,
    }
    extra_serial = serial + 1

    def emit(track: int, tick: int, order: int, msg: mido.Message) -> None:
        nonlocal extra_serial
        # order is a global stable sequence token. Generated pairs get adjacent
        # tokens so note-off always precedes note-on at the same tick.
        out_events[track].append((tick, order, msg.copy(time=0)))
        extra_serial = max(extra_serial, order + 1)

    for tick, track_index, event_index, order, msg in merged:
        if msg.type == "end_of_track":
            continue

        if msg.type == "control_change":
            ch = msg.channel
            # Track RPN 0,0 (pitch-bend sensitivity), but omit it from output:
            # once bends are baked into notes it is dead MIDI traffic.
            if msg.control == 101:
                rpn_msb[ch] = msg.value
                stats["rpn_removed"] += 1
                continue
            if msg.control == 100:
                rpn_lsb[ch] = msg.value
                stats["rpn_removed"] += 1
                continue
            if msg.control == 6 and rpn_msb[ch] == 0 and rpn_lsb[ch] == 0:
                bend_semitones[ch] = msg.value
                stats["rpn_removed"] += 1
                continue
            if msg.control == 38 and rpn_msb[ch] == 0 and rpn_lsb[ch] == 0:
                bend_cents[ch] = msg.value
                stats["rpn_removed"] += 1
                continue

        if msg.type == "pitchwheel":
            ch = msg.channel
            old_offset = quantized_offset(
                bend_pitch[ch], bend_semitones[ch], bend_cents[ch]
            )
            bend_pitch[ch] = msg.pitch
            new_offset = quantized_offset(
                bend_pitch[ch], bend_semitones[ch], bend_cents[ch]
            )
            stats["pitchwheel_removed"] += 1
            if new_offset != old_offset:
                # Pitch bend affects every sounding note on the MIDI channel.
                # Retrigger each in its own source track so MOD-derived sample /
                # instrument separation is not destroyed.
                for n in active[ch]:
                    new_note = clamp_note(n.base_note + new_offset)
                    if new_note == n.out_note:
                        continue
                    emit(
                        n.source_track,
                        tick,
                        order * 4,
                        mido.Message("note_off", channel=ch, note=n.out_note, velocity=0),
                    )
                    emit(
                        n.source_track,
                        tick,
                        order * 4 + 1,
                        mido.Message("note_on", channel=ch, note=new_note, velocity=n.velocity),
                    )
                    n.out_note = new_note
                    stats["sweep_note_changes"] += 1
            continue

        if msg.type == "note_on" and msg.velocity > 0:
            ch = msg.channel
            offset = quantized_offset(
                bend_pitch[ch], bend_semitones[ch], bend_cents[ch]
            )
            out_note = clamp_note(msg.note + offset)
            active[ch].append(
                ActiveNote(msg.note, out_note, msg.velocity, track_index, order)
            )
            emit(track_index, tick, order * 4 + 2, msg.copy(note=out_note))
            if out_note != msg.note:
                stats["notes_transformed"] += 1
            continue

        if msg.type == "note_off" or (msg.type == "note_on" and msg.velocity == 0):
            ch = msg.channel
            # MIDI permits overlapping instances of the same note.  End the
            # oldest matching source note, which is the conventional pairing.
            match = next((i for i, n in enumerate(active[ch]) if n.base_note == msg.note), None)
            if match is not None:
                n = active[ch].pop(match)
                if msg.type == "note_off":
                    out = msg.copy(note=n.out_note)
                else:
                    out = msg.copy(note=n.out_note, velocity=0)
                emit(track_index, tick, order * 4 + 2, out)
                if n.out_note != msg.note:
                    stats["notes_transformed"] += 1
            else:
                # Preserve unmatched note-offs rather than silently deleting
                # malformed source data.
                emit(track_index, tick, order * 4 + 2, msg)
            continue

        if msg.type == "sysex":
            # MOD-to-MIDI converters often emit reset/setup SysEx. It is not
            # needed by the Uzebox MIDI pipeline and can trip small converters.
            continue

        emit(track_index, tick, order * 4 + 2, msg)

    out = mido.MidiFile(type=midi.type, ticks_per_beat=midi.ticks_per_beat)
    for track_index, source_track in enumerate(midi.tracks):
        dst_track = mido.MidiTrack()
        events = sorted(out_events[track_index], key=lambda e: (e[0], e[1]))
        last_tick = 0
        for tick, _, msg in events:
            delta = tick - last_tick
            if delta < 0:
                raise RuntimeError("internal event ordering error")
            dst_track.append(msg.copy(time=delta))
            last_tick = tick
        # Keep the original track duration, even if its last real message was
        # stripped, by placing EOT at the source track's final absolute tick.
        source_total = sum(msg.time for msg in source_track)
        dst_track.append(mido.MetaMessage("end_of_track", time=max(0, source_total - last_tick)))
        out.tracks.append(dst_track)

    dst.parent.mkdir(parents=True, exist_ok=True)
    out.save(dst)
    return stats


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    stats = convert(args.input, args.output)
    print(f"wrote {args.output}")
    for key, value in stats.items():
        print(f"{key}: {value}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
