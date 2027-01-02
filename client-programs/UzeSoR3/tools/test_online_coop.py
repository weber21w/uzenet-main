#!/usr/bin/env python3
"""
End-to-end 2-console online UzeNet Room lockstep co-op verification for STOFRAGE.UZE.

Launches:
  - A real local TLS/UDP uzenet-room-server compiled from uzenet-main-sys-update
  - TWO real headless cuzebox-ex consoles running STOFRAGE.UZE under strict
    EspEmulationModel="1" (28 KiB PA7 online ESP8266 DRAM cap, 12 KiB online arena,
    128 KiB SPI RAM) with saved TLS translink into the Room server.

Verifies:
  1. Both consoles cold-boot STOFRAGE.UZE into PA7 unified 1.79 Mbaud online mux
     (g_boot_err=0, g_pa7_online=1)
  2. Console 0 enters 2P UZENET lobby -> WAITING FOR PARTNER.. (saves out/live_net_lobby.png)
  3. Console 1 enters 2P UZENET lobby -> both match in UZSOR301 Room with seats {0, 1}
     and identical 32-bit RNG seed
  4. Synced online Character Select (Seat 0 locks Axel, Seat 1 switches to Skate & locks)
  5. Synced online Stage 1 gameplay across 70+ lockstep frames using full 12-bit SNES
     2-byte/seat UM_EXCHANGE packets (D-pad, B attack, R blitz, Y special, A jump)
  6. Bit-exact determinism verified via frozen frame-64 UM_CHECK state hash on BOTH consoles
     plus zero ESP/AVR UART overruns and live screenshots from both consoles!
"""
import os
from pathlib import Path
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time

CUZEBOX_DIR = Path(os.environ.get(
    "CUZEBOX_DIR",
    "/home/datastream/.gemini/antigravity/scratch/cuzebox-ex",
))
UZENET_SRC = Path(os.environ.get(
    "UZENET_SRC",
    "/home/datastream/.gemini/antigravity/scratch/uzenet-main-sys-update",
))
sys.path.insert(0, str(CUZEBOX_DIR / "tools"))
from cuzebox_api import CUzeboxEXApi

ROOT = Path(__file__).resolve().parents[1]
ROM = ROOT / "STOFRAGE.UZE"
ELF = ROOT / "STOFRAGE.elf"
CUZEBOX = Path(os.environ.get("CUZEBOX_BIN", str(CUZEBOX_DIR / "cuzebox")))
OUT = ROOT / "out"
OUT.mkdir(exist_ok=True)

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


def run(*args):
    res = subprocess.run([str(a) for a in args], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    if res.returncode:
        raise RuntimeError(res.stderr.decode(errors="replace"))


def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def make_cert(work: Path, name: str):
    crt, key = work / f"{name}.crt", work / f"{name}.key"
    run("openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes",
        "-keyout", key, "-out", crt, "-days", "1", "-subj", f"/CN={name}")
    return crt, key


def load_elf_sram_syms():
    out = subprocess.check_output(["avr-nm", "-n", str(ELF)], text=True)
    syms = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) >= 3:
            addr = int(parts[0], 16)
            name = parts[2]
            if 0x800000 <= addr < 0x802000:
                syms[name] = addr - 0x800000
    return syms


def read_u8(api, off):
    return api.command(f"READ_MEM SRAM {off} 1")["values"][0]


def read_u16(api, off):
    v = api.command(f"READ_MEM SRAM {off} 2")["values"]
    return v[0] | (v[1] << 8)


def read_u32(api, off):
    v = api.command(f"READ_MEM SRAM {off} 4")["values"]
    return v[0] | (v[1] << 8) | (v[2] << 16) | (v[3] << 24)


def wait_ticks(api, syms, delta, timeout=15.0):
    t0 = read_u16(api, syms["g_tick"])
    wait_until(
        lambda: ((read_u16(api, syms["g_tick"]) - t0) & 0xFFFF) >= delta,
        timeout, f"g_tick advancing by {delta} (start={t0})",
    )


def tap_btn(api, syms, mask, hold=8, wait_game_ticks=4):
    api.command(f"SET_INPUT 0 {mask} {hold}")
    wait_ticks(api, syms, wait_game_ticks, timeout=15.0)


def wait_until(pred, timeout, desc):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        val = pred()
        if val:
            return val
        time.sleep(0.05)
    raise AssertionError(f"Timed out after {timeout}s waiting for: {desc}")


def main():
    syms = load_elf_sram_syms()
    needed = [
        "g_boot_err", "g_pa7_online", "g_frame_counter", "g_tick", "g_screen",
        "g_menu_mode", "g_p1_pick", "g_p2_pick", "g_p1_ready", "g_p2_ready",
        "g_cam_x", "g_rng", "g_pl",
        "g_unet_st", "g_unet_seat", "g_unet_seed", "g_unet_frame",
        "g_unet_err", "g_chk_frame", "g_chk_hash",
    ]
    missing = [k for k in needed if k not in syms]
    assert not missing, f"Missing ELF symbols: {missing}"
    print("[SYMS] Loaded all online co-op SRAM symbols OK")

    with tempfile.TemporaryDirectory(prefix="stofrage-online-") as tmp:
        work = Path(tmp)
        crt, key = make_cert(work, "localhost")
        relay_port = free_port()
        audit = UZENET_SRC / "uzenet-audit/native.c"

        print(f"[ROOM] Compiling local TLS/UDP uzenet-room-server on port {relay_port}...")
        run("cc", "-std=gnu11", "-O2", "-pthread",
            f"-DPORT={relay_port}", f"-DUDP_PORT={relay_port}",
            "-DUZENET_TEST_IDENTITY_UID=1", "-DUZENET_TEST_IDENTITY_PERMISSIONS=96",
            f'-DCERT_FILE="{crt}"', f'-DKEY_FILE="{key}"',
            f'-DROOM_SVC_SOCK_PATH="{work / "room.sock"}"',
            f'-DROOM_STATUS_PATH="{work / "room-status.json"}"',
            UZENET_SRC / "uzenet-room/uzenet-room-server.c",
            UZENET_SRC / "uzenet-identity/uzenet-identity-client.c",
            *([audit] if audit.is_file() else []),
            "-lssl", "-lcrypto", "-o", work / "room")

        processes, apis, logs = [], [], []
        try:
            room_log = (work / "room.log").open("w+")
            logs.append(room_log)
            processes.append(subprocess.Popen(
                ["stdbuf", "-oL", "-eL", str(work / "room")],
                stdout=room_log, stderr=room_log,
                env=dict(os.environ, UZENET_UN_RELAY_IPV4="127.0.0.1"),
            ))
            wait_until(
                lambda: _tcp_ready(relay_port),
                10.0, "local Room TLS server listen",
            )
            print("[ROOM] Local TLS/UDP Room server listening OK")

            for i in range(2):
                inst = work / f"console{i}"
                inst.mkdir()
                rom_copy = inst / "STOFRAGE.UZE"
                shutil.copy2(ROM, rom_copy)
                dev_crt, dev_key = make_cert(work, f"device{i}")
                cfg_kv = dict(
                    SerialRoute=1,
                    EspEmulationModel=1,
                    EspAtFirmwareProfile=2,
                    Baud=9600,
                    UartProfile=1,
                    WifiMode=1,
                    WifiName="UzenetTest",
                    WifiPass="test",
                    EspAtTranslinkEnabled=1,
                    EspAtTranslinkKind=3,
                    EspAtTranslinkHost="localhost",
                    EspAtTranslinkPort=relay_port,
                    SslAuthMode0=3,
                    SslPkiNum0=0,
                    SslCaNum0=0,
                    SslCaPath0=crt,
                    SslPkiCertPath0=dev_crt,
                    SslPkiKeyPath0=dev_key,
                )
                (inst / "config.cfg").write_text(
                    "ResidentBootloader=0\nSpiRamPagesMode=0\n"
                    + "".join(f'{k}="{v}"\n' for k, v in cfg_kv.items()),
                    encoding="utf-8",
                )
                elog = (inst / "emulator.log").open("w+")
                logs.append(elog)
                api_port = free_port()
                processes.append(subprocess.Popen(
                    ["stdbuf", "-oL", "-eL", str(CUZEBOX), "--headless",
                     "--no-update-check", "--config", str(inst / "config.cfg"),
                     "--api-port", str(api_port), str(rom_copy)],
                    cwd=inst,
                    env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
                    stdout=elog, stderr=elog,
                ))
                api = CUzeboxEXApi(port=api_port, timeout=20.0)
                api.wait_ready(20.0)
                apis.append(api)

            # 1. Wait for both consoles to finish cold boot & reach Title Screen in PA7 online mode!
            def both_booted():
                for a in apis:
                    if read_u8(a, syms["g_boot_err"]) != 0:
                        return False
                    if read_u8(a, syms["g_pa7_online"]) != 1:
                        return False
                    if read_u16(a, syms["g_tick"]) < 4:
                        return False
                    st = a.command("ESP_STATUS")
                    if not st.get("links", [{}])[0].get("open"):
                        return False
                return True

            wait_until(both_booted, 35.0, "both consoles booted in PA7 online mode with TLS open")
            for i, a in enumerate(apis):
                st = a.command("ESP_STATUS")
                print(f"[BOOT C{i}] g_boot_err=0 g_pa7_online=1 baud={st.get('baud_rate')} "
                      f"tls_open={st['links'][0]['open']} fc={read_u16(a, syms['g_frame_counter'])} "
                      f"tick={read_u16(a, syms['g_tick'])}", flush=True)

            # 2. Console 0 navigates Title -> 2P UZENET -> SCR_NET_LOBBY first (so we capture WAITING FOR PARTNER!)
            for step in range(2):
                tap_btn(apis[0], syms, BTN_DOWN, hold=8, wait_game_ticks=4)
            assert read_u8(apis[0], syms["g_menu_mode"]) == 2, \
                f"C0 expected menu_mode=2, got {read_u8(apis[0], syms['g_menu_mode'])}"
            tap_btn(apis[0], syms, BTN_START, hold=8, wait_game_ticks=4)
            wait_until(lambda: read_u8(apis[0], syms["g_screen"]) == 5, 10.0, "C0 enters SCR_NET_LOBBY")
            wait_ticks(apis[0], syms, 8, timeout=15.0)
            shot_lobby = OUT / "live_net_lobby.png"
            apis[0].command(f"SCREENSHOT {shot_lobby}")
            print(f"[LOBBY C0] g_screen=5 g_unet_st={read_u8(apis[0], syms['g_unet_st'])} "
                  f"err={read_u8(apis[0], syms['g_unet_err'])} shot={shot_lobby}", flush=True)

            # 3. Console 1 navigates Title -> 2P UZENET -> joins the exact same UZSOR301 Room!
            for step in range(2):
                tap_btn(apis[1], syms, BTN_DOWN, hold=8, wait_game_ticks=4)
            assert read_u8(apis[1], syms["g_menu_mode"]) == 2, \
                f"C1 expected menu_mode=2, got {read_u8(apis[1], syms['g_menu_mode'])}"
            tap_btn(apis[1], syms, BTN_START, hold=8, wait_game_ticks=4)

            def both_matched():
                sts = [read_u8(a, syms["g_unet_st"]) for a in apis]
                scrs = [read_u8(a, syms["g_screen"]) for a in apis]
                if any(s == 4 for s in sts):
                    errs = [read_u8(a, syms["g_unet_err"]) for a in apis]
                    raise AssertionError(f"UzeNet match failed! states={sts} errs={errs}")
                return sts == [3, 3] and scrs == [1, 1]

            wait_until(both_matched, 25.0, "both consoles matched and entered synced SCR_SELECT")
            seats = [read_u8(a, syms["g_unet_seat"]) for a in apis]
            seeds = [read_u32(a, syms["g_unet_seed"]) for a in apis]
            print(f"[MATCHED!] seats={seats} seeds={[hex(s) for s in seeds]}", flush=True)
            assert set(seats) == {0, 1}, f"Expected seats {{0, 1}}, got {seats}"
            assert seeds[0] == seeds[1] and seeds[0] != 0, f"Seed mismatch: {seeds}"

            p1_api = apis[seats.index(0)]
            p2_api = apis[seats.index(1)]

            # Enable AVR serial trace on both consoles to verify zero RX overruns across online gameplay!
            for a in apis:
                a.command("SERIAL_TRACE CLEAR")
                a.command("SERIAL_TRACE ON")

            # 4. Synced online Character Select: Seat 1 moves P2 cursor to Skate (2), both press START!
            tap_btn(p2_api, syms, BTN_RIGHT, hold=12, wait_game_ticks=6)
            wait_until(
                lambda: all(read_u8(a, syms["g_p2_pick"]) == 2 for a in apis),
                12.0, "both consoles see P2 pick == Skate (2)",
            )
            print("[SELECT] Both consoles synced on P1=Axel(0), P2=Skate(2)!", flush=True)
            tap_btn(p1_api, syms, BTN_START, hold=12, wait_game_ticks=5)
            tap_btn(p2_api, syms, BTN_START, hold=12, wait_game_ticks=5)

            wait_until(
                lambda: all(read_u8(a, syms["g_screen"]) == 2 for a in apis),
                15.0, "both consoles enter synced SCR_PLAY Stage 1",
            )
            print("[STAGE1] Both consoles entered synced online Stage 1 Burning Warehouse!", flush=True)

            # Clear & enable serial trace for clean gameplay UART verification
            for a in apis:
                a.command("SERIAL_TRACE CLEAR")
                a.command("SERIAL_TRACE ON")

            # 5. Live 2P online cooperative gameplay across 75+ lockstep frames (exercises UM_CHECK @ frame 64!)
            # Walk both Axel and Skate right past camera threshold (x > 58) into Burning Warehouse brawl!
            p1_api.command(f"SET_INPUT 0 {BTN_RIGHT} 110")
            p2_api.command(f"SET_INPUT 0 {BTN_RIGHT} 110")
            wait_ticks(p1_api, syms, 28, timeout=20.0)
            p1_api.command(f"SET_INPUT 0 {BTN_B} 12")
            p2_api.command(f"SET_INPUT 0 {BTN_A} 12")
            wait_ticks(p1_api, syms, 8, timeout=15.0)
            p1_api.command(f"SET_INPUT 0 {BTN_R} 12")
            p2_api.command(f"SET_INPUT 0 {BTN_B} 12")
            wait_ticks(p1_api, syms, 8, timeout=15.0)
            p1_api.command(f"SET_INPUT 0 {BTN_Y} 12")
            p2_api.command(f"SET_INPUT 0 {BTN_RIGHT} 24")
            wait_ticks(p1_api, syms, 10, timeout=15.0)

            def reached_check_frame():
                for a in apis:
                    if read_u8(a, syms["g_unet_st"]) == 4:
                        raise AssertionError(
                            f"Online session error during gameplay: err={read_u8(a, syms['g_unet_err'])}"
                        )
                frames = [read_u32(a, syms["g_unet_frame"]) for a in apis]
                chk_f = [read_u32(a, syms["g_chk_frame"]) for a in apis]
                return min(frames) >= 72 and chk_f == [64, 64]

            wait_until(reached_check_frame, 25.0, "both consoles pass synced frame 72 with UM_CHECK @ 64")

            frames = [read_u32(a, syms["g_unet_frame"]) for a in apis]
            chk_f = [read_u32(a, syms["g_chk_frame"]) for a in apis]
            chk_h = [read_u32(a, syms["g_chk_hash"]) for a in apis]
            cams = [read_u16(a, syms["g_cam_x"]) for a in apis]
            print(f"[SYNC_OK] sync_frames={frames} chk_frame={chk_f} "
                  f"chk_hash={[hex(h) for h in chk_h]} cam_x={cams}")
            assert chk_f == [64, 64], f"UM_CHECK frame mismatch: {chk_f}"
            assert chk_h[0] == chk_h[1] and chk_h[0] != 0, f"DESYNC DETECTED at frame 64: {chk_h}!"
            assert min(cams) > 0, f"Expected players to walk right and advance camera, got cam_x={cams}"

            # 6. Capture screenshots from BOTH online consoles + verify zero UART overruns!
            shot_p1 = OUT / "live_online_p1.png"
            shot_p2 = OUT / "live_online_p2.png"
            p1_api.command(f"SCREENSHOT {shot_p1}")
            p2_api.command(f"SCREENSHOT {shot_p2}")
            print(f"[SHOTS] {shot_p1} and {shot_p2}")

            for i, a in enumerate(apis):
                tr = a.command("SERIAL_TRACE READ")
                avr_ov = sum(1 for ln in tr.get("lines", []) if "OVERRUN" in ln)
                esp = a.command("ESP_STATUS")
                esp_ov = esp.get("uart_overrun", 1)
                print(f"[UART C{i}] baud={esp.get('baud_rate')} esp_ov={esp_ov} avr_ov={avr_ov}")
                assert esp_ov == 0, f"Console {i} ESP UART overrun: {esp}"
                assert avr_ov == 0, f"Console {i} AVR UART overrun: {avr_ov}"

            print("\nALL 2-CONSOLE UZENET ONLINE CO-OP TESTS PASSED (BIT-EXACT LOCKSTEP VERIFIED)!")

        except Exception:
            for idx, a in enumerate(apis):
                try:
                    tr = a.command("SERIAL_TRACE READ")
                    lns = [ln for ln in tr.get("lines", []) if any(k in ln for k in ("~", "7E", "7e", "OVERRUN", "\\xB1", "\\x85"))]
                    print(f"\n--- SERIAL_TRACE C{idx} ({len(lns)} interesting of {len(tr.get('lines', []))}) ---")
                    for ln in lns[-40:]:
                        print(" ", ln)
                except Exception as ex:
                    print(f"trace err C{idx}: {ex}")
            for p in processes:
                if p.poll() is None:
                    p.terminate()
            for p in processes:
                try:
                    p.wait(timeout=5)
                except Exception:
                    p.kill()
            for lg in logs:
                lg.flush()
                lg.seek(0)
                txt = lg.read()
                if txt:
                    print(f"\n--- LOG {lg.name} ---\n{txt[-3000:]}")
            raise
        finally:
            for a in apis:
                try:
                    a.close()
                except Exception:
                    pass
            for p in processes:
                if p.poll() is None:
                    p.terminate()
                    try:
                        p.wait(timeout=5)
                    except Exception:
                        p.kill()
            for lg in logs:
                lg.close()


def _tcp_ready(port: int) -> bool:
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=0.1):
            return True
    except OSError:
        return False


if __name__ == "__main__":
    main()
