#!/usr/bin/env python3
"""Static regressions for Pass 39 SRAM/headroom reductions."""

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
    # Keep Mode 3's stock sprite configuration. Some kernel revisions depend
    # on its default allocation/layout; application SRAM savings must not
    # destabilize video timing.
    require("-DMAX_SPRITES=" not in MAKEFILE,
            "Mode 3 sprite-pool override can destabilize video timing")
    require("-DRAM_TILES_COUNT=31" in MAKEFILE,
            "SRAM recovery unexpectedly reduced the RAM tile budget")
    require("TorSpritePoolSizeCheck" in SOURCE and
            "MAX_SPRITES >= (MAX_PLAYERS+4)" in SOURCE,
            "sprite-pool capacity lacks a compile-time check")
    set_sprite = re.search(
        r"void SetSprite\(u8 x, u8 y, u8 t, u8 f\)\{(.*?)\n\}",
        SOURCE,
        re.S,
    )
    require(set_sprite is not None and
            "if(sprite_num >= MAX_SPRITES)" in set_sprite.group(1),
            "player sprite insertion is not bounded")

    # SD directory metadata and no-SPI lava restoration are mutually
    # exclusive runtime modes and must share one 30-byte allocation.
    require("typedef union {" in SOURCE and
            "u8 lava_restore[SCREEN_TILES_H];" in SOURCE and
            "u32 cluster;" in SOURCE and "u16 sector[4];" in SOURCE,
            "resource/lava mode overlay is missing")
    require("TorStorageOverlaySizeCheck" in SOURCE,
            "resource/lava overlay size is not compile-time checked")
    require("tor_resource_ready" not in SOURCE,
            "redundant resource-ready byte returned")

    # AI hold and pause timers are disjoint and direction-tagged. The existing
    # rotating player order must also drive planner selection.
    require("static u8 tor_ai_timer[MAX_PLAYERS];" in SOURCE,
            "AI timer arrays were not merged")
    require("tor_ai_hold_frames" not in SOURCE and
            "tor_ai_pause_frames" not in SOURCE,
            "legacy AI timer arrays remain")
    require("#define TOR_AI_CURSOR_SHIFT" in SOURCE and
            "TorAISelectPlanner()" in SOURCE and
            "first_frame_player >> TOR_AI_CURSOR_SHIFT" in SOURCE and
            "tor_ai_plan_cursor" not in SOURCE,
            "AI planner is not independently packed into the player cursor")

    # Other one-byte state is folded into state already required at runtime.
    require("#define GS_HIGHSCORE_DIRTY" in HEADER and
            "tor_high_scores_dirty" not in SOURCE,
            "high-score dirty state still reserves a separate byte")
    require("static u8 tor_bot_menu_start;" in SOURCE and
            "tor_bot_menu_pad" not in SOURCE,
            "bot menu edge tracking still reserves two bytes")
    require("#define tor_hiscore_blink_tile pclimb_top_x" in SOURCE,
            "high-score blink restore still reserves a four-byte array")
    require("u8 beam_vw_next;" in HEADER and
            "u8 beam_v_tall_next[3];" in HEADER and
            "u8 beam_h_next;" in HEADER and
            "TorHazardTimerFitsByte" in HEADER,
            "192-frame beam timers are not byte-sized and checked")

    # The game boots UN_LOBBY.UZE directly; the legacy in-ROM Uzenet module
    # must not be compiled into this target.
    objects = re.search(r"^OBJECTS\s*=\s*(.+)$", MAKEFILE, re.M)
    require(objects is not None and "uzenet.o" not in objects.group(1),
            "legacy internal Uzenet object is still linked")
    require("uzenet.o:" not in MAKEFILE,
            "obsolete Uzenet compile rule remains")
    require("void UzenetGameSetup()" in SOURCE and "Bootld_Request" in SOURCE,
            "external Uzenet lobby handoff was removed")

    # Normal builds do not pay for parity-only hazard trace bytes.
    parity = re.search(
        r"#if TOR_PARITY_DEBUG\s+"
        r"u8 tor_hazard_trace_flags;.*?"
        r"#endif",
        HEADER,
        re.S,
    )
    require(parity is not None,
            "hazard trace state is not scoped to parity builds")

    print("PASS: Pass 39 SRAM headroom regressions")


if __name__ == "__main__":
    main()
