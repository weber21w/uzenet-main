#!/usr/bin/env python3
"""Regressions for Pass 56 compact UzeNet client resource cleanup."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CLIENT = (ROOT / "uzenet.c").read_text()
HEADER = (ROOT / "uzenet.h").read_text()
STATUS = (ROOT / "BUILD_STATUS.md").read_text()
DOC = (ROOT / "docs" / "UzenetCompactProtocol.md").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    require("#define UN_SPIR_TX_BASE			0xEE00U" in HEADER and
            "#define UN_SPIR_TX_CAPACITY		64U" in HEADER,
            "UzeNet SPI transmit spill buffer was not reduced to 64 bytes")
    require("UN_SPIR_CREDENTIAL_BASE" not in HEADER and
            "UN_SPIR_HOST_BASE" not in HEADER and
            "UN_SPIR_PASS_BASE" not in HEADER,
            "credential SPI-RAM reservation remains in the header")
    require("static void UnQueueEeprom(" in CLIENT and
            "static void UnQueueEepromExact(" in CLIENT and
            "UnCacheCredentials" not in CLIENT and
            "SpiRamWriteU8(UN_SPIR_BANK, UN_SPIR_HOST_BASE" not in CLIENT,
            "credentials are still cached through SPI RAM")
    require("#define UN_FLAG_HAS_ROOM" in CLIENT and
            "static u8 un_match_flags;" in CLIENT and
            "static u8 un_local_player;" not in CLIENT and
            "static u8 un_slot_count;" not in CLIENT and
            "static u8 un_room_id;" not in CLIENT,
            "room/local/slot state was not packed into one flag byte")
    require("static u8 un_rx_left;" in CLIENT and
            "if(!--un_rx_left)" in CLIENT and
            "UnPayloadBytes(un_rx_cmd)" not in CLIENT,
            "binary parser still recomputes payload length per payload byte")
    require("if(un_rx_a && un_rx_b < un_rx_a)" in CLIENT and
            "uzenet_error = UN_ERROR_SERVER;" in CLIENT,
            "malformed match-start validation is missing")
    require("64-byte SPI-RAM transmit spill" in DOC and
            "Pass 56 compact UzeNet client resource cleanup" in STATUS and
            "43-byte `AT+CIPSTART`" in STATUS,
            "resource cleanup is not documented")

    print("PASS: compact UzeNet client uses smaller credential-free resources")


if __name__ == "__main__":
    main()
