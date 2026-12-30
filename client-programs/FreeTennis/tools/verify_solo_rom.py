#!/usr/bin/env python3
"""Headless CUzeBoxEX solo verification & screenshot capture for FreeTennis 3D."""
import argparse
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--emulator-root", type=Path, default=Path("/home/datastream/dev/cuzebox-ex"))
    p.add_argument("--work", type=Path, default=Path("/tmp/ft_solo_test"))
    args = p.parse_args()

    sys.path.insert(0, str(args.emulator_root / "tools"))
    from cuzebox_api import CUzeBoxApi
    from uzenet_local import port

    if args.work.exists():
        shutil.rmtree(args.work)
    args.work.mkdir(parents=True)

    rom_dst = args.work / "FREETEN.UZE"
    shutil.copy2(ROOT / "default/FreeTennis.uze", rom_dst)

    cfg = args.work / "config.cfg"
    cfg.write_text(
        "ResidentBootloader=0\n"
        "SpiRamPagesMode=0\n"
        "EspAtEnable=1\n"
        "EspAtFirmware=uzenet\n"
        "EspAtBaud=9600\n"
    )

    symbols = {
        x.split()[-1]: int(x.split()[0], 16) - 0x800000
        for x in subprocess.check_output(["avr-nm", str(ROOT / "default/FreeTennis.elf")], text=True).splitlines()
        if len(x.split()) == 3 and x.split()[1].lower() in ("b", "d")
    }

    apiport = port()
    env = {**os.environ, "SDL_AUDIODRIVER": "dummy", "SDL_VIDEODRIVER": "dummy"}
    proc = subprocess.Popen(
        [str(args.emulator_root / "cuzebox"), "--headless", "--config", str(cfg),
         "--api-port", str(apiport), str(rom_dst)],
        cwd=str(args.work), env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE
    )
    api = CUzeBoxApi(port=apiport)

    def cmd(text: str):
        r = api.command(text)
        assert r.get("ok"), (text, r)
        return r

    def read(name: str, n: int = 1):
        return cmd(f"READ_MEM SRAM {symbols[name]} {n}")["values"]

    def val(name: str) -> int:
        return read(name, 1)[0]

    def u16(name: str) -> int:
        b = read(name, 2)
        return b[0] | (b[1] << 8)

    def button(mask: int, hold_s: float = 0.28, rest_s: float = 0.25):
        cmd(f"SET_INPUT 0 {mask} 16")
        time.sleep(hold_s)
        cmd("CLEAR_INPUT 0")
        time.sleep(rest_s)

    def wait(pred, desc: str, timeout: float = 25.0):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if pred():
                return
            time.sleep(0.05)
        raise AssertionError(f"Timeout waiting for: {desc}")

    try:
        api.wait_ready(20)
        cmd("LOAD_SYMBOLS " + str(ROOT / "default/FreeTennis.elf"))

        # Wait for boot: coproc ready + sprites loaded + frames rendered!
        try:
            wait(lambda: read("g_coproc_info", 4)[0] == 1 and read("g_coproc_info", 4)[3] == 1 and u16("ft_frame_count") >= 8,
                 "coproc boot + sprites + title 3D", 15.0)
        except Exception:
            print("BOOT FAIL:", "coproc=", read("g_coproc_info", 6), "state=", val("ft_state"), "fc=", u16("ft_frame_count"), "vb=", u16("g_vblank_counter"), flush=True)
            print("  ESP:", cmd("ESP_STATUS"), flush=True)
            print("  STACK:", cmd("CALLSTACK 6"), flush=True)
            cmd(f"SCREENSHOT {args.work / 'boot_fail.png'}")
            raise
        ci = read("g_coproc_info", 6)
        err_cnt = ci[4] | (ci[5] << 8)
        print(f"PASS boot: ready={ci[0]} online={ci[1]} fast_baud={ci[2]} sprites={ci[3]} err={err_cnt} frames={u16('ft_frame_count')}")
        assert ci[2] >= 2, f"Expected 3.58/1.79 Mbaud (fast_baud>=2), got {ci[2]}"
        assert err_cnt == 0, f"Coproc errors on boot: {err_cnt}"

        # Plant 64-byte stack guard at __bss_end
        cmd("WRITE_MEM SRAM " + str(symbols["__bss_end"]) + " " + " ".join(["165"] * 64))

        # Measure real hardware FPS (60 Hz VBLANKs vs rendered 3D frames)
        f0 = u16("ft_frame_count")
        vb0 = u16("g_vblank_counter")
        t0 = time.monotonic()
        time.sleep(2.0)
        f1 = u16("ft_frame_count")
        vb1 = u16("g_vblank_counter")
        dt = time.monotonic() - t0
        dvb = (vb1 - vb0) & 0xFFFF
        hw_fps = (60.0 * (f1 - f0) / dvb) if dvb > 0 else 0.0
        print(f"Title 3D live AI stadium HW FPS: {hw_fps:.1f} ({f1 - f0} frames / {dvb} VBLANKs, host {dt:.2f}s)")

        # Screenshot 1: Title Hard Court
        cmd(f"SCREENSHOT {args.work / '01_title_hard.png'}")

        # Cycle to Grass on Title (SELECT = 4)
        button(4)
        time.sleep(0.6)
        cmd(f"SCREENSHOT {args.work / '02_title_grass.png'}")

        # Cycle to Clay on Title
        button(4)
        time.sleep(0.6)
        cmd(f"SCREENSHOT {args.work / '03_title_clay.png'}")

        # Cycle back to Hard Court
        button(4)
        time.sleep(0.4)

        # Enter Setup Screen (A = 256)
        button(256)
        wait(lambda: val("ft_state") == 1, "ST_SETUP")
        time.sleep(0.3)
        cmd(f"SCREENSHOT {args.work / '04_setup.png'}")

        # Start 1P Quick Match (START = 8)
        button(8)
        wait(lambda: val("ft_state") == 3, "ST_PLAY")
        time.sleep(0.5)
        cmd(f"SCREENSHOT {args.work / '05_play_serve.png'}")

        # Press A to serve!
        button(256, 0.25, 0.7)
        cmd(f"SCREENSHOT {args.work / '06_play_rally.png'}")

        # Switch to Grass mid-match via SELECT and take rally screenshot
        button(4, 0.25, 0.6)
        cmd(f"SCREENSHOT {args.work / '07_play_grass.png'}")

        # Switch to Clay mid-match
        button(4, 0.25, 0.6)
        cmd(f"SCREENSHOT {args.work / '08_play_clay.png'}")

        # Pause menu -> Quit to Title
        button(8)
        wait(lambda: val("ft_state") == 4, "ST_PAUSE")
        for _ in range(4):
            button(32, 0.18, 0.18)  # DOWN
        button(256)  # Quit to Title
        wait(lambda: val("ft_state") == 0, "ST_TITLE after quit")

        # Enter Grand Slam Tour Bracket (RIGHT once, then A)
        button(128)
        button(256)
        wait(lambda: val("ft_state") == 2, "ST_TOUR_BRACKET")
        time.sleep(0.3)
        cmd(f"SCREENSHOT {args.work / '09_tour_bracket.png'}")

        guard = cmd(f"READ_MEM SRAM {symbols['__bss_end']} 64")["values"]
        assert guard == [165] * 64, "Stack guard corrupted!"
        ci_end = read("g_coproc_info", 6)
        err_end = ci_end[4] | (ci_end[5] << 8)
        print(f"PASS solo complete! final err_count={err_end}, hw_fps={hw_fps:.1f}, stack_guard=64B OK")
        assert err_end == 0, f"Unexpected coproc errors: {err_end}"

        (args.work / "solo_results.json").write_text(json.dumps({
            "passed": True,
            "fast_baud": ci_end[2],
            "sprites_loaded": ci_end[3],
            "err_count": err_end,
            "title_3d_hw_fps": round(hw_fps, 1),
            "stack_guard_bytes": 64,
        }, indent=2) + "\n")
    finally:
        try:
            api.close()
        except Exception:
            pass
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except Exception:
            proc.kill()


if __name__ == "__main__":
    main()
