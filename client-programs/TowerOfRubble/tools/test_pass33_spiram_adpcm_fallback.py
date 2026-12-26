#!/usr/bin/env python3
"""Static/resource regressions for VSYNC SPI-RAM ADPCM and MIDI fallback."""

from __future__ import annotations

import math
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text(encoding="utf-8")
HEADER = (ROOT / "TowerOfRubble.h").read_text(encoding="utf-8")
MIXER = (ROOT / "adpcmMixer" / "spiram_adpcm.c").read_text(encoding="utf-8")
MAKEFILE = (ROOT / "default" / "Makefile").read_text(encoding="utf-8")
PATCHES = (ROOT / "data" / "patches.inc").read_text(encoding="utf-8")
SD_CFG = (ROOT / "data" / "sd-resource-gen.cfg").read_text(encoding="utf-8")
DAT_PATH = ROOT / "default" / "TOWERUBL.DAT"


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def decode_precedent_scaling(packed: bytes, bits: int, sample_count: int) -> bytes:
    require(bits in (1, 2), "test decoder supports only one- and two-bit streams")
    accumulator = 0x80
    slope = 2
    up_count = 0
    down_count = 0
    neutral_count = 0
    output = bytearray()

    for byte in packed:
        symbols = 8 if bits == 1 else 4
        for _ in range(symbols):
            code = byte & ((1 << bits) - 1)
            byte >>= bits

            if code & (1 << (bits - 1)):
                accumulator = (accumulator + slope) & 0xFF
                up_count += 1
                down_count = 0
            else:
                accumulator = (accumulator - slope) & 0xFF
                down_count += 1
                up_count = 0

            if bits == 2:
                if code & 1:
                    accumulator = (accumulator + slope // 2) & 0xFF
                    up_count += 1
                    down_count = 0
                else:
                    accumulator = (accumulator - slope // 2) & 0xFF
                    down_count += 1
                    up_count = 0

            neutral_count += 1
            neutral_limit = 6 if bits == 1 else 4
            if neutral_count == neutral_limit:
                up_count = down_count = neutral_count = 0
                if bits == 1 and slope:
                    slope -= 1
                elif bits == 2 and slope > 2:
                    slope -= 1

            run_limit = 3 if bits == 1 else 2
            if up_count == run_limit or down_count == run_limit:
                up_count = down_count = neutral_count = 0
                if slope < 16:
                    slope += 2 if bits == 1 else 1

            output.append(accumulator)
            if len(output) == sample_count:
                return bytes(output)

    require(len(output) >= sample_count, "compressed resource ended too early")
    return bytes(output[:sample_count])


def average_error(actual: bytes, decoded: bytes) -> float:
    require(len(actual) == len(decoded), "PCM comparison length mismatch")
    return sum(abs(a - b) for a, b in zip(actual, decoded)) / len(actual)


def main() -> None:
    # The project now keeps both audio paths in separate links.
    require("GAME = TOWRUB" in MAKEFILE and "GAME = TOWRUBEX" in MAKEFILE,
            "MIDI and EX links are missing")
    require("-DSOUND_MIXER=0" in MAKEFILE, "VSYNC mixer selection is missing")
    require("spiram_adpcm.o" in MAKEFILE, "SPI-RAM ADPCM module is not linked")
    require("../data/inc/music-compressed.inc" in MAKEFILE,
            "flash MIDI resource is not generated for the base ROM")
    require("-rm -f TOWERUBL.DAT" in MAKEFILE,
            "dconvert output is not removed before regeneration")

    # The old bark/quack PCM samples are not hidden in the active build.
    active_text = "\n".join((SOURCE, HEADER, MIXER, MAKEFILE, PATCHES, SD_CFG)).lower()
    require("bark_pcm" not in active_text and "quack_pcm" not in active_text,
            "bark_pcm or quack_pcm is still referenced by the active build")
    patch_table = PATCHES.split(
        "const struct PatchStruct patches[] PROGMEM = {", 1
    )[1]
    require(len(re.findall(r"\{[01],\s*NULL,\s*patch\d{2},", patch_table)) == 21,
            "one or more patch PCM pointers is not NULL")

    # Foreground streaming must target the inactive stock VSYNC bank.
    require("TorAdpcmMixInactiveBank();" in SOURCE,
            "VSYNC wait wrapper does not service ADPCM")
    require("#define WaitVsync(frames) TorWaitVsync(frames)" in SOURCE,
            "game waits do not use the foreground streamer")
    require("u8 active_bank = tor_active_mix_bank;" in MIXER and
            "mix_pos = active_bank ? 0 : MIX_BANK_SIZE;" in MIXER,
            "ADPCM does not target the inactive VSYNC bank")
    require("SpiRamSeqReadStart" in MIXER and "SpiRamSeqReadU8" in MIXER,
            "ADPCM data is not streamed sequentially from SPI RAM")
    require("TorAdpcmDecode2Bit" in MIXER and
            "TorAdpcmDecode1Bit" not in MIXER,
            "EX is not using the all-2-bit decoder path")

    # Storage probing is EX-only; MIDI remains in the independent base link.
    require("game_state |= GS_NO_SD|GS_NO_SPIR;" in SOURCE,
            "failed SD initialization does not disable optional SPI access")
    require("if(TorResourcesAvailable()){" in SOURCE,
            "animated SPI-RAM intro is not guarded by resource availability")
    require("StartSong(mus_title);" in SOURCE and "StartSong(mus_level);" in SOURCE,
            "MIDI title/level fallbacks are missing")
    require("static u8 tor_lava_restore[SCREEN_TILES_H];" in SOURCE,
            "no-SPI lava restoration buffer is missing")
    require("TorLavaRestore" not in SOURCE and
            "tor_lava_restore[i]" in SOURCE,
            "lava restoration does not consistently use its SRAM buffer")
    require("SoftReset();" not in SOURCE,
            "optional storage failure can still reset the game")

    # If a freshly generated DAT is present, verify its three music streams.
    # Source-only checkpoints intentionally omit DAT so dconvert cannot be
    # confused with a stale pre-split resource file.
    if DAT_PATH.exists():
        dat = DAT_PATH.read_bytes()
        directory = [
            struct.unpack_from("<I", dat, index * 4)[0] for index in range(18)
        ]
        resources = (
            ("intro", 14, 2, 2.0, "TOR_ADPCM_INTRO_BYTES"),
            ("title", 15, 2, 2.0, "TOR_ADPCM_TITLE_BYTES"),
            ("map", 16, 2, 7.0, "TOR_ADPCM_LEVEL_BYTES"),
        )
        for name, index, bits, max_error, length_name in resources:
            raw = (ROOT / "data" / "pcm" / f"{name}.raw").read_bytes()
            first = directory[index] * 512
            end = directory[index + 1] * 512
            encoded_bytes = math.ceil(len(raw) / (8 // bits))
            expected_sectors = math.ceil(encoded_bytes / 512)
            require(directory[index + 1] - directory[index] == expected_sectors,
                    f"{name} resource has the wrong sector count")
            require(re.search(rf"#define\s+{length_name}\s+{encoded_bytes}UL\b", HEADER),
                    f"{name} exact encoded length is stale")
            decoded = decode_precedent_scaling(dat[first:end], bits, len(raw))
            require(average_error(raw, decoded) < max_error,
                    f"{name} ADPCM does not match its source PCM")
        level_bytes = (directory[17] - directory[16]) * 512
        require(level_bytes <= 128 * 1024 - 512,
                "level stream overlaps the reserved SPI-RAM state area")

    require("byte_length = TOR_ADPCM_TITLE_BYTES;" in SOURCE and
            "byte_length = TOR_ADPCM_LEVEL_BYTES;" in SOURCE and
            "TOR_ADPCM_INTRO_BYTES" in SOURCE,
            "playback still includes sector padding")

    print("PASS: VSYNC SPI-RAM ADPCM and separate MIDI/EX links")


if __name__ == "__main__":
    main()
