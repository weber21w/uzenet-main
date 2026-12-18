#!/usr/bin/env python3
"""Recover a Standard MIDI File format 0 from a raw Uzebox midiconv .inc.

The raw Uzebox MIDI stream stores delays as 60 Hz video-frame ticks.  midiconv
is designed around the conventional 120-PPQ source relationship and its default
speed factor of 30.  Recover at 120 PPQ, 240 BPM and 8 MIDI ticks per 60 Hz
frame: 8 * 30 / 240 = exactly one Uzebox music tick.  A normal `midiconv`
invocation therefore reproduces the legacy timing without any -f override.

Original authoring information discarded by midiconv (track names, arbitrary
meta events, exact note-off spelling, etc.) cannot be reconstructed.
"""
from __future__ import annotations
import argparse
import re
import struct
from pathlib import Path

PPQ = 120
TICKS_PER_FRAME = 8
US_PER_QUARTER = 250000  # 240 BPM; exact 8 MIDI ticks per 1/60 second


def read_vlq(data: bytes, pos: int) -> tuple[int, int]:
    if pos >= len(data):
        raise ValueError("truncated VLQ")
    c = data[pos]
    pos += 1
    if not (c & 0x80):
        return c, pos
    value = c & 0x7F
    while True:
        if pos >= len(data):
            raise ValueError("truncated VLQ")
        c = data[pos]
        pos += 1
        value = (value << 7) | (c & 0x7F)
        if not (c & 0x80):
            return value, pos


def write_vlq(value: int) -> bytes:
    parts = [value & 0x7F]
    value >>= 7
    while value:
        parts.append(0x80 | (value & 0x7F))
        value >>= 7
    return bytes(reversed(parts))


def extract_array(text: str, wanted: str | None) -> tuple[str, bytes]:
    pat = re.compile(
        r"const\s+char\s+(\w+)\s*\[\s*\]\s+PROGMEM\s*=\s*\{(.*?)\};",
        re.S,
    )
    arrays = []
    for name, body in pat.findall(text):
        toks = re.findall(r"0[xX][0-9A-Fa-f]+|\b\d+\b", body)
        raw = bytes(int(t, 16 if t.lower().startswith("0x") else 10) & 0xFF for t in toks)
        arrays.append((name, raw))
    if wanted is not None:
        for name, raw in arrays:
            if name == wanted:
                return name, raw
        raise ValueError(f"array {wanted!r} not found")
    if len(arrays) != 1:
        raise ValueError("input must contain exactly one music array, or pass --array NAME")
    return arrays[0]


def parse_raw_midiconv(data: bytes):
    pos = 0
    abs_frame = 0
    running = 0
    active = [-1] * 16
    events = []

    while pos < len(data):
        delta, pos = read_vlq(data, pos)
        abs_frame += delta
        if pos >= len(data):
            raise ValueError("unexpected end after delta")

        s = data[pos]
        pos += 1
        if s == 0xFF:
            if pos >= len(data):
                raise ValueError("truncated meta event")
            meta_type = data[pos]
            pos += 1
            mlen, pos = read_vlq(data, pos)
            if pos + mlen > len(data):
                raise ValueError("truncated meta data")
            payload = data[pos:pos + mlen]
            pos += mlen
            if meta_type == 0x2F:
                events.append((abs_frame, "eot"))
                break
            if meta_type == 0x06 and mlen == 1:
                events.append((abs_frame, "meta", meta_type, payload[0]))
            continue

        status = s
        if s < 0x80:
            if not running:
                raise ValueError("running status without prior status")
            data1 = s
            status = running
        else:
            running = status
            if pos >= len(data):
                raise ValueError("missing MIDI data byte")
            data1 = data[pos]
            pos += 1

        ch = status & 0x0F
        group = status & 0xF0
        if group == 0x90:
            if pos >= len(data):
                raise ValueError("truncated Note On")
            note, vel = data1, data[pos]
            pos += 1
            # Match the stock inc2midi recovery convention: one active note per
            # Uzebox channel, closing the previous one at the same frame.
            if vel > 0 and active[ch] >= 0:
                events.append((abs_frame, "note", ch, active[ch], 0))
                active[ch] = -1
            events.append((abs_frame, "note", ch, note, vel))
            if vel > 0:
                active[ch] = note
            elif active[ch] == note:
                active[ch] = -1
        elif group == 0x80:
            if pos >= len(data):
                raise ValueError("truncated Note Off")
            note = data1
            pos += 1  # discard original release velocity
            events.append((abs_frame, "note", ch, note, 0))
            if active[ch] == note:
                active[ch] = -1
        elif group == 0xB0:
            if pos >= len(data):
                raise ValueError("truncated controller")
            cc, val = data1, data[pos]
            pos += 1
            events.append((abs_frame, "ctrl", ch, cc, val))
        elif group == 0xC0:
            events.append((abs_frame, "prog", ch, data1))
        else:
            raise ValueError(f"unsupported status 0x{status:02X}")

    if not events or events[-1][1] != "eot":
        raise ValueError("raw stream has no End-of-Track")
    return events


def build_type0(events, max_channel: int | None) -> tuple[bytes, int]:
    tr = bytearray()
    tr += write_vlq(0) + b"\xFF\x51\x03" + US_PER_QUARTER.to_bytes(3, "big")
    last_frame = 0
    eot_frame = None
    dropped = 0

    for ev in events:
        frame, kind, *args = ev
        if kind == "eot":
            eot_frame = frame
            continue
        if kind in ("note", "ctrl", "prog") and max_channel is not None and args[0] > max_channel:
            dropped += 1
            continue

        tr += write_vlq((frame - last_frame) * TICKS_PER_FRAME)
        last_frame = frame
        if kind == "note":
            ch, note, vel = args
            tr += bytes((0x90 | ch, note, vel))
        elif kind == "ctrl":
            ch, cc, val = args
            tr += bytes((0xB0 | ch, cc, val))
        elif kind == "prog":
            ch, patch = args
            tr += bytes((0xC0 | ch, patch))
        elif kind == "meta":
            typ, value = args
            tr += bytes((0xFF, typ, 0x01, value))
        else:
            raise ValueError(kind)

    if eot_frame is None:
        eot_frame = last_frame
    tr += write_vlq((eot_frame - last_frame) * TICKS_PER_FRAME) + b"\xFF\x2F\x00"
    hdr = b"MThd" + struct.pack(">IHHH", 6, 0, 1, PPQ)
    return hdr + b"MTrk" + struct.pack(">I", len(tr)) + bytes(tr), dropped


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("input_inc", type=Path)
    ap.add_argument("output_midi", type=Path)
    ap.add_argument("--array", help="array name when the include contains more than one array")
    ap.add_argument("--max-channel", type=int, choices=range(16), metavar="N",
                    help="omit channel events above N (Megatris runtime uses channels 0-3)")
    args = ap.parse_args()

    array_name, raw = extract_array(args.input_inc.read_text(errors="replace"), args.array)
    events = parse_raw_midiconv(raw)
    midi, dropped = build_type0(events, args.max_channel)
    args.output_midi.parent.mkdir(parents=True, exist_ok=True)
    args.output_midi.write_bytes(midi)

    end_frame = next(e[0] for e in reversed(events) if e[1] == "eot")
    markers = "".join(chr(e[3]) for e in events if e[1] == "meta" and e[2] == 0x06)
    extra = f", dropped={dropped} events above channel {args.max_channel}" if dropped else ""
    print(f"{array_name} -> {args.output_midi}: raw={len(raw)} bytes, "
          f"end={end_frame} frames ({end_frame/60:.3f}s), markers={markers!r}{extra}")


if __name__ == "__main__":
    main()
