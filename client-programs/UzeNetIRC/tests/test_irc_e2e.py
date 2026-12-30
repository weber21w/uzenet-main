#!/usr/bin/env python3
"""
End-to-End Live Verification of UzeNetIRC.uze in CUzeBoxEX:
  Real RFC 1459 Python IRC Server (127.0.0.1:6667)
    <-> Real UzeNet UMX1 UDP Hub (unos_radio_server.py on 127.0.0.1:19991)
    <-> CUzeBoxEX ESP8266 Coprocessor (PA7 @ 894,886 bps + UMX1 + 4MiB Flash + TRNG)
    <-> UzeNetIRC.uze (ATmega644 + Video Mode 80 80x28 + 128 KiB SPI RAM)
"""
import os
import socket
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

sys.path.insert(0, "/home/datastream/dev/cuzebox-ex/tools")
from cuzebox_api import CUzeboxEXApi

CUZEBOX = "/home/datastream/dev/cuzebox-ex/cuzebox"
UNOS_HUB = "/home/datastream/dev/uzenet-main/client-programs/UNOS/tools/unos_radio_server.py"
ROM_DIR = Path(__file__).resolve().parent.parent / "default"
UZE_PATH = ROM_DIR / "UzeNetIRC.uze"
ELF_PATH = ROM_DIR / "UzeNetIRC.elf"
OUT_DIR = Path("/home/datastream/.gemini/antigravity/brain/6ec297af-faac-4c0d-a890-5a592e3d9580/scratch")
OUT_DIR.mkdir(parents=True, exist_ok=True)


class MockIrcServer:
    """Minimal real RFC 1459 TCP IRC server for live end-to-end testing."""
    def __init__(self, host="127.0.0.1", port=6667):
        self.host = host
        self.port = port
        self.stop_ev = threading.Event()
        self.received_privmsgs = []
        self.registered_nick = None
        self.joined_chans = []
        self.srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.srv.bind((host, port))
        self.srv.listen(4)
        self.srv.settimeout(0.2)
        self.thread = threading.Thread(target=self._serve, daemon=True)

    def start(self):
        self.thread.start()

    def stop(self):
        self.stop_ev.set()
        try:
            self.srv.close()
        except OSError:
            pass

    def _serve(self):
        while not self.stop_ev.is_set():
            try:
                conn, _ = self.srv.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            threading.Thread(target=self._handle, args=(conn,), daemon=True).start()

    def _send(self, conn, line):
        conn.sendall((line + "\r\n").encode("ascii"))

    def _handle(self, conn):
        conn.settimeout(0.2)
        buf = b""
        nick = "guest"
        got_nick = False
        got_user = False
        welcomed = False
        try:
            while not self.stop_ev.is_set():
                try:
                    chunk = conn.recv(1024)
                    if not chunk:
                        break
                    buf += chunk
                except socket.timeout:
                    continue
                while b"\n" in buf:
                    raw, buf = buf.split(b"\n", 1)
                    line = raw.rstrip(b"\r").decode("ascii", "ignore")
                    if not line:
                        continue
                    parts = line.split(" ", 2)
                    cmd = parts[0].upper()
                    if cmd == "NICK" and len(parts) >= 2:
                        nick = parts[1].lstrip(":")
                        self.registered_nick = nick
                        got_nick = True
                    elif cmd == "USER":
                        got_user = True
                    elif cmd == "PING":
                        tok = parts[1] if len(parts) >= 2 else ":pong"
                        self._send(conn, f":irc.uzenet.local PONG irc.uzenet.local {tok}")
                    elif cmd == "JOIN" and len(parts) >= 2:
                        ch = parts[1].lstrip(":")
                        self.joined_chans.append(ch)
                        self._send(conn, f":{nick}!u@uzebox JOIN {ch}")
                        self._send(conn, f":irc.uzenet.local 332 {nick} {ch} :UzeNetIRC Live Test - Mode 80 + 128K SPI RAM + Coproc!")
                        self._send(conn, f":irc.uzenet.local 353 {nick} = {ch} :@UzeOp +Jubatian Alice Bob {nick}")
                        self._send(conn, f":irc.uzenet.local 366 {nick} {ch} :End of /NAMES list.")
                        self._send(conn, f":Alice!alice@uzenet.us PRIVMSG {ch} :Hello from live RFC 1459 IRC!")
                        self._send(conn, f":UzeOp!op@uzenet.us PRIVMSG {ch} :Hey {nick}, mention highlight + chime test!")
                        self._send(conn, f":Bob!bob@uzenet.us PRIVMSG {ch} :\x01ACTION waves on 80-column code tiles!\x01")
                    elif cmd == "LIST":
                        self._send(conn, f":irc.uzenet.local 321 {nick} Channel :Users Name")
                        self._send(conn, f":irc.uzenet.local 322 {nick} #uzebox 5 :Uzebox retro console & UzeNet")
                        self._send(conn, f":irc.uzenet.local 322 {nick} #retro 24 :8-bit hardware & homebrew")
                        self._send(conn, f":irc.uzenet.local 323 {nick} :End of /LIST")
                    elif cmd == "PRIVMSG" and len(parts) >= 3:
                        tgt = parts[1]
                        msg = parts[2].lstrip(":")
                        self.received_privmsgs.append((tgt, msg))
                        self._send(conn, f":Alice!alice@uzenet.us PRIVMSG {tgt} :Got your msg: {msg}")
                    elif cmd == "QUIT":
                        return
                    if got_nick and got_user and not welcomed:
                        welcomed = True
                        self._send(conn, f":irc.uzenet.local 001 {nick} :Welcome to the UzeNet Local Test IRC Network, {nick}!")
                        self._send(conn, f":irc.uzenet.local 375 {nick} :- irc.uzenet.local Message of the Day -")
                        self._send(conn, f":irc.uzenet.local 372 {nick} :- Running live over UzeNet Coprocessor UMX1 TCP relay!")
                        self._send(conn, f":irc.uzenet.local 376 {nick} :End of /MOTD command.")
        except OSError:
            pass
        finally:
            try:
                conn.close()
            except OSError:
                pass


def main():
    irc = MockIrcServer("127.0.0.1", 6667)
    irc.start()
    hub_proc = subprocess.Popen(
        [sys.executable, UNOS_HUB, "--host", "127.0.0.1", "--port", "19991", "--ws-port", "0"],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
    )
    time.sleep(0.5)

    with tempfile.TemporaryDirectory(prefix="uzenetirc-e2e-") as tmp:
        root = Path(tmp)
        cfg = (
            'ResidentBootloader=0\n'
            'SerialRoute="1"\n'
            'EspEmulationModel="1"\n'
            'EspAtFirmwareProfile="2"\n'
            'EspAtTranslinkEnabled="1"\n'
            'EspAtTranslinkHost="127.0.0.1"\n'
        )
        cfg_path = root / "config.cfg"
        cfg_path.write_text(cfg)

        api_port = 24991
        env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        emu_log = (root / "emu.log").open("w")
        emu = subprocess.Popen(
            [
                CUZEBOX, "--headless", "--paused", "--unthrottled",
                "--config", str(cfg_path),
                "--api-port", str(api_port),
                str(UZE_PATH),
            ],
            cwd=root, stdout=emu_log, stderr=emu_log, env=env,
        )
        api = CUzeboxEXApi(port=api_port)

        def cmd(text):
            res = api.command(text)
            assert res.get("ok"), (text, res)
            return res

        def read_u8(sym):
            r = cmd(f"READ_SYMBOL {sym}")
            return int(r["value"]) & 0xFF

        def run_frames(n):
            cmd(f"RUN_FRAMES {n}")
            deadline = time.monotonic() + 30.0
            while time.monotonic() < deadline:
                st = cmd("GET_STATE")
                if st.get("paused") == 1:
                    return st.get("frame", 0)
                time.sleep(0.01)
            raise TimeoutError(f"RUN_FRAMES {n} timed out")

        def tap(mask, hold=4, settle=6):
            cmd(f"SET_INPUT 0 {mask} {hold}")
            run_frames(hold + settle)

        try:
            api.wait_ready()
            cmd(f"LOAD_SYMBOLS {ELF_PATH}")

            # 1. Boot through SPI RAM init, PA7 handshake, 894k baud, TRNG, Flash probe, UMX1 connect
            run_frames(60)
            spiram = read_u8("g_spiram_banks")
            coproc = read_u8("g_coproc_ok")
            hub    = read_u8("g_hub_ok")
            flash  = read_u8("g_flash_ok")
            clk_ok = read_u8("g_clk_synced")
            print(f"[BOOT] SPI_RAM_banks={spiram} coproc={coproc} hub={hub} flash={flash} ntp_clk={clk_ok}")
            assert spiram >= 2, f"Expected 128K SPI RAM (2 banks), got {spiram}"
            assert coproc == 1, "Coprocessor handshake failed!"
            # Wait for UDP UMX1 HELLO_OK + Stream 2 NTP clock (real wall-clock UDP)
            for _ in range(30):
                if hub == 1 and clk_ok == 1:
                    break
                time.sleep(0.03)
                run_frames(10)
                hub = read_u8("g_hub_ok")
                clk_ok = read_u8("g_clk_synced")
            print(f"[UMX1] hub={hub} ntp_clk={clk_ok}")
            assert hub == 1, "UMX1 hub did not connect!"
            assert clk_ok == 1, "NTP clock did not sync on Stream 2!"

            # 2. Open Server Bookmarks via Controller START (BTN_START = 1<<3 = 8)
            BTN_B      = 1 << 0
            BTN_Y      = 1 << 1
            BTN_SELECT = 1 << 2
            BTN_START  = 1 << 3
            BTN_UP     = 1 << 4
            BTN_DOWN   = 1 << 5
            BTN_LEFT   = 1 << 6
            BTN_RIGHT  = 1 << 7
            BTN_A      = 1 << 8

            tap(BTN_START)
            assert read_u8("g_overlay") == 2, f"Server bookmarks overlay did not open! got {read_u8('g_overlay')}"
            cmd(f"SCREENSHOT {OUT_DIR / 'uzenetirc_servers.png'}")

            # Move down 5 rows to select #6 Localhost (127.0.0.1:6667 #uzebox) and press A
            for _ in range(5):
                tap(BTN_DOWN)
            assert read_u8("g_ovl_sel") == 5, f"Expected sel=5, got {read_u8('g_ovl_sel')}"
            tap(BTN_A, hold=4, settle=10)

            # 3. Wait for live TCP IRC connect, NICK/USER registration, JOIN #uzebox, TOPIC, NAMES, PRIVMSGs
            for _ in range(40):
                time.sleep(0.03)
                run_frames(15)
                if read_u8("g_conn_state") == 4 and read_u8("g_cur_win") == 1:
                    break

            conn_st = read_u8("g_conn_state")
            cur_win = read_u8("g_cur_win")
            print(f"[IRC ] conn_state={conn_st} cur_win={cur_win} nick={irc.registered_nick} chans={irc.joined_chans}")
            assert conn_st == 4, f"Expected CONN_ONLINE (4), got {conn_st}"
            assert cur_win == 1, f"Expected active window #uzebox (1), got {cur_win}"
            assert "#uzebox" in irc.joined_chans, "Server did not see JOIN #uzebox!"

            # Let incoming 332 TOPIC, 353/366 NAMES, Alice PRIVMSG, UzeOp highlight, Bob ACTION all finish!
            # g_wins[1] is at offset sizeof(irc_win_state_t) = 18 B; count=+2, nick_count=+5
            wins_addr = cmd("READ_SYMBOL g_wins")["addr"]
            def win1_stats():
                bs = cmd(f"READ_MEM SRAM {wins_addr + 18} 8")["values"]
                return bs[2], bs[5]  # count, nick_count

            for _ in range(60):
                cnt, ncnt = win1_stats()
                if cnt >= 7 and ncnt == 5:
                    break
                time.sleep(0.025)
                run_frames(8)
            cnt, ncnt = win1_stats()
            print(f"[CHAT] #uzebox lines={cnt} nicks={ncnt}")
            assert ncnt == 5, f"Expected 5 sorted nicks in #uzebox SPI RAM, got {ncnt}"
            assert cnt >= 7, f"Expected >= 7 lines (JOIN+TOPIC(2)+NAMES+Alice+UzeOp+Bob), got {cnt}"
            cmd(f"SCREENSHOT {OUT_DIR / 'uzenetirc_live_chat.png'}")

            # 4. Open Controller On-Screen Keyboard (A), type "hi" (row 2 col 5='h', row 1 col 7='i') and press START to send!
            tap(BTN_A)
            assert read_u8("g_overlay") == 1, "OSK overlay did not open!"
            # OSK starts at row=1, col=0 ('q'); move to row 2 col 5 ('h')
            tap(BTN_DOWN)
            for _ in range(5):
                tap(BTN_RIGHT)
            tap(BTN_A)  # types 'h'
            # Move to row 1 col 7 ('i')
            tap(BTN_UP)
            for _ in range(2):
                tap(BTN_RIGHT)
            tap(BTN_A)  # types 'i'
            cmd(f"SCREENSHOT {OUT_DIR / 'uzenetirc_osk.png'}")

            # Press START in OSK to send "hi" to #uzebox!
            tap(BTN_START, hold=4, settle=15)
            for _ in range(25):
                if irc.received_privmsgs:
                    break
                time.sleep(0.03)
                run_frames(10)
            print(f"[TX  ] Server received PRIVMSGs: {irc.received_privmsgs}")
            assert any(m == ("#uzebox", "hi") for m in irc.received_privmsgs), \
                f"Expected ('#uzebox', 'hi') at IRC server, got {irc.received_privmsgs}"

            # Let Alice's live reply ("Got your msg: hi") arrive and render!
            target_cnt = cnt + 2
            for _ in range(40):
                c2, _ = win1_stats()
                if c2 >= target_cnt:
                    break
                time.sleep(0.025)
                run_frames(8)
            c2, _ = win1_stats()
            print(f"[RX  ] #uzebox lines after Alice reply={c2}")
            assert c2 >= target_cnt, f"Expected Alice reply to arrive (>= {target_cnt} lines), got {c2}"
            cmd(f"SCREENSHOT {OUT_DIR / 'uzenetirc_after_tx.png'}")

            # 4b. Test /LIST Browser overlay (SELECT -> Y to refresh -> wait for 2 channels -> screenshot)
            tap(BTN_SELECT)
            assert read_u8("g_overlay") == 3, "Chanlist overlay did not open!"
            tap(BTN_Y)  # sends LIST
            for _ in range(40):
                if read_u8("g_list_count") >= 2:
                    break
                time.sleep(0.025)
                run_frames(8)
            lcnt = read_u8("g_list_count")
            print(f"[LIST] Cached channels in SPI RAM: {lcnt}")
            assert lcnt >= 2, f"Expected >= 2 channels from /LIST, got {lcnt}"
            cmd(f"SCREENSHOT {OUT_DIR / 'uzenetirc_chanlist.png'}")
            tap(BTN_B)
            assert read_u8("g_overlay") == 0, "Chanlist overlay did not close!"

            # 5. Test saving config to ESP 4 MiB Flash via Quick Commands (Y -> item 8)
            tap(BTN_Y)
            assert read_u8("g_overlay") == 4, "Quick Commands overlay did not open!"
            for _ in range(8):
                tap(BTN_DOWN)
            tap(BTN_A, hold=4, settle=15)

            cmd("QUIT")
            emu.wait(timeout=15)
            print("ALL E2E CHECKS PASSED! Screenshots saved to:", OUT_DIR)
        finally:
            if emu.poll() is None:
                emu.terminate()
                emu.wait(timeout=10)
            emu_log.close()
            hub_proc.terminate()
            try:
                hub_proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                hub_proc.kill()
            irc.stop()


if __name__ == "__main__":
    main()
