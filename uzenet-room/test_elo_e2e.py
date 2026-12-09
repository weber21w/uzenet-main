#!/usr/bin/env python3
"""Real Identity + Room + score sidecar Elo integration test."""

from __future__ import annotations

import os
from pathlib import Path
import socket
import sqlite3
import subprocess
import tempfile
import time

from test_eeprom_matchmaking import (
    API, CODE_ONE, CODE_TWO, PEPPER, ROM,
    choose_shared_tcp_udp_port, choose_tcp_port, compile_daemons,
    create_accounts_db, login, recv_exact, stop_process, wait_for_tcp,
)

ROOT = Path(__file__).resolve().parent
REPO = ROOT.parent
SCORE = REPO / "uzenet-score"

TUNNEL_ELO = 7
CMD_REPORT = 0x01
CMD_SELF = 0x02
CMD_TOP = 0x03
RESULT_LOSS = 0
RESULT_DRAW = 1
RESULT_WIN = 2
R_STATE = 0x80
R_RESULT = 0x81
R_SELF = 0x82
R_TOP = 0x83
ST_SUBMITTED = 0
ST_WAITING = 1
STATUS_OK = 0
CMD_SCORE = 0x10
CMD_SCORE_BOARD = 0x11
CMD_SCORE_TOP = 0x12
R_SCORE = 0x90
R_SCORE_TOP = 0x91
SCORE_OK = 0
SCORE_DUPLICATE = 1


def grant_score_permission(db_path: Path) -> None:
    now = int(time.time())
    with sqlite3.connect(db_path) as db:
        for uid in (1, 2):
            db.execute(
                "INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(?,?,?)",
                (uid, "scores.submit", now),
            )


def wait_for_sidecar(status_path: Path) -> None:
    import json
    deadline = time.monotonic() + 5.0
    while time.monotonic() < deadline:
        try:
            data = json.loads(status_path.read_text())
            if data.get("summary", {}).get("sidecars", 0) >= 1:
                return
        except (OSError, ValueError):
            pass
        time.sleep(0.02)
    raise AssertionError("Elo sidecar never connected to Room")


def send_tunnel(sock: socket.socket, payload: bytes) -> None:
    assert len(payload) <= 255
    sock.sendall(bytes((0xF0 | TUNNEL_ELO, len(payload))) + payload)


def recv_tunnel(sock: socket.socket) -> bytes:
    hdr = recv_exact(sock, 2)
    assert hdr[0] == (0xF0 | TUNNEL_ELO), f"unexpected frame prefix {hdr!r}"
    return recv_exact(sock, hdr[1])


def recv_until(sock: socket.socket, wanted_type: int, limit: int = 5) -> tuple[bytes, list[bytes]]:
    seen: list[bytes] = []
    for _ in range(limit):
        payload = recv_tunnel(sock)
        seen.append(payload)
        if payload and payload[0] == wanted_type:
            return payload, seen
    raise AssertionError(f"did not receive Elo message {wanted_type:#x}; saw {seen!r}")


def u16(data: bytes, off: int) -> int:
    return int.from_bytes(data[off:off + 2], "big")


def s16(data: bytes, off: int) -> int:
    return int.from_bytes(data[off:off + 2], "big", signed=True)


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uz-elo-e2e-") as tmp_name:
        tmp = Path(tmp_name)
        db_path = tmp / "accounts.db"
        room_status = tmp / "room-status.json"
        port = choose_shared_tcp_udp_port()
        identity_port = choose_tcp_port()
        sidecar_port = choose_tcp_port()
        create_accounts_db(db_path)
        grant_score_permission(db_path)
        identity_binary, room_binary = compile_daemons(tmp, port, identity_port, sidecar_port)

        env_identity = os.environ.copy()
        env_identity["UZENET_DB_PATH"] = str(db_path)
        env_identity["UZENET_DEVICE_PEPPER"] = PEPPER
        identity = subprocess.Popen(
            [str(identity_binary)], env=env_identity,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        )
        room: subprocess.Popen[str] | None = None
        score: subprocess.Popen[str] | None = None
        first: socket.socket | None = None
        second: socket.socket | None = None
        try:
            wait_for_tcp(identity_port, identity)
            room = subprocess.Popen(
                [str(room_binary)], stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, text=True,
            )
            wait_for_tcp(port, room)

            score_env = os.environ.copy()
            score_env["UZENET_DB_PATH"] = str(db_path)
            score_env["UZENET_ROOM_TCP"] = f"127.0.0.1:{sidecar_port}"
            score = subprocess.Popen(
                ["python3", str(SCORE / "server.py")], env=score_env,
                cwd=str(SCORE), stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT, text=True,
            )
            wait_for_sidecar(room_status)

            first, first_rsvp = login(port, CODE_ONE)
            second, second_rsvp = login(port, CODE_TWO)
            assert first_rsvp[0] == 0x36 and first_rsvp[1] != 0
            assert second_rsvp == bytes((0x36, first_rsvp[1], 1))
            rsvp_id = first_rsvp[1]

            # A single-player/high-score title needs no match payload at all:
            # Room derives UID and ROM, while the client sends only a u32 score.
            send_tunnel(first, bytes((CMD_SCORE,)) + (12345).to_bytes(4, "big"))
            hs = recv_tunnel(first)
            assert hs[:3] == bytes((R_SCORE, SCORE_OK, 0)) and int.from_bytes(hs[3:7], "big") == 12345 and u16(hs, 7) == 1
            send_tunnel(first, bytes((CMD_SCORE,)) + (12345).to_bytes(4, "big"))
            hs_dup = recv_tunnel(first)
            assert hs_dup[:3] == bytes((R_SCORE, SCORE_DUPLICATE, 0)) and u16(hs_dup, 7) == 1
            send_tunnel(second, bytes((CMD_SCORE,)) + (12345).to_bytes(4, "big"))
            hs_tie = recv_tunnel(second)
            assert hs_tie[:3] == bytes((R_SCORE, SCORE_OK, 0)) and u16(hs_tie, 7) == 1
            send_tunnel(first, bytes((CMD_SCORE_TOP, 0, 8)))
            hs_top = recv_tunnel(first)
            assert hs_top[:4] == bytes((R_SCORE_TOP, SCORE_OK, 0, 2))

            first.sendall(bytes((0x27, 3, 5)))
            second.sendall(bytes((0x27, 9, 7)))
            assert recv_exact(first, 6) == bytes((0x41, 2, 0, 1, 3, 5))
            assert recv_exact(second, 6) == bytes((0x41, 2, 1, 1, 3, 5))

            # Client reports only its own result. Room already knows both UIDs,
            # the current ROM, and the RSVP, so no opponent/game identity is
            # accepted from the AVR payload.
            send_tunnel(first, bytes((CMD_REPORT, rsvp_id, RESULT_WIN)))
            assert recv_tunnel(first) == bytes((R_STATE, ST_WAITING))

            send_tunnel(second, bytes((CMD_REPORT, rsvp_id, RESULT_LOSS)))
            first_result, first_seen = recv_until(first, R_RESULT)
            second_result, second_seen = recv_until(second, R_RESULT)
            assert bytes((R_STATE, ST_SUBMITTED)) in first_seen
            assert bytes((R_STATE, ST_SUBMITTED)) in second_seen

            assert len(first_result) == 10 and first_result[:2] == bytes((R_RESULT, STATUS_OK))
            assert len(second_result) == 10 and second_result[:2] == bytes((R_RESULT, STATUS_OK))
            assert (u16(first_result, 2), s16(first_result, 4), u16(first_result, 6), u16(first_result, 8)) == (1216, 16, 1184, 1)
            assert (u16(second_result, 2), s16(second_result, 4), u16(second_result, 6), u16(second_result, 8)) == (1184, -16, 1216, 1)

            # Querying SELF/TOP also carries no ROM ID from the client; Room
            # injects the authenticated connection's eight-byte ROM identity.
            send_tunnel(first, bytes((CMD_SELF,)))
            own, _ = recv_until(first, R_SELF)
            assert own[:2] == bytes((R_SELF, STATUS_OK))
            assert [u16(own, x) for x in (2, 4, 6, 8, 10)] == [1216, 1, 1, 0, 0]

            send_tunnel(second, bytes((CMD_TOP, 2)))
            top, _ = recv_until(second, R_TOP)
            assert top[:2] == bytes((R_TOP, STATUS_OK)) and top[4] == 2
            # First row begins at offset 5: uid, rating, games, name length.
            assert u16(top, 5) == 1 and u16(top, 7) == 1216 and u16(top, 9) == 1

            with sqlite3.connect(db_path) as db:
                match = db.execute(
                    "SELECT room_rom_id,player1_user_id,player2_user_id,"
                    "player1_before,player1_after,player2_before,player2_after,k_factor "
                    "FROM elo_matches"
                ).fetchone()
                assert match == ("EEPROM01", 1, 2, 1200, 1216, 1200, 1184, 32), match
                ratings = db.execute(
                    "SELECT user_id,rating,games,wins,losses,draws FROM elo_ratings "
                    "WHERE room_rom_id='EEPROM01' ORDER BY user_id"
                ).fetchall()
                assert ratings == [(1, 1216, 1, 1, 0, 0), (2, 1184, 1, 0, 1, 0)]
                scores = db.execute(
                    "SELECT user_id,score FROM highscores WHERE room_rom_id='EEPROM01' AND board_id=0 ORDER BY user_id"
                ).fetchall()
                assert scores == [(1, 12345), (2, 12345)], scores

            # A rematch receives a fresh match key. Conflicting claims must not
            # create a ledger entry, and the same players can correct them.
            first.sendall(bytes((0x33,)))
            second.sendall(bytes((0x33,)))
            assert recv_exact(first, 1) == bytes((0x42,))
            assert recv_exact(second, 1) == bytes((0x42,))
            first.sendall(bytes((0x27, 3, 5)))
            second.sendall(bytes((0x27, 9, 7)))
            assert recv_exact(first, 6)[:3] == bytes((0x41, 2, 0))
            assert recv_exact(second, 6)[:3] == bytes((0x41, 2, 1))

            send_tunnel(first, bytes((CMD_REPORT, rsvp_id, RESULT_WIN)))
            assert recv_tunnel(first) == bytes((R_STATE, ST_WAITING))
            send_tunnel(second, bytes((CMD_REPORT, rsvp_id, RESULT_WIN)))
            assert recv_tunnel(first) == bytes((R_STATE, 4))
            assert recv_tunnel(second) == bytes((R_STATE, 4))
            with sqlite3.connect(db_path) as db:
                assert db.execute("SELECT count(*) FROM elo_matches").fetchone()[0] == 1

            send_tunnel(first, bytes((CMD_REPORT, rsvp_id, RESULT_WIN)))
            assert recv_tunnel(first) == bytes((R_STATE, ST_WAITING))
            send_tunnel(second, bytes((CMD_REPORT, rsvp_id, RESULT_LOSS)))
            first_second, _ = recv_until(first, R_RESULT)
            second_second, _ = recv_until(second, R_RESULT)
            assert u16(first_second, 2) == 1231 and s16(first_second, 4) == 15
            assert u16(second_second, 2) == 1169 and s16(second_second, 4) == -15
            with sqlite3.connect(db_path) as db:
                assert db.execute("SELECT count(*) FROM elo_matches").fetchone()[0] == 2
        finally:
            if first is not None:
                first.close()
            if second is not None:
                second.close()
            score_output = stop_process(score) if score is not None else ""
            room_output = stop_process(room) if room is not None else ""
            identity_output = stop_process(identity)
            if score is not None and score.returncode not in (-15, 0):
                raise AssertionError(f"score exited with {score.returncode}:\n{score_output}")
            if room is not None and room.returncode not in (-15, 0):
                raise AssertionError(f"Room exited with {room.returncode}:\n{room_output}")
            if identity.returncode not in (-15, 0):
                raise AssertionError(f"Identity exited with {identity.returncode}:\n{identity_output}")

    print("PASS: authenticated Room derives identity for simple high scores and two-player Elo")


if __name__ == "__main__":
    main()
