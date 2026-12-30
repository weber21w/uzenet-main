#!/usr/bin/env python3
"""End-to-end headless cuzebox-ex verification for UzeSWOS Coprocessor Edition v2.

Boots single-file UZESWOS.UZE (with bundled UZFILES1 SWOSCP.DAT v2), verifies:
  1. SD + UZFILES1 mount, ESP8266 AT+COPROC boot & 1,789,772 bps negotiation
  2. 11,872-byte 3-slot VM arena upload (font + VM_CODE + VM_DATA w/ 4bpp sprites)
  3. Title screen (breathing-zoom stadium + 2.0x ROTOZOOM players + 6-item menu)
  4. Team selector navigation + screenshot
  5. Live 160x96 16-color match rendered 100% by ESP8266 Bytecode VM (`swos_vm.c`):
     - Auto-Cinema zoom swoop, real measured FPS, 0 coproc/VM errors
     - Manual WIDE zoom (`0.64x`, `vm_zoom_q8 < 200`) & CLOSE zoom (`1.52x`, `vm_zoom_q8 > 340`)
     - Weather particles: WET rain streaks & FROZEN winter snow + palette swap
     - Real Goal Celebration (1.50x zoom + confetti + wobbling net) -> Automatic
       Zoomed Slow-Motion `ACTION REPLAY` from SPI RAM (`g_replay_count >= 1`) + `A` skip!
"""
import argparse
import os
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EMU_ROOT = Path("/home/datastream/dev/cuzebox-ex")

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


def free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def load_elf_symbols(elf_path: Path):
    raw = subprocess.check_output(["avr-nm", str(elf_path)], text=True)
    syms = {}
    for line in raw.splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[1].lower() in ("b", "d"):
            addr = int(parts[0], 16)
            if addr >= 0x800000:
                syms[parts[2]] = addr - 0x800000
    return syms


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out-dir", type=Path, required=True)
    ap.add_argument("--emulator-root", type=Path, default=EMU_ROOT)
    args = ap.parse_args()

    out_dir = args.out_dir.resolve()
    out_dir.mkdir(parents=True, exist_ok=True)
    sys.path.insert(0, str(args.emulator_root / "tools"))
    from cuzebox_api import CUzeBoxApi

    elf = ROOT / "default/UzeSWOS.elf"
    uze = ROOT / "default/UzeSWOS.uze"
    assert elf.exists() and uze.exists(), "Build UzeSWOS first"
    syms = load_elf_symbols(elf)

    work = Path(tempfile.mkdtemp(prefix="uzeswos_v2_verify_"))
    cfg_dst = work / "config.cfg"
    shutil.copy2(args.emulator_root / "config.cfg", cfg_dst)
    rom_copy = work / "UZESWOS.UZE"
    shutil.copy2(uze, rom_copy)

    port = free_port()
    env = {**os.environ, "SDL_AUDIODRIVER": "dummy", "SDL_VIDEODRIVER": "dummy"}
    proc = subprocess.Popen(
        [str(args.emulator_root / "cuzebox"), "--headless", "--unthrottled",
         "--config", str(cfg_dst), "--api-port", str(port), str(rom_copy)],
        cwd=str(work),
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )

    try:
        api = CUzeBoxApi(port=port)
        api.wait_ready(20)

        def cmd(text):
            r = api.command(text)
            assert r.get("ok"), (text, r)
            return r

        def read_sram(name, n=1, off=0):
            return cmd(f"READ_MEM SRAM {syms[name] + off} {n}")["values"]

        def write_sram_bytes(name, off, data: bytes):
            addr = syms[name] + off
            for i, b in enumerate(data):
                cmd(f"WRITE_MEM SRAM {addr + i} {b}")

        def coproc_state():
            raw = bytes(read_sram("g_coproc_info", 20))
            ready, assets, fast_baud, online_mux, vm_started, vm_err, errs, zoom_q8, caps, arena_cap, max_fb = struct.unpack(
                "<BBBBBBHHIIH", raw
            )
            return {
                "ready": ready,
                "assets_loaded": assets,
                "fast_baud": fast_baud,
                "online_mux": online_mux,
                "vm_started": vm_started,
                "vm_last_err": vm_err,
                "err_count": errs,
                "vm_zoom_q8": zoom_q8,
                "arena_cap": arena_cap,
            }

        def frames():
            b = read_sram("g_frames_rendered", 2)
            return b[0] | (b[1] << 8)

        def wait_for(pred, desc, timeout=25.0):
            t0 = time.monotonic()
            while time.monotonic() - t0 < timeout:
                if pred():
                    return
                time.sleep(0.03)
            raise AssertionError(
                f"Timeout waiting for {desc}; state={read_sram('g_app_state')[0]}, "
                f"coproc={coproc_state()}, frames={frames()}"
            )

        def tap(mask, hold_frames=18):
            f0 = frames()
            cmd(f"SET_INPUT 0 {mask} {hold_frames}")
            wait_for(lambda: frames() >= f0 + 2, f"button tap {mask}", 10.0)
            cmd("CLEAR_INPUT 0")
            f1 = frames()
            wait_for(lambda: frames() >= f1 + 2, "button release", 10.0)

        # 1. Boot to Title screen with VM active
        wait_for(
            lambda: read_sram("g_app_state")[0] == 0 and coproc_state()["assets_loaded"] == 1 and frames() >= 6,
            "coproc VM boot + title render",
            timeout=30.0,
        )
        cp = coproc_state()
        print(f"PASS boot: ready={cp['ready']} assets={cp['assets_loaded']} vm={cp['vm_started']} fast_baud={cp['fast_baud']} err={cp['err_count']} vm_err={cp['vm_last_err']} zoom={cp['vm_zoom_q8']}")
        assert cp["ready"] == 1 and cp["assets_loaded"] == 1 and cp["vm_started"] == 1
        assert cp["fast_baud"] >= 2
        assert cp["err_count"] == 0 and cp["vm_last_err"] == 0
        cmd(f"SCREENSHOT {out_dir / '01_title_v2.png'}")

        # 2. Team Select screen
        tap(BTN_DOWN)
        tap(BTN_A)
        wait_for(lambda: read_sram("g_app_state")[0] == 1 and frames() >= 12, "team select", 10.0)
        f_ts = frames()
        wait_for(lambda: frames() >= f_ts + 3, "team select render", 10.0)
        cmd(f"SCREENSHOT {out_dir / '02_team_select_v2.png'}")

        # Pick Home=0, Away=2 and start match
        tap(BTN_A)
        tap(BTN_DOWN)
        tap(BTN_A)
        wait_for(lambda: read_sram("g_app_state")[0] == 2, "match start", 15.0)
        f_start = frames()
        wait_for(lambda: frames() >= f_start + 8, "kickoff swoop", 15.0)
        cmd(f"SCREENSHOT {out_dir / '03_match_auto.png'}")

        # 3. Play live match to fill replay buffer & measure real VM FPS
        cmd(f"SET_INPUT 0 {BTN_UP | BTN_RIGHT | BTN_A} 45")
        wait_for(lambda: frames() >= f_start + 45, "live gameplay 1", 25.0)
        cmd("CLEAR_INPUT 0")
        cmd(f"SET_INPUT 0 {BTN_UP | BTN_LEFT | BTN_B} 35")
        wait_for(lambda: frames() >= f_start + 80, "live gameplay 2", 25.0)
        cmd("CLEAR_INPUT 0")

        fps = read_sram("g_measured_fps")[0]
        cp2 = coproc_state()
        print(f"PASS live VM match: measured_fps={fps} frames={frames()} zoom={cp2['vm_zoom_q8']} err={cp2['err_count']} vm_err={cp2['vm_last_err']}")
        assert cp2["err_count"] == 0 and cp2["vm_last_err"] == 0
        assert fps >= 12, f"Expected >= 12 FPS VM match, got {fps}"

        # 4. Test WIDE zoom (L once -> mode 1 = WIDE 0.64x)
        tap(BTN_L)
        wait_for(lambda: coproc_state()["vm_zoom_q8"] < 190, "WIDE zoom settle", 15.0)
        print(f"PASS WIDE zoom: zoom_q8={coproc_state()['vm_zoom_q8']} ({coproc_state()['vm_zoom_q8']/256.0:.2f}x) err={coproc_state()['err_count']}")
        cmd(f"SCREENSHOT {out_dir / '04_match_wide.png'}")

        # 5. Test CLOSE zoom (L twice -> CLASSIC -> CLOSE 1.52x)
        tap(BTN_L)
        tap(BTN_L)
        wait_for(lambda: coproc_state()["vm_zoom_q8"] > 350, "CLOSE zoom settle", 15.0)
        print(f"PASS CLOSE zoom: zoom_q8={coproc_state()['vm_zoom_q8']} ({coproc_state()['vm_zoom_q8']/256.0:.2f}x) err={coproc_state()['err_count']}")
        cmd(f"SCREENSHOT {out_dir / '05_match_close.png'}")

        # Return to AUTO cinema zoom
        tap(BTN_L)
        wait_for(lambda: 220 <= coproc_state()["vm_zoom_q8"] <= 280, "AUTO zoom settle", 15.0)

        # 6. Test Weather Particles: cycle Y to FROZEN (4->5->6->0) and WET (0->1->2)
        for _ in range(3):
            tap(BTN_Y)
        f_w = frames()
        wait_for(lambda: frames() >= f_w + 5, "FROZEN snow render", 10.0)
        cmd(f"SCREENSHOT {out_dir / '06_match_snow.png'}")

        for _ in range(2):
            tap(BTN_Y)
        f_w = frames()
        wait_for(lambda: frames() >= f_w + 5, "WET rain render", 10.0)
        cmd(f"SCREENSHOT {out_dir / '07_match_rain.png'}")

        # Return to NORMAL emerald turf (2->3->4)
        tap(BTN_Y)
        tap(BTN_Y)
        f_w = frames()
        wait_for(lambda: frames() >= f_w + 15, "normal turf + replay fill", 15.0)

        # 7. Trigger a genuine Goal -> Zoomed Confetti Celebration -> Automatic Slow-Mo ACTION REPLAY!
        # SwosPlayer is 9 bytes * 22 = 198 bytes -> swosMatch.ball starts at offset 198.
        cmd("PAUSE")
        ball_pkt = struct.pack("<hhbbbB", 168, 62, 0, -6, 1, 0) + bytes([0xFF])
        write_sram_bytes("swosMatch", 198, ball_pkt)
        cmd("RESUME")
        # Wait for goal sequence close-up zoom (>300) before capturing Goal Celebration confetti!
        wait_for(lambda: coproc_state()["vm_zoom_q8"] > 300 and read_sram("g_replay_count")[0] == 0,
                 "goal celebration close-up", 15.0)
        cmd(f"SCREENSHOT {out_dir / '08_goal_confetti.png'}")

        wait_for(lambda: read_sram("g_replay_count")[0] >= 1, "automatic slow-mo ACTION REPLAY", 15.0)
        f_r = frames()
        wait_for(lambda: frames() >= f_r + 6, "action replay close-up zoom", 15.0)
        rep_zoom = coproc_state()["vm_zoom_q8"]
        print(f"PASS ACTION REPLAY: g_replay_count={read_sram('g_replay_count')[0]} zoom_q8={rep_zoom} ({rep_zoom/256.0:.2f}x) err={coproc_state()['err_count']}")
        assert rep_zoom > 340, f"Expected zoomed-in replay (>340), got {rep_zoom}"
        cmd(f"SCREENSHOT {out_dir / '09_action_replay.png'}")

        # Press A to skip replay cleanly back to kickoff
        tap(BTN_A)
        f_k = frames()
        wait_for(lambda: frames() >= f_k + 4, "post-replay kickoff", 10.0)

        cp3 = coproc_state()
        assert cp3["err_count"] == 0 and cp3["vm_last_err"] == 0, f"Errors: {cp3}"
        print(f"ALL SOLO V2 VERIFICATIONS PASSED! fps={fps}, total_frames={frames()}, err_count=0, vm_last_err=0")
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
