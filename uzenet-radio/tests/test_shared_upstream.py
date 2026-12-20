#!/usr/bin/env python3
"""End-to-end verification of shared upstream radio hubs with real FFmpeg."""

from pathlib import Path
import http.server
import io
import json
import math
import socket
import struct
import subprocess
import tempfile
import threading
import time
import wave

ROOT = Path(__file__).resolve().parents[1]
TUNNEL = 1


def make_wav_bytes(seconds: int = 30, rate: int = 31469, freq: float = 440.0) -> bytes:
    buf = io.BytesIO()
    with wave.open(buf, "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(1)
        wav.setframerate(rate)
        one_sec = bytes(128 + int(60 * math.sin(2.0 * math.pi * freq * i / rate))
                        for i in range(rate))
        wav.writeframes(one_sec * seconds)
    return buf.getvalue()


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


class RoomReceiver:
    def __init__(self, sock: socket.socket) -> None:
        self.sock = sock
        self.lock = threading.Lock()
        self.cond = threading.Condition(self.lock)
        self.frames: dict[int, list[bytes]] = {}
        self.audio_count: dict[int, int] = {}
        self.audio_rate47: dict[int, int] = {}
        self.stopped = False
        self.thread = threading.Thread(target=self._run, daemon=True)
        self.thread.start()

    def _run(self) -> None:
        try:
            while True:
                header = recv_exact(self.sock, 5)
                uid, tunnel, size = struct.unpack("!HBH", header)
                assert tunnel == TUNNEL
                payload = recv_exact(self.sock, size)
                with self.cond:
                    self.frames.setdefault(uid, []).append(payload)
                    if payload and payload[0] == ord("A"):
                        self.audio_count[uid] = self.audio_count.get(uid, 0) + 1
                        if len(payload) >= 3 and (payload[2] & 0x40):
                            self.audio_rate47[uid] = self.audio_rate47.get(uid, 0) + 1
                    self.cond.notify_all()
        except (AssertionError, OSError):
            with self.cond:
                self.stopped = True
                self.cond.notify_all()

    def wait_for(self, uid: int, predicate, timeout: float = 8.0) -> bytes:
        deadline = time.monotonic() + timeout
        with self.cond:
            while True:
                q = self.frames.setdefault(uid, [])
                for i, p in enumerate(q):
                    if predicate(p):
                        return q.pop(i)
                rem = deadline - time.monotonic()
                if rem <= 0 or self.stopped:
                    raise AssertionError(
                        f"timed out waiting for uid={uid}; queued={q[:10]}"
                    )
                self.cond.wait(timeout=min(rem, 0.1))

    def wait_audio_at_least(self, uid: int, minimum: int, timeout: float = 8.0) -> int:
        with self.cond:
            deadline = time.monotonic() + timeout
            while self.audio_count.get(uid, 0) < minimum:
                rem = deadline - time.monotonic()
                if rem <= 0 or self.stopped:
                    raise AssertionError(
                        f"uid={uid} only got {self.audio_count.get(uid, 0)}/{minimum} audio packets"
                    )
                self.cond.wait(timeout=min(rem, 0.1))
            return self.audio_count.get(uid, 0)

    def wait_audio_delta(self, uid: int, delta: int, timeout: float = 8.0) -> int:
        with self.cond:
            start = self.audio_count.get(uid, 0)
            deadline = time.monotonic() + timeout
            while self.audio_count.get(uid, 0) - start < delta:
                rem = deadline - time.monotonic()
                if rem <= 0 or self.stopped:
                    raise AssertionError(
                        f"uid={uid} only got {self.audio_count.get(uid, 0) - start}/{delta} audio packets"
                    )
                self.cond.wait(timeout=min(rem, 0.1))
            return self.audio_count.get(uid, 0)


def send_credit_report(sock: socket.socket, uid: int, ack_samples: int,
                       level: int = 10000, capacity: int = 230016,
                       flags: int = 1) -> None:
    payload = (
        bytes((ord("B"),))
        + level.to_bytes(3, "little")
        + capacity.to_bytes(3, "little")
        + struct.pack("<HHBI", 0, 0, flags, ack_samples & 0xFFFFFFFF)
    )
    assert len(payload) == 16
    send_frame(sock, uid, payload)


def negotiate_legacy(sock: socket.socket, rx: RoomReceiver, uid: int) -> None:
    send_frame(sock, uid, b"Hello 5 03FF")
    p = rx.wait_for(uid, lambda m: m[:1] == b"V")
    assert p == bytes((ord("V"), 5, 5, 144, 0xFF, 0x03, 1, 4)), p


def negotiate_native47(sock: socket.socket, rx: RoomReceiver, uid: int) -> None:
    send_frame(sock, uid, b"Hello 5 FFFF")
    p = rx.wait_for(uid, lambda m: m[:1] == b"V")
    assert p[0] == ord("V") and p[1] == 5, p
    send_frame(sock, uid, b"Link 447443/PCM128")
    send_frame(sock, uid, b"Audio47")


def wait_status_json(path: Path, predicate, timeout: float = 6.0) -> dict:
    deadline = time.monotonic() + timeout
    last = None
    while time.monotonic() < deadline:
        try:
            last = json.loads(path.read_text())
            if predicate(last):
                return last
        except (OSError, json.JSONDecodeError):
            pass
        time.sleep(0.05)
    raise AssertionError(f"status JSON did not satisfy predicate; last={last}")


def main() -> None:
    wav_data = make_wav_bytes(seconds=30)
    wav_other = make_wav_bytes(seconds=30, freq=660.0)
    counts_lock = threading.Lock()
    counts = {"m3u": 0, "live": 0, "other": 0}

    class MediaHandler(http.server.BaseHTTPRequestHandler):
        def log_message(self, *args) -> None:
            pass

        def do_GET(self) -> None:
            port = self.server.server_port
            if self.path == "/zzap.m3u":
                with counts_lock:
                    counts["m3u"] += 1
                body = f"#EXTM3U\nhttp://127.0.0.1:{port}/live.wav\n".encode()
                self.send_response(200)
                self.send_header("Content-Type", "audio/x-mpegurl")
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)
            elif self.path == "/live.wav":
                with counts_lock:
                    counts["live"] += 1
                self.send_response(200)
                self.send_header("Content-Type", "audio/wav")
                self.send_header("Content-Length", str(len(wav_data)))
                self.end_headers()
                try:
                    self.wfile.write(wav_data)
                except (BrokenPipeError, ConnectionResetError):
                    pass
            elif self.path == "/other.wav":
                with counts_lock:
                    counts["other"] += 1
                self.send_response(200)
                self.send_header("Content-Type", "audio/wav")
                self.send_header("Content-Length", str(len(wav_other)))
                self.end_headers()
                try:
                    self.wfile.write(wav_other)
                except (BrokenPipeError, ConnectionResetError):
                    pass
            else:
                self.send_error(404)

    httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 0), MediaHandler)
    http_thread = threading.Thread(target=httpd.serve_forever, daemon=True)
    http_thread.start()
    http_port = httpd.server_port

    with tempfile.TemporaryDirectory(prefix="uzenet-radio-shared-") as tmp_name:
        tmp = Path(tmp_name)
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        room_port = listener.getsockname()[1]
        binary = tmp / "uzenet-radio-shared-test"
        status_path = tmp / "radio-status.json"
        control_path = tmp / "radio-control.sock"

        sources = [
            "uzenet-radio-server.c", "uzenet-radio-protocol.c",
            "uzenet-radio-clock.c", "uzenet-radio-wallclock.c",
            "uzenet-radio-search.c", "uzenet-radio-defaults.c",
            "uzenet-radio-favorites.c", "uzenet-radio-buttons.c",
            "uzenet-radio-playlist.c", "uzenet-radio-playlist-fetch.c",
            "uzenet-radio-state.c", "uzenet-radio-manifest.c",
            "uzenet-radio-settings.c", "uzenet-radio-tracks.c",
            "uzenet-radio-metadata.c", "uzenet-radio-dsp.c",
            "uzenet-radio-health.c", "uzenet-radio-url-policy.c",
            "../uzenet-common/uzenet-preferences.c",
            "../uzenet-audit/native.c",
        ]
        pkg = subprocess.check_output(
            ["pkg-config", "--cflags", "--libs",
             "libavformat", "libavcodec", "libswresample", "libavutil",
             "libcurl", "icu-i18n"],
            text=True,
        ).split()

        subprocess.run([
            "gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-pthread",
            "-DUZENET_RADIO_URL_POLICY_ALLOW_PRIVATE=1",
            "-DMAX_STREAM_WORKERS=1",
            f"-DROOM_SVC_TCP_PORT={room_port}",
            f'-DFAVORITES_ROOT="{tmp / "favorites"}"',
            f'-DBUTTONS_ROOT="{tmp / "buttons"}"',
            f'-DSTATE_ROOT="{tmp / "state"}"',
            f'-DPREFERENCES_ROOT="{tmp / "preferences"}"',
            f'-DLEGACY_SETTINGS_ROOT="{tmp / "legacy"}"',
            f'-DTRACKS_ROOT="{tmp / "tracks"}"',
            f'-DRADIO_STATUS_PATH="{status_path}"',
            f'-DRADIO_CONTROL_PATH="{control_path}"',
            "-o", str(binary),
            *[str(ROOT / s) for s in sources],
            *pkg, "-lm",
        ], check=True)

        proc = subprocess.Popen(
            [str(binary)], stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True,
        )
        listener.settimeout(5.0)
        conn, _ = listener.accept()
        conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        rx = RoomReceiver(conn)
        try:
            # 1. Multiple clients with mixed profiles share ONE upstream hub
            #    even when MAX_STREAM_WORKERS=1.
            negotiate_native47(conn, rx, 10)
            negotiate_legacy(conn, rx, 11)
            negotiate_native47(conn, rx, 12)
            negotiate_native47(conn, rx, 13)
            negotiate_native47(conn, rx, 14)
            negotiate_native47(conn, rx, 15)

            send_frame(conn, 12, b"SetVolume 60")
            rx.wait_for(12, lambda m: m[:2] == b"S\x00")
            send_frame(conn, 12, b"SetTone Warm")
            rx.wait_for(12, lambda m: m[:2] == b"S\x00")

            m3u_url = f"http://127.0.0.1:{http_port}/zzap.m3u"
            m3u_padded = f"  http://127.0.0.1:{http_port}/zzap.m3u  "
            live_url = f"http://127.0.0.1:{http_port}/live.wav"
            other_url = f"http://127.0.0.1:{http_port}/other.wav"

            send_frame(conn, 10, f"Stream {m3u_url}".encode())
            rx.wait_audio_at_least(10, 5)

            with counts_lock:
                assert counts["m3u"] == 1 and counts["live"] == 1, counts

            # Join with legacy client, DSP-customized Native47, padded URL,
            # and direct resolved URL — all must reuse the single upstream hub!
            send_frame(conn, 11, f"Stream {m3u_url}".encode())
            send_frame(conn, 12, f"Stream {m3u_url}".encode())
            send_frame(conn, 13, f"Stream {m3u_padded}".encode())
            send_frame(conn, 14, f"Stream {live_url}".encode())

            rx.wait_audio_at_least(11, 5)
            rx.wait_audio_at_least(12, 5)
            rx.wait_audio_at_least(13, 5)
            rx.wait_audio_at_least(14, 5)

            with counts_lock:
                assert counts["m3u"] == 1 and counts["live"] == 1, (
                    f"Expected 1 m3u + 1 live request for 5 shared clients, got {counts}"
                )

            with rx.lock:
                assert rx.audio_rate47.get(10, 0) >= 5
                assert rx.audio_rate47.get(12, 0) >= 5
                assert rx.audio_rate47.get(13, 0) >= 5
                assert rx.audio_rate47.get(14, 0) >= 5
                assert rx.audio_rate47.get(11, 0) == 0  # legacy 15.72kHz/31.47kHz
                uid10_audio = [p for p in rx.frames[10] if p[:1] == b"A"]
                uid12_audio = [p for p in rx.frames[12] if p[:1] == b"A"]
                assert uid10_audio and uid12_audio
                # Independent per-UID DSP (UID 12 has 60% volume + Warm tone).
                assert uid10_audio != uid12_audio

            # With MAX_STREAM_WORKERS=1, a distinct station must be rejected,
            # proving the cap bounds unique upstream stations, not shared listeners.
            send_frame(conn, 15, f"Stream {other_url}".encode())
            err = rx.wait_for(15, lambda m: m[:2] == b"S\x01")
            assert err == b"S\x01SERVER STREAM LIMIT", err

            status = wait_status_json(
                status_path,
                lambda d: d.get("upstream_streams") == 1 and d.get("stream_workers") == 5,
            )
            assert status["upstream_streams"] == 1 and status["stream_workers"] == 5

            # Grant fresh credit to Native47 clients so they can keep streaming.
            for uid in (10, 12, 13, 14):
                with rx.lock:
                    acked = rx.audio_count.get(uid, 0) * 240
                send_credit_report(conn, uid, acked)

            # 2. Pausing UID 10 must NOT stall UID 11..14.
            send_frame(conn, 10, b"Pause")
            rx.wait_for(10, lambda m: m == b"S\x00PAUSED")
            rx.wait_audio_delta(11, 5)
            rx.wait_audio_delta(14, 5)
            send_frame(conn, 10, b"Resume")
            rx.wait_for(10, lambda m: m == b"S\x00PLAYING")
            with rx.lock:
                acked10 = rx.audio_count.get(10, 0) * 240
            send_credit_report(conn, 10, acked10)
            rx.wait_audio_delta(10, 5)

            # 3. Stopping 4 of 5 listeners keeps the single upstream alive;
            #    stopping the last listener tears it down cleanly.
            for uid in (10, 11, 12, 13):
                send_frame(conn, uid, b"Stop")
                rx.wait_for(uid, lambda m: m == b"S\x03STOPPED")
            with rx.lock:
                acked14 = rx.audio_count.get(14, 0) * 240
            send_credit_report(conn, 14, acked14)
            rx.wait_audio_delta(14, 5)
            with counts_lock:
                assert counts["live"] == 1, counts

            send_frame(conn, 14, b"Stop")
            rx.wait_for(14, lambda m: m == b"S\x03STOPPED")
            wait_status_json(
                status_path,
                lambda d: d.get("upstream_streams") == 0 and d.get("stream_workers") == 0,
            )

            # 4. After teardown, opening another station succeeds on the freed slot.
            send_frame(conn, 15, f"Stream {other_url}".encode())
            rx.wait_audio_at_least(15, 5)
            with counts_lock:
                # Direct URLs do 1 SSRF/redirect preflight probe + 1 FFmpeg GET.
                assert counts["other"] in (1, 2), counts
            send_frame(conn, 15, b"Stop")
            rx.wait_for(15, lambda m: m == b"S\x03STOPPED")
            wait_status_json(
                status_path,
                lambda d: d.get("upstream_streams") == 0 and d.get("stream_workers") == 0,
            )
        finally:
            proc.terminate()
            conn.close()
            listener.close()
            try:
                out, _ = proc.communicate(timeout=3.0)
            except subprocess.TimeoutExpired:
                proc.kill()
                out, _ = proc.communicate(timeout=3.0)
            if proc.returncode not in (-9, 0):
                raise AssertionError(f"Radio exited with {proc.returncode}:\n{out}")

        # 5. Reverse-order redirect test (MAX_STREAM_WORKERS=2): direct URL opened
        #    first, then .m3u playlist resolves to same URL -> redirects to existing
        #    hub without a second upstream audio GET, and caches alias for client 3!
        listener2 = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener2.bind(("127.0.0.1", 0))
        listener2.listen(1)
        room_port2 = listener2.getsockname()[1]
        binary2 = tmp / "uzenet-radio-shared-redirect"
        status_path2 = tmp / "radio-status2.json"
        control_path2 = tmp / "radio-control2.sock"

        subprocess.run([
            "gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-pthread",
            "-DUZENET_RADIO_URL_POLICY_ALLOW_PRIVATE=1",
            "-DMAX_STREAM_WORKERS=2",
            f"-DROOM_SVC_TCP_PORT={room_port2}",
            f'-DFAVORITES_ROOT="{tmp / "favorites2"}"',
            f'-DBUTTONS_ROOT="{tmp / "buttons2"}"',
            f'-DSTATE_ROOT="{tmp / "state2"}"',
            f'-DPREFERENCES_ROOT="{tmp / "preferences2"}"',
            f'-DLEGACY_SETTINGS_ROOT="{tmp / "legacy2"}"',
            f'-DTRACKS_ROOT="{tmp / "tracks2"}"',
            f'-DRADIO_STATUS_PATH="{status_path2}"',
            f'-DRADIO_CONTROL_PATH="{control_path2}"',
            "-o", str(binary2),
            *[str(ROOT / s) for s in sources],
            *pkg, "-lm",
        ], check=True)

        proc2 = subprocess.Popen(
            [str(binary2)], stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True,
        )
        listener2.settimeout(5.0)
        conn2, _ = listener2.accept()
        conn2.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        rx2 = RoomReceiver(conn2)
        try:
            with counts_lock:
                counts["m3u"] = 0
                counts["live"] = 0

            negotiate_native47(conn2, rx2, 20)
            negotiate_native47(conn2, rx2, 21)
            negotiate_native47(conn2, rx2, 22)

            send_frame(conn2, 20, f"Stream {live_url}".encode())
            rx2.wait_audio_at_least(20, 5)
            with counts_lock:
                live_after_first = counts["live"]
                assert live_after_first in (1, 2) and counts["m3u"] == 0, counts

            # UID 21 opens .m3u -> fetches playlist once, resolves to live.wav,
            # redirects to UID 20's existing hub without a 2nd live.wav fetch!
            send_frame(conn2, 21, f"Stream {m3u_url}".encode())
            rx2.wait_audio_at_least(21, 5)
            with counts_lock:
                assert counts["m3u"] == 1 and counts["live"] == live_after_first, counts

            # UID 22 opens .m3u -> hits alias cache directly -> NO extra m3u fetch!
            send_frame(conn2, 22, f"Stream {m3u_url}".encode())
            rx2.wait_audio_at_least(22, 5)
            with counts_lock:
                assert counts["m3u"] == 1 and counts["live"] == live_after_first, counts

            wait_status_json(
                status_path2,
                lambda d: d.get("upstream_streams") == 1 and d.get("stream_workers") == 3,
            )

            for uid in (20, 21, 22):
                send_frame(conn2, uid, b"Stop")
                rx2.wait_for(uid, lambda m: m == b"S\x03STOPPED")
            wait_status_json(
                status_path2,
                lambda d: d.get("upstream_streams") == 0 and d.get("stream_workers") == 0,
            )
        finally:
            proc2.terminate()
            conn2.close()
            listener2.close()
            try:
                out2, _ = proc2.communicate(timeout=3.0)
            except subprocess.TimeoutExpired:
                proc2.kill()
                out2, _ = proc2.communicate(timeout=3.0)
            if proc2.returncode not in (-9, 0):
                raise AssertionError(f"Radio2 exited with {proc2.returncode}:\n{out2}")

    httpd.shutdown()
    httpd.server_close()
    http_thread.join(timeout=2.0)
    print("PASS: shared upstream radio hub (5 mixed clients = 1 upstream, pause isolation, limit, teardown, .m3u->direct redirect & alias cache)")


if __name__ == "__main__":
    main()
