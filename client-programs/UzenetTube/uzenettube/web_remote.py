"""Zero-dependency companion Web Remote for UzenetTube (paste URLs / search from phone or PC)."""

from __future__ import annotations

import html
import threading
import urllib.parse
from dataclasses import dataclass, field
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


@dataclass
class RemoteState:
    lock: threading.Lock = field(default_factory=threading.Lock)
    connected_clients: int = 0
    current_source: str = ""
    current_pos_sec: float = 0.0
    streaming: bool = False
    pending_action: dict | None = None  # {"action": "play"|"stop"|"seek", ...}

    def enqueue(self, action: dict) -> None:
        with self.lock:
            self.pending_action = action

    def pop_action(self) -> dict | None:
        with self.lock:
            act = self.pending_action
            self.pending_action = None
            return act

    def snapshot(self) -> dict:
        with self.lock:
            return {
                "connected_clients": self.connected_clients,
                "current_source": self.current_source,
                "current_pos_sec": round(self.current_pos_sec, 1),
                "streaming": self.streaming,
            }


_PAGE_HTML = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>UzenetTube Remote</title>
<style>
  body { font-family: system-ui, sans-serif; background: #10131a; color: #e8edf5; max-width: 540px; margin: 24px auto; padding: 0 16px; }
  h1 { font-size: 1.4rem; color: #78f0a0; margin-bottom: 4px; }
  .card { background: #191e29; border: 1px solid #2b3345; border-radius: 10px; padding: 16px; margin: 14px 0; }
  label { display: block; font-size: 0.85rem; color: #9aa7bd; margin-bottom: 6px; }
  input[type=text], input[type=number] { width: 100%; box-sizing: border-box; padding: 10px; border-radius: 6px; border: 1px solid #344057; background: #0e1118; color: #fff; margin-bottom: 10px; }
  .row { display: flex; gap: 8px; flex-wrap: wrap; }
  button { flex: 1; padding: 10px 14px; border: none; border-radius: 6px; font-weight: 600; cursor: pointer; background: #38c172; color: #0b1410; }
  button.sec { background: #2d3748; color: #e2e8f0; }
  button.stop { background: #e05252; color: #fff; }
  .status { font-family: monospace; font-size: 0.88rem; color: #9ec5fe; }
</style>
</head>
<body>
  <h1>UzenetTube Remote</h1>
  <div class="card status">
    Clients: {clients} | Streaming: {streaming} | Pos: {pos}s<br>
    Now: {source}
  </div>
  <div class="card">
    <form method="post" action="/play">
      <label>YouTube URL, Video ID, or Server Video Path</label>
      <input type="text" name="source" placeholder="https://www.youtube.com/watch?v=... or out/demo_source.mp4" required>
      <div class="row">
        <div style="flex:1">
          <label>Target KB/s (24-38)</label>
          <input type="number" name="kbps" value="34" min="16" max="42">
        </div>
        <div style="flex:1">
          <label>Start (sec)</label>
          <input type="number" name="start" value="0" min="0" max="36000">
        </div>
      </div>
      <button type="submit">Play on Uzebox</button>
    </form>
  </div>
  <div class="card">
    <div class="row">
      <form method="post" action="/seek" style="flex:1"><input type="hidden" name="delta" value="-15"><button class="sec" type="submit">-15s</button></form>
      <form method="post" action="/seek" style="flex:1"><input type="hidden" name="delta" value="15"><button class="sec" type="submit">+15s</button></form>
      <form method="post" action="/stop" style="flex:1"><button class="stop" type="submit">Stop</button></form>
    </div>
  </div>
</body>
</html>
"""


def start_web_remote(state: RemoteState, host: str = "127.0.0.1", port: int = 8080) -> ThreadingHTTPServer:
    """Start companion HTTP remote in a background daemon thread."""

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, fmt: str, *args) -> None:
            pass

        def _send_html(self, body: str, code: int = 200) -> None:
            raw = body.encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(raw)))
            self.end_headers()
            self.wfile.write(raw)

        def _redirect_home(self) -> None:
            self.send_response(303)
            self.send_header("Location", "/")
            self.end_headers()

        def do_GET(self) -> None:
            snap = state.snapshot()
            if self.path == "/status":
                txt = (
                    f"clients={snap['connected_clients']}\n"
                    f"streaming={int(snap['streaming'])}\n"
                    f"pos={snap['current_pos_sec']}\n"
                    f"source={snap['current_source']}\n"
                ).encode("utf-8")
                self.send_response(200)
                self.send_header("Content-Type", "text/plain; charset=utf-8")
                self.send_header("Content-Length", str(len(txt)))
                self.end_headers()
                self.wfile.write(txt)
                return

            page = (
                _PAGE_HTML.replace("{clients}", str(snap["connected_clients"]))
                .replace("{streaming}", "YES" if snap["streaming"] else "IDLE")
                .replace("{pos}", str(snap["current_pos_sec"]))
                .replace("{source}", html.escape(snap["current_source"] or "(none)"))
            )
            self._send_html(page)

        def do_POST(self) -> None:
            length = int(self.headers.get("Content-Length", "0"))
            raw = self.rfile.read(min(length, 4096)).decode("utf-8", "replace")
            form = urllib.parse.parse_qs(raw)

            if self.path == "/play":
                src = form.get("source", [""])[0].strip()
                kbps = max(16, min(42, int(form.get("kbps", ["34"])[0] or "34")))
                start = max(0, int(form.get("start", ["0"])[0] or "0"))
                if src:
                    state.enqueue({"action": "play", "source": src, "target_kbps": kbps, "start_sec": start})
                self._redirect_home()
            elif self.path == "/seek":
                delta = int(form.get("delta", ["0"])[0] or "0")
                state.enqueue({"action": "seek", "delta_sec": delta})
                self._redirect_home()
            elif self.path == "/stop":
                state.enqueue({"action": "stop"})
                self._redirect_home()
            else:
                self._send_html("Not Found", code=404)

    srv = ThreadingHTTPServer((host, port), Handler)
    t = threading.Thread(target=srv.serve_forever, daemon=True)
    t.start()
    return srv
