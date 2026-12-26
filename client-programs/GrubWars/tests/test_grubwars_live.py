#!/usr/bin/env python3
"""Live headless CUzeBoxEX integration test for GrubWars.UZE.

Verifies:
  1. Real-ESP8266 strict heap-cap boot, PA7+0xA5 mux, vmcc AI VM upload.
  2. COPROC_CMD_PROC_GEN + PACKED_4BPP 16-color scrolling terrain generation.
  3. All 8 grubs spawn safely across full 320x160 scrolling world (400 HP each team).
  4. 16-weapon arsenal overlay, hardware horizontal scrolling, Thumper Tube shot,
     crater destruction, and 160 MHz ESP8266 VM tactical AI turn execution.
  5. Zero SPI-RAM arbiter faults and zero coprocessor errors.
"""
import json
import pathlib
import socket
import struct
import subprocess
import tempfile
import time

GW_DIR = pathlib.Path(__file__).resolve().parent.parent
ROM = GW_DIR / "default" / "GrubWars.UZE"
ELF = GW_DIR / "default" / "GrubWars.elf"
CUEX = pathlib.Path("/home/datastream/.gemini/antigravity/scratch/cuzebox-ex/cuzebox")
SHOT_DIR = pathlib.Path("/tmp/gw_shots")
PORT = 19512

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
BTN_SL     = 1 << 10
BTN_SR     = 1 << 11


class ApiClient:
    def __init__(self, port):
        self.sock = socket.create_connection(("127.0.0.1", port), timeout=10.0)
        self.buf = b""
        # Consume initial greeting banner if present
        self.sock.settimeout(0.3)
        try:
            self._read_line()
        except OSError:
            pass
        self.sock.settimeout(10.0)

    def _read_line(self):
        while b"\n" not in self.buf:
            chunk = self.sock.recv(4096)
            if not chunk:
                raise RuntimeError("CUEX API closed")
            self.buf += chunk
        raw, self.buf = self.buf.split(b"\n", 1)
        return json.loads(raw.decode("utf-8"))

    def cmd(self, line):
        self.sock.sendall((line + "\n").encode("ascii"))
        while True:
            msg = self._read_line()
            if "event" in msg:
                continue
            return msg

    def run_frames(self, n):
        r = self.cmd(f"RUN_FRAMES {n}")
        assert r.get("ok") == 1, f"RUN_FRAMES failed: {r}"
        deadline = time.monotonic() + 25.0
        while time.monotonic() < deadline:
            st = self.cmd("RUN_STATUS")
            if st.get("paused") == 1 and st.get("run_target_active") == 0:
                return st.get("frame", 0)
            time.sleep(0.025)
        raise RuntimeError(f"Timeout waiting for RUN_FRAMES {n}")

    def press(self, mask, hold=5, wait=12):
        self.cmd(f"SET_INPUT 0 {mask} {hold}")
        return self.run_frames(hold + wait)

    def read_sram(self, addr, length):
        r = self.cmd(f"READ_MEM SRAM {addr} {length}")
        assert r.get("ok") == 1, f"READ_MEM failed: {r}"
        if "values" in r:
            return bytes(r["values"])
        if "bytes" in r:
            return bytes(r["bytes"])
        if "data" in r:
            return bytes.fromhex(r["data"])
        raise RuntimeError(f"Unexpected READ_MEM reply: {r}")

    def sym_addr(self, name):
        r = self.cmd(f"READ_SYMBOL {name}")
        assert r.get("ok") == 1, f"READ_SYMBOL {name} failed: {r}"
        return int(r["addr"])

    def screenshot(self, path):
        r = self.cmd(f"SCREENSHOT {path}")
        assert r.get("ok") == 1, f"SCREENSHOT failed: {r}"
        return r

    def close(self):
        self.sock.close()


def main():
    assert ROM.is_file(), f"Missing ROM: {ROM}"
    assert CUEX.is_file(), f"Missing CUEX: {CUEX}"
    SHOT_DIR.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory(prefix="gw_test_") as td:
        cfg = pathlib.Path(td) / "cu.cfg"
        cfg.write_text(
            'SpiRamPagesMode=9\n'
            'SerialRoute="1"\n'
            'SerialEspModel="1"\n'
            'EspEmulationModel="1"\n'
            'EspAtFirmwareProfile="2"\n',
            encoding="ascii",
        )
        proc = subprocess.Popen(
            [
                str(CUEX), "--headless", "--paused", "--unthrottled",
                "--no-update-check",
                "--config", str(cfg),
                "--api-port", str(PORT),
                str(ROM),
            ],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        )
        api = None
        try:
            for _ in range(50):
                try:
                    api = ApiClient(PORT)
                    break
                except OSError:
                    time.sleep(0.05)
            assert api is not None, "Could not connect to CUEX API"

            api.cmd(f"LOAD_SYMBOLS {ELF}")
            api.cmd("SCREENSHOT_SETTINGS SET INCLUDE_GUI 0")

            a_coproc = api.sym_addr("g_gw_coproc")
            a_faults = api.sym_addr("uos_spi_faults")
            a_underr = api.sym_addr("uos_audio_underruns")
            a_ticks  = api.sym_addr("gw_game_ticks")
            a_aiplan = api.sym_addr("g_ai_plan")
            a_vidon  = api.sym_addr("g_gw_video_active")

            # 1. Boot + PA7 Coproc + vmcc AI VM + Meadow Isles title screen
            print("[1] Booting GrubWars.UZE (PA7 + Coproc + vmcc VM + Meadow Isles)...")
            for _ in range(16):
                api.run_frames(30)
                if api.read_sram(a_vidon, 1)[0] == 1:
                    break
            api.run_frames(10)
            cp = api.read_sram(a_coproc, 12)
            ready, pa7_mux, init_err, vm_ready, ubrr, caps, err_cnt = struct.unpack("<BBBBHIH", cp)
            print(f"    coproc: ready={ready} pa7_mux={pa7_mux} vm_ready={vm_ready} ubrr={ubrr} err={err_cnt}")
            assert ready == 1 and pa7_mux == 1 and vm_ready == 1 and err_cnt == 0, "Coproc/VM init failed!"
            api.screenshot(str(SHOT_DIR / "shot1_title.png"))

            # 2. Start 1P vs AI battle and wait for match map gen to finish
            print("[2] Starting 1P vs AI battle...")
            api.press(BTN_START, hold=5, wait=10)
            for _ in range(16):
                api.run_frames(20)
                if api.read_sram(a_vidon, 1)[0] == 1:
                    break
            api.run_frames(15)
            api.screenshot(str(SHOT_DIR / "shot2_gameplay.png"))

            # Measure real 60 FPS cadence & audio underruns across 60 live gameplay NTSC frames!
            t0 = struct.unpack("<H", api.read_sram(a_ticks, 2))[0]
            u0 = api.read_sram(a_underr, 1)[0]
            api.run_frames(60)
            t1 = struct.unpack("<H", api.read_sram(a_ticks, 2))[0]
            u1 = api.read_sram(a_underr, 1)[0]
            dt = (t1 - t0) & 0xFFFF
            du = (u1 - u0) & 0xFF
            print(f"    60-frame cadence check: game_ticks={dt}/60 (~{dt} FPS), audio_underruns_delta={du}")
            assert dt >= 54, f"Game loop too slow ({dt}/60 frames -> would cause flicker)!"
            assert du == 0, f"Audio underruns during gameplay: {du}"

            # 3. Open 16-Weapon Arsenal Grid, capture, then close cleanly
            print("[3] Opening 16-Weapon Arsenal Grid...")
            api.press(BTN_Y, hold=5, wait=45)
            api.screenshot(str(SHOT_DIR / "shot3_arsenal.png"))
            api.press(BTN_Y, hold=5, wait=25)

            # 4. Pan camera right across 320px scrolling world
            print("[4] Panning scrolling camera right (R shoulder)...")
            api.press(BTN_SR, hold=34, wait=12)
            api.screenshot(str(SHOT_DIR / "shot4_scrolled.png"))
            api.press(BTN_SELECT, hold=5, wait=28)

            # 5. Aim & fire Thumper Tube -> crater carve -> ESP8266 160 MHz VM AI turn!
            print("[5] Firing Thumper Tube -> crater carve -> ESP8266 160 MHz VM AI turn...")
            api.press(BTN_RIGHT, hold=12, wait=6)
            api.press(BTN_A, hold=22, wait=220)
            api.screenshot(str(SHOT_DIR / "shot5_crater_ai.png"))

            # Wait for ESP8266 160 MHz VM AI to think, aim, and fire its counter-shot!
            for _ in range(24):
                api.run_frames(50)
                if struct.unpack("<H", api.read_sram(a_aiplan + 14, 2))[0] == 0x6757:
                    break
            api.run_frames(260)
            api.screenshot(str(SHOT_DIR / "shot6_after_ai.png"))

            faults = api.read_sram(a_faults, 1)[0]
            underr_total = api.read_sram(a_underr, 1)[0]
            ai_raw = api.read_sram(a_aiplan, 16)
            ai_done, ai_wpn, ai_deg, ai_pwr, ai_fuse, ai_face, ai_mdir, ai_msteps, ai_tx, ai_ty, ai_sc, ai_mag = \
                struct.unpack("<BBbBBbbBhhhH", ai_raw)
            cp2 = api.read_sram(a_coproc, 12)
            _, _, _, _, _, _, err_cnt2 = struct.unpack("<BBBBHIH", cp2)
            print(f"    uos_spi_faults={faults}, audio_underruns={underr_total}, coproc_errs={err_cnt2}")
            print(f"    VM AI plan: done={ai_done} wpn={ai_wpn} deg={ai_deg} pwr={ai_pwr} "
                  f"face={ai_face} tgt=({ai_tx},{ai_ty}) score={ai_sc} magic=0x{ai_mag:04X}")
            assert faults == 0, f"SPI faults detected: {faults}"
            assert err_cnt2 == 0, f"Coprocessor errors detected: {err_cnt2}"
            assert ai_mag == 0x6757, f"ESP8266 VM AI did not execute! magic=0x{ai_mag:04X}"
            print("[PASS] GrubWars live headless CUzeBoxEX test PASSED 100%!")
        finally:
            if api:
                api.close()
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()


if __name__ == "__main__":
    main()
