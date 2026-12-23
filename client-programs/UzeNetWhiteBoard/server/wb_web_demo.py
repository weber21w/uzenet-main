#!/usr/bin/env python3
"""Local Web Emulator + Live Whiteboard/Voice Server (single port HTTP + WebSocket + UDP).

Serves the real CUzeboxEX WebAssembly emulator (uzenet-site/try/cuzebox-coproc-20261222g)
pre-loaded with UzeNetWhiteBoard.UZE and wired directly to the in-process WhiteboardHub
over /whiteboard/ws (and optionally UMX1 UDP 8449 for native CUzeBoxEX/hardware clients).

Open http://127.0.0.1:8787/ in two browser tabs to draw collaboratively and test voice chat!
"""
from __future__ import annotations

import argparse
import base64
import hashlib
import mimetypes
import pathlib
import select
import signal
import socket
import sys
import threading

HERE = pathlib.Path(__file__).resolve().parent
WB_ROOT = HERE.parent
REPO_ROOT = WB_ROOT.parent.parent
TRY_DIR = REPO_ROOT / "uzenet-site" / "try"
ROM_PATH = WB_ROOT / "default" / "UzeNetWhiteBoard.UZE"

sys.path.insert(0, str(HERE))
import wb_server as wb  # noqa: E402

WASM_JS = "cuzebox-coproc-20261222g.js"
WASM_BIN = "cuzebox-coproc-20261222g.wasm"

INDEX_HTML = f"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>UzeNetWhiteBoard — Web Emulator</title>
<style>
  :root {{ color-scheme: dark; }}
  body {{ margin:0; background:#14171f; color:#e9eef7; font:14px/1.45 system-ui,-apple-system,sans-serif; text-align:center; }}
  header {{ padding:10px 14px 6px; background:#1b202c; border-bottom:1px solid #2b3345; }}
  h1 {{ margin:0 0 4px; font-size:18px; color:#ffd866; }}
  .bar {{ display:flex; flex-wrap:wrap; gap:8px; justify-content:center; align-items:center; margin:6px 0; }}
  button, a.btn {{ background:#2a3347; color:#eef3fc; border:1px solid #41506e; border-radius:6px; padding:6px 12px; cursor:pointer; font:inherit; text-decoration:none; }}
  button:hover, a.btn:hover {{ background:#36435e; }}
  button.primary {{ background:#2266aa; border-color:#4499ee; }}
  #status {{ font-size:13px; color:#9cd1ff; min-height:1.3em; margin-top:4px; }}
  #netStatus {{ font-size:13px; color:#7ee787; min-height:1.3em; }}
  #screen {{ display:flex; justify-content:center; padding:10px; }}
  canvas {{ display:block; width:min(96vw, 720px); height:auto; image-rendering:pixelated; border:2px solid #2e384e; border-radius:6px; background:#000; }}
  #screen:fullscreen {{ display:flex; align-items:center; justify-content:center; background:#000; padding:0; }}
  #screen:fullscreen canvas {{ width:min(100vw, calc(100vh * 4 / 3)); border:none; }}
  footer {{ max-width:760px; margin:4px auto 16px; padding:0 12px; color:#aeb8cc; font-size:12.5px; }}
  kbd {{ background:#262d3d; border:1px solid #45516d; border-radius:4px; padding:1px 5px; font-family:ui-monospace,monospace; font-size:11.5px; color:#f4f7ff; }}
</style>
</head>
<body>
<header>
  <h1>UzeNetWhiteBoard — Live Web Emulator (16-Color Coprocessor + UMX1 Voice)</h1>
  <div class="bar">
    <button id="audioBtn" class="primary">Enable Audio</button>
    <button id="reloadBtn">Reload ROM</button>
    <button id="fsBtn">Fullscreen</button>
    <a class="btn" href="/" target="_blank" rel="noopener">Open 2nd Collaborator Tab</a>
  </div>
  <div id="status">Loading CUzeboxEX Coprocessor WebAssembly…</div>
  <div id="netStatus">Ready — click NT (top-right) or press Enter, then Connect Lobby!</div>
</header>
<div id="screen"><canvas id="canvas" oncontextmenu="event.preventDefault()" tabindex="0"></canvas></div>
<footer>
  <p>
    <strong>Controls:</strong>
    <kbd>Arrows</kbd> move cursor · <kbd>S</kbd> (A) draw / click · <kbd>A</kbd> (B) eraser / back ·
    <kbd>Q</kbd> (Y) cycle tool · <kbd>W</kbd> (X) cycle color · <kbd>Tab</kbd> (Select) brush/fill/stamp ·
    <kbd>Shift</kbd> (L/R) Push-to-Talk · <kbd>Enter</kbd> (Start) Network &amp; Rooms Menu.
    (Move mouse to the top of the canvas for MicroUI → Input to switch Port 1 to SNES Mouse!)
  </p>
  <p>
    <strong>Multiplayer test:</strong> Open a second tab, press <kbd>Enter</kbd> → <kbd>S</kbd> (Connect Lobby) in both tabs, and draw together or send a Voice Beep!
  </p>
</footer>
<script>
const statusEl = document.getElementById('status');
const netEl = document.getElementById('netStatus');
const canvas = document.getElementById('canvas');

let umxSocket = null;
let umxTxQueue = [];
let umxRxQueue = [];
let umxDrainTimer = null;

function drainUmxRx() {{
  if (!Module._web_umx_rx_buf || !Module._web_umx_rx_push) return;
  while (umxRxQueue.length) {{
    const frame = umxRxQueue[0];
    const payload = frame.subarray(3);
    if (payload.length) Module.HEAPU8.set(payload, Module._web_umx_rx_buf());
    if (!Module._web_umx_rx_push(frame[0], frame[1], frame[2], payload.length)) break;
    umxRxQueue.shift();
  }}
  if (umxRxQueue.length && !umxDrainTimer) {{
    umxDrainTimer = setTimeout(() => {{ umxDrainTimer = null; drainUmxRx(); }}, 16);
  }}
}}

function closeUmx(msg) {{
  umxTxQueue = [];
  umxRxQueue = [];
  if (umxDrainTimer) {{ clearTimeout(umxDrainTimer); umxDrainTimer = null; }}
  if (Module._web_umx_set_connected) Module._web_umx_set_connected(0);
  const old = umxSocket;
  umxSocket = null;
  if (old) {{ try {{ old.close(); }} catch (_) {{}} }}
  if (msg) netEl.textContent = msg;
}}

function openUmx() {{
  closeUmx();
  const proto = (location.protocol === 'https:') ? 'wss://' : 'ws://';
  const ws = new WebSocket(proto + location.host + '/whiteboard/ws');
  umxSocket = ws;
  ws.binaryType = 'arraybuffer';
  netEl.textContent = 'Connecting to UzeNetWhiteBoard hub (/whiteboard/ws)…';
  ws.onopen = () => {{
    if (umxSocket !== ws) return;
    if (Module._web_umx_set_connected) Module._web_umx_set_connected(1);
    while (umxTxQueue.length) ws.send(umxTxQueue.shift());
    netEl.textContent = 'Connected to UzeNetWhiteBoard Hub (UMX1 WebSocket — Stream 1 Draw + Stream 2 Voice).';
  }};
  ws.onmessage = ev => {{
    if (umxSocket !== ws || typeof ev.data === 'string') return;
    const bytes = new Uint8Array(ev.data);
    if (bytes.length < 3) return;
    umxRxQueue.push(bytes);
    if (umxRxQueue.length > 96) umxRxQueue.shift();
    drainUmxRx();
  }};
  ws.onclose = () => {{
    if (umxSocket !== ws) return;
    umxSocket = null;
    if (Module._web_umx_set_connected) Module._web_umx_set_connected(0);
    netEl.textContent = 'Disconnected from Whiteboard Hub (solo canvas stays active).';
  }};
  ws.onerror = () => {{
    if (umxSocket === ws) netEl.textContent = 'Whiteboard Hub WebSocket error.';
  }};
}}

async function loadWhiteboardRom() {{
  statusEl.textContent = 'Fetching UzeNetWhiteBoard.UZE…';
  try {{
    const resp = await fetch('/UzeNetWhiteBoard.UZE?t=' + Date.now(), {{ cache: 'no-store' }});
    if (!resp.ok) throw new Error('HTTP ' + resp.status);
    const bytes = new Uint8Array(await resp.arrayBuffer());
    const path = '/user/roms/UzeNetWhiteBoard.UZE';
    try {{ Module.FS.mkdir('/user'); }} catch (_) {{}}
    try {{ Module.FS.mkdir('/user/roms'); }} catch (_) {{}}
    Module.FS.writeFile(path, bytes);
    closeUmx();
    const ok = Module.ccall('mainui_load_rom_file', 'number', ['string'], [path]);
    if (Module._web_uart_unmux) Module._web_uart_unmux(1);
    statusEl.textContent = ok
      ? 'Running UzeNetWhiteBoard.UZE (' + bytes.length + ' B) — 16-color 4bpp Coprocessor GPU active!'
      : 'Failed to load UzeNetWhiteBoard.UZE';
    canvas.focus({{ preventScroll: true }});
  }} catch (err) {{
    statusEl.textContent = 'ROM load error: ' + err.message;
  }}
}}

var Module = {{
  canvas: canvas,
  print: console.log,
  printErr: console.error,
  onAbort: e => {{ statusEl.textContent = 'Emulator error: ' + e; }},
  uzenetUnmuxOpen: () => {{ openUmx(); }},
  uzenetUnmuxClose: () => {{ closeUmx('Closed Whiteboard Hub session.'); }},
  uzenetUmxTx: bytes => {{
    if (!umxSocket) openUmx();
    if (umxSocket && umxSocket.readyState === 1) umxSocket.send(bytes);
    else {{ umxTxQueue.push(bytes); if (umxTxQueue.length > 64) umxTxQueue.shift(); }}
  }},
  onRuntimeInitialized: () => {{
    Module.ready = true;
    loadWhiteboardRom();
  }}
}};

document.getElementById('audioBtn').onclick = async () => {{
  if (Module.SDL2 && Module.SDL2.audioContext) {{
    await Module.SDL2.audioContext.resume();
    statusEl.textContent = 'Audio enabled — ready for voice chat & UI chimes.';
  }}
  canvas.focus({{ preventScroll: true }});
}};
document.getElementById('reloadBtn').onclick = () => {{ if (Module.ready) loadWhiteboardRom(); }};
document.getElementById('fsBtn').onclick = async () => {{
  const scr = document.getElementById('screen');
  if (document.fullscreenElement) await document.exitFullscreen();
  else await scr.requestFullscreen();
  canvas.focus({{ preventScroll: true }});
}};
canvas.addEventListener('pointerdown', () => canvas.focus({{ preventScroll: true }}));
window.addEventListener('pagehide', () => closeUmx());
</script>
<script async src="/{WASM_JS}"></script>
</body>
</html>
"""


class CombinedWebServer:
    """Single-port HTTP static file server + RFC 6455 WebSocket bridge to WhiteboardHub."""

    def __init__(self, host: str, port: int, hub: wb.WhiteboardHub):
        self.host = host
        self.port = port
        self.hub = hub
        self.stop_ev = threading.Event()
        self.srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.srv.bind((host, port))
        self.srv.listen(64)
        self.srv.settimeout(0.5)

    def _send_http(self, conn: socket.socket, status: str, ctype: str, body: bytes):
        hdr = (
            f"HTTP/1.1 {status}\r\n"
            f"Content-Type: {ctype}\r\n"
            f"Content-Length: {len(body)}\r\n"
            f"Cache-Control: no-cache\r\n"
            f"Connection: close\r\n\r\n"
        ).encode("ascii")
        conn.sendall(hdr + body)

    def _handle_ws(self, conn: socket.socket, addr, ws_key: str):
        tx_lock = threading.Lock()

        def send_ev(sid: int, ev_type: int, flags: int, payload: bytes = b""):
            with tx_lock:
                try:
                    wb._ws_send_frame(conn, 0x02, bytes([sid, ev_type, flags]) + payload)
                except OSError:
                    pass

        accept = base64.b64encode(hashlib.sha1((ws_key + wb.WS_GUID).encode("ascii")).digest()).decode("ascii")
        conn.sendall(
            f"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
            f"Sec-WebSocket-Accept: {accept}\r\n\r\n".encode("ascii")
        )
        conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)

        client = self.hub.new_client(
            lambda sid, pl, unrel=False: send_ev(sid, wb.UMX_DATA, wb.UMX_FLAG_UNRELIABLE if unrel else 0, pl),
            f"web:{addr[0]}:{addr[1]}",
        )
        print(f"[WEB WS] connected {client.label} (uid={client.uid})", flush=True)
        try:
            while not self.stop_ev.is_set():
                rdy, _, _ = select.select([conn], [], [], 0.25)
                if not rdy:
                    continue
                conn.settimeout(5.0)
                fr = wb._ws_recv_frame(conn)
                if fr is None:
                    break
                op, msg = fr
                if op == 0x08:
                    break
                elif op == 0x09:
                    with tx_lock:
                        wb._ws_send_frame(conn, 0x0A, msg)
                elif op == 0x02 and len(msg) >= 2:
                    sub, sid = msg[0], msg[1]
                    if sub == 1:
                        if sid == wb.WB_STREAM_VOICE:
                            client.stream2_open = True
                        send_ev(sid, wb.UMX_OPEN_OK, wb.INIT_CREDITS)
                    elif sub in (2, 3):
                        if sid == wb.WB_STREAM_DRAW:
                            self.hub.disconnect(client)
                        elif sid == wb.WB_STREAM_VOICE:
                            client.stream2_open = False
                    elif sub == 4 and len(msg) >= 3:
                        if sid == wb.WB_STREAM_VOICE:
                            self.hub.handle_voice_payload(client, msg[3:])
                        else:
                            self.hub.handle_draw_payload(client, msg[3:])
        finally:
            self.hub.disconnect(client)
            print(f"[WEB WS] disconnected {client.label}", flush=True)

    def _handle_conn(self, conn: socket.socket, addr):
        try:
            conn.settimeout(5.0)
            req = b""
            while b"\r\n\r\n" not in req and len(req) < 8192:
                chunk = conn.recv(4096)
                if not chunk:
                    return
                req += chunk
            lines = req.decode("latin1", "ignore").split("\r\n")
            if not lines:
                return
            parts = lines[0].split(" ")
            if len(parts) < 2:
                return
            path = parts[1].split("?", 1)[0]
            headers = {}
            for ln in lines[1:]:
                if ":" in ln:
                    k, v = ln.split(":", 1)
                    headers[k.strip().lower()] = v.strip()

            if path == "/whiteboard/ws" and headers.get("upgrade", "").lower() == "websocket":
                ws_key = headers.get("sec-websocket-key", "")
                if ws_key:
                    self._handle_ws(conn, addr, ws_key)
                return

            if path in ("/", "/index.html"):
                self._send_http(conn, "200 OK", "text/html; charset=utf-8", INDEX_HTML.encode("utf-8"))
                return

            if path == "/UzeNetWhiteBoard.UZE" and ROM_PATH.is_file():
                self._send_http(conn, "200 OK", "application/octet-stream", ROM_PATH.read_bytes())
                return

            if path in (f"/{WASM_JS}", f"/{WASM_BIN}"):
                fp = TRY_DIR / path.lstrip("/")
                if fp.is_file():
                    ctype = "application/javascript; charset=utf-8" if path.endswith(".js") else "application/wasm"
                    self._send_http(conn, "200 OK", ctype, fp.read_bytes())
                    return

            self._send_http(conn, "404 Not Found", "text/plain", b"Not found\n")
        except Exception as exc:
            print(f"[WEB] {addr} error: {exc}", flush=True)
        finally:
            try:
                conn.close()
            except OSError:
                pass

    def serve_forever(self):
        print(f"[WEB] UzeNetWhiteBoard Web Emulator ready at http://{self.host}:{self.port}/", flush=True)
        while not self.stop_ev.is_set():
            try:
                conn, addr = self.srv.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            threading.Thread(target=self._handle_conn, args=(conn, addr), daemon=True).start()

    def close(self):
        self.stop_ev.set()
        try:
            self.srv.close()
        except OSError:
            pass


def main() -> int:
    ap = argparse.ArgumentParser(description="UzeNetWhiteBoard local web emulator + hub")
    ap.add_argument("--http-host", default="127.0.0.1")
    ap.add_argument("--http-port", type=int, default=8787)
    ap.add_argument("--udp-port", type=int, default=8449, help="UMX1 UDP port (0=disable)")
    ap.add_argument("--max-users", type=int, default=64)
    args = ap.parse_args()

    if not ROM_PATH.is_file():
        print(f"ERROR: ROM not found at {ROM_PATH}. Run: make -C default", file=sys.stderr)
        return 1
    if not (TRY_DIR / WASM_JS).is_file():
        print(f"ERROR: WASM build not found in {TRY_DIR}", file=sys.stderr)
        return 1

    hub = wb.WhiteboardHub(max_users=args.max_users)
    ticker = wb.TickWorker(hub)
    ticker.start()

    udp = wb.UmxUdpServer("0.0.0.0", args.udp_port, wb.DEFAULT_SID, wb.DEFAULT_KEY, hub) if args.udp_port > 0 else None
    web = CombinedWebServer(args.http_host, args.http_port, hub)

    def _sig(_s, _f):
        ticker.stop_ev.set()
        if udp:
            udp.close()
        web.close()

    signal.signal(signal.SIGINT, _sig)
    signal.signal(signal.SIGTERM, _sig)

    if udp:
        threading.Thread(target=udp.serve_forever, daemon=True).start()
    web.serve_forever()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
