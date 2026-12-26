#!/usr/bin/env python3
"""Regressions for multi-slot compact UzeNet input retention."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CLIENT = (ROOT / "uzenet.c").read_text()
HEADER = (ROOT / "uzenet.h").read_text()
DOC = (ROOT / "docs" / "UzenetCompactProtocol.md").read_text()
STATUS = (ROOT / "BUILD_STATUS.md").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    require("#define UN_MAX_PLAYERS			4" in HEADER,
            "client slot capacity is not explicit")
    require("static u16 un_remote_pad[UN_MAX_PLAYERS];" in CLIENT,
            "remote input is still represented by one shared pad")
    require("static void UnClearRemotePads(void)" in CLIENT and
            CLIENT.count("UnClearRemotePads();") >= 4,
            "remote pads are not reset at every room/match boundary")
    require("un_rx_a < UN_MAX_PLAYERS" in CLIENT and
            "un_remote_pad[un_rx_a]" in CLIENT,
            "server-stamped slot is not used as the remote-pad index")
    require("player < UN_MAX_PLAYERS && player < UnSlotCount()" in CLIENT and
            "return un_remote_pad[player];" in CLIENT,
            "gameplay reads are not bounded by negotiated slot count")
    require("3-4 player RSVPs" in DOC and "Server-stamped `PAD_DATA_SIMPLE`" in STATUS,
            "multi-slot behavior is not documented")

    print("PASS: compact UzeNet retains one remote pad per server slot")


if __name__ == "__main__":
    main()
