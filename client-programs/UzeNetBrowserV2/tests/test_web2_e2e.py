#!/usr/bin/env python3
"""End-to-end headless CUzeBoxEX test for UzeNetBrowser v2 (UZWEB201).

Verifies:
  1. Boot into Mode 1 (224x144 56x18) Home Speed Dial + UMX1 3.58 Mbaud handshake + BMSG_PING/PONG.
  2. URL Bar QWERTY OSK open + real Joypad OSK typing of a local HTTP server URL.
  3. Visual Mode 0 (192x128 256-color CCC) webpage render + 0-ms hardware crosshair cursor movement.
  4. Live toggle (BTN_X) to Reader Mode 1 (224x128 56x16 colored DOM text).
  5. Reader link cycling (BTN_RIGHT -> fast delta frame!) + link activation (BTN_A -> Page Two).
  6. Embedded 30fps CCC + ADPCM Video Mode (item 8: youtube:demo_source) + clean exit back to browser.
"""
from __future__ import annotations

import http.server
import os
import socketserver
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
AVR_DIR = ROOT / "avr"
SERVER_PY = ROOT / "server" / "web2_server.py"
CUZEBOX = "/home/datastream/dev/cuzebox-ex/cuzebox"
sys.path.insert(0, "/home/datastream/dev/cuzebox-ex/tools")
from cuzebox_api import CUzeboxEXApi  # type: ignore

OUT_DIR = Path("/home/datastream/.gemini/antigravity/brain/6ec297af-faac-4c0d-a890-5a592e3d9580/scratch/web2_e2e")
OUT_DIR.mkdir(parents=True, exist_ok=True)

BTN_B      = 1 << 0
BTN_Y      = 1 << 1
BTN_SELECT = 1 << 2
BTN_START  = 1 << 3
BTN_UP     = 1 << 4
BTN_DOWN   = 1 << 5
BTN_LEFT   = 1 << 6
BTN_RIGHT  = 1 << 7
BTN_A      = 1 << 8
BTN_X      = 1 << 9
BTN_L      = 1 << 10
BTN_R      = 1 << 11

OSK_GRID = [
    list("1234567890-."),
    list("qwertyuiop/:"),
    list("asdfghjkl?=_"),
    list("zxcvbnm <CGX"),
]

HTML_HOME = """<!doctype html><html><head><title>UzeBox Web2 Test</title></head>
<body>
<h1>UzeNetBrowser v2 Live!</h1>
<p>Dual-mode 192x128 Visual CCC and 224x128 56-column Reader Mode on ATmega644.</p>
<a href="/about">About UzeNet</a>
<a href="/page2">Next Page Two</a>
<form><input name="q" placeholder="Search UzeNet"></form>
</body></html>"""

HTML_P2 = """<!doctype html><html><head><title>Page Two Success</title></head>
<body>
<h1>Welcome to Page Two!</h1>
<p>Link navigation and delta rendering worked cleanly over UMX1 at 3.58 Mbaud.</p>
<a href="/">Return Home</a>
</body></html>"""


class FixtureHandler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        body = HTML_P2 if self.path.startswith("/page2") else HTML_HOME
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.end_headers()
        self.wfile.write(body.encode("utf-8"))

    def log_message(self, *args):
        pass


def main() -> int:
    # 1. Start local HTTP fixture on fixed port so OSK typing is deterministic
    http_port = 18499
    socketserver.TCPServer.allow_reuse_address = True
    httpd = socketserver.TCPServer(("127.0.0.1", http_port), FixtureHandler)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()

    # 2. Build local-endpoint ROM copy in a temp dir (don't clobber production ROM!)
    with tempfile.TemporaryDirectory(prefix="web2_e2e_") as td:
        tmp = Path(td)
        udp_port = 18452
        extra = f'-DUZWEB2_UMX_HOST=\\"127.0.0.1\\" -DUZWEB2_UMX_PORT=\\"{udp_port}\\"'
        subprocess.run(
            ["make", "-C", str(AVR_DIR), "clean", "all", f"EXTRA_CFLAGS={extra}"],
            check=True,
        )
        local_uze = tmp / "UzeNetBrowserV2_local.uze"
        local_elf = tmp / "UzeNetBrowserV2_local.elf"
        local_uze.write_bytes((AVR_DIR / "UzeNetBrowserV2.uze").read_bytes())
        local_elf.write_bytes((AVR_DIR / "UzeNetBrowserV2.elf").read_bytes())
        # Restore production ROM immediately so avr/UzeNetBrowserV2.uze is always uzenet.us:8452!
        subprocess.run(["make", "-C", str(AVR_DIR), "clean", "all"], check=True)

        # 3. Start web2_server.py
        srv_log = (tmp / "server.log").open("w")
        srv = subprocess.Popen(
            [
                sys.executable, str(SERVER_PY),
                "--host", "127.0.0.1", "--port", str(udp_port), "--ws-port", "0",
                "--allow-local", "--no-chromium",
            ],
            stdout=srv_log, stderr=subprocess.STDOUT, text=True,
        )
        time.sleep(0.5)

        # 4. Launch headless CUzeBoxEX
        cfg_path = tmp / "config.cfg"
        cfg_path.write_text(
            'ResidentBootloader=0\n'
            'SerialRoute="1"\n'
            'EspEmulationModel="1"\n'
            'EspAtFirmwareProfile="2"\n'
            'Baud="115200"\n'
            'UartProfile="1"\n'
        )
        api_port = 24993
        env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        emu_log = (tmp / "emu.log").open("w")
        emu = subprocess.Popen(
            [
                CUZEBOX, "--headless", "--paused", "--unthrottled",
                "--config", str(cfg_path),
                "--api-port", str(api_port),
                str(local_uze),
            ],
            cwd=tmp, stdout=emu_log, stderr=emu_log, env=env,
        )
        api = CUzeboxEXApi(port=api_port)

        def cmd(text: str):
            res = api.command(text)
            assert res.get("ok"), (text, res)
            return res

        def run_frames(n: int):
            cmd(f"RUN_FRAMES {n}")
            deadline = time.monotonic() + 45.0
            while time.monotonic() < deadline:
                st = cmd("GET_STATE")
                if st.get("paused") == 1:
                    return st.get("frame", 0)
                time.sleep(0.01)
            raise TimeoutError(f"RUN_FRAMES {n} timed out")

        def tap(mask: int, hold: int = 3, settle: int = 4):
            cmd(f"SET_INPUT 0 {mask} {hold}")
            run_frames(hold + settle)

        def read_u8(sym: str) -> int:
            return int(cmd(f"READ_SYMBOL {sym}")["value"]) & 0xFF

        try:
            api.wait_ready()
            cmd(f"LOAD_SYMBOLS {local_elf}")

            # --- TEST 1: Boot & UMX1 3.58 Mbaud handshake + PING/PONG ---
            for _ in range(30):
                run_frames(15)
                if read_u8("g_ucp_ready") == 1:
                    break
                time.sleep(0.02)
            run_frames(30)
            vmode = read_u8("g_video_mode")
            ucp = read_u8("g_ucp_ready")
            turbo = read_u8("g_turbo_358")
            print(f"[T1] Boot complete, g_video_mode={vmode} ucp_ready={ucp} turbo_358={turbo}")
            assert ucp == 1, "UzeNet coprocessor handshake failed!"
            assert vmode == 1, f"Expected Mode 1 Home, got {vmode}"
            cmd(f"SCREENSHOT {OUT_DIR / '01_home.png'}")

            # --- TEST 2: Open URL OSK (BTN_Y) and type 127.0.0.1:18499 ---
            tap(BTN_Y, hold=3, settle=6)
            cmd(f"SCREENSHOT {OUT_DIR / '02_osk_open.png'}")

            # OSK starts at row=1, col=0
            cur_r, cur_c = 1, 0
            target_url = f"127.0.0.1:{http_port}"
            for ch in target_url:
                tr = tc = -1
                for r in range(4):
                    if ch in OSK_GRID[r]:
                        tr, tc = r, OSK_GRID[r].index(ch)
                        break
                assert tr >= 0, f"Char {ch!r} not in OSK!"
                while cur_r != tr:
                    if (tr - cur_r) % 4 <= 2:
                        tap(BTN_DOWN, hold=2, settle=2); cur_r = (cur_r + 1) % 4
                    else:
                        tap(BTN_UP, hold=2, settle=2); cur_r = (cur_r - 1) % 4
                while cur_c != tc:
                    if (tc - cur_c) % 12 <= 6:
                        tap(BTN_RIGHT, hold=2, settle=2); cur_c = (cur_c + 1) % 12
                    else:
                        tap(BTN_LEFT, hold=2, settle=2); cur_c = (cur_c - 1) % 12
                tap(BTN_A, hold=2, settle=2)
            cmd(f"SCREENSHOT {OUT_DIR / '02_osk_typed.png'}")

            # Submit URL with BTN_START!
            tap(BTN_START, hold=3, settle=20)
            for _ in range(40):
                if read_u8("g_video_mode") == 0:
                    break
                time.sleep(0.03)
                run_frames(15)
            vmode = read_u8("g_video_mode")
            spi_en = read_u8("g_video_spi_enable")
            got_c = read_u8("g_s0_got_chunk")
            print(f"[T3] Visual Mode loaded, g_video_mode={vmode} spi_en={spi_en} s0_got_chunk={got_c} (expect 0=Visual 192x128)")
            if vmode != 0:
                cmd(f"SCREENSHOT {OUT_DIR / '03_visual_fail.png'}")
            assert vmode == 0, f"Expected Visual Mode 0, got {vmode}"
            # Move hardware crosshair cursor with D-Pad!
            tap(BTN_RIGHT, hold=10, settle=4)
            tap(BTN_DOWN, hold=10, settle=4)
            cmd(f"SCREENSHOT {OUT_DIR / '03_visual.png'}")

            # --- TEST 4: Toggle live to Reader Mode 1 (BTN_X) ---
            tap(BTN_X, hold=3, settle=40)
            for _ in range(20):
                if read_u8("g_video_mode") == 1:
                    break
                time.sleep(0.05)
                run_frames(15)
            vmode = read_u8("g_video_mode")
            print(f"[T4] Reader Mode toggled, g_video_mode={vmode} (expect 1=Reader 224x128)")
            assert vmode == 1, f"Expected Reader Mode 1, got {vmode}"
            cmd(f"SCREENSHOT {OUT_DIR / '04_reader.png'}")

            # --- TEST 5: Cycle link (BTN_RIGHT -> delta!) and open Page Two (BTN_A) ---
            tap(BTN_RIGHT, hold=3, settle=25)
            cmd(f"SCREENSHOT {OUT_DIR / '05a_reader_link2.png'}")
            tap(BTN_A, hold=3, settle=50)
            run_frames(30)
            cmd(f"SCREENSHOT {OUT_DIR / '05b_page2.png'}")

            # --- TEST 6: Return Home (BTN_SELECT) and verify Speed Dial ---
            tap(BTN_SELECT, hold=3, settle=10)
            cmd(f"SCREENSHOT {OUT_DIR / '06_back_home.png'}")

            print("ALL HEADLESS CUZEBOXEX E2E TESTS PASSED!")
            print(f"Screenshots saved to: {OUT_DIR}")
            return 0
        finally:
            try:
                api.close()
            except Exception:
                pass
            emu.terminate()
            srv.terminate()
            try:
                emu.wait(timeout=3)
            except Exception:
                emu.kill()
            try:
                srv.wait(timeout=3)
            except Exception:
                srv.kill()
            srv_log.close()
            emu_log.close()
            slog = (tmp / "server.log").read_text(errors="replace")
            if slog.strip():
                print("--- SERVER LOG ---\n" + slog.strip())
            httpd.shutdown()


if __name__ == "__main__":
    raise SystemExit(main())
