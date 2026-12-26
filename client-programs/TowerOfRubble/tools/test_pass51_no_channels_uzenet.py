#!/usr/bin/env python3
"""Regressions for the EX stock-channel exclusion and Uzenet warning fixes."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
MAKEFILE = (ROOT / "default" / "Makefile").read_text()
UZENET = (ROOT / "uzenet.c").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    ex_block = MAKEFILE[
        MAKEFILE.index("ifeq ($(VARIANT),EX)\n# The EX core owns"):
        MAKEFILE.index("\nendif", MAKEFILE.index("ifeq ($(VARIANT),EX)\n# The EX core owns"))
    ]
    require("-DNO_CHANNELS=1" in ex_block,
            "EX still exposes the absent stock mixer/channel ABI")
    require("-DUART=1" in ex_block and
            "-DUART_RX_BUFFER_SIZE=16" in ex_block and
            "-DUART_TX_BUFFER_SIZE=8" in ex_block,
            "EX UART settings changed")
    require("-DNO_CHANNELS=1" not in
            MAKEFILE[:MAKEFILE.index("ifeq ($(VARIANT),EX)\n# The EX core owns")],
            "MIDI/base build incorrectly disables stock channels")

    require("Uzenet_FlashCRC" not in UZENET and "u8 *pos = 0;" not in UZENET,
            "obsolete flash CRC warning path remains")
    require("return un_remote_pad[player];" in UZENET,
            "compact remote joypad value is not returned")
    require("UN_FONT_SPECIFICATION_COMMON" not in UZENET,
            "unused font negotiation remains in the game client")

    print("PASS: EX omits stock channels and Uzenet warning paths are corrected")


if __name__ == "__main__":
    main()
