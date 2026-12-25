#!/usr/bin/env python3
"""UNOS Computer-Use & Hub MCP Server (Zero-dependency Python stdlib JSON-RPC 2.0 over stdio).

Allows ANY external AI agent (Antigravity, Claude Code, Codex, Cursor, etc.) to drive UNOS
and build/playtest real Uzebox games & UNOS apps from the inside via TWO live bridges:

  1. CUzeBoxEX Visual Computer-Use Bridge (headless cuzebox --api-port):
     - Start UNOS.UZE or any freshly compiled .UZE ROM headlessly
     - Capture real PNG screenshots returned directly as MCP image/png blocks
     - Inject joypad/input, step frames, hot-load ROMs, inspect CPU/ESP state

  2. Direct UNOS Hub WebSocket Bridge (wss://uzenet.us/unos-radio/ws or ws://127.0.0.1:8446):
     - Log into your UzeNet account (Stream 3 NetFS H:/ & S:/)
     - Open & drive ANY 80-column UNOS app (tui:uzeide, tui:freedos, tui:python, tui:books,
       tui:teletext, tui:mail, tui:bbs, tui:agent) with exact 80x23 screen capture (0 OCR!)
     - Send keystrokes, function keys (F1..F6), and mouse clicks
     - Compile real ATmega644 Mode 1 / Mode 3 .UZE ROMs locally or via UNOS Studio

Usage (MCP stdio config):
  python3 unos_mcp_server.py [--ws-url wss://uzenet.us/unos-radio/ws] [--cuzebox /path/to/cuzebox]
"""
from __future__ import annotations

import argparse
import base64
import hashlib
import json
import os
import pathlib
import secrets
import select
import socket
import ssl
import struct
import subprocess
import sys
import tempfile
import time
import urllib.parse


# =========================================================================
# Minimal Zero-Dependency RFC-6455 WebSocket Client for UNOS Hub Bridge
# =========================================================================
class UnosHubClient:
    """Connects directly to UNOS Hub WS (:8446 / wss://uzenet.us/unos-radio/ws)."""

    def __init__(self):
        self.sock: socket.socket | None = None
        self.s3_lines: list[str] = []
        self.t80_rows: list[str] = [""] * 23
        self.t80_cur = (0, 0)
        self.t80_state = 0
        self.t80_row = 0
        self.t80_len = 0
        self.t80_buf = bytearray()
        self.s4_text = bytearray()
        self.connected = False

    def close(self):
        if self.sock:
            try:
                self.sock.close()
            except OSError:
                pass
            self.sock = None
        self.connected = False

    def connect(self, ws_url: str) -> str:
        self.close()
        u = urllib.parse.urlparse(ws_url)
        use_tls = u.scheme == "wss"
        host = u.hostname or "127.0.0.1"
        port = u.port or (443 if use_tls else 80)
        path = u.path or "/"
        if u.query:
            path += "?" + u.query
        raw = socket.create_connection((host, port), timeout=6.0)
        if use_tls:
            ctx = ssl.create_default_context()
            raw = ctx.wrap_socket(raw, server_hostname=host)
        key = base64.b64encode(secrets.token_bytes(16)).decode("ascii")
        req = (
            f"GET {path} HTTP/1.1\r\nHost: {host}\r\nUpgrade: websocket\r\n"
            f"Connection: Upgrade\r\nSec-WebSocket-Key: {key}\r\n"
            f"Sec-WebSocket-Version: 13\r\n\r\n"
        ).encode("ascii")
        raw.sendall(req)
        resp = b""
        while b"\r\n\r\n" not in resp and len(resp) < 4096:
            ch = raw.recv(1024)
            if not ch:
                break
            resp += ch
        if b"101 " not in resp.split(b"\r\n", 1)[0]:
            raw.close()
            raise RuntimeError("WebSocket handshake failed: " + resp[:120].decode("latin1", "ignore"))
        raw.settimeout(0.15)
        self.sock = raw
        self.connected = True
        # Open Stream 3 (Web/NetFS=7) and Stream 4 (Apps/TUI=8)
        self._ws_send(bytes([1, 3, 7]))
        self._ws_send(bytes([1, 4, 8]))
        self.pump(0.25)
        return f"Connected to UNOS Hub {ws_url}"

    def _ws_send(self, payload: bytes):
        if not self.sock:
            raise RuntimeError("Not connected to UNOS Hub")
        mask = secrets.token_bytes(4)
        n = len(payload)
        if n < 126:
            hdr = struct.pack("!BB", 0x82, 0x80 | n)
        else:
            hdr = struct.pack("!BBH", 0x82, 0x80 | 126, n)
        masked = bytes(b ^ mask[i & 3] for i, b in enumerate(payload))
        self.sock.sendall(hdr + mask + masked)

    def _ws_recv_one(self) -> tuple[int, bytes] | None:
        if not self.sock:
            return None
        def _ex(n: int) -> bytes | None:
            buf = bytearray()
            while len(buf) < n:
                try:
                    c = self.sock.recv(n - len(buf))
                except socket.timeout:
                    return None if not buf else bytes(buf)
                if not c:
                    return None
                buf.extend(c)
            return bytes(buf)
        h = _ex(2)
        if not h or len(h) < 2:
            return None
        op = h[0] & 0x0F
        ln = h[1] & 0x7F
        if ln == 126:
            e = _ex(2)
            if not e:
                return None
            ln = struct.unpack("!H", e)[0]
        elif ln == 127:
            e = _ex(8)
            if not e:
                return None
            ln = struct.unpack("!Q", e)[0]
        data = _ex(ln) if ln else b""
        return op, (data or b"")

    def _parse_t80(self, data: bytes):
        for c in data:
            if self.t80_state == 0:
                if c == 1:
                    self.t80_rows = [""] * 23
                elif c == 2:
                    self.t80_state = 1
                elif c == 3:
                    self.t80_state = 3
                elif c == 4:
                    self.t80_state = 6
                elif c == 5:
                    self.t80_state = 8
            elif self.t80_state == 1:
                self.t80_state = 2
            elif self.t80_state == 2:
                self.t80_state = 0
            elif self.t80_state == 3:
                self.t80_row = c
                self.t80_state = 4
            elif self.t80_state == 4:
                self.t80_len = min(80, c)
                self.t80_buf.clear()
                if self.t80_len == 0:
                    if self.t80_row < 23:
                        self.t80_rows[self.t80_row] = ""
                    self.t80_state = 0
                else:
                    self.t80_state = 5
            elif self.t80_state == 5:
                self.t80_buf.append(c)
                if len(self.t80_buf) >= self.t80_len:
                    if self.t80_row < 23:
                        self.t80_rows[self.t80_row] = self.t80_buf.decode("ascii", "replace")
                    self.t80_state = 0
            elif self.t80_state == 6:
                self.t80_row = c
                self.t80_state = 7
            elif self.t80_state == 7:
                self.t80_cur = (self.t80_row, c)
                self.t80_state = 0
            elif self.t80_state == 8:
                self.t80_len = c
                self.t80_buf.clear()
                self.t80_state = 9 if c > 0 else 0
            elif self.t80_state == 9:
                self.t80_buf.append(c)
                if len(self.t80_buf) >= self.t80_len:
                    self.t80_state = 0

    def pump(self, max_wait: float = 1.5, idle_wait: float = 0.25):
        if not self.sock:
            return
        start = time.monotonic()
        last_rx = start
        s3_cur = bytearray()
        while (time.monotonic() - start) < max_wait:
            r, _, _ = select.select([self.sock], [], [], 0.04)
            if not r:
                if (time.monotonic() - last_rx) >= idle_wait:
                    break
                continue
            fr = self._ws_recv_one()
            if fr is None:
                break
            last_rx = time.monotonic()
            op, msg = fr
            if op == 0x09:
                self._ws_send(msg)
                continue
            if op != 0x02 or len(msg) < 3:
                continue
            sid, _ev, _fl = msg[0], msg[1], msg[2]
            pl = msg[3:]
            if sid == 3 and pl:
                if pl[0] in (ord("x"), ord("X")):
                    s3_cur.extend(pl[1:])
                    if pl[0] == ord("X"):
                        self.s3_lines.append(s3_cur.decode("ascii", "replace"))
                        s3_cur.clear()
                elif pl[0] == ord("E"):
                    self._ws_send(bytes([4, 3, 0, ord("A")]))
            elif sid == 4 and pl:
                if pl[0] == ord("D"):
                    self._ws_send(bytes([4, 4, 0, ord("A")]))
                    self._parse_t80(pl[1:])
                    self.s4_text.extend(pl[1:])

    def shell(self, cmd: str) -> str:
        self.s3_lines.clear()
        self._ws_send(bytes([4, 3, 0, ord("Q")]) + cmd.encode("ascii", "ignore")[:30])
        self.pump(0.6)
        return "\n".join(self.s3_lines) or "(no output)"

    def open_app(self, target: str) -> str:
        self.t80_rows = [""] * 23
        self.t80_state = 0
        self.s4_text.clear()
        self._ws_send(bytes([4, 4, 0, ord("O")]) + target.encode("ascii", "ignore"))
        self.pump(2.0, 0.30)
        return self.screen_text()

    def send_tui_keys(self, text: str = "", special: str = "") -> str:
        sp_map = {
            "ENTER": 0x0D, "ESC": 0x1B, "BKSP": 0x08, "TAB": 0x09,
            "UP": 0x1A, "DOWN": 0x1C, "LEFT": 0x1D, "RIGHT": 0x1E,
            "F1": 0x0E, "F2": 0x0F, "F3": 0x10, "F4": 0x11, "F5": 0x12, "F6": 0x13,
        }
        buf = bytearray()
        for ch in text:
            b = ord(ch)
            if 1 <= b <= 127:
                buf += bytes([ord("K"), b])
        if special and special.upper() in sp_map:
            buf += bytes([ord("K"), sp_map[special.upper()]])
        for off in range(0, len(buf), 26):
            self._ws_send(bytes([4, 4, 0, ord("D")]) + bytes(buf[off:off + 26]))
            self.pump(1.5, 0.15)
        self.pump(2.5, 0.35)
        return self.screen_text()

    def send_tui_click(self, row: int, col: int) -> str:
        self._ws_send(bytes([4, 4, 0, ord("D"), ord("M"), max(0, min(22, row)), max(0, min(79, col))]))
        self.pump(0.5)
        return self.screen_text()

    def screen_text(self) -> str:
        if any(r.strip() for r in self.t80_rows):
            return "\n".join(r.rstrip() for r in self.t80_rows)
        return self.s4_text.decode("ascii", "replace")


# =========================================================================
# CUzeBoxEX Headless Visual Computer-Use Bridge (api_server.c TCP API)
# =========================================================================
class CuzeboxController:
    """Drives a local headless CUzeBoxEX instance over its native TCP API."""

    def __init__(self, cuzebox_bin: str = ""):
        self.cuzebox_bin = cuzebox_bin or os.environ.get("CUZEBOX_BIN", "/home/datastream/dev/cuzebox-ex/cuzebox")
        self.proc: subprocess.Popen | None = None
        self.port: int = 19995

    def start(self, rom_path: str, api_port: int = 19995, headless: bool = True) -> str:
        self.stop()
        if not os.path.isfile(self.cuzebox_bin):
            raise FileNotFoundError(f"CUzeBoxEX binary not found: {self.cuzebox_bin}")
        if not os.path.isfile(rom_path):
            raise FileNotFoundError(f"ROM file not found: {rom_path}")
        self.port = int(api_port)
        cmd = [self.cuzebox_bin]
        if headless:
            cmd.append("--headless")
        cmd += ["--api-port", str(self.port), "--no-update-check", rom_path]
        self.proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(30):
            try:
                res = self.command("GET_STATE")
                if res:
                    return f"CUzeBoxEX started on port {self.port}: {res}"
            except OSError:
                time.sleep(0.1)
        raise RuntimeError("Timed out waiting for CUzeBoxEX API server")

    def command(self, line: str) -> str:
        with socket.create_connection(("127.0.0.1", self.port), timeout=5.0) as sk:
            sk.sendall((line.strip() + "\n").encode("ascii"))
            sk.settimeout(3.0)
            chunks = bytearray()
            while True:
                c = sk.recv(4096)
                if not c:
                    break
                chunks.extend(c)
                if b"\n" in chunks:
                    break
        return chunks.decode("utf-8", "replace").strip()

    def screenshot_png(self) -> bytes:
        with tempfile.NamedTemporaryFile(prefix="unos_mcp_", suffix=".png", delete=False) as tf:
            p = tf.name
        try:
            self.command(f"SCREENSHOT {p}")
            for _ in range(20):
                if os.path.isfile(p) and os.path.getsize(p) > 64:
                    return pathlib.Path(p).read_bytes()
                time.sleep(0.05)
            raise RuntimeError("CUzeBoxEX did not produce screenshot PNG")
        finally:
            try:
                os.unlink(p)
            except OSError:
                pass

    def stop(self):
        if self.proc is not None:
            try:
                self.command("QUIT")
            except Exception:
                pass
            try:
                self.proc.terminate()
                self.proc.wait(timeout=2.0)
            except Exception:
                try:
                    self.proc.kill()
                except Exception:
                    pass
            self.proc = None


# =========================================================================
# MCP Stdio JSON-RPC 2.0 Server (protocolVersion 2024-11-05)
# =========================================================================
TOOLS = [
    {"name": "unos_hub_connect", "description": "Connect to live UNOS Hub WebSocket and optionally sign in to H:/ drive.",
     "inputSchema": {"type": "object", "properties": {"ws_url": {"type": "string"}, "username": {"type": "string"}, "password": {"type": "string"}}}},
    {"name": "unos_shell", "description": "Execute a UNOS NetFS shell command on Stream 3 (ls, cat, pwd, quota, mkdir, etc.).",
     "inputSchema": {"type": "object", "properties": {"command": {"type": "string"}}, "required": ["command"]}},
    {"name": "unos_open_app", "description": "Open any Stream 4 UNOS app (tui:uzeide, tui:freedos, tui:python, tui:books, tui:teletext, tui:mail, tui:bbs, tui:agent) and return its 80x23 screen.",
     "inputSchema": {"type": "object", "properties": {"target": {"type": "string"}}, "required": ["target"]}},
    {"name": "unos_app_keys", "description": "Type text and/or send a special key (ENTER, ESC, UP, DOWN, LEFT, RIGHT, BKSP, TAB, F1..F6) to the active 80-col UNOS app and return updated screen.",
     "inputSchema": {"type": "object", "properties": {"text": {"type": "string"}, "special_key": {"type": "string"}}}},
    {"name": "unos_app_click", "description": "Click (row 0..22, col 0..79) inside the active 80-col UNOS app and return updated screen.",
     "inputSchema": {"type": "object", "properties": {"row": {"type": "integer"}, "col": {"type": "integer"}}, "required": ["row", "col"]}},
    {"name": "unos_app_screen", "description": "Read the current 80x23 UNOS TUI screen buffer without OCR.",
     "inputSchema": {"type": "object", "properties": {}}},
    {"name": "unos_emu_start", "description": "Start a headless CUzeBoxEX emulator running UNOS.UZE or any compiled .UZE ROM for visual computer-use and playtesting.",
     "inputSchema": {"type": "object", "properties": {"rom_path": {"type": "string"}, "api_port": {"type": "integer"}, "headless": {"type": "boolean"}}, "required": ["rom_path"]}},
    {"name": "unos_emu_screenshot", "description": "Capture a real PNG screenshot from the running CUzeBoxEX emulator (returned as an image block).",
     "inputSchema": {"type": "object", "properties": {}}},
    {"name": "unos_emu_step", "description": "Advance the running CUzeBoxEX emulator by N frames.",
     "inputSchema": {"type": "object", "properties": {"frames": {"type": "integer"}}}},
    {"name": "unos_emu_input", "description": "Set SNES joypad input on the running CUzeBoxEX emulator (e.g. 'P1 A', 'P1 LEFT', 'P1 NONE').",
     "inputSchema": {"type": "object", "properties": {"input_spec": {"type": "string"}}, "required": ["input_spec"]}},
    {"name": "unos_emu_load_rom", "description": "Hot-load a newly compiled .UZE game ROM into the running CUzeBoxEX emulator to playtest it.",
     "inputSchema": {"type": "object", "properties": {"rom_path": {"type": "string"}}, "required": ["rom_path"]}},
    {"name": "unos_emu_command", "description": "Send any raw command to the CUzeBoxEX TCP API server (GET_STATE, GET_ROM_INFO, RESET, ESP_STATUS, etc.).",
     "inputSchema": {"type": "object", "properties": {"cmd": {"type": "string"}}, "required": ["cmd"]}},
    {"name": "unos_emu_stop", "description": "Stop the running CUzeBoxEX emulator.",
     "inputSchema": {"type": "object", "properties": {}}},
]


def _reply(msg_id, result=None, error=None):
    obj = {"jsonrpc": "2.0", "id": msg_id}
    if error is not None:
        obj["error"] = error
    else:
        obj["result"] = result
    sys.stdout.write(json.dumps(obj) + "\n")
    sys.stdout.flush()


def main():
    ap = argparse.ArgumentParser(description="UNOS Computer-Use & Hub MCP Server")
    ap.add_argument("--ws-url", default="wss://uzenet.us/unos-radio/ws")
    ap.add_argument("--cuzebox", default=os.environ.get("CUZEBOX_BIN", "/home/datastream/dev/cuzebox-ex/cuzebox"))
    args = ap.parse_args()

    hub = UnosHubClient()
    emu = CuzeboxController(args.cuzebox)

    try:
        for line in sys.stdin:
            line = line.strip()
            if not line:
                continue
            try:
                req = json.loads(line)
            except Exception:
                continue
            mid = req.get("id")
            method = req.get("method", "")
            params = req.get("params") or {}

            if method == "initialize":
                _reply(mid, {
                    "protocolVersion": "2024-11-05",
                    "capabilities": {"tools": {}},
                    "serverInfo": {"name": "unos-mcp", "version": "1.0.0"},
                })
            elif method == "notifications/initialized":
                continue
            elif method == "tools/list":
                _reply(mid, {"tools": TOOLS})
            elif method == "tools/call":
                tname = params.get("name", "")
                targs = params.get("arguments") or {}
                try:
                    if tname == "unos_hub_connect":
                        msg = hub.connect(targs.get("ws_url") or args.ws_url)
                        if targs.get("username") and targs.get("password"):
                            msg += "\n" + hub.shell(f"login {targs['username']} {targs['password']}")
                        _reply(mid, {"content": [{"type": "text", "text": msg}]})
                    elif tname == "unos_shell":
                        _reply(mid, {"content": [{"type": "text", "text": hub.shell(str(targs.get("command", "")))}]})
                    elif tname == "unos_open_app":
                        _reply(mid, {"content": [{"type": "text", "text": hub.open_app(str(targs.get("target", "")))}]})
                    elif tname == "unos_app_keys":
                        _reply(mid, {"content": [{"type": "text", "text": hub.send_tui_keys(str(targs.get("text", "")), str(targs.get("special_key", "")))}]})
                    elif tname == "unos_app_click":
                        _reply(mid, {"content": [{"type": "text", "text": hub.send_tui_click(int(targs.get("row", 0)), int(targs.get("col", 0)))}]})
                    elif tname == "unos_app_screen":
                        _reply(mid, {"content": [{"type": "text", "text": hub.screen_text()}]})
                    elif tname == "unos_emu_start":
                        txt = emu.start(str(targs["rom_path"]), int(targs.get("api_port", 19995)), bool(targs.get("headless", True)))
                        _reply(mid, {"content": [{"type": "text", "text": txt}]})
                    elif tname == "unos_emu_screenshot":
                        png = emu.screenshot_png()
                        _reply(mid, {"content": [{"type": "image", "data": base64.b64encode(png).decode("ascii"), "mimeType": "image/png"}]})
                    elif tname == "unos_emu_step":
                        txt = emu.command(f"RUN_FRAMES {max(1, int(targs.get('frames', 30)))}")
                        _reply(mid, {"content": [{"type": "text", "text": txt}]})
                    elif tname == "unos_emu_input":
                        txt = emu.command(f"SET_INPUT {targs['input_spec']}")
                        _reply(mid, {"content": [{"type": "text", "text": txt}]})
                    elif tname == "unos_emu_load_rom":
                        txt = emu.command(f"LOAD_ROM {targs['rom_path']}")
                        _reply(mid, {"content": [{"type": "text", "text": txt}]})
                    elif tname == "unos_emu_command":
                        txt = emu.command(str(targs["cmd"]))
                        _reply(mid, {"content": [{"type": "text", "text": txt}]})
                    elif tname == "unos_emu_stop":
                        emu.stop()
                        _reply(mid, {"content": [{"type": "text", "text": "CUzeBoxEX stopped."}]})
                    else:
                        _reply(mid, error={"code": -32601, "message": f"Unknown tool {tname}"})
                except Exception as exc:
                    _reply(mid, {"content": [{"type": "text", "text": f"Error: {exc}"}], "isError": True})
            elif mid is not None:
                _reply(mid, error={"code": -32601, "message": f"Method not found: {method}"})
    finally:
        hub.close()
        emu.stop()


if __name__ == "__main__":
    main()
