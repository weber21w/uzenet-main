#!/usr/bin/env python3
"""Audit the Standard/EX split and external STREAM music layout."""

from __future__ import annotations

import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def bytes_from_array(path: Path) -> bytes:
    source = path.read_text()
    body = source[source.index("{") + 1:source.index("}")]
    return bytes(int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]{2})", body))


def stream_loop_offset(data: bytes) -> int:
    pos = 0
    while pos < len(data):
        command = data[pos]
        pos += 1
        command_type = command & 0xE0
        if command == 0xFF:
            raise AssertionError("unsupported future stream command")
        if command_type < 0xA0 or command_type == 0xA0:
            pos += 1
        elif command_type == 0xC0:
            subtype = command & 0x03
            if subtype == 1:
                return pos
            if subtype == 3 and ((command & 0x1C) >> 2) == 7:
                pos += 1
        else:
            pos += 1
    raise AssertionError("loop-start marker not found")


def main() -> None:
    makefile = (ROOT / "default" / "Makefile").read_text()
    sounds = (ROOT / "Sounds.c").read_text()
    sounds_header = (ROOT / "Sounds.h").read_text()
    game = (ROOT / "Game.c").read_text()
    metadata = (ROOT / "Generated" / "MusicData.inc").read_text()
    config = (ROOT / "Generated" / "catacombs-data.cfg").read_text()
    data = bytes_from_array(ROOT / "Generated" / "music-compressed.inc")
    dat_path = ROOT / "default" / "CATACMBS.DAT"
    dat = dat_path.read_bytes() if dat_path.exists() else None

    assert ".DEFAULT_GOAL := variants" in makefile
    assert "BUILD_EX ?= 0" in makefile
    assert "override WITH_UZENET := 1" in makefile
    assert "override EXTERNAL_MUSIC := 1" in makefile
    assert "-DSONG_BUFFER_SIZE=16" in makefile
    assert "KERNEL_OBJECTS += pff.o diskio.o" in makefile
    assert "bootlib.o" not in makefile
    assert "-DPF_USE_LSEEK=1" in makefile
    assert '$(KERNEL_DIR)/petitfatfs' in makefile
    assert "../Tools/bundle_music.py --data $< $@" in makefile
    assert "ROMNAME = CATACMBS" in makefile and "ROMNAME = CATACMEX" in makefile

    assert '#include "Generated/music-compressed.inc"' in sounds
    assert '#if EXTERNAL_MUSIC' in sounds
    assert '#include <pff.h>' in sounds
    assert '#include <bootlib.h>' not in sounds
    assert "pf_mount(fs)" in sounds
    assert "PORTA |= _BV(PA4);" in sounds
    assert "DDRA |= _BV(PA4);" in sounds
    assert sounds.index("PORTA |= _BV(PA4);") < sounds.index("pf_mount(fs)")
    assert 'pf_open((const char *)scratch)' in sounds
    assert 'PSTR("CATACMEX.UZE")' in sounds
    assert "pf_read(scratch, 4U, &bytesRead)" in sounds
    assert "pf_lseek(musicOffset)" in sounds
    assert sounds.index("pf_lseek(musicOffset)") < sounds.index("SpiStore_Init();", sounds.index("pf_lseek(musicOffset)"))
    assert "SOUNDS_EXTERNAL_SD_INIT" in sounds
    assert "SOUNDS_EXTERNAL_FILE_NOT_FOUND" in sounds
    assert "SOUNDS_EXTERNAL_SPI_RAM" in sounds
    assert "FS_Select_Cluster" not in sounds
    assert "FS_Read_Sector" not in sounds
    assert "FS_Next_Sector" not in sounds
    assert "SpiRamWriteFrom" in sounds
    assert "Sounds_PhysicalStreamOffset" in sounds
    assert "Sounds_streamOffset - loopEnd + loopStart" in sounds
    assert "Sounds_PumpStream();" in game
    assert "Sounds_LoadExternalMusic();" in game
    assert 'PSTR("CATACMBS.DAT ERROR")' not in game
    assert 'PSTR("PFF MOUNT ERROR")' in game
    assert 'PSTR("SD/FAT INIT ERROR")' not in game
    assert 'PSTR("FILE NOT FOUND")' in game
    assert 'PSTR("SPI RAM NOT FOUND")' in game
    assert 'PSTR("DAT HEADER ERROR")' in game
    assert 'PSTR("DAT MUSIC READ ERROR")' in game
    assert "uint8_t Sounds_LoadExternalMusic(void);" in sounds_header
    assert "Sounds_GetExternalLoadDetail" in sounds_header
    assert "Sounds_GetExternalFsType" in sounds_header
    assert "void Sounds_PumpStream(void);" in sounds_header
    assert "#define Sounds_PumpStream() ((void)0)" in sounds_header
    assert "&& !EXTERNAL_MUSIC" in game

    byte_count = int(re.search(r"CATACOMBS_MUSIC_BYTES (\d+)U", metadata).group(1))
    sector_count = int(re.search(r"CATACOMBS_MUSIC_SECTORS (\d+)U", metadata).group(1))
    loop_offset = int(re.search(r"CATACOMBS_MUSIC_LOOP_OFFSET (\d+)U", metadata).group(1))
    assert byte_count == len(data) == 6756
    assert sector_count == (len(data) + 511) // 512 == 14
    assert loop_offset == stream_loop_offset(data) == 9

    assert "0,1,0,512,1,0,CATACMBS.DAT," in config
    if dat is not None:
        assert len(dat) == 512 + sector_count * 512
        assert struct.unpack_from("<I", dat, 0)[0] == 1
        assert dat[512:512 + len(data)] == data
        assert set(dat[512 + len(data):]) <= {0}

    rom = (ROOT / "default/CATACMEX.UZE").read_bytes()
    assert rom[61952:] == dat, "Bundled DAT bytes differ"
    assert struct.unpack_from("<I", rom, 0x195)[0] == len(dat)
    app_size = struct.unpack_from("<I", rom, 8)[0]
    assert app_size <= 61440
    assert set(rom[512 + app_size:61952]) <= {255}
    assert "pf_lseek(61952UL)" in sounds
    assert "61952UL + (musicSector << 9)" in sounds

    # Model both ring sizes at end-of-song. The source mapping must
    # continue with bytes immediately after the loop-start marker, not DAT pad.
    for ring_size in (16, 128):
        logical = len(data) - 4
        mapped = bytearray()
        for _ in range(ring_size):
            physical = logical if logical < len(data) else loop_offset + logical - len(data)
            mapped.append(data[physical])
            logical += 1
        assert mapped == data[-4:] + data[loop_offset:loop_offset + ring_size - 4]

    print("Standard/EX external music split and 16/128-byte loop read-ahead OK")


if __name__ == "__main__":
    main()


