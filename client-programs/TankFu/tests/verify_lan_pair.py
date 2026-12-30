#!/usr/bin/env python3
"""End-to-end 2-ROM Tank Fu SoftAP LAN (AT+UNROOM) verification — zero server!

Launches two headless CUzeboxEX instances with NO uzenet-room or uzenet-identity
server at all. Console 1 starts LAN JOIN first (exercising retry while waiting
for host), Console 0 starts LAN HOST on the same slot, and both verify:
- AT+UNROOM=1,<slot> / AT+UNROOM=2,<slot> -> PA7 binary v4 entry
- Local UrRoomCore matchmaking, distinct seats, shared seed, synced names
- LAN MATCH Versus screen with player names
- 140+ frames of bit-for-bit deterministic lockstep gameplay + UM_CHECK
- Synchronized Pause+X clean exit + ESP reset teardown
- 64-byte AVR stack guard integrity
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ELF = ROOT / "src/default/TankFu.elf"
UZE = ROOT / "src/default/TankFu.uze"

BTN_Y      = 1 << 1
BTN_SELECT = 1 << 2
BTN_START  = 1 << 3
BTN_UP     = 1 << 4
BTN_DOWN   = 1 << 5
BTN_LEFT   = 1 << 6
BTN_RIGHT  = 1 << 7
BTN_A      = 1 << 8
BTN_B      = 1 << 0
BTN_X      = 1 << 9


def parse_args():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--emulator-root", required=True, type=Path)
    p.add_argument("--work", required=True, type=Path)
    p.add_argument("--baud", type=int, choices=[9600, 115200], default=9600)
    p.add_argument("--slot", type=int, default=2)
    p.add_argument("--guard-bytes", type=int, default=64)
    return p.parse_args()


def load_symbols(elf: Path) -> dict:
    raw = subprocess.check_output(["avr-nm", str(elf)], text=True)
    syms = {}
    for line in raw.splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[1].lower() in ("b", "d"):
            syms[parts[2]] = int(parts[0], 16) - 0x800000
    return syms


def probe_offsets(work: Path) -> dict:
    probe_c = work / "tf_lan_layout.c"
    probe_c.write_text(
        '#include <stddef.h>\n'
        '#include <uzebox.h>\n'
        '#define PATCH_TANK_EXPLODE 0\n'
        '#include "types.h"\n'
        '#include "network/un_minimal.h"\n'
        'typedef struct { UnMinimal s; uint8_t req[26]; char st[34]; uint8_t h[2][3]; char names[2][14]; '
        'uint32_t compat, seed, cf, ch; uint16_t sent, start, nat; '
        'uint8_t phase, seat, op, ubrr, sub, err; } TfNetProbe;\n'
        'const uint16_t off[] = {\n'
        '  offsetof(Game, current_screen),\n'
        '  offsetof(Game, current_level),\n'
        '  offsetof(Game, paused),\n'
        '  offsetof(Game, selection),\n'
        '  offsetof(Player, netMessage) + offsetof(NetMessage, score),\n'
        '  offsetof(Player, netMessage) + offsetof(NetMessage, level_score),\n'
        '  offsetof(Player, netMessage) + offsetof(NetMessage, shared) + offsetof(SpriteShared, direction),\n'
        '  offsetof(Player, netMessage) + offsetof(NetMessage, shared) + offsetof(SpriteShared, x),\n'
        '  offsetof(Player, netMessage) + offsetof(NetMessage, shared) + offsetof(SpriteShared, y),\n'
        '  offsetof(Level, level_map),\n'
        '  offsetof(TfNetProbe, names),\n'
        '  offsetof(TfNetProbe, seed),\n'
        '  offsetof(TfNetProbe, phase),\n'
        '  offsetof(TfNetProbe, seat),\n'
        '};\n'
    )
    subprocess.run(
        ["avr-gcc", "-mmcu=atmega644", "-DF_CPU=28636360UL",
         "-I" + str(ROOT / "src"),
         "-I" + str(ROOT / "src/network"), "-I" + str(ROOT.parents[1] / "kernel"),
         "-DVIDEO_MODE=3", "-DSOUND_MIXER=1", "-DUART=3",
         "-DSOUND_CHANNEL_5_ENABLE=0", "-DUART_RX_BUFFER_SIZE=64",
         "-DUART_TX_BUFFER_SIZE=32", "-DMAX_SPRITES=10", "-DRAM_TILES_COUNT=21",
         "-c", str(probe_c), "-o", str(work / "tf_lan_layout.o")],
        check=True,
    )
    subprocess.run(
        ["avr-objcopy", "-j", ".rodata", "-O", "binary",
         str(work / "tf_lan_layout.o"), str(work / "tf_lan_layout.bin")],
        check=True,
    )
    raw = (work / "tf_lan_layout.bin").read_bytes()
    names = [
        "screen", "level", "paused", "selection",
        "score", "level_score", "dir", "x", "y",
        "level_map", "net_names", "net_seed", "net_phase", "net_seat",
    ]
    return {
        names[i]: int.from_bytes(raw[i * 2:i * 2 + 2], "little")
        for i in range(len(names))
    }


def main():
    args = parse_args()
    sys.path.insert(0, str(args.emulator_root / "tools"))
    from test_uzenet_room import port
    from cuzebox_api import CUzeBoxApi

    if args.work.exists():
        shutil.rmtree(args.work)
    args.work.mkdir(parents=True)

    syms = load_symbols(ELF)
    off = probe_offsets(args.work)
    procs, logs, apis = [], [], []
    profile_names = ["LANHOST", "LANJOIN"]

    def cmd(i, text):
        r = apis[i].command(text)
        assert r.get("ok"), (i, text, r)
        return r

    def rmem(i, addr, n):
        return cmd(i, f"READ_MEM SRAM {addr} {n}")["values"]

    def wmem(i, addr, vals):
        cmd(i, "WRITE_MEM SRAM " + str(addr) + " " + " ".join(map(str, vals)))

    def u8(i, name, o=0): return rmem(i, syms[name] + o, 1)[0]
    def u16(i, name, o=0):
        v = rmem(i, syms[name] + o, 2)
        return v[0] | (v[1] << 8)
    def u32(i, name, o=0):
        v = rmem(i, syms[name] + o, 4)
        return v[0] | (v[1] << 8) | (v[2] << 16) | (v[3] << 24)

    def screen(i): return u8(i, "game", off["screen"])
    def net_phase(i): return u8(i, "tf_net", off["net_phase"])
    def net_seat(i): return u8(i, "tf_net", off["net_seat"])
    def net_seed(i): return u32(i, "tf_net", off["net_seed"])
    def sim_frames(i): return u32(i, "net_sim_frames")

    def tap(i, mask, hold_s=0.14, pause_s=0.18):
        cmd(i, f"SET_INPUT 0 {mask} 8")
        time.sleep(hold_s)
        cmd(i, "CLEAR_INPUT 0")
        time.sleep(pause_s)

    def wait_for(pred, desc, timeout=45.0):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if pred():
                return
            if any(net_phase(i) == 7 or screen(i) == 5 for i in range(len(apis))):
                errs = [
                    (i, screen(i), net_phase(i), u8(i, "net_err_code"),
                     bytes(rmem(i, syms["net_err_text"], 34)).split(b"\0", 1)[0].decode("ascii", "replace"))
                    for i in range(len(apis))
                ]
                raise AssertionError((f"unexpected NET_ERROR during {desc}", errs))
            time.sleep(0.05)
        raise AssertionError((f"timeout waiting for {desc}",
                              [(screen(i), net_phase(i)) for i in range(len(apis))]))

    def select_lan(i, target_mode, slot):
        wait_for(lambda: screen(i) == 0, f"client {i} on SPLASH", timeout=20.0)
        # Navigate to LAN_PLAY (selection == 3)
        while u8(i, "game", off["selection"]) < 3:
            tap(i, BTN_DOWN)
        while u8(i, "lan_mode") != target_mode:
            tap(i, BTN_RIGHT)
        while u8(i, "lan_slot") != slot:
            tap(i, BTN_Y)
        tap(i, BTN_START)
        wait_for(lambda: screen(i) == 4, f"client {i} on NET_LOBBY", timeout=15.0)

    def snapshot_state(i):
        return dict(
            lvl=u8(i, "game", off["level"]),
            paused=u8(i, "game", off["paused"]),
            p1=(u16(i, "player1", off["x"]), u16(i, "player1", off["y"]),
                u8(i, "player1", off["dir"]), u8(i, "player1", off["score"]), u8(i, "player1", off["level_score"])),
            p2=(u16(i, "player2", off["x"]), u16(i, "player2", off["y"]),
                u8(i, "player2", off["dir"]), u8(i, "player2", off["score"]), u8(i, "player2", off["level_score"])),
            map=rmem(i, syms["level"] + off["level_map"], 375),
        )

    try:
        for i in range(2):
            folder = args.work / f"lan-{i}"
            folder.mkdir()
            cfg = folder / "config.cfg"
            cfg.write_text(
                "ResidentBootloader=0\nRenderPath=3\nSpiRamPagesMode=0\n"
                'SerialRoute="1"\nEspEmulationModel="1"\nEspAtFirmwareProfile="2"\n'
                f'Baud="{args.baud}"\nUartProfile="1"\nWifiMode="1"\n'
                'EspAtTranslinkEnabled="0"\n',
                encoding="utf-8",
            )
            prof = bytearray(4 * 25)
            for s in range(4):
                prof[s * 25] = 0xFF
            pname = profile_names[i].encode("ascii")
            prof[0] = len(pname)
            prof[1:1 + len(pname)] = pname
            Path(str(cfg) + ".uzenet-profiles.bin").write_bytes(prof)

            rom_copy = folder / "TANKFU.UZE"
            shutil.copy2(UZE, rom_copy)
            apiport = port()
            log = (args.work / f"lan-{i}.log").open("w", encoding="utf-8")
            logs.append(log)
            p = subprocess.Popen(
                [str(args.emulator_root / "cuzebox"), "--headless", "--config", str(cfg),
                 "--api-port", str(apiport), str(rom_copy)],
                cwd=folder,
                env={**os.environ, "SDL_AUDIODRIVER": "dummy", "SDL_VIDEODRIVER": "dummy"},
                stdout=log, stderr=log,
            )
            procs.append(p)
            api = CUzeBoxApi(port=apiport)
            apis.append(api)
            api.wait_ready(20)
            cmd(i, "LOAD_SYMBOLS " + str(ELF))

        wait_for(lambda: all(screen(i) == 0 for i in range(2)), "both on SPLASH", timeout=25.0)
        for i in range(2):
            wmem(i, syms["__bss_end"], [0xA5] * args.guard_bytes)
        print(f"PASS both ROMs booted for zero-server AT+UNROOM LAN test (baud={args.baud}, slot={args.slot})", flush=True)

        # Start JOIN (mode=2) slightly BEFORE HOST (mode=1) to verify host-wait retry!
        select_lan(1, 2, args.slot)
        time.sleep(0.5)
        select_lan(0, 1, args.slot)

        wait_for(lambda: all(net_phase(i) == 6 and screen(i) == 6 for i in range(2)),
                 "LAN NET_VERSUS", timeout=45.0)
        seats = {net_seat(i): i for i in range(2)}
        assert len(seats) == 2 and net_seed(0) == net_seed(1) and net_seed(0) != 0
        n0 = bytes(rmem(0, syms["tf_net"] + off["net_names"], 14)).split(b"\0", 1)[0].decode("ascii", "replace")
        n1 = bytes(rmem(0, syms["tf_net"] + off["net_names"] + 14, 14)).split(b"\0", 1)[0].decode("ascii", "replace")
        assert {n0, n1} == set(profile_names), (n0, n1)
        time.sleep(0.4)
        for i in range(2):
            cmd(i, "SCREENSHOT " + str((args.work / f"lan-versus-{i}.png").resolve()))
        print(f"PASS AT+UNROOM LAN matched + Versus screen ({n0} VS {n1}), seats={seats}, seed=0x{net_seed(0):08x}", flush=True)

        wait_for(lambda: all(screen(i) == 3 and sim_frames(i) >= 10 for i in range(2)),
                 "LAN Level 0 active", timeout=25.0)

        p1_idx, p2_idx = seats[0], seats[1]
        cmd(p1_idx, f"SET_INPUT 0 {BTN_RIGHT | BTN_A} 30")
        cmd(p2_idx, f"SET_INPUT 0 {BTN_LEFT | BTN_A} 30")
        time.sleep(0.9)
        cmd(p1_idx, "CLEAR_INPUT 0")
        cmd(p2_idx, "CLEAR_INPUT 0")

        wait_for(lambda: all(sim_frames(i) >= 140 for i in range(2)),
                 "LAN 140+ lockstep frames + UM_CHECK", timeout=25.0)
        tap(p1_idx, BTN_START)
        wait_for(lambda: all(u8(i, "game", off["paused"]) == 1 for i in range(2)),
                 "LAN synchronized PAUSE", timeout=15.0)
        s0, s1 = snapshot_state(0), snapshot_state(1)
        assert s0 == s1, f"LAN DESYNC!\nc0={s0}\nc1={s1}"
        print(f"PASS LAN exact lockstep agreement: P1={s0['p1']} P2={s0['p2']}", flush=True)

        # Clean synchronized Pause+X exit
        tap(p1_idx, BTN_X)
        wait_for(lambda: all(screen(i) == 0 and net_phase(i) == 0 for i in range(2)),
                 "LAN synchronized PAUSE+X exit", timeout=20.0)
        for i in range(2):
            assert rmem(i, syms["__bss_end"], args.guard_bytes) == [0xA5] * args.guard_bytes
        print("ALL AT+UNROOM LAN E2E CHECKS PASSED", flush=True)
        (args.work / "results.json").write_text(json.dumps({
            "passed": True, "baud": args.baud, "slot": args.slot,
            "seats": seats, "names": [n0, n1],
        }, indent=2) + "\n")
    finally:
        for p in procs:
            try:
                p.terminate()
                p.wait(timeout=3)
            except Exception:
                try:
                    p.kill()
                except Exception:
                    pass
        for log in logs:
            log.close()


if __name__ == "__main__":
    main()
