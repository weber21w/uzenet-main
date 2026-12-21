#!/usr/bin/env python3
"""Verify that the generated game song uses native stream loop markers."""

from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]


def bytes_from_array(path: Path) -> list[int]:
    source = path.read_text()
    body = source[source.index("{") + 1:source.index("}")]
    return [int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]{2})", body)]


def stream_controller_types(data: list[int]) -> set[int]:
    """Return controller subtypes used by the compact STREAM music data."""
    types: set[int] = set()
    pos = 0
    while pos < len(data):
        command = data[pos]
        pos += 1
        if command == 0xFF:
            raise AssertionError("unsupported future stream command")
        if (command & 0xE0) < 0xA0:  # note-on, two bytes
            pos += 1
        elif (command & 0xE0) == 0xA0:  # program change
            pos += 1
        elif (command & 0xE0) == 0xC0:  # marker or delay
            if (command & 0x03) == 0x03 and ((command & 0x1C) >> 2) == 7:
                pos += 1
        else:  # controller event
            types.add((command & 0x18) >> 3)
            pos += 1
    assert pos == len(data), "truncated compact music stream"
    return types


def main() -> None:
    midi = (ROOT / "Generated" / "game.mid").read_bytes()
    uncompressed = bytes_from_array(
        ROOT / "Generated" / "music-uncompressed" / "game_mus.inc"
    )
    compressed = bytes_from_array(ROOT / "Generated" / "music-compressed.inc")
    makefile = (ROOT / "default" / "Makefile").read_text()

    assert b"\xFF\x06\x01S" in midi, "source MIDI must contain loop-start marker S"
    assert b"\xFF\x06\x01E" in midi, "source MIDI must contain loop-end marker E"
    loop_start = [0xFF, 0x06, 0x01, ord("S")]
    loop_end = [0xFF, 0x06, 0x01, ord("E")]
    assert any(uncompressed[i:i + 4] == loop_start for i in range(len(uncompressed) - 3))
    assert any(uncompressed[i:i + 4] == loop_end for i in range(len(uncompressed) - 3))
    assert 0xC1 in compressed[:16], "stream must establish its loop start after setup"
    assert compressed[-1] == 0xC0, "stream must jump to loop start, not stop"
    assert not stream_controller_types(compressed), (
        "compressed song unexpectedly uses controller events"
    )
    # Preserve the stock Track structure. The compact stream contains no
    # controller events, but removing expressionVol changes the live sound
    # engine ABI and correlated exactly with the periodic-stall regression.
    assert "-DNO_CHAN_EXPRESSION" not in makefile
    # SONG_SPEED is already treated as disabled by the kernel when undefined.
    assert "-DSONG_SPEED" not in makefile
    assert "$(MIDI_UNCOMPRESSED_LIST) ../Generated/music-compressed.inc" in makefile
    print("music stream loop markers OK; stock sound Track layout retained")


if __name__ == "__main__":
    main()
