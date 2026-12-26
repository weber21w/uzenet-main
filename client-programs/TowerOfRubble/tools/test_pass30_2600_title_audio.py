#!/usr/bin/env python3
"""Static and binary regressions for Pass 30 title music/audio modes."""

from __future__ import annotations

import struct
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text(encoding="utf-8")
HEADER = (ROOT / "TowerOfRubble.h").read_text(encoding="utf-8")
MAKEFILE = (ROOT / "default" / "Makefile").read_text(encoding="utf-8")
CFG = (ROOT / "data" / "music-compression.cfg").read_text(encoding="utf-8")
DOC = (ROOT / "TOR_AUDIO_MODES.md").read_text(encoding="utf-8")
PATCHES = (ROOT / "data" / "patches.inc").read_text(encoding="utf-8")
TITLE_INC = (ROOT / "data" / "music-uncompressed" / "title.inc").read_text(encoding="utf-8")
TITLE_MIDI = ROOT / "data" / "midi" / "title.mid"
REFERENCE_MIDI = ROOT / "data" / "midi" / "2600" / "tor-2600-title-reference-60hz.mid"


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def read_vlq(data: bytes, offset: int) -> tuple[int, int]:
    value = 0
    for _ in range(4):
        require(offset < len(data), "truncated MIDI variable-length quantity")
        byte = data[offset]
        offset += 1
        value = (value << 7) | (byte & 0x7F)
        if not (byte & 0x80):
            return value, offset
    raise AssertionError("invalid MIDI variable-length quantity")


def midi_stats(path: Path) -> dict[str, object]:
    data = path.read_bytes()
    require(data[:4] == b"MThd", f"{path.name} lacks an MThd header")
    header_len, midi_type, tracks, tpq = struct.unpack(">IHHH", data[4:14])
    require(header_len == 6, f"{path.name} has a nonstandard header length")
    require(midi_type == 0 and tracks == 1, f"{path.name} is not Type 0")
    require(data[14:18] == b"MTrk", f"{path.name} lacks a track chunk")
    track_len = struct.unpack(">I", data[18:22])[0]
    track = data[22:22 + track_len]
    require(len(track) == track_len, f"{path.name} has a truncated track")

    offset = 0
    tick = 0
    running_status: int | None = None
    note_ons = 0
    note_offs = 0
    channels: set[int] = set()
    programs: set[tuple[int, int]] = set()
    notes: set[tuple[int, int]] = set()
    markers: list[tuple[int, bytes]] = []
    end_tick = 0

    while offset < len(track):
        delta, offset = read_vlq(track, offset)
        tick += delta
        require(offset < len(track), f"{path.name} ends after a delta time")
        status = track[offset]
        if status & 0x80:
            offset += 1
            if status < 0xF0:
                running_status = status
        else:
            require(running_status is not None, f"{path.name} uses invalid running status")
            status = running_status

        if status == 0xFF:
            require(offset < len(track), f"{path.name} has a truncated meta event")
            meta_type = track[offset]
            offset += 1
            length, offset = read_vlq(track, offset)
            require(offset + length <= len(track), f"{path.name} has truncated meta data")
            payload = track[offset:offset + length]
            offset += length
            running_status = None
            if meta_type == 0x06:
                markers.append((tick, payload))
            if meta_type == 0x2F:
                end_tick = tick
                break
            continue

        if status in (0xF0, 0xF7):
            length, offset = read_vlq(track, offset)
            require(offset + length <= len(track), f"{path.name} has truncated SysEx data")
            offset += length
            running_status = None
            continue

        kind = status & 0xF0
        channel = status & 0x0F
        data_len = 1 if kind in (0xC0, 0xD0) else 2
        require(offset + data_len <= len(track), f"{path.name} has a truncated channel event")
        first = track[offset]
        second = track[offset + 1] if data_len == 2 else None
        offset += data_len

        if kind == 0x90:
            channels.add(channel)
            if second == 0:
                note_offs += 1
            else:
                note_ons += 1
                notes.add((channel, first))
        elif kind == 0x80:
            channels.add(channel)
            note_offs += 1
        elif kind == 0xC0:
            programs.add((channel, first))

    return {
        "type": midi_type,
        "tracks": tracks,
        "tpq": tpq,
        "note_ons": note_ons,
        "note_offs": note_offs,
        "channels": channels,
        "programs": programs,
        "notes": notes,
        "markers": markers,
        "end_tick": end_tick,
    }


def main() -> None:
    # MIDI and EX audio are separate links with isolated object directories.
    require("GAME = TOWRUB" in MAKEFILE and "GAME = TOWRUBEX" in MAKEFILE,
            "dual ROM audio targets are missing")
    require("$(MAKE) VARIANT=BASE build" in MAKEFILE and
            "$(MAKE) VARIANT=EX build" in MAKEFILE,
            "BASE/EX recursive links are missing")
    require("-DSOUND_MIXER=0" in MAKEFILE, "VSYNC mixer selection is missing")
    require("-DTOR_BUILD_EX=$(TOR_BUILD_EX)" in MAKEFILE,
            "selected ROM variant is not passed to C")

    # Both songs must be converted, compressed, and named independently.
    require("../data/midi/title.mid" in MAKEFILE and "-vmus_title" in MAKEFILE,
            "title MIDI conversion rule is missing")
    require("../data/midi/level.mid" in MAKEFILE and "-vmus_level" in MAKEFILE,
            "gameplay MIDI conversion rule is missing")
    require("title.inc,255,mus_title" in CFG, "title song is missing from compression config")
    require("level.inc,255,mus_level" in CFG, "gameplay song is missing from compression config")

    # Generated MIDI belongs only to the base link.
    require("#ifndef TOR_BUILD_EX" in HEADER and "#define TOR_BUILD_EX 0" in HEADER,
            "compile-time EX selector is missing")
    require('#include "data/inc/music-compressed.inc"' in SOURCE,
            "compressed MIDI source is not included")
    require("static void TorStartTitleMusic()" in SOURCE and "StartSong(mus_title);" in SOURCE,
            "title runtime wrapper is missing")
    require("static void TorStartGameplayMusic()" in SOURCE and "StartSong(mus_level);" in SOURCE,
            "gameplay runtime wrapper is missing")
    require("LoadSpiRamSong(TOR_ADPCM_SONG_TITLE)" in SOURCE and
            "LoadSpiRamSong(TOR_ADPCM_SONG_LEVEL)" in SOURCE,
            "SPI-RAM title/gameplay selection was lost")
    require("TorStartTitleMusic();" in SOURCE and "TorStartGameplayMusic();" in SOURCE,
            "title/gameplay flow does not use the common wrappers")
    require("TOWRUB.uze" in DOC and "TOWRUBEX.uze" in DOC,
            "dual ROM build outputs are not documented")

    # Validate the current user-authored title MIDI and its compact patch map.
    build = midi_stats(TITLE_MIDI)
    reference = midi_stats(REFERENCE_MIDI)
    require(build["tpq"] == 960 and build["end_tick"] == 30720,
            "title.mid timing changed unexpectedly")
    require(build["note_ons"] == 16 and build["note_offs"] == 16,
            "title.mid must retain twelve wave and four percussion notes")
    require(build["channels"] == {0, 1, 2, 3},
            "title.mid must use three wave channels and percussion channel 3")
    require(build["programs"] == {(0, 6), (1, 6), (2, 6), (3, 0)},
            "title.mid program changes no longer select title wave patch 6")
    require(build["notes"] == {
                (0, 45), (0, 46), (0, 47), (0, 50),
                (1, 33), (1, 34), (1, 35), (1, 38),
                (2, 21), (2, 22), (2, 23), (2, 26),
                (3, 7), (3, 8), (3, 9), (3, 10),
            }, "title.mid no longer targets title noise patches 7..10")
    require(build["markers"] == [(0, b"S"), (30720, b"E")],
            "title.mid loop markers S/E changed unexpectedly")

    # The generated midiconv stream must agree with the active source.
    generated = bytes(int(value, 16)
                      for value in re.findall(r"0x([0-9a-fA-F]{2})", TITLE_INC))
    require(generated[:12] == bytes([
                0x00, 0xC0, 0x06, 0x00, 0xC1, 0x06,
                0x00, 0xC2, 0x06, 0x00, 0xC3, 0x00,
            ]), "generated title stream has the wrong program map")
    require({generated[index + 1] for index, byte in enumerate(generated[:-1])
             if byte == 0x93} == {7, 8, 9, 10},
            "generated title percussion does not use patches 7..10")
    require(bytes([0xFF, 0x06, 0x01, 0x53]) in generated and
            bytes([0xFF, 0x06, 0x01, 0x45]) in generated,
            "generated title stream is missing S/E loop markers")

    # Music owns 0..10, menu blips own 11..12, and all other SFX follow.
    for name, value in (
            ("TOR_PATCH_LEVEL_WAVE_0", 0),
            ("TOR_PATCH_LEVEL_NOISE_2", 5),
            ("TOR_PATCH_TITLE_WAVE", 6),
            ("TOR_PATCH_TITLE_NOISE_3", 10),
            ("TOR_PATCH_MENU_MOVE", 11),
            ("TOR_PATCH_MENU_ADJUST", 12),
            ("TOR_PATCH_GAMEPLAY_FIRST", 13)):
        require(f"#define {name}" in PATCHES and
                re.search(rf"#define\s+{name}\s+{value}\b", PATCHES),
                f"{name} is not assigned patch {value}")
    table = PATCHES.split("const struct PatchStruct patches[] PROGMEM = {", 1)[1]
    entries = [(int(kind), int(number))
               for kind, number in re.findall(
                   r"\{([01]),\s*NULL,\s*patch(\d{2}),", table)]
    require([number for _, number in entries] == list(range(21)),
            "patch table is not a contiguous 0..20 allocation")
    require([kind for kind, _ in entries[:11]] ==
            [0, 0, 0, 1, 1, 1, 0, 1, 1, 1, 1],
            "music patch types are not 3+3 level and 1+4 title")
    require("TorTriggerFx(TOR_PATCH_MENU_MOVE,200,1)" in SOURCE and
            "TorTriggerFx(TOR_PATCH_MENU_ADJUST,200,1)" in SOURCE,
            "menu navigation still uses music patch numbers")

    # Keep the archived Atari extraction auditable even though it is no longer
    # the active title song.
    require(reference["note_ons"] == 22 and reference["note_offs"] == 22,
            "reference MIDI does not contain matched note-on/off events")

    print("PASS: revised title MIDI, patch allocation, and dual audio links")


if __name__ == "__main__":
    main()
