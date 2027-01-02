#!/usr/bin/env python3
"""Regression: a matchmaking LEAVE on tunnel 3 must not wedge Room.

mm_handle_cmd_locked() runs with g_lock held. MM_CMD_LEAVE used to call
rsvp_detach_client(), which takes the same non-recursive g_lock again, so a
single 3-byte packet froze every Room thread for good.
"""

from __future__ import annotations

import os
import socket
import subprocess
import tempfile
from pathlib import Path

from test_eeprom_matchmaking import (
    CODE_ONE,
    CODE_TWO,
    PEPPER,
    choose_shared_tcp_udp_port,
    choose_tcp_port,
    compile_daemons,
    create_accounts_db,
    login,
    stop_process,
    wait_for_tcp,
)

TUNNEL_MATCHMAKING_FRAME = 0xF3
MM_CMD_LEAVE = 0x04
MM_ACK_OK = bytes((0x84, 0x00))


def read_until(sock: socket.socket, needle: bytes, timeout: float) -> bytes:
    sock.settimeout(timeout)
    data = bytearray()
    while needle not in data:
        try:
            chunk = sock.recv(256)
        except socket.timeout:
            break
        if not chunk:
            break
        data.extend(chunk)
    return bytes(data)


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uz-mm-leave-") as tmp_name:
        tmp = Path(tmp_name)
        db_path = tmp / "accounts.db"
        port = choose_shared_tcp_udp_port()
        identity_port = choose_tcp_port()
        sidecar_port = choose_tcp_port()
        create_accounts_db(db_path)
        identity_binary, room_binary = compile_daemons(
            tmp, port, identity_port, sidecar_port
        )

        env = os.environ.copy()
        env["UZENET_DB_PATH"] = str(db_path)
        env["UZENET_DEVICE_PEPPER"] = PEPPER
        identity = subprocess.Popen(
            [str(identity_binary)], env=env, stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True,
        )
        room: subprocess.Popen[str] | None = None
        sockets: list[socket.socket] = []
        try:
            wait_for_tcp(identity_port, identity)
            room = subprocess.Popen(
                [str(room_binary)], stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, text=True,
            )
            wait_for_tcp(port, room)

            first, first_rsvp = login(port, CODE_ONE)
            sockets.append(first)
            assert first_rsvp[0] == 0x36 and first_rsvp[1] != 0, first_rsvp

            first.sendall(bytes((TUNNEL_MATCHMAKING_FRAME, 1, MM_CMD_LEAVE)))
            reply = read_until(first, MM_ACK_OK, 3.0)
            assert MM_ACK_OK in reply, f"no LEAVE ack (Room wedged?): {reply!r}"

            second, second_rsvp = login(port, CODE_TWO)
            sockets.append(second)
            assert second_rsvp[0] == 0x36, second_rsvp
        finally:
            for sock in sockets:
                sock.close()
            room_output = stop_process(room) if room is not None else ""
            stop_process(identity)
            if room is not None and room.returncode not in (-15, 0):
                raise AssertionError(
                    f"Room exited with {room.returncode}:\n{room_output}"
                )

    print("PASS: matchmaking LEAVE acks and Room keeps serving new logins")


if __name__ == "__main__":
    main()
