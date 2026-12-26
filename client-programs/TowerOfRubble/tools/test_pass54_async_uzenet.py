#!/usr/bin/env python3
"""Static/model regressions for the compact asynchronous UzeNet profile."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
CLIENT = (ROOT / "uzenet.c").read_text()
HEADER = (ROOT / "uzenet.h").read_text()
DOC = (ROOT / "docs" / "UzenetCompactProtocol.md").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    require("TorAdpcmMixInactiveBank();\n\t\t\tUzenet_Update();" in SOURCE,
            "foreground Uzenet update is not sequenced after EX audio mixing")
    require("if(value != un_last_local_pad)" in CLIENT and
            "UnQueueByte(UN_CMD_PAD_DATA_SIMPLE);" in CLIENT,
            "local input is not transmitted as compact change-only events")
    require("while((uzenet_remote_tick" not in CLIENT and
            "UN_PAD_HISTORY" not in HEADER and
            "Uzenet_Sync" not in CLIENT,
            "old lockstep/history client code remains")

    require("if(p != Uzenet_LocalPlayer())\n\t\t\treturn;" in SOURCE and
            "Uzenet_SendDeath();" in SOURCE and
            "void TorUzenetRemoteDeath(u8 p)" in SOURCE,
            "network death is not local-player authoritative")
    require("un_remote_pad[UN_MAX_PLAYERS]" in CLIENT and
            "un_remote_pad[un_rx_a]" in CLIENT and
            "if(Uzenet_IsPlaying())\n\t\t\t\t\tpad[p] = Uzenet_ReadJoypad(p);" in SOURCE,
            "remote asynchronous input is not consumed per server slot")

    require("Uzenet_JoinAny();" in SOURCE and
            "tor_text_join_any" in SOURCE and
            "Bootld_Request(&sd_struct);" in SOURCE,
            "JOIN ANY or external lobby handoff is missing")
    require("Uzenet_ReturnToRoom();" in SOURCE and
            "UN_EVT_ROOM_RETURN" in CLIENT,
            "network matches do not return to the same room for rematches")

    require("static void UnQueueEeprom(" in CLIENT and
            "static void UnQueueEepromExact(" in CLIENT and
            "UnCacheCredentials" not in CLIENT and
            "UN_SPIR_HOST_BASE" not in HEADER and
            "UN_SPIR_PASS_BASE" not in HEADER,
            "credentials are still mirrored through an SPI-RAM cache")
    require("#define UN_SPIR_TX_CAPACITY\t\t64U" in HEADER and
            "UN_SPIR_END" in HEADER and
            "UN_PLAYER_INFO_BASE" not in HEADER,
            "compact client retained oversized SPI queues/player tables")

    require("never waits for a network" in DOC and
            "may kill only its local player" in DOC,
            "trusted asynchronous authority is not documented")

    print("PASS: compact UzeNet RSVP, async input, authority, and rematch flow")


if __name__ == "__main__":
    main()
