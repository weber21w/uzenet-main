#!/usr/bin/env python3
"""Integration tests for server-side station playlist resolution."""

from __future__ import annotations

import contextlib
import http.server
import pathlib
import socketserver
import subprocess
import threading
import urllib.parse

ROOT = pathlib.Path(__file__).resolve().parents[1]
PROBE = ROOT / "tests" / "playlist_resolve_probe"


class PlaylistHandler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.0"

    def log_message(self, _format: str, *_args: object) -> None:
        return

    def send_body(self, content_type: str, body: bytes, status: int = 200) -> None:
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self) -> None:  # noqa: N802 - BaseHTTPRequestHandler API
        host = f"http://127.0.0.1:{self.server.server_address[1]}"
        path = urllib.parse.urlsplit(self.path).path
        if path == "/station.m3u":
            self.send_body(
                "audio/x-mpegurl",
                f"#EXTM3U\n#EXTINF:-1,Test Station\n{host}/stream\n".encode(),
            )
        elif path == "/station.pls":
            self.send_body(
                "audio/x-scpls",
                f"[playlist]\nNumberOfEntries=1\nFile1={host}/stream\n".encode(),
            )
        elif path == "/station.xspf":
            self.send_body(
                "application/xspf+xml",
                (
                    "<?xml version=\"1.0\"?><playlist><trackList><track>"
                    f"<location>{host}/stream?left=1&amp;right=2</location>"
                    "</track></trackList></playlist>"
                ).encode(),
            )
        elif path == "/nested.m3u":
            self.send_body("audio/x-mpegurl", f"{host}/station.pls\n".encode())
        elif path == "/hls.m3u":
            self.send_body(
                "application/vnd.apple.mpegurl",
                b"#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:6\n",
            )
        elif path == "/redirect.m3u":
            self.send_response(302)
            self.send_header("Location", "/stream")
            self.end_headers()
        elif path == "/stream":
            self.send_body("audio/mpeg", b"ID3" + bytes(64))
        elif path == "/bad.m3u":
            self.send_body("audio/x-mpegurl", b"#EXTM3U\nnot-a-url\n")
        else:
            self.send_error(404)


class ThreadingServer(socketserver.ThreadingMixIn, http.server.HTTPServer):
    daemon_threads = True


def build_probe() -> None:
    flags = subprocess.check_output(
        ["pkg-config", "--cflags", "libcurl"], text=True
    ).split()
    libs = subprocess.check_output(
        ["pkg-config", "--libs", "libcurl"], text=True
    ).split()
    subprocess.run(
        [
            "gcc",
            "-std=c11",
            "-Wall",
            "-Wextra",
            "-Werror",
            "-O2",
            "-DUZENET_RADIO_URL_POLICY_ALLOW_PRIVATE=1",
            *flags,
            "-o",
            str(PROBE),
            str(ROOT / "uzenet-radio-playlist.c"),
            str(ROOT / "uzenet-radio-playlist-fetch.c"),
            str(ROOT / "uzenet-radio-url-policy.c"),
            str(ROOT / "tests" / "playlist_resolve_probe.c"),
            *libs,
        ],
        check=True,
    )


def resolve(url: str, expected: str | None) -> None:
    result = subprocess.run(
        [str(PROBE), url], text=True, capture_output=True, check=False
    )
    if expected is None:
        assert result.returncode != 0, (url, result.stdout, result.stderr)
        return
    assert result.returncode == 0, (url, result.stdout, result.stderr)
    assert result.stdout.strip() == expected, (url, result.stdout, expected)


def main() -> None:
    build_probe()
    server = ThreadingServer(("127.0.0.1", 0), PlaylistHandler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    port = server.server_address[1]
    base = f"http://127.0.0.1:{port}"
    try:
        resolve(f"{base}/station.m3u", f"{base}/stream")
        resolve(f"{base}/station.pls", f"{base}/stream")
        resolve(
            f"{base}/station.xspf", f"{base}/stream?left=1&right=2"
        )
        resolve(f"{base}/nested.m3u", f"{base}/stream")
        resolve(f"{base}/hls.m3u", f"{base}/hls.m3u")
        resolve(f"{base}/redirect.m3u", f"{base}/stream")
        resolve(f"{base}/stream", f"{base}/stream")
        resolve(f"{base}/bad.m3u", None)
    finally:
        server.shutdown()
        server.server_close()
        thread.join(timeout=2)
        with contextlib.suppress(FileNotFoundError):
            PROBE.unlink()
    print("PASS: HTTP playlist fetch, redirect, nesting, HLS, and direct stream")


if __name__ == "__main__":
    main()
