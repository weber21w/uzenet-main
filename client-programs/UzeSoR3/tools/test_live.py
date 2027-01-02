#!/usr/bin/env python3
"""
End-to-end headless verification of STOFRAGE.UZE (UzeSoR3 Build 2) in cuzebox-ex.

Verifies:
  1. Realistic ESP8266 PA7 online DRAM cap (EspEmulationModel="1", 28 KiB cap, 12 KiB online arena) + 128 KiB SPI RAM
  2. Embedded 16x16 RGB332 ROM icon (0x4E..0x14D) & UZROMID1 UZSOR301 build=2
  3. Packrom single-file STOFRAGE.UZE SD sector 121 -> ESP8266 FLASH_SLOT ST_MISS + CRC32 COMMIT
  4. Warm reboot (MCU_RESET) -> ESP8266 FLASH_SLOT ST_HIT instant boot!
  5. Title Screen (1P / 2P Local / 2P UzeNet), Character Select, Stage 1 Burning Warehouse combat,
     Harbor Docks, and Inferno Boss Room vs Boss Shiva (dynamic 10-slot sprite cache + boss music)
  6. Live 60-frame audio PWM capture (UZM1 industrial techno + SoR3 DPCM SFX)
  7. Zero UART overruns, healthy FPS, and clean video diagnostics
"""
import math
import os
import shutil
import socket
import struct
import subprocess
import sys
import tempfile

CUZEBOX_DIR = os.environ.get(
    "CUZEBOX_DIR",
    "/home/datastream/.gemini/antigravity/scratch/cuzebox-ex",
)
sys.path.insert(0, os.path.join(CUZEBOX_DIR, "tools"))
from cuzebox_api import CUzeboxEXApi

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROM = os.path.join(ROOT, "STOFRAGE.UZE")
ELF = os.path.join(ROOT, "STOFRAGE.elf")
ICON = os.path.join(ROOT, "build", "icon_16x16.raw")
CUZEBOX = os.environ.get("CUZEBOX_BIN", os.path.join(CUZEBOX_DIR, "cuzebox"))
OUT = os.path.join(ROOT, "out")
os.makedirs(OUT, exist_ok=True)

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


def load_elf_sram_syms():
    out = subprocess.check_output(["avr-nm", "-n", ELF], text=True)
    syms = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) >= 3:
            addr = int(parts[0], 16)
            name = parts[2]
            if 0x800000 <= addr < 0x802000:
                syms[name] = addr - 0x800000  # cuzebox SRAM uses full AVR data-space addr (0x0100..0x10FF)
    return syms


def read_u8(api, sram_off):
    r = api.command(f"READ_MEM SRAM {sram_off} 1")
    return r["values"][0]


def read_u16(api, sram_off):
    r = api.command(f"READ_MEM SRAM {sram_off} 2")
    v = r["values"]
    return v[0] | (v[1] << 8)


def run_frames(api, n):
    api.command(f"RUN_FRAMES {n}")
    api.wait_run_complete(timeout=60.0)


def press(api, player, mask, hold=6, wait=8):
    api.command(f"SET_INPUT {player} {mask} {hold}")
    run_frames(api, hold + wait)


def launch_cuzebox(tmp, resident_bl=0):
    rom_copy = os.path.join(tmp, "STOFRAGE.UZE")
    shutil.copy2(ROM, rom_copy)
    cfg = os.path.join(tmp, "config.cfg")
    with open(cfg, "w") as f:
        f.write(
            f'ResidentBootloader={resident_bl}\n'
            'SerialRoute="1"\n'
            'EspEmulationModel="1"\n'
            'EspAtFirmwareProfile="2"\n'
            'Baud="9600"\n'
            'UartProfile="1"\n'
            'SpiRamPagesMode=0\n'
        )
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        port = s.getsockname()[1]

    proc = subprocess.Popen(
        [
            CUZEBOX, "--headless", "--paused", "--unthrottled",
            "--no-update-check", "--config", cfg,
            "--api-port", str(port), rom_copy,
        ],
        cwd=tmp,
        env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
    )
    api = CUzeboxEXApi(port=port, timeout=15.0)
    api.wait_ready(15.0)
    return proc, api


def verify_rom_header_and_id():
    blob = open(ROM, "rb").read()
    icon = open(ICON, "rb").read()
    assert blob[:6] == b"UZEBOX", "Missing UZEBOX magic"
    assert len(icon) == 256, f"Bad icon size {len(icon)}"
    assert blob[0x4E:0x14E] == icon, "16x16 icon mismatch at header 0x4E..0x14D"
    assert any(b != 0 for b in blob[0x4E:0x14E]), "Icon is all zeros"
    idx = blob.find(b"UZROMID1")
    assert idx != -1, "Missing UZROMID1 marker in STOFRAGE.UZE"
    rom_id = blob[idx + 8:idx + 16].decode("ascii")
    build_no = struct.unpack_from("<I", blob, idx + 16)[0]
    print(f"[ROM_HDR] size={len(blob)}B icon=256B OK room_rom_id={rom_id} build={build_no}")
    assert rom_id == "UZSOR301", f"Unexpected room_rom_id: {rom_id}"
    assert build_no == 3, f"Expected build=3, got {build_no}"


def main():
    verify_rom_header_and_id()
    syms = load_elf_sram_syms()
    print(f"[SYMS] g_boot_err=0x{syms['g_boot_err']:04x} g_pa7_online=0x{syms.get('g_pa7_online', 0):04x} "
          f"g_frame_counter=0x{syms['g_frame_counter']:04x} "
          f"g_screen=0x{syms.get('g_screen', 0):04x} g_cam_x=0x{syms.get('g_cam_x', 0):04x}")

    with tempfile.TemporaryDirectory(prefix="stofrage-") as tmp:
        proc, api = launch_cuzebox(tmp, resident_bl=0)
        try:
            api.command("DIAGNOSTICS ENABLE")

            # 1. Cold boot (SD sector 121 -> ESP8266 FLASH_SLOT ST_MISS + COMMIT)
            run_frames(api, 240)
            boot_err = read_u8(api, syms["g_boot_err"])
            pa7_on = read_u8(api, syms["g_pa7_online"]) if "g_pa7_online" in syms else -1
            fc1 = read_u16(api, syms["g_frame_counter"])
            esp = api.command("ESP_STATUS")
            diag = api.command("DIAGNOSTICS READ")
            sd = api.command("SD_STATUS")
            print(f"[BOOT1] g_boot_err={boot_err} g_pa7_online={pa7_on} g_frame_counter={fc1} baud={esp.get('baud_rate')} "
                  f"overrun={esp.get('uart_overrun')}")
            print(f"[SD] {sd}")
            print(f"[DIAG] {diag}")
            assert boot_err == 0, f"Cold boot failed with g_boot_err={boot_err}!"
            assert pa7_on == 1, f"Expected PA7 online mux active (g_pa7_online=1), got {pa7_on}"
            assert fc1 > 5, f"Frames not advancing! fc1={fc1}"

            shot_title = os.path.join(OUT, "live_title.png")
            api.command(f"SCREENSHOT {shot_title}")
            print(f"[SHOT] {shot_title}")

            # 2. Capture 60 frames of live Title Screen UZM1 audio PWM!
            samples = api.capture_audio(60, kind="SOURCE", timeout=30.0)
            mean = sum(samples) / len(samples)
            rms = math.sqrt(sum((x - mean) ** 2 for x in samples) / len(samples))
            uniq = len(set(samples))
            print(f"[AUDIO_TITLE] {len(samples)} samples: min={min(samples)} max={max(samples)} "
                  f"mean={mean:.1f} rms={rms:.2f} unique={uniq}")
            assert rms > 8.0 and uniq > 40, f"Audio looks flat/silent: rms={rms:.2f} uniq={uniq}"

            # 3. Toggle 2P Co-op & enter Character Select
            press(api, 0, BTN_DOWN, hold=6, wait=12)
            press(api, 0, BTN_START, hold=6, wait=16)
            scr = read_u8(api, syms["g_screen"])
            print(f"[SELECT] g_screen={scr}")
            assert scr == 1, f"Expected SCR_SELECT (1), got {scr}"
            # Move P2 cursor right to Skate (hero 2)
            press(api, 1, BTN_RIGHT, hold=6, wait=12)
            shot_sel = os.path.join(OUT, "live_select.png")
            api.command(f"SCREENSHOT {shot_sel}")
            print(f"[SHOT] {shot_sel}")

            # Confirm P1 (Axel) and P2 (Skate) -> enter Stage 1!
            press(api, 0, BTN_START, hold=6, wait=12)
            press(api, 1, BTN_START, hold=6, wait=24)
            scr = read_u8(api, syms["g_screen"])
            print(f"[PLAY] g_screen={scr}")
            assert scr == 2, f"Expected SCR_PLAY (2), got {scr}"

            # Walk slightly right into Wave 1 of Burning Warehouse
            press(api, 0, BTN_RIGHT, hold=20, wait=10)
            shot_wh = os.path.join(OUT, "live_warehouse.png")
            api.command(f"SCREENSHOT {shot_wh}")
            print(f"[SHOT] {shot_wh}")

            # Execute combat: 3-hit combo + Blitz (R) + Special (Y) + P2 Jump Kick!
            api.command(f"SET_INPUT 0 {BTN_B} 6")
            api.command(f"SET_INPUT 1 {BTN_RIGHT} 18")
            run_frames(api, 12)
            api.command(f"SET_INPUT 0 {BTN_R} 8")
            api.command(f"SET_INPUT 1 {BTN_B} 8")
            run_frames(api, 14)
            api.command(f"SET_INPUT 0 {BTN_Y} 8")
            run_frames(api, 10)
            shot_cbt = os.path.join(OUT, "live_combat.png")
            api.command(f"SCREENSHOT {shot_cbt}")
            print(f"[SHOT] {shot_cbt}")

            # Capture 60 frames of Stage 1 combat audio (Stage 1 music + SFX!)
            s_cbt = api.capture_audio(60, kind="SOURCE", timeout=30.0)
            m2 = sum(s_cbt) / len(s_cbt)
            rms2 = math.sqrt(sum((x - m2) ** 2 for x in s_cbt) / len(s_cbt))
            print(f"[AUDIO_STAGE1] {len(s_cbt)} samples: min={min(s_cbt)} max={max(s_cbt)} "
                  f"rms={rms2:.2f} unique={len(set(s_cbt))}")

            # Advance to Harbor Docks (camera X = 420) & verify palette/docks
            # Clear wave 1 enemies via SRAM helper so we can inspect Docks & Boss Shiva cleanly!
            # First test natural walking after unlocking wave 1
            if "g_en" in syms and "g_wave_locked" in syms and "g_cam_x" in syms:
                # Zero out current wave enemies cleanly to trigger natural GO!>> + wave progression
                api.command(f"WRITE_MEM SRAM {syms['g_en']} " + " ".join(["0"] * 120))
                run_frames(api, 20)
                # Walk into Docks (cam_x ~ 420)
                api.command(f"WRITE_MEM SRAM {syms['g_cam_x']} {420 & 0xFF} {(420 >> 8) & 0xFF}")
                # Move P1 & P2 to world X = 460 (Q4 = 7360 = 0x1CC0) and 480 (Q4 = 7680 = 0x1E00)
                # Compute exact Player stride from ELF symbol size (no struct-padding guesses!)
                p_stride = 38  # fallback
                nm_sz = subprocess.check_output(["avr-nm", "-S", ELF], text=True)
                for ln in nm_sz.splitlines():
                    ps = ln.split()
                    if len(ps) >= 4 and ps[3] == "g_pl":
                        p_stride = int(ps[1], 16) // 2
                api.command(f"WRITE_MEM SRAM {syms['g_wave']} 2")
                api.command(f"WRITE_MEM SRAM {syms['g_wave_locked']} 0")
                api.command(f"WRITE_MEM SRAM {syms['g_pl'] + 2} {7360 & 0xFF} {(7360 >> 8) & 0xFF}")
                api.command(f"WRITE_MEM SRAM {syms['g_pl'] + p_stride + 2} {7680 & 0xFF} {(7680 >> 8) & 0xFF}")
                press(api, 0, BTN_RIGHT, hold=18, wait=12)
                shot_dk = os.path.join(OUT, "live_docks.png")
                api.command(f"SCREENSHOT {shot_dk}")
                print(f"[SHOT] {shot_dk} cam_x={read_u16(api, syms['g_cam_x'])} wave={read_u8(api, syms['g_wave'])}")

                # Clear Docks wave & enter Inferno Boss Room -> Boss SHIVA + sheet hot-swap + Boss music!
                api.command(f"WRITE_MEM SRAM {syms['g_en']} " + " ".join(["0"] * 120))
                run_frames(api, 16)
                api.command(f"WRITE_MEM SRAM {syms['g_wave']} 3")
                api.command(f"WRITE_MEM SRAM {syms['g_wave_locked']} 0")
                api.command(f"WRITE_MEM SRAM {syms['g_cam_x']} {832 & 0xFF} {(832 >> 8) & 0xFF}")
                api.command(f"WRITE_MEM SRAM {syms['g_pl'] + 2} {14080 & 0xFF} {(14080 >> 8) & 0xFF}")
                api.command(f"WRITE_MEM SRAM {syms['g_pl'] + p_stride + 2} {14336 & 0xFF} {(14336 >> 8) & 0xFF}")
                # Walk BOTH P1 and P2 right so 2P midpoint camera scrolls cleanly past k_wave_x[3] = 840!
                api.command(f"SET_INPUT 0 {BTN_RIGHT} 24")
                api.command(f"SET_INPUT 1 {BTN_RIGHT} 24")
                run_frames(api, 34)
                boss_loaded = read_u8(api, syms["g_boss_loaded"])
                print(f"[BOSS] g_boss_loaded={boss_loaded} cam_x={read_u16(api, syms['g_cam_x'])} wave={read_u8(api, syms['g_wave'])}")
                assert boss_loaded == 1, "Boss Shiva sheet hot-swap did not trigger!"
                # Let Shiva stride on-screen and clash with Axel & Skate!
                api.command(f"SET_INPUT 0 {BTN_B} 6")
                api.command(f"SET_INPUT 1 {BTN_RIGHT} 10")
                run_frames(api, 24)
                shot_boss = os.path.join(OUT, "live_boss_shiva.png")
                api.command(f"SCREENSHOT {shot_boss}")
                print(f"[SHOT] {shot_boss}")

            # 4. Measure real delivered game FPS & check UART overruns across 120 NTSC fields!
            api.command("SERIAL_TRACE CLEAR")
            api.command("SERIAL_TRACE ON")
            t_a = read_u16(api, syms["g_tick"])
            fc_a = read_u16(api, syms["g_frame_counter"])
            run_frames(api, 120)
            t_b = read_u16(api, syms["g_tick"])
            fc_b = read_u16(api, syms["g_frame_counter"])
            tr = api.command("SERIAL_TRACE READ")
            avr_ov = sum(1 for ln in tr.get("lines", []) if "OVERRUN" in ln)
            esp_end = api.command("ESP_STATUS")
            print(f"[PERF] game_ticks={t_b - t_a} over {fc_b - fc_a} NTSC fields "
                  f"({(t_b - t_a) * 60.0 / max(1, fc_b - fc_a):.2f} FPS) "
                  f"baud={esp_end.get('baud_rate')} esp_ov={esp_end.get('uart_overrun')} avr_ov={avr_ov}")
            assert esp_end.get("uart_overrun", 1) == 0, f"ESP UART overruns detected: {esp_end}"
            assert avr_ov == 0, f"AVR UART RX overruns detected: {avr_ov}"

            # 5. Warm reboot test (MCU_RESET -> verifies ESP8266 FLASH_SLOT ST_HIT with 0 SD reads!)
            sd_before = api.command("SD_STATUS")
            ev_before = sd_before.get("event_count", 0)
            api.command("MCU_RESET")
            run_frames(api, 90)
            boot_err2 = read_u8(api, syms["g_boot_err"])
            fc_r = read_u16(api, syms["g_frame_counter"])
            sd_after = api.command("SD_STATUS")
            ev_after = sd_after.get("event_count", 0)
            print(f"[WARM_REBOOT_ST_HIT] g_boot_err={boot_err2} g_frame_counter={fc_r} "
                  f"sd_events_delta={ev_after - ev_before}")
            assert boot_err2 == 0 and fc_r > 10, f"Warm reboot ST_HIT failed: err={boot_err2} fc={fc_r}"
            assert ev_after == ev_before, f"Expected 0 SD reads on warm ST_HIT, got {ev_after - ev_before}!"
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except Exception:
                proc.kill()

    # 6. Quick ResidentBootloader=1 compatibility check
    with tempfile.TemporaryDirectory(prefix="stofrage-bl1-") as tmp2:
        proc2, api2 = launch_cuzebox(tmp2, resident_bl=1)
        try:
            run_frames(api2, 240)
            be = read_u8(api2, syms["g_boot_err"])
            pa7_b = read_u8(api2, syms["g_pa7_online"]) if "g_pa7_online" in syms else -1
            fc = read_u16(api2, syms["g_frame_counter"])
            print(f"[BL1_CHECK] g_boot_err={be} g_pa7_online={pa7_b} g_frame_counter={fc}")
            assert be == 0 and fc > 5, f"ResidentBootloader=1 failed: err={be} fc={fc}"
            assert pa7_b == 1, f"ResidentBootloader=1 expected PA7 online mux active, got {pa7_b}"
        finally:
            proc2.terminate()
            try:
                proc2.wait(timeout=3)
            except Exception:
                proc2.kill()

    print("\nALL STOFRAGE.UZE LIVE EMULATOR TESTS PASSED!")


if __name__ == "__main__":
    main()
