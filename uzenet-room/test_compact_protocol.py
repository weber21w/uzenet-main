#!/usr/bin/env python3
"""Static regressions for the compact trusted-player room profile."""

from pathlib import Path


ROOT = Path(__file__).resolve().parent
SOURCE = (ROOT / "uzenet-room-server.c").read_text()
HEADER = (ROOT / "uzenet_compact_protocol.h").read_text()
DOC = (ROOT / "COMPACT_GAME_PROTOCOL.md").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    require("PROBE_MODE_TCP_GAMEPLAY" in HEADER and
            "PROBE_MODE_JOIN_ANY_DEFAULT" in HEADER,
            "generic compact probe profile is missing")
    require("ARMED means prearranged/reserved" in SOURCE and
            "rsvp_has_unbound_uid_reservation_locked(r, uid)" in SOURCE and
            "if(!bound && !rsvp_has_unbound_uid_reservation_locked(r, uid)) continue;" in SOURCE,
            "ARMED RSVP is not restricted to its reserved authenticated account/device")

    relay_start = SOURCE.index(
        "static void compact_relay(int client_index, uint8_t cmd,\n"
        "\t\t\t  const uint8_t *data, int len){"
    )
    relay = SOURCE[relay_start:
                   SOURCE.index("static void compact_match_done(", relay_start)]
    require("send_data_all" in relay and "have_mask" not in relay and
            "frame" not in relay,
            "compact gameplay relay still contains a lockstep barrier")
    require("out[1] = slot;" in relay,
            "server does not stamp the authenticated sender slot")
    require("UN_CMD_PLAYER_DIED" in SOURCE and
            "compact_relay(client_index, b, NULL, 0)" in SOURCE,
            "self-authored death event is not relayed")

    require("r->tcp_rules = rules;" in SOURCE and
            "r->tcp_match_points = match_points;" in SOURCE and
            "tcp_send_match_start" in SOURCE,
            "shared match settings are not distributed by the room")
    require("UN_EVT_ROOM_RETURN" in SOURCE and
            "(r->have_mask & r->run_mask) == r->run_mask" in SOURCE,
            "rematch return does not wait for every participant to finish")
    require("append_unique_client(send_tcp_ci, &send_tcp_n, ci);" in SOURCE and
            "const uint8_t out_left = UN_EVT_ROOM_LEFT;" in SOURCE,
            "a running TCP room does not notify peers when it aborts")

    require("trusted asynchronous relay" in DOC and
            "optional game-specific sidecar" in DOC and
            "keeps sidecar framing and routing costs off the AVR wire" in DOC,
            "generic profile/sidecar split is not documented")

    print("PASS: room provides generic async relay, authority, and rematches")


if __name__ == "__main__":
    main()
