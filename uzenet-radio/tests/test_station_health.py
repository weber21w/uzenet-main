#!/usr/bin/env python3
"""Local, deterministic regression for the curated station health checker."""
from __future__ import annotations
import http.server
import json
import pathlib
import socketserver
import subprocess
import tempfile
import threading

ROOT = pathlib.Path(__file__).resolve().parents[1]

class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == "/station.m3u":
            body = f"#EXTM3U\nhttp://127.0.0.1:{self.server.server_address[1]}/stream\n".encode()
            ctype = "audio/x-mpegurl"
        elif self.path == "/stream":
            body = b"ID3" + bytes(range(32))
            ctype = "audio/mpeg"
        else:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)
    def log_message(self, *_args):
        pass

class Server(socketserver.TCPServer):
    allow_reuse_address = True

with Server(("127.0.0.1", 0), Handler) as server, tempfile.TemporaryDirectory() as td:
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    tmp = pathlib.Path(td)
    port = server.server_address[1]
    manifest = tmp / "stations.tsv"
    output = tmp / "health.json"
    summary = tmp / "health.tsv"
    manifest.write_text(
        f"playlist-test\tTest\tPlaylist Station\thttp://127.0.0.1:{port}/station.m3u|http://127.0.0.1:1/dead\n"
        f"Test\tFallback Station\thttp://127.0.0.1:1/dead|http://127.0.0.1:{port}/stream\n",
        encoding="utf-8",
    )
    subprocess.run([
        "python3", str(ROOT / "validate-stations.py"),
        "--manifest", str(manifest), "--output", str(output),
        "--timeout", "1", "--summary-output", str(summary), "--strict",
    ], check=True)
    report = json.loads(output.read_text(encoding="utf-8"))
    assert len(report["stations"]) == 2
    assert report["stations"][0]["healthy"] is True
    assert report["stations"][0]["preferred_endpoint"] == 0
    assert report["stations"][0]["endpoints"][0]["resolved"]["ok"] is True
    assert report["stations"][1]["healthy"] is True
    assert report["stations"][1]["preferred_endpoint"] == 1
    compact = summary.read_text(encoding="utf-8")
    assert "\t0\t2\t" in compact and "Playlist Station" in compact
    assert "\t1\t2\t" in compact and "Fallback Station" in compact
    server.shutdown()
print("PASS: curated station health playlist and fallback probing")
