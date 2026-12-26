#!/usr/bin/env python3
"""Static regressions for Pass 46 UART SRAM headroom and MIDI override."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
HEADER = (ROOT / "TowerOfRubble.h").read_text()
MAKEFILE = (ROOT / "default" / "Makefile").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    savings = 0

    # Three mutually exclusive per-bot arrays (12 bytes) become one (4 bytes).
    require("static u8 tor_ai_state[MAX_PLAYERS];" in SOURCE,
            "packed bot state is missing")
    require(all(old not in SOURCE for old in (
        "tor_ai_direction", "tor_ai_hold_frames", "tor_ai_pause_frames"
    )), "legacy bot direction/timer arrays remain")
    require("TorAIStateFitsByte" in SOURCE and
            "TorAIPauseFitsEncoding" in SOURCE,
            "packed bot ranges lack compile-time checks")
    savings += 8

    # Script position 0xff is outside the verified 0xA5-byte table.
    require("pscript_active" not in HEADER and "pscript_active" not in SOURCE,
            "script active array still consumes four bytes")
    require("#define TOR_SCRIPT_INACTIVE\t0xff" in SOURCE and
            "pscript_pos[p] = TOR_SCRIPT_INACTIVE;" in SOURCE,
            "script position does not carry its inactive sentinel")
    savings += 4

    # High-score entry and climbing are disjoint for the same player.
    require("#define tor_hiscore_blink_tile pclimb_top_x" in SOURCE,
            "blink tile is not overlaid with the player-local climb byte")
    require("tor_hiscore_blink_pos" not in SOURCE and
            "tor_hiscore_blink_active" not in SOURCE,
            "dedicated high-score blink arrays remain")
    require("if(!py[p])" in SOURCE and "py[p] = 1;" in SOURCE,
            "high-score blink state is not using its state-local player bytes")
    savings += 12

    # All active beam counters are exactly 192 frames, so bytes are sufficient.
    require("u8 beam_vw_next;" in HEADER and
            "u8 beam_v_tall_next[3];" in HEADER and
            "u8 beam_h_next;" in HEADER and
            "TorHazardTimerFitsByte" in HEADER,
            "beam timers were not safely narrowed")
    savings += 5

    # One-bit state and normal-build-only state do not need standalone bytes.
    require("#define GS_HIGHSCORE_DIRTY\t8" in HEADER and
            "tor_high_scores_dirty" not in SOURCE,
            "high-score dirty flag still consumes a byte")
    savings += 1
    require("static u8 tor_bot_menu_start;" in SOURCE and
            "tor_bot_menu_pad" not in SOURCE,
            "bot menu edge tracking still consumes two bytes")
    savings += 1
    require("tor_resource_ready" not in SOURCE and
            "static u8 TorResourcesAvailable(void)" in SOURCE,
            "resource availability still consumes a redundant byte")
    savings += 1
    parity_decl = re.search(
        r"#if TOR_PARITY_DEBUG\s+"
        r"u8 tor_hazard_trace_flags;.*?"
        r"u8 tor_hazard_trace_y;",
        HEADER,
        re.S,
    )
    require(parity_decl is not None,
            "normal builds still reserve hazard trace bytes")
    savings += 3

    require(savings >= 32,
            f"only {savings} bytes of static SRAM were recovered")

    # MIDI testing is now the standalone TOWRUB link; EX has no runtime MIDI
    # fallback or shoulder-button branch.
    require("GAME = TOWRUB" in MAKEFILE and "GAME = TOWRUBEX" in MAKEFILE,
            "standalone MIDI and EX targets are missing")
    require("-DTOR_BUILD_EX=$(TOR_BUILD_EX)" in MAKEFILE,
            "ROM split is not compile-time")
    require("u16 boot_pad = ReadJoypad(0);" not in SOURCE,
            "obsolete shoulder-button audio override remains")
    require("StartSong(mus_title);" in SOURCE and
            "StartSong(mus_level);" in SOURCE,
            "standalone MIDI link cannot reach both songs")

    # Preserve the user's fixed constraints.
    require("static u8 tor_lava_restore[SCREEN_TILES_H];" in SOURCE,
            "fast SRAM lava restoration was removed")
    require("$(OBJDIR)/uzenet.o" in MAKEFILE and
            "-Wl,-u,Uzenet_Update" in MAKEFILE,
            "Uzenet client was removed from the build")
    require("u8 net_ids;" in HEADER,
            "reserved Uzenet player mapping state was removed")

    print(f"PASS: Pass 46 retained {savings} SRAM bytes in the dual-ROM source")


if __name__ == "__main__":
    main()
