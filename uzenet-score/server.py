#!/usr/bin/env python3
from __future__ import annotations

import os
import socket
import struct
import sys
import time

from elo_core import EloDisabled, connect, initialize, record_match
from highscore_core import HighScoreDisabled, submit_score, top_scores
from protocol import (
    TUNNEL_ELO, RESULT_LOSS, RESULT_DRAW, RESULT_WIN,
    R_RESULT, R_SELF, R_TOP, STATUS_OK, STATUS_DISABLED, STATUS_ERROR, STATUS_UNRATED,
    SVC_MATCH, SVC_SELF, SVC_TOP,
    R_SCORE, R_SCORE_TOP, SCORE_STATUS_OK, SCORE_STATUS_DUPLICATE,
    SCORE_STATUS_DISABLED, SCORE_STATUS_INVALID, SCORE_STATUS_ERROR,
    SVC_SCORE, SVC_SCORE_TOP, SVC_SCORE_RPC, SVC_SCORE_TOP_RPC, R_SCORE_RPC, R_SCORE_TOP_RPC,
)

ROOM_SOCKET = os.environ.get("UZENET_ROOM_SOCKET", "/run/uzenet/room.sock")
ROOM_TCP = os.environ.get("UZENET_ROOM_TCP", "").strip()
DB_PATH = os.environ.get("UZENET_DB_PATH", "/var/lib/uzenet/accounts.db")
TOP_MAX = 8
ROOM_FRAME_HEADER = struct.Struct(">HBH")


def _read_exact(sock: socket.socket, length: int) -> bytes:
    data = bytearray()
    while len(data) < length:
        chunk = sock.recv(length - len(data))
        if not chunk:
            raise EOFError
        data.extend(chunk)
    return bytes(data)


def read_frame(sock: socket.socket) -> tuple[int, int, bytes]:
    uid, tunnel, length = ROOM_FRAME_HEADER.unpack(_read_exact(sock, ROOM_FRAME_HEADER.size))
    return uid, tunnel, _read_exact(sock, length)


def write_frame(sock: socket.socket, uid: int, tunnel: int, payload: bytes) -> None:
    if len(payload) > 255:
        raise ValueError("AVR tunnel payload exceeds 255 bytes")
    sock.sendall(ROOM_FRAME_HEADER.pack(int(uid), int(tunnel), len(payload)) + payload)


def _u16(value: int) -> bytes:
    return struct.pack(">H", max(0, min(65535, int(value))))


def _s16(value: int) -> bytes:
    return struct.pack(">h", max(-32768, min(32767, int(value))))


def _u32(value: int) -> bytes:
    return struct.pack(">I", max(0, min(0xFFFFFFFF, int(value))))


class ScoreService:
    def __init__(self, database_path: str):
        self.database_path = database_path
        initialize(database_path)

    def _rating(self, uid: int, rom_id: str):
        with connect(self.database_path) as db:
            return db.execute(
                "SELECT rating,games,wins,losses,draws FROM elo_ratings WHERE room_rom_id=? AND user_id=?",
                (rom_id, uid),
            ).fetchone()

    def handle(self, uid: int, payload: bytes) -> list[tuple[int, bytes]]:
        if not payload:
            return []
        op = payload[0]
        try:
            if op == SVC_MATCH:
                # [40][match8][rom8][p1:u16][p2:u16][p1_result]
                if len(payload) != 22:
                    return []
                match_key = payload[1:9]
                rom_id = payload[9:17].decode("ascii")
                p1, p2 = struct.unpack(">HH", payload[17:21])
                p1_result = payload[21]
                if p1_result not in (RESULT_LOSS, RESULT_DRAW, RESULT_WIN):
                    return []
                try:
                    row = record_match(self.database_path, match_key, rom_id, p1, p2, p1_result)
                except EloDisabled:
                    return [(p1, bytes((R_RESULT, STATUS_DISABLED))), (p2, bytes((R_RESULT, STATUS_DISABLED)))]
                p1_games = self._rating(p1, rom_id)["games"]
                p2_games = self._rating(p2, rom_id)["games"]
                a = bytes((R_RESULT, STATUS_OK)) + _u16(row["player1_after"]) + _s16(row["player1_delta"]) + _u16(row["player2_after"]) + _u16(p1_games)
                b = bytes((R_RESULT, STATUS_OK)) + _u16(row["player2_after"]) + _s16(row["player2_delta"]) + _u16(row["player1_after"]) + _u16(p2_games)
                return [(p1, a), (p2, b)]

            if op in (SVC_SCORE_RPC, SVC_SCORE_TOP_RPC):
                expected=22 if op==SVC_SCORE_RPC else 19
                if len(payload)!=expected or uid<=0:return []
                correlation=payload[1:9];rom_id=payload[9:17].decode("ascii");board_id=payload[17]
                if op==SVC_SCORE_RPC:
                    score=struct.unpack(">I",payload[18:22])[0]
                    try:
                        row=submit_score(self.database_path,rom_id,board_id,uid,score)
                        state=SCORE_STATUS_DUPLICATE if row["duplicate"] else SCORE_STATUS_OK
                        rank=row["rank"]
                    except HighScoreDisabled:state=SCORE_STATUS_DISABLED;rank=0
                    out=bytes((R_SCORE_RPC,))+correlation+bytes((state,board_id))+_u32(score)+_u16(rank)
                else:
                    if not 1<=payload[18]<=TOP_MAX:return []
                    rows=top_scores(self.database_path,rom_id,board_id,payload[18])
                    out=bytearray((R_SCORE_TOP_RPC,))+correlation+bytes((SCORE_STATUS_OK,board_id,len(rows)))
                    for row in rows:
                        name=str(row["name"]).encode("ascii","replace")[:13]
                        name=bytes(c if 32<=c<=126 else 63 for c in name)
                        out+=_u16(row["rank"])+_u32(row["score"])+bytes((len(name),))+name
                return [(uid,bytes(out))]

            if op == SVC_SCORE:
                # [50][rom8][board:u8][score:u32]; uid comes from Room's authenticated sidecar envelope.
                if len(payload) != 14 or uid <= 0:
                    return []
                rom_id = payload[1:9].decode("ascii")
                board_id = payload[9]
                score = struct.unpack(">I", payload[10:14])[0]
                try:
                    row = submit_score(self.database_path, rom_id, board_id, uid, score)
                except HighScoreDisabled:
                    return [(uid, bytes((R_SCORE, SCORE_STATUS_DISABLED, board_id)) + _u32(score) + _u16(0))]
                status = SCORE_STATUS_DUPLICATE if row["duplicate"] else SCORE_STATUS_OK
                return [(uid, bytes((R_SCORE, status, board_id)) + _u32(score) + _u16(row["rank"]))]

            if op == SVC_SCORE_TOP:
                # [51][rom8][board:u8][count:u8]
                if len(payload) != 11 or uid <= 0:
                    return []
                rom_id = payload[1:9].decode("ascii")
                board_id = payload[9]
                count = max(1, min(TOP_MAX, payload[10]))
                rows = top_scores(self.database_path, rom_id, board_id, count)
                out = bytearray((R_SCORE_TOP, SCORE_STATUS_OK, board_id, len(rows)))
                for row in rows:
                    name = str(row["name"]).encode("ascii", "replace")[:13]
                    rec = _u16(row["user_id"]) + _u32(row["score"]) + bytes((len(name),)) + name
                    if len(out) + len(rec) > 255:
                        break
                    out.extend(rec)
                return [(uid, bytes(out))]

            if op == SVC_SELF:
                if len(payload) != 9 or uid <= 0:
                    return []
                rom_id = payload[1:9].decode("ascii")
                row = self._rating(uid, rom_id)
                if not row:
                    return [(uid, bytes((R_SELF, STATUS_UNRATED)))]
                out = bytes((R_SELF, STATUS_OK))
                for key in ("rating", "games", "wins", "losses", "draws"):
                    out += _u16(row[key])
                return [(uid, out)]

            if op == SVC_TOP:
                if len(payload) != 10 or uid <= 0:
                    return []
                rom_id = payload[1:9].decode("ascii")
                count = max(1, min(TOP_MAX, payload[9]))
                with connect(self.database_path) as db:
                    rows = db.execute(
                        "SELECT r.user_id,r.rating,r.games,u.display_name FROM elo_ratings r "
                        "JOIN users u ON u.id=r.user_id WHERE r.room_rom_id=? "
                        "ORDER BY r.rating DESC,r.games DESC,r.user_id LIMIT ?",
                        (rom_id, count),
                    ).fetchall()
                out = bytearray((R_TOP, STATUS_OK, 0, 0, len(rows)))
                for row in rows:
                    name = str(row["display_name"]).encode("ascii", "replace")[:13]
                    rec = _u16(row["user_id"]) + _u16(row["rating"]) + _u16(row["games"]) + bytes((len(name),)) + name
                    if len(out) + len(rec) > 255:
                        break
                    out.extend(rec)
                out[4] = sum(1 for _ in self._iter_top_records(bytes(out[5:])))
                return [(uid, bytes(out))]
        except Exception as exc:
            print(f"uzenet-score: request failed: {exc}", file=sys.stderr, flush=True)
            if uid > 0:
                if op in (SVC_SCORE_RPC,SVC_SCORE_TOP_RPC) and len(payload)==(22 if op==SVC_SCORE_RPC else 19):
                    prefix=bytes((R_SCORE_RPC if op==SVC_SCORE_RPC else R_SCORE_TOP_RPC,))+payload[1:9]+bytes((SCORE_STATUS_ERROR,payload[17]))
                    return [(uid,prefix+(payload[18:22]+_u16(0) if op==SVC_SCORE_RPC else b'\0'))]
                if op == SVC_SELF:
                    return [(uid, bytes((R_SELF, STATUS_ERROR)))]
                if op == SVC_TOP:
                    return [(uid, bytes((R_TOP, STATUS_ERROR)))]
                if op in (SVC_SCORE, SVC_SCORE_TOP):
                    code = R_SCORE if op == SVC_SCORE else R_SCORE_TOP
                    return [(uid, bytes((code, SCORE_STATUS_ERROR)))]
                return [(uid, bytes((R_RESULT, STATUS_ERROR)))]
        return []

    @staticmethod
    def _iter_top_records(data: bytes):
        p = 0
        while p + 7 <= len(data):
            name_len = data[p + 6]
            if p + 7 + name_len > len(data):
                return
            yield data[p:p + 7 + name_len]
            p += 7 + name_len


def _connect_room() -> tuple[socket.socket, str]:
    # Production uses the private Unix sidecar socket.  Tests may opt into a
    # loopback-only TCP listener compiled into Room; keeping this behind an
    # explicit environment variable avoids adding a second production ingress.
    if ROOM_TCP:
        host, sep, port_text = ROOM_TCP.rpartition(":")
        if not sep or not host or not port_text.isdigit():
            raise ValueError("UZENET_ROOM_TCP must be HOST:PORT")
        if host not in ("127.0.0.1", "localhost", "::1"):
            raise ValueError("UZENET_ROOM_TCP is test-only and must be loopback")
        port = int(port_text)
        if port < 1 or port > 65535:
            raise ValueError("UZENET_ROOM_TCP port out of range")
        return socket.create_connection((host, port), timeout=5.0), f"{host}:{port}"

    sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    sock.connect(ROOM_SOCKET)
    return sock, ROOM_SOCKET


def run() -> None:
    service = ScoreService(DB_PATH)
    while True:
        sock = None
        try:
            sock, endpoint = _connect_room()
            # Reads are deliberately blocking after connect; Room sidecars are
            # persistent and can remain idle for long periods between matches.
            sock.settimeout(None)
            print(f"uzenet-score: connected to {endpoint}", flush=True)
            while True:
                uid, tunnel, payload = read_frame(sock)
                if tunnel != TUNNEL_ELO:
                    continue
                for target_uid, response in service.handle(uid, payload):
                    write_frame(sock, target_uid, TUNNEL_ELO, response)
        except (OSError, EOFError, ValueError) as exc:
            print(f"uzenet-score: Room sidecar reconnect after {exc}", file=sys.stderr, flush=True)
            try:
                if sock is not None:
                    sock.close()
            except Exception:
                pass
            time.sleep(1.0)


if __name__ == "__main__":
    run()
