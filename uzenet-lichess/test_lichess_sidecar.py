#!/usr/bin/env python3
"""Exercise the real sidecar against local Room and Lichess HTTP fixtures."""
from __future__ import annotations

import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs


HERE = Path(__file__).resolve().parent
REPO = Path(os.environ.get("UZENET_TEST_REPO_ROOT", str(HERE.parent)))
sys.path.insert(0, str(REPO / "uzenet-api"))
from account_store import AccountStore  # noqa: E402

TUNNEL = 6
UID = 42
SHARED_UID = 43
TOKEN = "lip_sidecar_personal_test_token"
SHARED_TOKEN = "lip_sidecar_shared_test_token"


class Scenario:
    def __init__(self):
        self.seek_started = threading.Event()
        self.event_open = threading.Event()
        self.first_move = threading.Event()
        self.first_echo = threading.Event()
        self.first_response = threading.Event()
        self.second_response = threading.Event()
        self.release_second_echo = threading.Event()
        self.third_move = threading.Event()
        self.third_echo = threading.Event()
        self.finish = threading.Event()
        self.paths: list[str] = []
        self.errors: list[BaseException] = []


class FakeLichess(BaseHTTPRequestHandler):
    scenario: Scenario

    def log_message(self, format, *args):
        pass

    def _check_request(self):
        assert self.headers.get("Authorization") == f"Bearer {TOKEN}"
        assert "uzenet-lichess" in self.headers.get("User-Agent", "")
        self.scenario.paths.append(self.path)

    def _json(self, status, payload):
        body = json.dumps(payload).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)
        self.wfile.flush()

    def _stream_start(self):
        self.send_response(200)
        self.send_header("Content-Type", "application/x-ndjson")
        self.end_headers()

    def _line(self, value):
        self.wfile.write((json.dumps(value, separators=(",", ":")) + "\n").encode())
        self.wfile.flush()

    def _state(self, moves, **extra):
        return {
            "type": "gameState", "moves": moves,
            "wtime": 599000, "btime": 598000, "winc": 5000,
            "binc": 5000, "status": "started", **extra,
        }

    def do_GET(self):
        try:
            self._check_request()
            if self.path == "/api/stream/event":
                self._stream_start()
                self.scenario.event_open.set()
                assert self.scenario.seek_started.wait(5), "seek never started"
                self._line({
                    "type": "gameStart",
                    "game": {
                        "fullId": "game1234ABCD", "gameId": "game1234",
                        "color": "white", "hasMoved": False,
                    },
                })
                return
            if self.path == "/api/board/game/stream/game1234":
                self._stream_start()
                self._line({
                    "type": "gameFull", "id": "game1234",
                    "state": self._state(""),
                })
                assert self.scenario.first_move.wait(5), "first move never submitted"
                # Deliver own echo while the move POST is still in progress.
                self._line(self._state("e2e4"))
                self._line(self._state("e2e4"))
                self.scenario.first_echo.set()
                assert self.scenario.first_response.wait(5)
                self._line(self._state("e2e4 e7e5"))
                self._line(self._state("e2e4 e7e5"))
                # The test waits for a Room PONG after the second HTTP response,
                # proving handle_move returned before this second stream echo.
                assert self.scenario.release_second_echo.wait(5)
                self._line(self._state("e2e4 e7e5 g1f3"))
                self._line(self._state("e2e4 e7e5 g1f3"))
                self._line(self._state("e2e4 e7e5 g1f3 b8c6"))
                assert self.scenario.third_move.wait(5)
                # A snapshot can coalesce our move with an immediate reply.
                self._line(self._state("e2e4 e7e5 g1f3 b8c6 f1b5 a7a6"))
                self._line(self._state("e2e4 e7e5 g1f3 b8c6 f1b5 a7a6"))
                self.scenario.third_echo.set()
                assert self.scenario.finish.wait(5)
                self._line(self._state(
                    "e2e4 e7e5 g1f3 b8c6 f1b5 a7a6", status="resign", winner="white"
                ))
                return
            raise AssertionError(f"unexpected GET {self.path}")
        except (BrokenPipeError, ConnectionResetError):
            return  # Cancellation is expected for persistent API streams.
        except BaseException as exc:
            self.scenario.errors.append(exc)
            self.send_error(500)

    def do_POST(self):
        try:
            self._check_request()
            body = self.rfile.read(int(self.headers.get("Content-Length", "0")))
            if self.path == "/api/board/seek":
                assert self.scenario.event_open.is_set(), "seek preceded event stream"
                assert self.headers.get("Content-Type") == "application/x-www-form-urlencoded"
                form = parse_qs(body.decode())
                assert form == {
                    "rated": ["true"], "time": ["10"], "increment": ["5"],
                    "variant": ["standard"], "color": ["random"],
                }, form
                self.scenario.seek_started.set()
                self._stream_start()
                return
            assert body == b"", body
            if self.path == "/api/board/game/game1234/move/d2d5":
                self._json(400, {"error": "Not a legal move"})
                return
            if self.path == "/api/board/game/game1234/move/e2e4":
                self.scenario.first_move.set()
                assert self.scenario.first_echo.wait(5)
                # Give the game stream thread time to process the early echo;
                # successful POST handling must not misclassify it as an opponent.
                time.sleep(0.1)
                self._json(200, {"ok": True})
                self.scenario.first_response.set()
                return
            if self.path == "/api/board/game/game1234/move/g1f3":
                self._json(200, {"ok": True})
                self.scenario.second_response.set()
                return
            if self.path == "/api/board/game/game1234/move/f1b5":
                self.scenario.third_move.set()
                assert self.scenario.third_echo.wait(5)
                self._json(200, {"ok": True})
                return
            raise AssertionError(f"unexpected POST {self.path}")
        except (BrokenPipeError, ConnectionResetError):
            return
        except BaseException as exc:
            self.scenario.errors.append(exc)
            self.send_error(500)


def send_frame(sock: socket.socket, payload: bytes, uid: int = UID) -> None:
    sock.sendall(
        uid.to_bytes(2, "big") + bytes((TUNNEL,))
        + len(payload).to_bytes(2, "big") + payload
    )


def recv_exact(sock: socket.socket, length: int) -> bytes:
    data = bytearray()
    while len(data) < length:
        chunk = sock.recv(length - len(data))
        if not chunk:
            raise EOFError
        data.extend(chunk)
    return bytes(data)


def recv_frame(sock: socket.socket) -> tuple[int, bytes]:
    header = recv_exact(sock, 5)
    assert header[2] == TUNNEL
    return int.from_bytes(header[:2], "big"), recv_exact(
        sock, int.from_bytes(header[3:5], "big")
    )


def compile_fixture(source: Path, binary: Path, room_port: int = 0) -> None:
    compiler = subprocess.run(
        [
            "gcc", "-O1", "-Wall", "-Wextra", "-pthread",
            f"-DROOM_SVC_TCP_PORT={room_port}",
            "-I", str(REPO / "uzenet-identity" / "tests" / "include"),
            "-I", str(REPO / "uzenet-lichess"), str(source),
            str(REPO / "uzenet-audit" / "native.c"),
            "-lcurl", "-l:libsqlite3.so.0", "-lcrypto", "-o", str(binary),
        ],
        text=True, capture_output=True,
    )
    if compiler.returncode:
        raise AssertionError(compiler.stderr)


def test_game_events(root: Path) -> None:
    source = root / "test-game-events.c"
    source.write_text(
        "#define main sidecar_main\n"
        f"#include {json.dumps(str(HERE / 'uzenet-lichess.c'))}\n"
        "#undef main\n"
        + r'''#include <assert.h>

static void assert_rejected_initial(const char *snapshot, int side) {
    client_t client = {0};
    u8 payload[LCH_OUTQ_SLOT_BYTES], length;
    client.my_side = side;
    client.in_game = 1;
    pthread_mutex_init(&client.outq_mutex, NULL);
    game_stream_cb(snapshot, &client);
    assert(lch_dequeue_from_client(&client, payload, &length) == 0);
    assert(length == 4 && payload[0] == LCH_SV_ERROR);
    assert(payload[1] == LCH_ERR_ALREADY_GAME);
    assert(client.stream_quit && !client.in_game && !client.processed_plies);
    assert(lch_dequeue_from_client(&client, payload, &length) != 0);
    pthread_mutex_destroy(&client.outq_mutex);
}

int main(void) {
    GameStateInfo gs;
    lch_parse_game_state_line("{\"status\":\"outoftime\",\"winner\":\"white\"}", &gs);
    assert(lch_map_status_to_result(&gs, LCH_SIDE_WHITE) == LCH_RESULT_WIN);
    assert(lch_map_status_to_result(&gs, LCH_SIDE_BLACK) == LCH_RESULT_LOSS);
    assert(lch_map_status_to_reason(gs.status) == LCH_REASON_TIMEOUT);
    lch_parse_game_state_line("{\"status\":\"outoftime\"}", &gs);
    assert(lch_map_status_to_result(&gs, LCH_SIDE_WHITE) == LCH_RESULT_DRAW);
    lch_parse_game_state_line("{\"status\":\"timeout\"}", &gs);
    assert(lch_map_status_to_result(&gs, LCH_SIDE_BLACK) == LCH_RESULT_DRAW);
    lch_parse_game_state_line("{\"status\":\"noStart\",\"winner\":\"white\"}", &gs);
    assert(lch_map_status_to_result(&gs, LCH_SIDE_WHITE) == LCH_RESULT_WIN);
    assert(lch_map_status_to_result(&gs, LCH_SIDE_BLACK) == LCH_RESULT_LOSS);
    lch_parse_game_state_line("{\"status\":\"noStart\"}", &gs);
    assert(lch_map_status_to_result(&gs, LCH_SIDE_WHITE) == LCH_RESULT_ABORTED);
    lch_parse_game_state_line("{\"status\":\"insufficientMaterialClaim\"}", &gs);
    assert(lch_map_status_to_result(&gs, LCH_SIDE_WHITE) == LCH_RESULT_DRAW);
    assert(lch_map_status_to_result(&gs, LCH_SIDE_BLACK) == LCH_RESULT_DRAW);
    assert(lch_map_status_to_reason(gs.status) == LCH_REASON_MATERIAL);

    client_t client = {0};
    u8 payload[LCH_OUTQ_SLOT_BYTES], length;
    client.my_side = LCH_SIDE_BLACK;
    pthread_mutex_init(&client.outq_mutex, NULL);
    game_stream_cb("{\"type\":\"gameFull\",\"variant\":{\"key\":\"standard\"},"
        "\"initialFen\":\"startpos\",\"state\":{\"type\":\"gameState\","
        "\"moves\":\"e2e4\",\"status\":\"started\"}}", &client);
    const char *snapshot = "{\"type\":\"gameState\",\"moves\":\"e2e4 e7e5\","
        "\"status\":\"started\"}";
    game_stream_cb(snapshot, &client);
    game_stream_cb(snapshot, &client);
    assert(lch_dequeue_from_client(&client, payload, &length) == 0);
    assert(length == 4 && payload[0] == LCH_SV_OPP_MOVE);
    assert(payload[1] == 12 && payload[2] == 28 && payload[3] == 0);
    assert(lch_dequeue_from_client(&client, payload, &length) == 0);
    assert(length == 4 && payload[0] == LCH_SV_MOVE_ACCEPTED);
    assert(payload[1] == 52 && payload[2] == 36 && payload[3] == 0);
    assert(lch_dequeue_from_client(&client, payload, &length) != 0);
    pthread_mutex_destroy(&client.outq_mutex);

    /* GAME_START can reach the ROM before its initial gameFull reaches the
     * relay. Accept a legitimate first move plus a fast opponent response. */
    memset(&client, 0, sizeof(client));
    client.my_side = LCH_SIDE_WHITE;
    pthread_mutex_init(&client.outq_mutex, NULL);
    const char *early_full = "{\"type\":\"gameFull\",\"state\":{"
        "\"type\":\"gameState\",\"moves\":\"e2e4 e7e5\",\"status\":\"started\"}}";
    game_stream_cb(early_full, &client);
    game_stream_cb(early_full, &client);
    assert(lch_dequeue_from_client(&client, payload, &length) == 0);
    assert(length == 4 && payload[0] == LCH_SV_MOVE_ACCEPTED);
    assert(payload[1] == 12 && payload[2] == 28 && payload[3] == 0);
    assert(lch_dequeue_from_client(&client, payload, &length) == 0);
    assert(length == 4 && payload[0] == LCH_SV_OPP_MOVE);
    assert(payload[1] == 52 && payload[2] == 36 && payload[3] == 0);
    assert(lch_dequeue_from_client(&client, payload, &length) != 0);
    pthread_mutex_destroy(&client.outq_mutex);
    assert_rejected_initial("{\"type\":\"gameFull\",\"initialFen\":\"custom\","
        "\"state\":{\"type\":\"gameState\",\"moves\":\"\",\"status\":\"started\"}}",
        LCH_SIDE_WHITE);
    assert_rejected_initial("{\"type\":\"gameFull\",\"variant\":{\"key\":\"chess960\"},"
        "\"state\":{\"type\":\"gameState\",\"moves\":\"\",\"status\":\"started\"}}",
        LCH_SIDE_WHITE);

    client_t event = {0};
    account_event_cb("{\"type\":\"gameStart\",\"game\":{\"opponent\":{\"id\":\"wrong123\"},"
        "\"gameId\":\"right123\",\"color\":\"black\",\"hasMoved\":false}}", &event);
    assert(event.event_found && event.event_side == LCH_SIDE_BLACK);
    assert(!strcmp(event.event_game_id, "right123") && !event.event_error);
    memset(&event, 0, sizeof(event));
    account_event_cb("{\"type\":\"gameStart\",\"game\":{\"id\":\"legacy12\","
        "\"color\":\"white\",\"hasMoved\":false}}", &event);
    assert(event.event_found && !strcmp(event.event_game_id, "legacy12"));
    memset(&event, 0, sizeof(event));
    account_event_cb("{\"type\":\"gameStart\",\"game\":{\"gameId\":\"right123\","
        "\"color\":\"black\",\"hasMoved\":true}}", &event);
    assert(!event.event_found && event.event_error == LCH_ERR_ALREADY_GAME && event.seek_quit);
    memset(&event, 0, sizeof(event));
    account_event_cb("{\"type\":\"gameStart\",\"game\":{\"gameId\":\"right123\","
        "\"color\":\"unknown\",\"hasMoved\":false}}", &event);
    assert(!event.event_found && event.event_error == LCH_ERR_LICHESS_HTTP && event.seek_quit);
    memset(&event, 0, sizeof(event));
    account_event_cb("{\"type\":\"gameStart\",\"game\":{\"gameId\":\"right123\","
        "\"color\":\"white\"}}", &event);
    assert(!event.event_found && event.event_error == LCH_ERR_LICHESS_HTTP && event.seek_quit);

    /* Rate-limit coverage uses a synthetic monotonic deadline, without sleeping
     * or contacting a real API. These helpers must return before opening HTTP. */
    assert(!lichess_api_paused());
    struct timespec before;
    clock_gettime(CLOCK_MONOTONIC, &before);
    lichess_http_status(429);
    assert(lichess_api_paused());
    assert(g_api_resume.tv_sec >= before.tv_sec + 60);
    lichess_http_status(200);
    assert(lichess_api_paused());
    assert(lichess_post_no_body("fixture-token", "http://127.0.0.1:1") == -2);
    assert(lichess_open_seek(&client, "fixture-token", 0, 10, 5) == -2);
    assert(lichess_stream_game("fixture-token", "game1234", NULL, &client) == -2);
    assert(lichess_send_chat("fixture-token", "game1234", "fixture message") == -2);
    clock_gettime(CLOCK_MONOTONIC, &g_api_resume);
    --g_api_resume.tv_sec;
    assert(!lichess_api_paused());
    assert(lichess_init() == 0);
    assert(lichess_post_no_body("fixture-token", "invalid-fixture://no-network") == -1);
    lichess_shutdown();
    memset(&event, 0, sizeof(event));
    char rate_limited[] = "HTTP/2 429 Too Many Requests\r\n";
    assert(account_event_header_cb(rate_limited, 1, sizeof(rate_limited) - 1, &event)
        == sizeof(rate_limited) - 1);
    assert(event.event_error == LCH_ERR_LICHESS_HTTP && event.seek_quit);
    assert(lichess_api_paused());
    clock_gettime(CLOCK_MONOTONIC, &g_api_resume);
    --g_api_resume.tv_sec;
    assert(!lichess_api_paused());
    return 0;
}
'''
    )
    binary = root / "test-game-events"
    compile_fixture(source, binary)
    subprocess.run([str(binary)], check=True)


def main() -> None:
    scenario = Scenario()
    FakeLichess.scenario = scenario
    with tempfile.TemporaryDirectory(prefix="uzenet-lichess-test-") as temp:
        root = Path(temp)
        test_game_events(root)
        database = root / "accounts.db"
        secret = "lichess-test-session-secret-with-at-least-32-characters"
        pepper = "lichess-test-device-pepper-with-at-least-32-characters"
        store = AccountStore(str(database), pepper, scrypt_n=1024)
        store.initialize()
        now = int(time.time())
        with store.connect() as db:
            for uid in (UID, SHARED_UID):
                db.execute(
                    "INSERT INTO users(id,display_name,password_hash,status,created_at,updated_at)"
                    " VALUES(?,?,?,?,?,?)",
                    (uid, f"ChessUser{uid}", "unused", "active", now, now),
                )
        store.set_lichess_account(
            UID, "personalchess", "PersonalChess", TOKEN, ["board:play"], secret
        )
        store.set_default_lichess_account(
            "sharedchess", "SharedChess", SHARED_TOKEN, ["board:play"], secret
        )

        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(6)
        room_port = listener.getsockname()[1]
        httpd = ThreadingHTTPServer(("127.0.0.1", 0), FakeLichess)
        httpd.daemon_threads = True
        http_thread = threading.Thread(target=httpd.serve_forever, daemon=True)
        http_thread.start()

        binary = root / "uzenet-lichess-test"
        compile_fixture(HERE / "uzenet-lichess.c", binary, room_port)
        env = os.environ.copy()
        env.pop("LICHESS_GUEST_AI_USER_ID", None)
        env.update({
            "UZENET_DB_PATH": str(database), "UZENET_SESSION_SECRET": secret,
            "LICHESS_API_BASE": f"http://127.0.0.1:{httpd.server_port}",
        })
        process = subprocess.Popen([str(binary)], env=env)
        connection = None
        messages: list[tuple[int, bytes]] = []

        def until(predicate):
            deadline = time.monotonic() + 6
            while time.monotonic() < deadline:
                envelope = recv_frame(connection)
                messages.append(envelope)
                if predicate(*envelope):
                    return envelope[1]
            raise AssertionError(f"expected Room message missing; got {messages}")

        try:
            connection, _ = listener.accept()
            connection.settimeout(6)
            # A shared fallback must not create a public seek, even casual.
            send_frame(connection, bytes((0x01, 1, 0, 0)), SHARED_UID)
            until(lambda uid, message: uid == SHARED_UID and message[0] == 0x81)
            send_frame(connection, bytes((0x02, 0, 10, 5)), SHARED_UID)
            rejected = until(lambda uid, message: uid == SHARED_UID and message[0] == 0x85)
            assert rejected[1] == 2, rejected  # LCH_ERR_NO_TOKEN: personal account required.
            assert not scenario.paths, scenario.paths

            send_frame(connection, bytes((0x01, 1, 0, 0)))
            hello = until(lambda uid, message: uid == UID and message[0] == 0x81)
            assert hello == bytes((0x81, 1, 12, 0)), hello
            send_frame(connection, bytes((0x02, 1, 10, 5)))
            start = until(lambda uid, message: uid == UID and message[0] == 0x82)
            assert start[1:6] == bytes((1, 10, 5, 0, 8)), start
            assert start[6:14] == b"game1234"
            until(lambda uid, message: uid == UID and message[0] == 0x88)

            send_frame(connection, bytes((0x03, 11, 35, 0)))  # illegal d2d5
            until(lambda uid, message: uid == UID and message[0] == 0x85)
            assert not any(message[0] == 0x8B for _, message in messages)

            send_frame(connection, bytes((0x03, 12, 28, 0)))  # e2e4
            until(lambda uid, message: uid == UID and message[0] == 0x83)
            first_messages = [message for uid, message in messages if uid == UID]
            assert first_messages.count(bytes((0x8B, 12, 28, 0))) == 1, first_messages
            assert bytes((0x83, 52, 36, 0)) in first_messages, first_messages
            assert bytes((0x83, 12, 28, 0)) not in first_messages, first_messages

            send_frame(connection, bytes((0x03, 6, 21, 0)))  # g1f3
            assert scenario.second_response.wait(5)
            send_frame(connection, bytes((0x06, 0x5A, 0, 0)))
            until(lambda uid, message: uid == UID and message == bytes((0x86, 0x5A, 0, 0)))
            assert not any(message == bytes((0x8B, 6, 21, 0)) for _, message in messages)
            scenario.release_second_echo.set()
            until(lambda uid, message: uid == UID and message == bytes((0x8B, 6, 21, 0)))
            until(lambda uid, message: uid == UID and message == bytes((0x83, 57, 42, 0)))
            send_frame(connection, bytes((0x03, 5, 33, 0)))  # f1b5
            until(lambda uid, message: uid == UID and message == bytes((0x83, 48, 40, 0)))
            scenario.finish.set()
            end = until(lambda uid, message: uid == UID and message[0] == 0x84)
            assert end[1] == 1, end  # connected player won by opponent resignation.

            first_messages = [message for uid, message in messages if uid == UID]
            assert [message for message in first_messages if message[0] == 0x8B] == [
                bytes((0x8B, 12, 28, 0)), bytes((0x8B, 6, 21, 0)),
                bytes((0x8B, 5, 33, 0)),
            ], first_messages
            assert [message for message in first_messages if message[0] == 0x83] == [
                bytes((0x83, 52, 36, 0)),
                bytes((0x83, 57, 42, 0)), bytes((0x83, 48, 40, 0)),
            ], first_messages
            assert bytes((0x8A, 1, 10, 5)) in first_messages
            assert scenario.paths.count("/api/board/seek") == 1, scenario.paths
            assert scenario.paths.count("/api/board/game/game1234/move/d2d5") == 1
            assert scenario.paths.count("/api/board/game/game1234/move/e2e4") == 1
            assert scenario.paths.count("/api/board/game/game1234/move/g1f3") == 1
            assert scenario.paths.count("/api/board/game/game1234/move/f1b5") == 1
            assert not scenario.errors, scenario.errors
        finally:
            scenario.finish.set()
            scenario.release_second_echo.set()
            if connection is not None:
                connection.close()
            process.terminate()
            process.wait(timeout=5)
            httpd.shutdown()
            httpd.server_close()
            listener.close()

    print(
        "PASS: personal account, shared seek rejected, tunnel 6, seek/event ordering, "
        "illegal move, early/late and coalesced echoes, single acknowledgements, opponent, "
        "result, black-side acknowledgements, initial-position guards, terminal statuses "
        "and 429 cooldown"
    )


if __name__ == "__main__":
    main()
