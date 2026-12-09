#!/usr/bin/env python3
"""Live Radio daemon session-capacity and idle-reclamation regression."""

from pathlib import Path
import json
import socket
import struct
import subprocess
import tempfile
import time


ROOT = Path(__file__).resolve().parents[1]
TUNNEL = 1


def recv_exact(sock: socket.socket, size: int) -> bytes:
    data = bytearray()
    while len(data) < size:
        chunk = sock.recv(size - len(data))
        if not chunk:
            raise AssertionError("unexpected Radio EOF")
        data.extend(chunk)
    return bytes(data)


def send_frame(sock: socket.socket, uid: int, payload: bytes) -> None:
    sock.sendall(struct.pack("!HBH", uid, TUNNEL, len(payload)) + payload)


def receive_frame(sock: socket.socket) -> tuple[int, bytes]:
    uid, tunnel, size = struct.unpack("!HBH", recv_exact(sock, 5))
    assert tunnel == TUNNEL
    return uid, recv_exact(sock, size)


def expect_status(sock: socket.socket, uid: int, code: int, text: str) -> None:
    got_uid, payload = receive_frame(sock)
    assert got_uid == uid
    assert payload == bytes((ord("S"), code)) + text.encode()


def negotiate(sock: socket.socket, uid: int) -> None:
    send_frame(sock, uid, b"Hello 5 03FF")
    got_uid, payload = receive_frame(sock)
    assert got_uid == uid
    assert payload == bytes((ord("V"), 5, 5, 144, 0xFF, 0x03, 1, 4)), payload


def wait_for_radio_status(path: Path, uid: int) -> dict:
    deadline = time.monotonic() + 3.0
    while time.monotonic() < deadline:
        try:
            value = json.loads(path.read_text())
        except (OSError, json.JSONDecodeError):
            time.sleep(0.03)
            continue
        if any(int(item.get("uid", -1)) == uid for item in value.get("sessions", [])):
            return value
        time.sleep(0.03)
    raise AssertionError("Radio dashboard status snapshot did not update")


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-radio-sessions-") as tmp_name:
        tmp = Path(tmp_name)
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        port = listener.getsockname()[1]
        binary = tmp / "uzenet-radio-server"
        control_path = tmp / "radio-control.sock"

        subprocess.run(
            [
                "gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                "-pthread", "-DUZENET_RADIO_TEST_MODE=1",
                f"-DROOM_SVC_TCP_PORT={port}",
                "-DSESSION_IDLE_RECLAIM_MS=1000",
                f'-DFAVORITES_ROOT="{tmp / "favorites"}"', f'-DBUTTONS_ROOT="{tmp / "buttons"}"',
                f'-DSTATE_ROOT="{tmp / "state"}"',
                f'-DPREFERENCES_ROOT="{tmp / "preferences"}"',
                f'-DLEGACY_SETTINGS_ROOT="{tmp / "legacy-settings"}"',
                f'-DTRACKS_ROOT="{tmp / "tracks"}"',
                f'-DRADIO_STATUS_PATH="{tmp / "radio-status.json"}"',
                f'-DRADIO_CONTROL_PATH="{control_path}"',
                f'-DRADIO_FW_DEBUG_DIRECTORY="{tmp / "fw-debug"}"',
                "-o", str(binary),
                str(ROOT / "uzenet-radio-server.c"), str(ROOT.parent / "uzenet-audit/native.c"),
                str(ROOT / "uzenet-radio-protocol.c"), str(ROOT / "uzenet-radio-wallclock.c"), "-licui18n", "-licuuc", "-licudata",
                str(ROOT / "uzenet-radio-search.c"),
                str(ROOT / "uzenet-radio-defaults.c"),
                str(ROOT / "uzenet-radio-favorites.c"),
                str(ROOT / "uzenet-radio-buttons.c"),
                str(ROOT / "uzenet-radio-playlist.c"),
            str(ROOT / "uzenet-radio-state.c"),
            str(ROOT / "uzenet-radio-manifest.c"),
            str(ROOT / "uzenet-radio-settings.c"),
            str(ROOT.parent / "uzenet-common" / "uzenet-preferences.c"),
            str(ROOT / "uzenet-radio-tracks.c"),
            str(ROOT / "uzenet-radio-metadata.c"),
            str(ROOT / "uzenet-radio-dsp.c"),
            str(ROOT / "uzenet-radio-health.c"),
                str(ROOT / "uzenet-radio-url-policy.c"),
            ],
            check=True,
        )

        radio = subprocess.Popen(
            [str(binary)],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )
        listener.settimeout(5.0)
        conn, _ = listener.accept()
        conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        conn.settimeout(5.0)
        try:
            debug=b"DBG\x01\x0a"+struct.pack('<6I',26748,4960,24000,10000,11000,225)
            send_frame(conn,1,debug) # Must be ignored before Hello.
            send_frame(conn,1,b"DBG\x01\xff"+bytes(24))
            time.sleep(.05)
            assert not (tmp/'fw-debug').exists()
            send_frame(conn, 1, b"Pause")
            expect_status(conn, 1, 1, "HELLO 5 REQUIRED")

            send_frame(conn, 1, b"Hello 4 03FF")
            hello_uid, hello = receive_frame(conn)
            assert hello_uid == 1
            assert hello == bytes((ord("V"), 5, 5, 144, 0xFF, 0x03, 1, 4))
            expect_status(conn, 1, 1, "PROTOCOL 5 REQUIRED")

            send_frame(conn, 1, b"Hello 5 0001")
            hello_uid, hello = receive_frame(conn)
            assert hello_uid == 1
            assert hello == bytes((ord("V"), 5, 5, 144, 0xFF, 0x03, 1, 4))
            expect_status(conn, 1, 1, "PROTOCOL 5 REQUIRED")

            send_frame(conn, 1, b"Hello 5 07FF")
            hello_uid, hello = receive_frame(conn)
            assert hello_uid == 1 and hello == bytes((ord("V"),5,5,144,255,7,1,4))
            send_frame(conn, 1, b"G\x3c")
            send_frame(conn, 1, b"G\xff") # rejected without breaking the session
            negotiate(conn, 1)
            send_frame(conn,1,debug)
            send_frame(conn,1,b"Ping")
            expect_status(conn,1,0,"PONG") # No telemetry reply/UI noise.
            rows=[json.loads(l) for l in (tmp/'fw-debug/firmware-current.jsonl').read_text().splitlines()]
            assert len(rows)==1 and rows[0]['uid']==1 and rows[0]['page']==10
            assert rows[0]['words']==[26748,4960,24000,10000,11000,225]
            send_frame(conn, 1, b"Time")
            clock_uid, clock = receive_frame(conn)
            assert clock_uid == 1 and len(clock) == 10 and clock[0] == ord('C')
            utc = int.from_bytes(clock[1:5], 'little')
            assert abs(utc-time.time()) < 3 and clock[5:7] == b'\0\0'
            assert tuple(clock[7:10]) == time.gmtime(utc)[3:6]
            send_frame(conn, 1, b"Time") # rate limited, next response must be PONG
            # Radio uses this exact round-trip to distinguish a dead station
            # worker from a dead Room/TLS/sidecar path before escalating recovery.
            send_frame(conn, 1, b"Ping")
            expect_status(conn, 1, 0, "PONG")

            for obsolete in (b"Meta", b"SetFrameLen 64", b"Play https://example.invalid/live"):
                send_frame(conn, 1, obsolete)
                expect_status(conn, 1, 1, "UNKNOWN COMMAND")
            send_frame(conn, 1, b"SetFrameSamples 64")
            expect_status(conn, 1, 0, "FRAME SIZE SET")

            for uid in range(2, 65):
                negotiate(conn, uid)
                send_frame(conn, uid, b"SetFrameSamples 64")
                expect_status(conn, uid, 0, "FRAME SIZE SET")

            send_frame(conn, 65, b"Hello 5 03FF")
            expect_status(conn, 65, 1, "TOO MANY SESSIONS")

            time.sleep(1.1)
            negotiate(conn, 65)
            send_frame(conn, 65, b"SetFrameSamples 64")
            expect_status(conn, 65, 0, "FRAME SIZE SET")

            send_frame(conn, 66, b"Pause")
            expect_status(conn, 66, 1, "HELLO 5 REQUIRED")

            dashboard = wait_for_radio_status(tmp / "radio-status.json", 65)
            assert dashboard["service"] == "radio" and dashboard["schema"] == 1
            assert dashboard["room_connected"] is True
            session = next(item for item in dashboard["sessions"] if item["uid"] == 65)
            assert session["protocol"] == 5 and session["protocol_ready"] is True

            deadline = time.time() + 3.0
            while not control_path.exists() and time.time() < deadline:
                time.sleep(0.02)
            assert control_path.exists()
            control = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            control.settimeout(2.0)
            control.connect(str(control_path))
            control.sendall(b"RESTART 65\n")
            assert control.recv(64) == b"ERROR NO ACTIVE SOURCE\n"
            control.close()
        finally:
            radio.terminate()
            conn.close()
            listener.close()
            try:
                output, _ = radio.communicate(timeout=3.0)
            except subprocess.TimeoutExpired:
                radio.kill()
                output, _ = radio.communicate(timeout=3.0)
            if radio.returncode not in (-9, 0):
                raise AssertionError(f"Radio exited with {radio.returncode}:\n{output}")

    print("PASS: protocol-v5 handshake + 64-session limit + idle reclaim")


if __name__ == "__main__":
    main()
