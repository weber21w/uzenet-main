#!/usr/bin/env python3
"""Validate Mole Mania's bufferless flash music conversion."""

from __future__ import annotations

import importlib.util
import json
import re
import sys
from pathlib import Path


def load_builder(path: Path):
    spec = importlib.util.spec_from_file_location("build_native_flash_music", path)
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load native music builder")
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


def parse_array(text: str, name: str) -> bytes:
    match = re.search(
        rf"(?:static\s+)?const char\s+{re.escape(name)}\[\]\s+PROGMEM\s*=\s*\{{(.*?)\}};",
        text, re.S)
    if not match:
        raise AssertionError(f"missing array {name}")
    return bytes(int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]{2})", match.group(1)))


def main() -> int:
    project = Path(sys.argv[1] if len(sys.argv) > 1 else ".").resolve()
    builder = load_builder(project / "tools" / "build_native_flash_music.py")
    arrays_text = (project / "data" / "mole_music_arrays.inc").read_text(encoding="utf-8")
    total = 0

    for source, _logical_name, array_name in builder.SONGS:
        events, _report = builder.build_optimized_events(
            project / "audio" / "midi" / f"{source}.mid")
        expected = builder.compile_stream(events)
        actual = parse_array(arrays_text, array_name)
        if actual != expected:
            raise AssertionError(f"{array_name}: checked-in stream does not match optimized SMF-0")
        total += len(actual)

        midi = (project / "audio" / "midi" / "native" / f"{source}.mid").read_bytes()
        if midi[:14] != b"MThd\x00\x00\x00\x06\x00\x00\x00\x01\x01\xe0":
            raise AssertionError(f"{source}: native handoff is not SMF-0/one-track/480 PPQN")
        # Channel Note Off status bytes are deliberately absent. True rests
        # use velocity-zero Note On events, which midiconv/mconvert understand.
        if any(event.data[0] != 0xff and
               (event.data[0] & 0xf0) == 0x80 for event in events):
            raise AssertionError(f"{source}: contains MIDI 0x80 Note Off status")

    report = json.loads((project / "audio" / "native_music_report.json").read_text())
    if report["totalNativeStreamBytes"] != total:
        raise AssertionError("native music report total is stale")
    if total > 7600:
        raise AssertionError(f"native flash music unexpectedly grew to {total} bytes")

    makefile = (project / "default" / "Makefile.flash").read_text()
    source = (project / "MoleMania.c").read_text()
    patches = (project / "data" / "mole_audio_patches.inc").read_text()
    required_make = (
        "-DMUSIC_ENGINE=STREAM -DSTREAM_MUSIC_RAM=0",
        "validate-native-music",
        "$(MIDICONV) --varname=mm_song_frontend",
        "$(MCONVERT) ../audio/mconvert_flash.cfg",
    )
    for token in required_make:
        if token not in makefile:
            raise AssertionError(f"Makefile missing {token}")
    for forbidden in ("sdBase.o", "spiram.o", "SONG_BUFFER_SIZE"):
        if forbidden in makefile:
            raise AssertionError(f"obsolete buffered-music build item remains: {forbidden}")
    for forbidden in ("sdBase.h", "spiram.h", "SongBuf", "SpiRam", "sdCard", "service_music_stream"):
        if forbidden in source:
            raise AssertionError(f"obsolete storage/player glue remains: {forbidden}")
    if "StartSong(song);" not in source:
        raise AssertionError("game does not start kernel flash STREAM songs")
    if "MM_PATCH_COUNT = 18" not in patches:
        raise AssertionError("patch table was not compacted")

    print(f"PASS native flash music: {total} bytes, kernel bufferless STREAM player")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
