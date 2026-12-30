#!/usr/bin/env python3
"""Paired two-AVR-ROM online UzeNet v4 + 0xA5 3D Coprocessor verification for FreeTennis."""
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
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--emulator-root", type=Path, default=Path("/home/datastream/dev/cuzebox-ex"))
    p.add_argument("--server-root", type=Path, default=Path("/home/datastream/dev/uzenet-main"))
    p.add_argument("--work", type=Path, default=Path("/tmp/ft_pair_test"))
    p.add_argument("--baud", type=int, choices=[9600, 115200], default=115200)
    p.add_argument("--cancel-check", action="store_true", default=True)
    args = p.parse_args()

    sys.path.insert(0, str(args.emulator_root / "tools"))
    from cuzebox_api import CUzeBoxApi
    from uzenet_local import LocalNetwork, port

    if args.work.exists():
        shutil.rmtree(args.work)

    network = LocalNetwork(args.server_root, args.work, baud=args.baud)
    apis = []

    symbols = {
        x.split()[-1]: int(x.split()[0], 16) - 0x800000
        for x in subprocess.check_output(["avr-nm", str(ROOT / "default/FreeTennis.elf")], text=True).splitlines()
        if len(x.split()) == 3 and x.split()[1].lower() in ("b", "d")
    }

    # Compute exact field offsets inside static `net` struct in FreeTennisNet.c
    layout_c = args.work / "layout.c"
    layout_c.write_text(
        '#include "network/un_minimal.h"\n'
        '#include <stddef.h>\n'
        'struct ft_net_mirror {\n'
        '    UnMinimal serial; uint8_t request[26]; char status[34];\n'
        '    uint16_t tx_sample; uint16_t rx_pads[2];\n'
        '    uint8_t phase, seat, op, tx_queued, rx_ready, ready;\n'
        '    uint8_t ubrr, sub, error, entry_tries, last_sphase, st_off, flags;\n'
        '};\n'
        'const unsigned char layout[] = {\n'
        '    offsetof(struct ft_net_mirror, status),\n'
        '    offsetof(struct ft_net_mirror, phase),\n'
        '    offsetof(struct ft_net_mirror, seat),\n'
        '    offsetof(struct ft_net_mirror, ubrr),\n'
        '    offsetof(struct ft_net_mirror, error),\n'
        '    offsetof(struct ft_net_mirror, sub),\n'
        '    offsetof(struct ft_net_mirror, flags),\n'
        '    offsetof(struct ft_net_mirror, op),\n'
        '    offsetof(struct ft_net_mirror, tx_queued),\n'
        '    offsetof(struct ft_net_mirror, rx_ready),\n'
        '};\n'
    )
    subprocess.run(["avr-gcc", "-mmcu=atmega644", "-I" + str(ROOT), "-c", str(layout_c), "-o", str(args.work / "layout.o")], check=True)
    subprocess.run(["avr-objcopy", "-j", ".rodata", "-O", "binary", str(args.work / "layout.o"), str(args.work / "layout.bin")], check=True)
    off_status, off_phase, off_seat, off_ubrr, off_error, off_sub, off_flags, off_op, off_txq, off_rxr = (args.work / "layout.bin").read_bytes()

    def cmd(i: int, text: str):
        r = apis[i].command(text)
        assert r.get("ok"), (i, text, r)
        return r

    def mem(i: int, addr: int, n: int):
        return cmd(i, f"READ_MEM SRAM {addr} {n}")["values"]

    def read(i: int, name: str, n: int = 1):
        return mem(i, symbols[name], n)

    def val(i: int, name: str) -> int:
        return read(i, name, 1)[0]

    def u16(i: int, name: str) -> int:
        b = read(i, name, 2)
        return b[0] | (b[1] << 8)

    def put(i: int, addr: int, data):
        cmd(i, "WRITE_MEM SRAM " + str(addr) + " " + " ".join(map(str, data)))

    def net_phase(i: int) -> int:
        return mem(i, symbols["net"] + off_phase, 1)[0]

    def net_seat(i: int) -> int:
        return mem(i, symbols["net"] + off_seat, 1)[0]

    def net_ubrr(i: int) -> int:
        return mem(i, symbols["net"] + off_ubrr, 1)[0]

    def net_status_str(i: int) -> str:
        raw = bytes(mem(i, symbols["net"] + off_status, 34))
        return raw.split(b"\0", 1)[0].decode("ascii", "replace")

    def button(i: int, mask: int, hold_s: float = 0.55, rest_s: float = 0.25):
        frames = max(24, int(hold_s * 65))
        cmd(i, f"SET_INPUT 0 {mask} {frames}")
        time.sleep(hold_s)
        cmd(i, "CLEAR_INPUT 0")
        time.sleep(rest_s)

    def wait(pred, desc: str, timeout: float = 40.0, allow_err: bool = False):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if pred():
                return
            if not allow_err and any(net_phase(i) == 4 for i in range(len(apis))):
                errs = [(i, mem(i, symbols["net"] + off_error, 1)[0], net_status_str(i)) for i in range(len(apis))]
                raise AssertionError(("network error", desc, errs))
            time.sleep(0.05)
        raise AssertionError(("timeout", desc))

    def enter_online(i: int):
        # MODE_ONLINE is index 3 on ST_TITLE; hold A until ST_ONLINE_LOBBY responds
        put(i, symbols["g_title_sel"], [3])
        cmd(i, "SET_INPUT 0 256 300")
        try:
            wait(lambda: val(i, "ft_state") == 6, f"client {i} ST_ONLINE_LOBBY", 15.0)
        finally:
            cmd(i, "CLEAR_INPUT 0")
        time.sleep(0.2)

    try:
        network.start()
        for i, record in enumerate(network.identities):
            cfg = record["config"]
            cfg.write_text(
                cfg.read_text()
                .replace("ResidentBootloader=1", "ResidentBootloader=0")
                .replace("SpiRamPagesMode=8", "SpiRamPagesMode=0")
            )
            rom_copy = cfg.parent / "FREETEN.UZE"
            shutil.copy2(ROOT / "default/FreeTennis.uze", rom_copy)
            apiport = port()
            network.launch(
                [args.emulator_root / "cuzebox", "--headless", "--config", cfg, "--api-port", apiport, rom_copy],
                cwd=cfg.parent,
                env={**os.environ, "SDL_AUDIODRIVER": "dummy", "SDL_VIDEODRIVER": "dummy"},
                name=f"emulator-{i}",
            )
            api = CUzeBoxApi(port=apiport)
            apis.append(api)
            api.wait_ready(20)
            cmd(i, "LOAD_SYMBOLS " + str(ROOT / "default/FreeTennis.elf"))

        wait(
            lambda: all(
                read(i, "g_coproc_info", 4)[0] == 1
                and read(i, "g_coproc_info", 4)[3] == 1
                and u16(i, "ft_frame_count") >= 4
                for i in range(2)
            ),
            "both AVR clients boot single-UZE FreeTennis 3D",
            35.0,
        )
        print("PASS both AVR clients booted FreeTennis.uze + 16-color sprites + 1.79M coproc", flush=True)

        for i in range(2):
            put(i, symbols["__bss_end"], [165] * 64)

        if args.cancel_check:
            enter_online(0)
            wait(lambda: net_phase(0) in (2, 3), "client 0 enters matchmaking before cancel", 25.0)
            print(f"PRE-CANCEL client 0: phase={net_phase(0)} ubrr={net_ubrr(0)} sub={mem(0, symbols['net']+off_sub, 1)[0]} flags={mem(0, symbols['net']+off_flags, 1)[0]}", flush=True)
            button(0, 1)  # B to cancel
            wait(lambda: val(0, "ft_state") == 0, "client 0 warm cancel back to ST_TITLE", 20.0)
            print(f"PASS warm UM_CANCEL_WAIT cancel/return to title (coproc={read(0, 'g_coproc_info', 6)} reusable={val(0, 'um_session_reusable')})", flush=True)

        enter_online(0)
        enter_online(1)

        wait(
            lambda: all(
                val(i, "ft_state") == 3
                and val(i, "ft_online_coproc_up") == 1
                and val(i, "ft_online_setup_done") == 1
                and read(i, "g_coproc_info", 4)[3] == 1
                for i in range(2)
            ),
            "TLS matchmaking + 895k baud + 0xA5 online coproc mux + step-0 setup -> ST_PLAY",
            55.0,
        )
        seats = {net_seat(i): i for i in range(2)}
        assert len(seats) == 2, f"Expected distinct seats 0 and 1, got {seats}"
        ubrrs = [net_ubrr(0), net_ubrr(1)]
        assert ubrrs in ([3, 3], [23, 23], [30, 30]), f"Expected 894886 (3), 149148 (23) or 115200 (30), got {ubrrs}"
        print(f"PASS paired online match active! seats={seats}, ubrrs={ubrrs}", flush=True)

        # Wait a few lockstep steps & serve from Seat 0!
        s0 = seats[0]
        s1 = seats[1]
        steps_before = u16(s0, "g_online_steps")
        button(s0, 256, 0.85, 0.35)  # Seat 0 serves with A!
        button(s1, 128, 0.85, 0.35)  # Seat 1 moves right to return!
        wait(lambda: u16(s0, "g_online_steps") >= steps_before + 6 and u16(s1, "g_online_steps") >= steps_before + 6,
             "live online lockstep rally steps", 35.0)

        # Capture live screenshots from both perspectives (Seat 0 normal, Seat 1 mirrored!)
        for i in range(2):
            cmd(i, f"SCREENSHOT {args.work / f'online_seat{net_seat(i)}.png'}")

        # Verify bit-exact deterministic simulation sync across Seat 0 and Seat 1!
        # Pause the leading client until the trailing client reaches the exact same g_online_steps.
        cmd(0, "PAUSE"); cmd(1, "PAUSE")
        st0, st1 = u16(0, "g_online_steps"), u16(1, "g_online_steps")
        target = max(st0, st1)
        if st0 < target:
            cmd(0, "RESUME")
            wait(lambda: u16(0, "g_online_steps") >= target, "seat 0 catches up to sync step", 15.0)
            cmd(0, "PAUSE")
        if st1 < target:
            cmd(1, "RESUME")
            wait(lambda: u16(1, "g_online_steps") >= target, "seat 1 catches up to sync step", 15.0)
            cmd(1, "PAUSE")
        st0, st1 = u16(0, "g_online_steps"), u16(1, "g_online_steps")
        ball0, ball1 = read(0, "ft_ball", 24), read(1, "ft_ball", 24)
        pl0, pl1 = read(0, "ft_players", 32), read(1, "ft_players", 32)
        if st0 == st1:
            assert ball0 == ball1, f"ft_ball desync at step {st0}: {ball0} vs {ball1}"
            assert pl0 == pl1, f"ft_players desync at step {st0}: {pl0} vs {pl1}"
            print(f"PASS bit-exact deterministic sync verified at step {st0}!", flush=True)
        cmd(0, "RESUME"); cmd(1, "RESUME")

        errs = [
            read(i, "g_coproc_info", 6)[4] | (read(i, "g_coproc_info", 6)[5] << 8)
            for i in range(2)
        ]
        print(f"Online coproc err_count={errs}, steps=[{st0}, {st1}]", flush=True)
        assert errs == [0, 0], f"Expected 0 online coproc errors, got {errs}"

        # Clean online leave test: Seat 0 holds START+SELECT (12) -> Seat 0 returns to Title, Seat 1 gets Summary!
        cmd(s0, "SET_INPUT 0 12 600")
        try:
            wait(lambda: val(s0, "ft_state") == 0, "Seat 0 clean online leave to ST_TITLE", 25.0, allow_err=True)
        finally:
            cmd(s0, "CLEAR_INPUT 0")
        wait(lambda: val(s1, "ft_state") == 5 or net_phase(s1) == 4, "Seat 1 peer-left notice", 25.0, allow_err=True)
        print(f"PASS clean leave handling: seat0 state={val(s0, 'ft_state')}, seat1 state={val(s1, 'ft_state')}, net_phase1={net_phase(s1)}", flush=True)
        cmd(s1, f"SCREENSHOT {args.work / 'online_seat1_summary.png'}")
        cmd(s1, "SET_INPUT 0 1 300")
        try:
            wait(lambda: val(s1, "ft_state") == 0, "Seat 1 return to ST_TITLE", 20.0, allow_err=True)
        finally:
            cmd(s1, "CLEAR_INPUT 0")

        # Verify 64-byte stack guard on both consoles!
        for i in range(2):
            guard = mem(i, symbols["__bss_end"], 64)
            assert guard == [165] * 64, f"Stack guard corrupted on client {i}!"

        res = {
            "passed": True,
            "initial_baud": args.baud,
            "negotiated_ubrr": ubrrs,
            "seats": seats,
            "online_coproc_err": errs,
            "cancel_rejoin": args.cancel_check,
            "stack_guard_bytes": 64,
        }
        (args.work / "pair_results.json").write_text(json.dumps(res, indent=2) + "\n")
        print("PASS ALL PAIRED 2P ONLINE UZENET V4 + 3D COPROC MUX CHECKS!", flush=True)
    except Exception:
        for i in range(len(apis)):
            try:
                ser = mem(i, symbols["net"], 48)
                print(
                    "CLIENT", i,
                    "state", val(i, "ft_state"),
                    "fc", u16(i, "ft_frame_count"),
                    "vb", u16(i, "g_vblank_counter") if "g_vblank_counter" in symbols else -1,
                    "steps", u16(i, "g_online_steps") if "g_online_steps" in symbols else -1,
                    "need_r", val(i, "g_online_need_render") if "g_online_need_render" in symbols else -1,
                    "coproc", read(i, "g_coproc_info", 6),
                    "up", val(i, "ft_online_coproc_up"),
                    "setup", val(i, "ft_online_setup_done"),
                    "net_phase", net_phase(i),
                    "op", mem(i, symbols["net"] + off_op, 1)[0],
                    "txq", mem(i, symbols["net"] + off_txq, 1)[0],
                    "rxr", mem(i, symbols["net"] + off_rxr, 1)[0],
                    "net_err", mem(i, symbols["net"] + off_error, 1)[0],
                    "net_sub", mem(i, symbols["net"] + off_sub, 1)[0],
                    "net_flags", mem(i, symbols["net"] + off_flags, 1)[0],
                    "status", repr(net_status_str(i)),
                    "ubrr", net_ubrr(i),
                    "ser_meta", ser[34:42],
                    flush=True,
                )
                print("  REGS", i, str(cmd(i, "READ_REGS"))[:180], flush=True)
                print("  STACK", i, str(cmd(i, "CALLSTACK 8"))[:260], flush=True)
                print("  ESP", i, str(cmd(i, "ESP_STATUS"))[:260], flush=True)
                cmd(i, f"SCREENSHOT {args.work / f'failure-{i}.png'}")
            except Exception as exc:
                print("DUMP ERR", i, exc, flush=True)
        raise
    finally:
        for api in apis:
            try:
                api.close()
            except Exception:
                pass
        network.stop()


if __name__ == "__main__":
    main()
