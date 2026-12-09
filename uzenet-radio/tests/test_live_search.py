#!/usr/bin/env python3
"""Exercise the production Radio search worker against the live catalog."""

from __future__ import annotations

from pathlib import Path
import argparse
import shlex
import re
import socket
import struct
import subprocess
import tempfile
import time


ROOT = Path(__file__).resolve().parents[1]
TUNNEL = 1
UID = 7


def recv_exact(sock: socket.socket, size: int) -> bytes:
    data = bytearray()
    while len(data) < size:
        chunk = sock.recv(size - len(data))
        if not chunk:
            raise AssertionError("unexpected Radio EOF")
        data.extend(chunk)
    return bytes(data)


def send_frame(sock: socket.socket, payload: bytes) -> None:
    sock.sendall(struct.pack("!HBH", UID, TUNNEL, len(payload)) + payload)


def receive_frame(sock: socket.socket) -> bytes:
    uid, tunnel, size = struct.unpack("!HBH", recv_exact(sock, 5))
    assert uid == UID
    assert tunnel == TUNNEL
    return recv_exact(sock, size)


def negotiate(sock: socket.socket) -> None:
    send_frame(sock, b"Hello 5 03FF")
    payload = receive_frame(sock)
    assert payload == bytes((ord("V"), 5, 5, 144, 0xFF, 0x03, 1, 4)), payload


def build(binary: Path, port: int) -> None:
    packages = [
        "libavformat", "libavcodec", "libswresample", "libavutil", "libcurl"
    ]
    pkg_flags = shlex.split(
        subprocess.check_output(
            ["pkg-config", "--cflags", "--libs", *packages], text=True
        )
    )
    # Every runtime path stays private even when this test is run as root.
    private_paths = {
        'FAVORITES_ROOT':'favorites','BUTTONS_ROOT':'buttons','STATE_ROOT':'state',
        'PREFERENCES_ROOT':'preferences','LEGACY_SETTINGS_ROOT':'settings',
        'TRACKS_ROOT':'tracks','RADIO_STATUS_PATH':'status.json',
        'RADIO_CONTROL_PATH':'control.sock',
    }
    defines = [f'-D{key}="{binary.parent / leaf}"' for key,leaf in private_paths.items()]
    subprocess.run(
        [
            "gcc", "-std=c11", "-O2", "-Wall", "-Wextra",
            "-pthread", f"-DROOM_SVC_TCP_PORT={port}", *defines,
            "-o", str(binary),
            str(ROOT / "uzenet-radio-server.c"), str(ROOT.parent / "uzenet-audit/native.c"),
            str(ROOT / "uzenet-radio-protocol.c"), str(ROOT / "uzenet-radio-wallclock.c"), "-licui18n", "-licuuc", "-licudata",
            str(ROOT / "uzenet-radio-clock.c"),
            str(ROOT / "uzenet-radio-search.c"),
            str(ROOT / "uzenet-radio-defaults.c"),
            str(ROOT / "uzenet-radio-favorites.c"),
            str(ROOT / "uzenet-radio-buttons.c"),
            str(ROOT / "uzenet-radio-playlist.c"),
            str(ROOT / "uzenet-radio-playlist-fetch.c"),
            str(ROOT / "uzenet-radio-state.c"),
            str(ROOT / "uzenet-radio-manifest.c"),
            str(ROOT / "uzenet-radio-settings.c"),
            str(ROOT.parent / "uzenet-common" / "uzenet-preferences.c"),
            str(ROOT / "uzenet-radio-tracks.c"),
            str(ROOT / "uzenet-radio-metadata.c"),
            str(ROOT / "uzenet-radio-dsp.c"),
            str(ROOT / "uzenet-radio-health.c"),
                str(ROOT / "uzenet-radio-url-policy.c"),
            *pkg_flags, "-lm",
        ],
        check=True,
    )


def run_search(sock: socket.socket, query: str, timeout: float) -> list[str]:
    send_frame(sock, f"Search {query}".encode("utf-8"))
    results: dict[int, str] = {}
    expected_count: int | None = None
    searching_seen = False
    deadline = time.monotonic() + timeout

    while time.monotonic() < deadline:
        sock.settimeout(max(0.1, deadline - time.monotonic()))
        payload = receive_frame(sock)
        if len(payload) >= 2 and payload[0] == ord("S"):
            code = payload[1]
            text = payload[2:].decode("ascii", "replace")
            if text == "SEARCHING":
                searching_seen = True
            if code == 1:
                raise AssertionError(f"live search failed: {text}")
            if text == "SEARCH READY":
                break
            continue
        if len(payload) >= 2 and payload[0] == ord("R"):
            index = payload[1]
            name_bytes = payload[2:]
            assert len(name_bytes) <= 63
            assert all(0x20 <= value <= 0x7E for value in name_bytes)
            results[index] = name_bytes.decode("ascii")
        elif len(payload) == 2 and payload[0] == ord("L"):
            expected_count = payload[1]
    else:
        raise AssertionError("timed out waiting for SEARCH READY")

    assert searching_seen
    assert expected_count is not None
    assert 0 < expected_count <= 32
    assert sorted(results) == list(range(expected_count))
    ordered = [results[index] for index in range(expected_count)]
    assert all(re.match(r"^\[[+!?] (?:HTTP|HTTPS)(?: HLS)?(?: [^] ]+)?(?: [0-9]+K)?\] ", row)
               for row in ordered), ordered[:3]
    return ordered


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--query", default="synthwave")
    parser.add_argument("--timeout", type=float, default=30.0)
    return parser.parse_args()


def main() -> None:
    args = parse_args()
    with tempfile.TemporaryDirectory(prefix="uzenet-radio-live-search-") as name:
        tmp = Path(name)
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(5.0)
        build(tmp / "uzenet-radio-server", listener.getsockname()[1])

        radio = subprocess.Popen(
            [str(tmp / "uzenet-radio-server")],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )
        conn, _ = listener.accept()
        conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        try:
            negotiate(conn)
            stations = run_search(conn, args.query, args.timeout)
        finally:
            conn.close()
            listener.close()
            radio.terminate()
            try:
                output, _ = radio.communicate(timeout=3.0)
            except subprocess.TimeoutExpired:
                radio.kill()
                output, _ = radio.communicate(timeout=3.0)
            if radio.returncode not in (-9, 0):
                raise AssertionError(
                    f"Radio exited with {radio.returncode}:\n{output}"
                )

    print(
        f"PASS: production Radio worker returned {len(stations)} live "
        f"'{args.query}' stations"
    )
    for index, station in enumerate(stations[:5]):
        print(f"  {index:2d}: {station}")


if __name__ == "__main__":
    main()
