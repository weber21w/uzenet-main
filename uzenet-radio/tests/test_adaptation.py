#!/usr/bin/env python3
"""Adaptive quality, resync header, and buffer-feedback regression."""

from pathlib import Path
import json
import socket
import struct
import subprocess
import time
import tempfile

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
    assert payload == bytes((ord("S"), code)) + text.encode(), payload


def le24(value: int) -> bytes:
    assert 0 <= value <= 0xFFFFFF
    return bytes((value & 0xFF, (value >> 8) & 0xFF, (value >> 16) & 0xFF))


def send_buffer(sock: socket.socket, uid: int, level: int,
                capacity: int = 128512, underruns: int = 0,
                drops: int = 0, flags: int = 1) -> None:
    payload = (bytes((ord("B"),)) + le24(level) + le24(capacity) +
               struct.pack("<HHB", underruns, drops, flags))
    assert len(payload) == 12
    send_frame(sock, uid, payload)



def send_obsolete_buffer(sock: socket.socket, uid: int, level: int) -> None:
    payload = bytes((ord("B"),)) + struct.pack("<HHHB", level, 0, 0, 1)
    assert len(payload) == 8
    send_frame(sock, uid, payload)


def negotiate(sock: socket.socket, uid: int) -> None:
    send_frame(sock, uid, b"Hello 5 03FF")
    got_uid, payload = receive_frame(sock)
    assert got_uid == uid
    assert payload == bytes((ord("V"), 5, 5, 144, 0xFF, 0x03, 1, 4)), payload


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uzenet-radio-adapt-") as tmp_name:
        tmp = Path(tmp_name)
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        port = listener.getsockname()[1]
        binary = tmp / "uzenet-radio-server"
        subprocess.run([
            "gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-pthread",
            "-DUZENET_RADIO_TEST_MODE=1", "-DFEEDBACK_TIMEOUT_MS=100", f"-DROOM_SVC_TCP_PORT={port}",
            f'-DFAVORITES_ROOT="{tmp / "favorites"}"', f'-DBUTTONS_ROOT="{tmp / "buttons"}"',
            f'-DSTATE_ROOT="{tmp / "state"}"',
            f'-DRADIO_STATUS_PATH="{tmp / "status.json"}"',
            f'-DPREFERENCES_ROOT="{tmp / "preferences"}"',
                f'-DLEGACY_SETTINGS_ROOT="{tmp / "legacy-settings"}"',
            f'-DTRACKS_ROOT="{tmp / "tracks"}"', "-o", str(binary),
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
        ], check=True)

        radio = subprocess.Popen([str(binary)], stdout=subprocess.PIPE,
                                 stderr=subprocess.STDOUT, text=True)
        listener.settimeout(5.0)
        conn, _ = listener.accept()
        conn.settimeout(5.0)
        uid = 7
        try:
            negotiate(conn, uid)
            send_frame(conn, uid, b"SetFrameSamples 64")
            expect_status(conn, uid, 0, "FRAME SIZE SET")
            send_frame(conn, uid, b"Quality")
            expect_status(conn, uid, 0, "QUALITY 1-BIT")

            # The unreleased 8-byte development report is no longer accepted.
            for _ in range(3):
                send_obsolete_buffer(conn, uid, 1572)
            send_frame(conn, uid, b"Quality")
            expect_status(conn, uid, 0, "QUALITY 1-BIT")

            # Three stable reports promote 1 -> 2. The 70,000-sample fill
            # proves that the 24-bit report is not truncated to 16 bits.
            send_buffer(conn, uid, 70000)
            send_buffer(conn, uid, 70000)
            send_buffer(conn, uid, 70000)
            expect_status(conn, uid, 2, "QUALITY 2-BIT")

            # Normal delivery jitter above the healthy reserve must not cause
            # a downgrade, including reports drained toward the clock target.
            send_buffer(conn, uid, 68000)
            send_frame(conn, uid, b"Quality")
            expect_status(conn, uid, 0, "QUALITY 2-BIT")
            # A depth change gets its remaining settling report, even with a
            # falling buffer above the low-water threshold.
            send_buffer(conn, uid, 30000)
            send_frame(conn, uid, b"Quality")
            expect_status(conn, uid, 0, "QUALITY 2-BIT")
            # Continued depletion after settling still steps down early.
            send_buffer(conn, uid, 28000)
            expect_status(conn, uid, 2, "QUALITY 1-BIT")

            # Two cooldown reports, then three stable reports promote 1 -> 2.
            for _ in range(5):
                send_buffer(conn, uid, 70000)
            expect_status(conn, uid, 2, "QUALITY 2-BIT")

            # Repeat the cooldown/stability window to promote 2 -> 3.
            for _ in range(5):
                send_buffer(conn, uid, 70000)
            expect_status(conn, uid, 2, "QUALITY 3-BIT")

            for fill in (48000, 45000, 48000, 45000, 48000):
                send_buffer(conn, uid, fill, capacity=3929344)
            expect_status(conn, uid, 2, "QUALITY 4-BIT")
            for fill in (45000, 48000, 45000, 48000):
                send_buffer(conn, uid, fill, capacity=3929344)
            send_frame(conn, uid, b"Quality")
            expect_status(conn, uid, 0, "QUALITY 4-BIT")

            # A critically low buffer immediately returns to the 1-bit floor.
            send_buffer(conn, uid, 100)
            expect_status(conn, uid, 2, "QUALITY 1-BIT")

            # Missing client telemetry also fails safe. Promote once, let the
            # test's shortened feedback timeout expire, then query the state.
            for _ in range(5):
                send_buffer(conn, uid, 70000)
            expect_status(conn, uid, 2, "QUALITY 2-BIT")
            time.sleep(0.15)
            send_frame(conn, uid, b"Quality")
            expect_status(conn, uid, 0, "QUALITY 1-BIT")

            # Fixed quality is honored by the next packet. The packet itself
            # carries depth, predictor, and slope, so the transition is explicit.
            send_frame(conn, uid, b"SetQuality 4")
            got_uid, settings = receive_frame(conn)
            assert got_uid == uid and settings == bytes((ord("P"), 6, 100, 0, 1, 1, 1)), settings
            expect_status(conn, uid, 0, "QUALITY 4-BIT FIXED")
            send_frame(conn, uid, b"Stream http://example.invalid/live")
            expect_status(conn, uid, 2, "CONNECTING")
            got_uid, station = receive_frame(conn)
            assert got_uid == uid and station == b"Nexample.invalid"
            got_uid, meta = receive_frame(conn)
            assert got_uid == uid and meta == b"M"
            got_uid, station = receive_frame(conn)
            assert got_uid == uid and station == b"NTEST STATION"
            got_uid, meta = receive_frame(conn)
            assert got_uid == uid and meta == b"MTEST STREAM"
            expect_status(conn, uid, 0, "PLAYING 4-BIT")
            got_uid, audio = receive_frame(conn)
            assert got_uid == uid and audio[0] == ord("A")
            assert audio[2] == 4, audio
            assert len(audio) == 5 + (64 * 4 + 7) // 8
            # Upper buffer flag bits carry AVR UART faults without changing
            # the playing/paused bits or the existing report length.
            send_buffer(conn, uid, 70000, flags=0xe9)
            deadline = time.monotonic() + 4
            while True:
                try:
                    snapshot = json.loads((tmp / "status.json").read_text())
                    session = next(s for s in snapshot["sessions"] if s["uid"] == uid)
                    if session.get("uart_faults") == 0xe8:
                        assert session["paused"] is False
                        break
                except (FileNotFoundError, json.JSONDecodeError, StopIteration):
                    pass
                assert time.monotonic() < deadline, "UART faults missing from server status"
                time.sleep(.05)
            send_frame(conn, uid, b"SetSampleRate Auto")
            got_uid, settings = receive_frame(conn)
            assert got_uid == uid and settings == bytes((ord("P"), 6, 100, 0, 1, 1, 0)), settings
            expect_status(conn, uid, 0, "SAMPLE RATE AUTO")
            for _ in range(4):
                send_buffer(conn, uid, 70000)
            send_buffer(conn, uid, 70001)
            def wait_rate(level, rate):
                deadline = time.monotonic() + 4
                while True:
                    snapshot = json.loads((tmp / "status.json").read_text())
                    session = next(s for s in snapshot["sessions"] if s["uid"] == uid)
                    if session["buffer_samples"] == level and session["sample_rate_policy"] == 0:
                        assert session["sample_rate"] == rate, session
                        return
                    assert time.monotonic() < deadline, (level, rate, session)
                    time.sleep(.05)
            wait_rate(70001, 31469)
            # A healthy reserve falling toward the target is not starvation.
            send_buffer(conn, uid, 68000)
            wait_rate(68000, 31469)
            # Actual depletion must still fall back promptly.
            send_buffer(conn, uid, 100)
            wait_rate(100, 15720)
            assert 2 <= audio[4] <= 127

            # Station and track information share the existing framed Radio
            # tunnel. A low-rate Info request refreshes both after any client
            # display reset without opening another TCP connection.
            send_frame(conn, uid, b"Info")
            got_uid, station = receive_frame(conn)
            assert got_uid == uid and station == b"NTEST STATION"
            got_uid, meta = receive_frame(conn)
            assert got_uid == uid and meta == b"MTEST STREAM"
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

    print("PASS: protocol-v5 128 KiB adaptation + packet resync header")


if __name__ == "__main__":
    main()
