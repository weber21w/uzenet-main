#!/usr/bin/env python3
"""Prepare the MegaLemmings MIDI source set for Uzebox conversion.

The checked-in files are deliberately *source assets*, not runtime data:
  * SMF type 0 / one track
  * only channels 1..4 (MIDI channel indices 0..3)
  * channel 4 is the Uzebox noise channel
  * channel-4 note number is the MegaLemmings noise patch number
  * tonal General-MIDI program numbers are rewritten to MegaLemmings patch numbers
  * exact one-character S/E loop markers
  * redundant second loop pass and editor metadata/controllers removed

The original Master System MIDI set commonly includes a GM percussion mirror on
channel 10.  If an authored channel-4 Synth Drum track exists, that is treated
as the authoritative noise part and the channel-10 mirror is discarded.  When
there is no authored channel-4 part, channel 10 is converted to channel 4.
"""

from __future__ import annotations

import argparse
import json
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable

import mido

SOURCE_NAMES = [
    "title-screen.mid",
    "failure.mid",
    "success.mid",
    "level-1-can-can(1).mid",
    "level-2.mid",
    "level-3.mid",
    "level-4.mid",
    "level-5-dance-of-the-four-little-swans.mid",
    "level-6.mid",
    "level-7.mid",
    "level-9-dance-of-the-reed-flutes.mid",
    "level-10.mid",
    "level-11-ronda-alla-turca.mid",
    "level-12-london-bridge-is-falling-down.mid",
    "level-13.mid",
    "level-14-miniature-overture.mid",
    "level-15-scotland-the-brave.mid",
    "level-16-she-ll-be-coming-round-the-mountain-when-she-comes.mid",
    "level-17-don-t-dilly-dally-on-the-way.mid",
]

OUTPUT_RENAMES = {
    "level-1-can-can(1).mid": "level-1-can-can.mid",
}

# Programs in the supplied MIDI files are GM placeholders, not Uzebox patch
# numbers.  These three MegaLemmings patch slots are intentionally stable.
TONAL_PROGRAM_TO_PATCH = {
    80: 0,   # GM Lead 1 (square) -> MegaLemmings square lead
    81: 1,   # GM Lead 2 (saw)    -> MegaLemmings saw/bass
    118: 2,  # GM Synth Drum      -> MegaLemmings percussive tonal voice
}

# Authored channel-4 Synth Drum pitches become individual noise patches.  The
# note *is* the patch number on MegaLemmings's channel 4, so preserve the ten pitch
# classes with ten stable patch slots.
SYNTH_DRUM_NOTE_TO_PATCH = {
    53: 3,
    55: 4,
    56: 5,
    57: 6,
    58: 7,
    60: 8,
    61: 9,
    62: 10,
    64: 11,
    65: 12,
}

# Files without an authored channel-4 track use their GM percussion track.
GM_DRUM_NOTE_TO_PATCH = {
    36: 13,       # bass drum
    38: 14,       # snare
    42: 15,       # closed hi-hat
    44: 15,       # pedal hi-hat -> same short hat patch
    46: 16,       # open hi-hat
}

KEEP_META_TYPES = {"set_tempo"}


@dataclass
class AbsEvent:
    tick: int
    order: int
    msg: mido.Message | mido.MetaMessage


def read_absolute(mid: mido.MidiFile) -> list[AbsEvent]:
    out: list[AbsEvent] = []
    serial = 0
    for track_index, track in enumerate(mid.tracks):
        tick = 0
        for track_order, msg in enumerate(track):
            tick += msg.time
            # Track index first gives deterministic ordering for equal ticks.
            order = track_index * 1_000_000 + track_order
            out.append(AbsEvent(tick, order, msg.copy(time=0)))
            serial += 1
    out.sort(key=lambda e: (e.tick, e.order))
    return out


def marker_ticks(events: Iterable[AbsEvent]) -> tuple[int | None, int | None]:
    start = None
    end = None
    for ev in events:
        msg = ev.msg
        if not msg.is_meta or msg.type != "marker":
            continue
        text = msg.text.strip().lower()
        if text in {"s", "start"} and start is None:
            start = ev.tick
        elif text in {"e", "end"} and end is None:
            end = ev.tick
    return start, end


def meaningful_end(events: Iterable[AbsEvent]) -> int:
    tick = 0
    for ev in events:
        msg = ev.msg
        if msg.is_meta:
            if msg.type == "set_tempo":
                tick = max(tick, ev.tick)
        elif msg.type in {"note_on", "note_off", "program_change"}:
            tick = max(tick, ev.tick)
    return tick


def channel_has_notes(events: Iterable[AbsEvent], channel: int, cutoff: int) -> bool:
    for ev in events:
        if ev.tick > cutoff:
            break
        msg = ev.msg
        if (not msg.is_meta and msg.channel == channel and msg.type == "note_on"
                and msg.velocity > 0):
            return True
    return False


def mapped_program(program: int) -> int:
    try:
        return TONAL_PROGRAM_TO_PATCH[program]
    except KeyError as exc:
        raise ValueError(f"unsupported tonal GM program {program}") from exc


def mapped_noise_note(note: int, authored_channel4: bool) -> int:
    table = SYNTH_DRUM_NOTE_TO_PATCH if authored_channel4 else GM_DRUM_NOTE_TO_PATCH
    try:
        return table[note]
    except KeyError as exc:
        kind = "channel-4 Synth Drum" if authored_channel4 else "GM drum"
        raise ValueError(f"unsupported {kind} note {note}") from exc


def state_at_tick(events: list[AbsEvent], tick: int) -> dict[int, int]:
    """Return mapped tonal program state effective immediately before tick."""
    state: dict[int, int] = {}
    for ev in events:
        if ev.tick > tick:
            break
        msg = ev.msg
        if not msg.is_meta and msg.type == "program_change" and msg.channel in (0, 1, 2):
            state[msg.channel] = mapped_program(msg.program)
    return state


def prepare_one(src: Path, dst: Path) -> dict:
    mid = mido.MidiFile(src)
    if mid.type not in (0, 1):
        raise ValueError(f"{src.name}: unsupported MIDI type {mid.type}")

    events = read_absolute(mid)
    src_s, src_e = marker_ticks(events)
    start_tick = 0 if src_s is None else src_s
    end_tick = meaningful_end(events) if src_e is None else src_e
    if end_tick < start_tick:
        raise ValueError(f"{src.name}: E marker precedes S marker")

    authored_channel4 = channel_has_notes(events, 3, end_tick)
    noise_source_channel = 3 if authored_channel4 else (9 if channel_has_notes(events, 9, end_tick) else None)

    # Build absolute output event buckets.  The priority field controls exact
    # same-tick ordering: tempo -> S -> patch reset -> note off -> note on -> E.
    output: list[tuple[int, int, int, mido.Message | mido.MetaMessage]] = []
    serial = 0

    def add(tick: int, priority: int, msg):
        nonlocal serial
        output.append((tick, priority, serial, msg.copy(time=0)))
        serial += 1

    # Keep only tempo meta events.  All editor names/copyright/key/time/midi
    # port/controller fluff is intentionally stripped.
    seen_tempo = None
    for ev in events:
        if ev.tick > end_tick:
            break
        msg = ev.msg
        if msg.is_meta and msg.type == "set_tempo":
            if seen_tempo != (ev.tick, msg.tempo):
                add(ev.tick, 0, msg)
                seen_tempo = (ev.tick, msg.tempo)

    # Exact one-character loop marker required by Uzebox tooling.
    add(start_tick, 10, mido.MetaMessage("marker", text="S", time=0))

    # Track mapped program state to discard redundant program changes.
    program_state: dict[int, int] = {}
    active_notes: dict[int, set[int]] = defaultdict(set)

    # Preserve musical events through E, remapping channels/programs.
    for ev in events:
        if ev.tick > end_tick:
            break
        msg = ev.msg
        if msg.is_meta:
            continue

        if msg.type == "program_change":
            if msg.channel not in (0, 1, 2):
                continue
            patch = mapped_program(msg.program)
            if program_state.get(msg.channel) != patch:
                add(ev.tick, 20, mido.Message("program_change", channel=msg.channel, program=patch, time=0))
                program_state[msg.channel] = patch
            continue

        if msg.type not in {"note_on", "note_off"}:
            continue

        src_ch = msg.channel
        if src_ch in (0, 1, 2):
            out_ch = src_ch
            out_note = msg.note
        elif noise_source_channel is not None and src_ch == noise_source_channel:
            out_ch = 3
            out_note = mapped_noise_note(msg.note, authored_channel4)
        else:
            # Drop GM percussion mirror when authored ch4 exists, and drop all
            # channels beyond the four Uzebox voices.
            continue

        is_on = msg.type == "note_on" and msg.velocity > 0
        if is_on:
            add(ev.tick, 40, mido.Message("note_on", channel=out_ch, note=out_note,
                                          velocity=msg.velocity, time=0))
            active_notes[out_ch].add(out_note)
        else:
            # Canonicalize note-off as NoteOn velocity 0.  It is semantically
            # equivalent in MIDI and lets SMF0 running status stay on 0x9n,
            # which saves bytes after the type-1 tracks are merged.
            add(ev.tick, 30, mido.Message("note_on", channel=out_ch, note=out_note,
                                          velocity=0, time=0))
            active_notes[out_ch].discard(out_note)

    # Reassert the patch state at S *after* the marker.  This matters when a
    # loop contains later program changes: E->S must restore its entry patch.
    loop_programs = state_at_tick(events, start_tick)
    for ch in sorted(loop_programs):
        add(start_tick, 21, mido.Message("program_change", channel=ch,
                                         program=loop_programs[ch], time=0))

    # Dedup same-tick/same-channel program changes after adding loop resets.
    output.sort(key=lambda x: (x[0], x[1], x[2]))
    deduped: list[tuple[int, int, int, object]] = []
    last_prog_at_tick: dict[tuple[int, int], int] = {}
    for item in output:
        tick, pri, seq, msg = item
        if not msg.is_meta and msg.type == "program_change":
            key = (tick, msg.channel)
            if last_prog_at_tick.get(key) == msg.program:
                continue
            last_prog_at_tick[key] = msg.program
        deduped.append(item)
    output = deduped

    # Determine active notes from the final output and force a clean loop edge.
    active: dict[int, set[int]] = defaultdict(set)
    for tick, pri, seq, msg in output:
        if tick > end_tick or msg.is_meta:
            continue
        if msg.type == "note_on" and msg.velocity > 0:
            active[msg.channel].add(msg.note)
        elif msg.type == "note_on":
            active[msg.channel].discard(msg.note)
    for ch in sorted(active):
        for note in sorted(active[ch]):
            add(end_tick, 80, mido.Message("note_on", channel=ch, note=note,
                                           velocity=0, time=0))

    add(end_tick, 90, mido.MetaMessage("marker", text="E", time=0))

    output.sort(key=lambda x: (x[0], x[1], x[2]))

    # Remove exact duplicate same-tick events, common in exported type-1 files.
    unique = []
    signatures = set()
    for tick, pri, seq, msg in output:
        if msg.is_meta:
            sig = (tick, "meta", msg.type, getattr(msg, "tempo", None), getattr(msg, "text", None))
        elif msg.type == "program_change":
            sig = (tick, msg.type, msg.channel, msg.program)
        else:
            sig = (tick, msg.type, msg.channel, msg.note, getattr(msg, "velocity", 0))
        if sig in signatures:
            continue
        signatures.add(sig)
        unique.append((tick, pri, seq, msg))
    output = unique

    out_mid = mido.MidiFile(type=0, ticks_per_beat=mid.ticks_per_beat)
    track = mido.MidiTrack()
    out_mid.tracks.append(track)
    last_tick = 0
    for tick, pri, seq, msg in output:
        if tick < last_tick:
            raise AssertionError("non-monotonic MIDI event")
        track.append(msg.copy(time=tick - last_tick))
        last_tick = tick
    track.append(mido.MetaMessage("end_of_track", time=0))

    dst.parent.mkdir(parents=True, exist_ok=True)
    out_mid.save(dst)

    # Audit the file we just wrote rather than trusting the construction path.
    check = mido.MidiFile(dst)
    if check.type != 0 or len(check.tracks) != 1:
        raise AssertionError(f"{dst.name}: not SMF0")
    abs_tick = 0
    markers = []
    channels = set()
    programs = set()
    noise_notes = set()
    metas = set()
    for msg in check.tracks[0]:
        abs_tick += msg.time
        if msg.is_meta:
            metas.add(msg.type)
            if msg.type == "marker":
                markers.append((abs_tick, msg.text))
        else:
            channels.add(msg.channel)
            if msg.type == "program_change":
                if msg.channel == 3:
                    raise AssertionError(f"{dst.name}: program change on noise channel")
                programs.add(msg.program)
            if msg.type in {"note_on", "note_off"} and msg.channel == 3:
                noise_notes.add(msg.note)
    if markers != [(start_tick, "S"), (end_tick, "E")]:
        raise AssertionError(f"{dst.name}: marker audit failed: {markers}")
    if channels - {0, 1, 2, 3}:
        raise AssertionError(f"{dst.name}: illegal channels: {channels}")
    if programs - {0, 1, 2}:
        raise AssertionError(f"{dst.name}: illegal patch numbers: {programs}")
    if metas - {"set_tempo", "marker", "end_of_track"}:
        raise AssertionError(f"{dst.name}: unstripped metadata: {metas}")
    valid_noise = set(SYNTH_DRUM_NOTE_TO_PATCH.values()) | set(GM_DRUM_NOTE_TO_PATCH.values())
    if noise_notes - valid_noise:
        raise AssertionError(f"{dst.name}: illegal noise patch notes: {noise_notes}")

    return {
        "source": src.name,
        "output": dst.name,
        "source_bytes": src.stat().st_size,
        "output_bytes": dst.stat().st_size,
        "ticks_per_beat": mid.ticks_per_beat,
        "start_tick": start_tick,
        "end_tick": end_tick,
        "source_end_tick": meaningful_end(events),
        "truncated_duplicate_tail": src_e is not None and meaningful_end(events) > end_tick,
        "noise_source": "channel4" if authored_channel4 else ("gm_channel10" if noise_source_channel == 9 else "none"),
        "output_channels_1_based": [c + 1 for c in sorted(channels)],
        "tonal_patch_numbers": sorted(programs),
        "noise_patch_numbers": sorted(noise_notes),
    }


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--source-dir", type=Path, required=True)
    ap.add_argument("--output-dir", type=Path, required=True)
    ap.add_argument("--manifest", type=Path)
    args = ap.parse_args()

    records = []
    missing = []
    for name in SOURCE_NAMES:
        src = args.source_dir / name
        if not src.exists():
            missing.append(name)
            continue
        out_name = OUTPUT_RENAMES.get(name, name)
        records.append(prepare_one(src, args.output_dir / out_name))

    if missing:
        raise SystemExit("missing source MIDI(s): " + ", ".join(missing))

    manifest = {
        "format": "MegaLemmings canonical MIDI source v1",
        "count": len(records),
        "tonal_program_map": {str(k): v for k, v in TONAL_PROGRAM_TO_PATCH.items()},
        "channel4_synth_drum_note_map": {str(k): v for k, v in SYNTH_DRUM_NOTE_TO_PATCH.items()},
        "gm_drum_note_map": {str(k): v for k, v in GM_DRUM_NOTE_TO_PATCH.items()},
        "files": records,
    }
    manifest_path = args.manifest or (args.output_dir / "manifest.json")
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    total_in = sum(r["source_bytes"] for r in records)
    total_out = sum(r["output_bytes"] for r in records)
    print(f"PASS: {len(records)} MIDI files -> SMF0, {total_in} -> {total_out} bytes ({100*total_out/total_in:.1f}%)")
    for r in records:
        print(f"  {r['output']}: S={r['start_tick']} E={r['end_tick']} noise={r['noise_source']} {r['source_bytes']}->{r['output_bytes']}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
