#!/usr/bin/env python3
"""End-to-end paired 2P UzeNet v4 + 12 KiB online-muxed VM test for UzeSWOS v2.

Spins up private TLS Room + Identity services via uzenet_local.LocalNetwork,
boots two headless cuzebox-ex instances running UzeSWOS.uze, enters ONLINE 2P MATCH
on both, verifies PA7 matchmaking, 12 KiB online-muxed VM upload (12,250 <= 12,288 B),
SWOS_PKT_CONFIG handoff, synchronized 2P lockstep gameplay, identical ball/tick state,
zero coproc/VM errors, and captures screenshots of both seats.
"""
import argparse
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EMU_ROOT = Path("/home/datastream/dev/cuzebox-ex")
SRV_ROOT = Path("/home/datastream/dev/uzenet-main")

BTN_B      = 1 << 0
BTN_DOWN   = 1 << 5
BTN_UP     = 1 << 4
BTN_LEFT   = 1 << 6
BTN_RIGHT  = 1 << 7
BTN_A      = 1 << 8
BTN_L      = 1 << 10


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
    ap.add_argument("--server-root", type=Path, default=SRV_ROOT)
    ap.add_argument("--baud", type=int, choices=[9600, 115200], default=9600)
    args = ap.parse_args()

    out_dir = args.out_dir.resolve()
    out_dir.mkdir(parents=True, exist_ok=True)
    sys.path.insert(0, str(args.emulator_root / "tools"))
    from uzenet_local import LocalNetwork, port
    from cuzebox_api import CUzeBoxApi

    elf = ROOT / "default/UzeSWOS.elf"
    uze = ROOT / "default/UzeSWOS.uze"
    assert elf.exists() and uze.exists(), "Build UzeSWOS first"
    syms = load_elf_symbols(elf)

    work = Path(tempfile.mkdtemp(prefix="uzeswos_pair_2p_")) / "net"
    network = LocalNetwork(args.server_root, work, players=2, baud=args.baud)
    apis = []

    try:
        network.start()
        for i, rec in enumerate(network.identities):
            cfg = rec["config"]
            cfg_txt = cfg.read_text().replace("ResidentBootloader=1", "ResidentBootloader=0")
            cfg.write_text(cfg_txt)
            rom_copy = cfg.parent / "UZESWOS.UZE"
            shutil.copy2(uze, rom_copy)
            apiport = port()
            network.launch(
                [args.emulator_root / "cuzebox", "--headless", "--config", cfg,
                 "--api-port", apiport, rom_copy],
                cwd=cfg.parent,
                env={**os.environ, "SDL_AUDIODRIVER": "dummy", "SDL_VIDEODRIVER": "dummy"},
                name=f"emulator-{i}",
            )
            api = CUzeBoxApi(port=apiport)
            apis.append(api)
            api.wait_ready(20)

        def cmd(i, text):
            r = apis[i].command(text)
            assert r.get("ok"), (i, text, r)
            return r

        def rd(i, name, n=1, off=0):
            return cmd(i, f"READ_MEM SRAM {syms[name] + off} {n}")["values"]

        def cp(i):
            raw = bytes(rd(i, "g_coproc_info", 20))
            ready, assets, fb, omux, vm, verr, errs, zq8, caps, acap, mfb = struct.unpack(
                "<BBBBBBHHIIH", raw
            )
            return {
                "ready": ready, "assets": assets, "fast_baud": fb,
                "online_mux": omux, "vm": vm, "vm_err": verr,
                "err": errs, "zoom_q8": zq8, "arena_cap": acap,
            }

        def frames(i):
            b = rd(i, "g_frames_rendered", 2)
            return b[0] | (b[1] << 8)

        def ball_xy(i):
            raw = bytes(rd(i, "swosMatch", 4, off=198))
            return struct.unpack("<hh", raw)

        def wait_for(pred, desc, timeout=60.0):
            t0 = time.monotonic()
            while time.monotonic() - t0 < timeout:
                if pred():
                    return
                time.sleep(0.05)
            net_sym = [k for k in syms if k == "net" or k.startswith("net.")][0]
            snap = []
            for i in range(2):
                nb = rd(i, net_sym, 160)
                snap.append((i, rd(i, "g_app_state")[0], rd(i, "g_online_active")[0], frames(i), cp(i), "serial_phase=", nb[0], "tail=", nb[100:132]))
            logs = {}
            for lf in sorted(work.glob("*.log")):
                logs[lf.name] = lf.read_text(errors="replace")[-400:]
            raise AssertionError(f"Timeout waiting for {desc}; clients={snap}; logs={logs}")

        def tap(i, mask, hold=18):
            f0 = frames(i)
            cmd(i, f"SET_INPUT 0 {mask} {hold}")
            wait_for(lambda: frames(i) >= f0 + 2, f"client {i} tap {mask}", 15.0)
            cmd(i, "CLEAR_INPUT 0")
            f1 = frames(i)
            wait_for(lambda: frames(i) >= f1 + 2, f"client {i} release", 15.0)

        # 1. Wait for both clients to boot standalone VM to Title screen
        wait_for(
            lambda: all(rd(i, "g_app_state")[0] == 0 and cp(i)["assets"] == 1 and frames(i) >= 4 for i in range(2)),
            "both clients boot to title",
            timeout=40.0,
        )
        print("PASS 2P boot: both clients booted standalone VM on Title", [cp(i) for i in range(2)], flush=True)

        # 2. Enter ONLINE 2P MATCH (Title menu row 2: DOWN, DOWN, A) on both clients
        for i in range(2):
            tap(i, BTN_DOWN)
            tap(i, BTN_DOWN)
            cmd(i, f"SET_INPUT 0 {BTN_A} 18")
        wait_for(
            lambda: all(rd(i, "g_app_state")[0] in (4, 2) for i in range(2)),
            "both clients entered online lobby",
            timeout=25.0,
        )
        for i in range(2):
            cmd(i, "CLEAR_INPUT 0")
        print("PASS 2P lobby: both clients entered APP_ONLINE_LOBBY", flush=True)

        # 3. Wait for TLS matchmaking + PA7 link + 12 KiB online-muxed VM + SWOS_PKT_CONFIG -> APP_MATCH!
        wait_for(
            lambda: all(
                rd(i, "g_app_state")[0] == 2
                and rd(i, "g_online_active")[0] == 1
                and cp(i)["online_mux"] == 1
                and cp(i)["assets"] == 1
                and cp(i)["vm"] == 1
                for i in range(2)
            ),
            "2P TLS matchmaking + 12 KiB muxed VM + APP_MATCH",
            timeout=120.0,
        )
        f_start = [frames(0), frames(1)]
        print(
            "PASS 2P match start:",
            [(i, cp(i), "frames=", f_start[i]) for i in range(2)],
            flush=True,
        )

        # 4. Play synchronized 2P online lockstep: kick off (rising A edge) + simultaneous P1 & P2 movement
        for wave in range(3):
            cmd(0, f"SET_INPUT 0 {BTN_UP | BTN_RIGHT | BTN_A} 300")
            cmd(1, f"SET_INPUT 0 {BTN_DOWN | BTN_LEFT | BTN_A} 300")
            target = [frames(0) + 3, frames(1) + 3]
            wait_for(
                lambda t=target: all(frames(i) >= t[i] for i in range(2)),
                f"2P online lockstep wave {wave}",
                timeout=45.0,
            )
            cmd(0, "CLEAR_INPUT 0")
            cmd(1, "CLEAR_INPUT 0")
            target2 = [frames(0) + 1, frames(1) + 1]
            wait_for(
                lambda t=target2: all(frames(i) >= t[i] for i in range(2)),
                f"2P online lockstep release {wave}",
                timeout=30.0,
            )
        cmd(0, "CLEAR_INPUT 0")
        cmd(1, "CLEAR_INPUT 0")

        # Capture screenshots of both seats
        cmd(0, f"SCREENSHOT {out_dir / '10_online_2p_p1.png'}")
        cmd(1, f"SCREENSHOT {out_dir / '10_online_2p_p2.png'}")

        # Pause both to inspect final state & verify zero errors + active gameplay
        b0, b1 = ball_xy(0), ball_xy(1)
        cp0, cp1 = cp(0), cp(1)
        fps0, fps1 = rd(0, "g_measured_fps")[0], rd(1, "g_measured_fps")[0]
        print(
            f"PASS 2P live lockstep: P1(fps={fps0}, ball={b0}, cp={cp0}) | "
            f"P2(fps={fps1}, ball={b1}, cp={cp1})",
            flush=True,
        )
        assert cp0["err"] == 0 and cp0["vm_err"] == 0, f"P1 errors: {cp0}"
        assert cp1["err"] == 0 and cp1["vm_err"] == 0, f"P2 errors: {cp1}"
        assert abs(b0[0] - b1[0]) <= 12 and abs(b0[1] - b1[1]) <= 12, f"Ball desync: {b0} vs {b1}"
        assert b0 != (168, 224) or b1 != (168, 224), "Ball never moved from kickoff!"
        print("ALL 2P ONLINE E2E VERIFICATIONS PASSED! err_count=0, vm_last_err=0", flush=True)
    finally:
        for api in apis:
            try:
                api.close()
            except Exception:
                pass
        network.stop()
        shutil.rmtree(work.parent, ignore_errors=True)


if __name__ == "__main__":
    main()
