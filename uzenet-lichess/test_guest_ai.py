#!/usr/bin/env python3
"""AI-only guest regression using fake encrypted tokens and local HTTP/Room."""
from __future__ import annotations

import json
import os
from pathlib import Path
import queue
import socket
import subprocess
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs

from test_lichess_sidecar import (
    AccountStore, HERE, TOKEN, SHARED_TOKEN, compile_fixture, recv_frame, send_frame,
)

OWNER, GUEST, SECOND, PERSONAL = 42, 43, 44, 45
PERSONAL_TOKEN = "lip_guest_personal_account_fixture"


class Fixture:
    def __init__(self):
        self.mode = "empty"
        self.requests = []
        self.errors = []
        self.creates = 0
        self.resigns = 0
        self.api_token = TOKEN
        self.event_token = PERSONAL_TOKEN
        self.level, self.minutes, self.increment = 1, 10, 5
        self.create_started = threading.Event()
        self.release_create = threading.Event()
        self.release_create.set()
        self.updates = queue.Queue()
        self.moves = ""


class HTTP(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def answer(self, status, value):
        body = json.dumps(value).encode()  # Exercise ordinary whitespace too.
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)
        self.wfile.flush()

    def check(self):
        fixture = self.server.fixture
        fixture.requests.append(self.path)
        token = fixture.event_token if self.path == "/api/stream/event" else fixture.api_token
        assert self.headers.get("Authorization") == "Bearer " + token
        return fixture

    def state(self, **extra):
        return dict(type="gameState", moves=self.server.fixture.moves,
                    wtime=599000, btime=598000, status="started", **extra)

    def line(self, value):
        self.wfile.write((json.dumps(value, separators=(",", ":")) + "\n").encode())
        self.wfile.flush()

    def do_GET(self):
        try:
            fixture = self.check()
            if self.path == "/api/stream/event":
                self.answer(401, {"error": "Personal account fixture"})
            elif self.path == "/api/account/playing?nb=1":
                if fixture.mode == "rate":
                    self.answer(429, {"error": "Too many requests"})
                elif fixture.mode == "auth":
                    self.answer(401, {"error": "Invalid fixture token"})
                else:
                    self.answer(200, {"nowPlaying": [{"gameId": "oldgame1"}]
                                      if fixture.mode == "busy" else []})
            elif self.path == "/api/board/game/stream/guest123":
                self.send_response(200)
                self.send_header("Content-Type", "application/x-ndjson")
                self.end_headers()
                self.line(dict(type="gameFull", id="guest123", rated=False,
                               variant={"key": "standard"}, initialFen="startpos",
                               state=self.state()))
                if fixture.mode == "stream-close":
                    return
                updates = fixture.updates
                while True:
                    state = updates.get(timeout=10)
                    if state is None:
                        return
                    self.line(state)
                    if state["status"] != "started":
                        return
            else:
                raise AssertionError("Unexpected GET " + self.path)
        except (BrokenPipeError, ConnectionResetError):
            pass
        except BaseException as error:
            self.server.fixture.errors.append(error)
            self.answer(500, {"error": "Fixture failed"})

    def do_POST(self):
        try:
            fixture = self.check()
            body = self.rfile.read(int(self.headers.get("Content-Length", 0)))
            if self.path == "/api/challenge/ai":
                expected = {"level": [str(fixture.level)], "variant": ["standard"], "color": ["white"]}
                if fixture.minutes or fixture.increment:
                    expected.update({"clock.limit": [str(fixture.minutes * 60)],
                                     "clock.increment": [str(fixture.increment)]})
                assert parse_qs(body.decode()) == expected
                fixture.creates += 1
                fixture.create_started.set()
                assert fixture.release_create.wait(5)
                if fixture.mode == "create-fail":
                    self.answer(400, {"error": "Cannot create fixture game"})
                    return
                fixture.moves = ""
                fixture.updates = queue.Queue()
                self.answer(201, dict(id="guest123", player="white", turns=0,
                                      rated=False, source="ai", variant={"key": "standard"}))
            elif self.path == "/api/board/game/guest123/move/e2e4":
                fixture.moves = "e2e4 e7e5"
                fixture.updates.put(self.state())
                self.answer(200, {"ok": True})
            elif self.path == "/api/board/game/guest123/resign":
                self.answer(200, {"ok": True})
                state = self.state()
                state.update(status="resign", winner="black")
                fixture.updates.put(state)
                fixture.resigns += 1
            else:
                raise AssertionError("Unexpected POST " + self.path)
        except (BrokenPipeError, ConnectionResetError):
            pass
        except BaseException as error:
            self.server.fixture.errors.append(error)
            self.answer(500, {"error": "Fixture failed"})


def main():
    with tempfile.TemporaryDirectory(prefix="lichess-guest-test-") as temp:
        root = Path(temp)
        secret = "guest-fixture-session-secret-at-least-32-characters"
        database = root / "accounts.db"
        store = AccountStore(str(database), "guest-fixture-pepper-at-least-32-characters", scrypt_n=1024)
        store.initialize()
        now = int(time.time())
        with store.connect() as db:
            for uid in (OWNER, GUEST, SECOND, PERSONAL):
                db.execute("INSERT INTO users(id,display_name,password_hash,status,created_at,updated_at)"
                           " VALUES(?,?,?,'active',?,?)", (uid, str(uid), "unused", now, now))

        def restore_owner():
            store.set_lichess_account(OWNER, "guestchess", "GuestChess", TOKEN, ["board:play"], secret)

        restore_owner()
        store.set_lichess_account(PERSONAL, "personalchess", "PersonalChess", PERSONAL_TOKEN, ["board:play"], secret)
        store.set_default_lichess_account("legacy", "Legacy", SHARED_TOKEN, ["board:play"], secret)
        fixture = Fixture()
        httpd = ThreadingHTTPServer(("127.0.0.1", 0), HTTP)
        httpd.daemon_threads = True
        httpd.fixture = fixture
        threading.Thread(target=httpd.serve_forever, daemon=True).start()
        listener = socket.socket()
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(6)
        binary = root / "relay"
        compile_fixture(HERE / "uzenet-lichess.c", binary, listener.getsockname()[1])
        environment = os.environ.copy()
        environment.update(UZENET_DB_PATH=str(database), UZENET_SESSION_SECRET=secret,
                           LICHESS_GUEST_AI_USER_ID=str(OWNER),
                           LICHESS_API_BASE=f"http://127.0.0.1:{httpd.server_port}")
        process = subprocess.Popen([str(binary)], env=environment)
        connection = None
        messages = []
        try:
            connection, _ = listener.accept()
            connection.settimeout(6)

            def until(uid, kind):
                while True:
                    who, message = recv_frame(connection)
                    messages.append((who, message))
                    if who == uid and message[0] == kind:
                        return message

            def hello(uid):
                send_frame(connection, bytes((1, 1, 0, 0)), uid)
                return until(uid, 0x81)

            def new(uid):
                send_frame(connection, bytes((2, 3, 10, 5)), uid)  # Rated + white: must force casual.

            def error(uid, code):
                assert until(uid, 0x85)[1] == code

            assert hello(GUEST) == bytes((0x81, 1, 14, 0))
            assert hello(OWNER) == bytes((0x81, 1, 12, 0))
            assert hello(PERSONAL) == bytes((0x81, 1, 12, 0))
            new(PERSONAL)
            error(PERSONAL, 3)  # Its own credential goes to the public event stream.
            assert fixture.requests == ["/api/stream/event"]
            send_frame(connection, bytes((2, 3, 181, 5)), GUEST)
            error(GUEST, 9)
            assert len(fixture.requests) == 1

            fixture.release_create.clear()
            new(GUEST)
            assert fixture.create_started.wait(5)
            new(SECOND)
            error(SECOND, 8)
            new(OWNER)
            error(OWNER, 8)
            assert fixture.creates == 1
            assert hello(GUEST)[2] == 14  # A HELLO during creation preserves its token.
            fixture.release_create.set()
            start = until(GUEST, 0x82)
            assert start[1:6] == bytes((2, 10, 5, 0, 8)), start
            new(SECOND)
            error(SECOND, 8)
            send_frame(connection, bytes((3, 12, 28, 0)), GUEST)
            assert until(GUEST, 0x8B) == bytes((0x8B, 12, 28, 0))
            assert until(GUEST, 0x83) == bytes((0x83, 52, 36, 0))
            send_frame(connection, bytes((4,)), GUEST)
            assert until(GUEST, 0x84)[1] == 2

            # Deleting the selected row disables access: no copied fallback key.
            store.delete_lichess_account(OWNER)
            assert hello(GUEST)[2] == 12
            new(GUEST)
            error(GUEST, 2)
            restore_owner()

            # Cancellation while the create POST commits must resign that game.
            fixture.create_started.clear()
            fixture.release_create.clear()
            new(GUEST)
            assert fixture.create_started.wait(5)
            send_frame(connection, bytes((0x0A,)), GUEST)
            send_frame(connection, bytes((6, 99, 0, 0)), GUEST)
            until(GUEST, 0x86)  # Proves cancellation reached the main thread.
            mark = len(messages)
            fixture.release_create.set()
            fixture.mode = "busy"
            deadline = time.monotonic() + 5
            while time.monotonic() < deadline:
                new(SECOND)
                error(SECOND, 8)
                if fixture.resigns == 2 and fixture.requests[-1] == "/api/account/playing?nb=1":
                    break
                time.sleep(.02)
            else:
                raise AssertionError("Cancelled AI game did not release its account")
            assert not any(uid == GUEST and msg[0] == 0x82 for uid, msg in messages[mark:])

            # A cancel can also arrive just after GAME_START was queued.
            fixture.mode = "empty"
            new(SECOND)
            until(SECOND, 0x82)
            send_frame(connection, bytes((0x0A,)), SECOND)
            until(SECOND, 0x84)
            assert fixture.resigns == 3

            fixture.mode = "busy"
            before = fixture.creates
            new(OWNER)
            error(OWNER, 8)
            assert fixture.creates == before
            fixture.mode = "auth"
            new(GUEST)
            error(GUEST, 3)
            fixture.mode = "stream-close"
            new(GUEST)
            until(GUEST, 0x82)
            error(GUEST, 7)
            fixture.mode = "busy"
            calls = len(fixture.requests)
            new(SECOND)
            error(SECOND, 8)
            assert len(fixture.requests) == calls + 1  # EOF released the local slot.
            fixture.mode = "create-fail"
            new(GUEST)
            error(GUEST, 3)
            fixture.mode = "busy"
            calls = len(fixture.requests)
            new(SECOND)
            error(SECOND, 8)
            assert len(fixture.requests) == calls + 1  # Creation failure released the slot.
            # Explicit modes never silently fall back to a different opponent.
            fixture.mode = "empty"
            calls = len(fixture.requests)
            send_frame(connection, bytes((2, 0x10, 10, 5)), GUEST)
            error(GUEST, 2)  # Shared fallback cannot request human matchmaking.
            for flags, minutes, inc, code in ((0x18,10,5,1), (8,1,0,9), (8,2,1,9), (0x10,5,3,9)):
                send_frame(connection, bytes((2,flags,minutes,inc)), OWNER)
                error(OWNER,code)
            assert len(fixture.requests) == calls
            # The signed-in owner can explicitly choose Human with their own key.
            fixture.event_token = TOKEN
            send_frame(connection, bytes((2,0x10,10,5)), OWNER)
            error(OWNER,3)  # This fixture deliberately rejects its event stream.
            assert fixture.requests[-1] == "/api/stream/event"
            fixture.event_token = PERSONAL_TOKEN
            time.sleep(.05)
            # Every AI strength, Blitz clocks, and unlimited are transmitted.
            for uid, level, minutes, inc, token in (
                    (GUEST,8,3,0,TOKEN), (GUEST,1,0,0,TOKEN), (PERSONAL,5,10,5,PERSONAL_TOKEN)):
                fixture.level, fixture.minutes, fixture.increment = level, minutes, inc
                fixture.api_token = token
                flags = 0x0B | ((level-1)<<5)  # rated + white + AI: server clears rated
                send_frame(connection, bytes((2,flags,minutes,inc)), uid)
                start = until(uid,0x82)
                assert not start[1]&1 and start[2:4] == bytes((minutes,inc))
                send_frame(connection,bytes((4,)),uid)
                until(uid,0x84)
                time.sleep(.05)
            fixture.api_token = TOKEN
            fixture.level, fixture.minutes, fixture.increment = 1,10,5
            fixture.mode = "rate"
            new(GUEST)
            error(GUEST, 3)
            calls = len(fixture.requests)
            new(SECOND)
            error(SECOND, 3)
            assert len(fixture.requests) == calls  # Cooldown blocks HTTP immediately.
            assert "/api/board/seek" not in fixture.requests
            assert not fixture.errors, fixture.errors
        finally:
            fixture.release_create.set()
            fixture.updates.put(None)
            if connection:
                connection.close()
            process.terminate()
            process.wait(timeout=5)
            httpd.shutdown()
            httpd.server_close()
            listener.close()
    print("PASS: AI-only guests, saved row reference, personal precedence, casual flags, "
          "explicit Human/AI, levels, Blitz/unlimited, shared lock, ongoing games, move/reply, resignation, cancellation races, "
          "revocation, HTTP failure and 429 cooldown")


if __name__ == "__main__":
    main()
