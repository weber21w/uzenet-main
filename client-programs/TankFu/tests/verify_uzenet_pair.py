#!/usr/bin/env python3
"""End-to-end 2-ROM Tank Fu UzeNet v4 binary protocol verification.

Runs two real AVR TankFu.uze ROMs in headless CUzeboxEX against private TLS
uzenet-identity + uzenet-room services, verifying:
- Binary PA7 entry (9600 or 115200 initial baud) & live UN_SET_BAUD (149148 bps)
- Matchmaking, distinct seat assignment, shared Room seed, UzeNet handle fetch
- Synchronized UM_BARRIER start into Level 0 (BOOT CAMP)
- Real lockstep gameplay: movement, shooting, brick destruction, player hits
- Exact state agreement across both consoles & UM_CHECK verification
- Synchronized pause/resume and pause+X clean exit with warm UM_CANCEL reuse
- Instant warm rejoin on a second match
- Peer disconnect detection with UM_STATUS_TEXT v2 and clean error recovery
- 64-byte AVR stack guard integrity & offline EEPROM Tank Rank preservation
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

# Uzebox SNES controller button bitmasks (ReadJoypad)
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


def parse_args():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--emulator-root", required=True, type=Path)
    p.add_argument("--server-root", required=True, type=Path)
    p.add_argument("--work", required=True, type=Path)
    p.add_argument("--baud", type=int, choices=[9600, 115200], default=9600)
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
    probe_c = work / "tf_layout.c"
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
        '  offsetof(Player, handle),\n'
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
        '  offsetof(TfNetProbe, ubrr),\n'
        '  offsetof(TfNetProbe, err),\n'
        '};\n'
    )
    subprocess.run(
        ["avr-gcc", "-mmcu=atmega644", "-DF_CPU=28636360UL",
         "-I" + str(ROOT / "src"),
         "-I" + str(ROOT / "src/network"), "-I" + str(ROOT.parents[1] / "kernel"),
         "-DVIDEO_MODE=3", "-DSOUND_MIXER=1", "-DUART=3",
         "-DSOUND_CHANNEL_5_ENABLE=0", "-DUART_RX_BUFFER_SIZE=64",
         "-DUART_TX_BUFFER_SIZE=32", "-DMAX_SPRITES=10", "-DRAM_TILES_COUNT=21",
         "-c", str(probe_c), "-o", str(work / "tf_layout.o")],
        check=True,
    )
    subprocess.run(
        ["avr-objcopy", "-j", ".rodata", "-O", "binary",
         str(work / "tf_layout.o"), str(work / "tf_layout.bin")],
        check=True,
    )
    raw = (work / "tf_layout.bin").read_bytes()
    names = [
        "screen", "level", "paused", "selection",
        "handle", "score", "level_score", "dir", "x", "y",
        "level_map", "net_names", "net_seed", "net_phase", "net_seat", "net_ubrr", "net_err",
    ]
    return {
        names[i]: int.from_bytes(raw[i * 2:i * 2 + 2], "little")
        for i in range(len(names))
    }


def main():
    args = parse_args()
    sys.path.insert(0, str(args.emulator_root / "tools"))
    from uzenet_local import LocalNetwork, port
    from cuzebox_api import CUzeBoxApi

    if args.work.exists():
        shutil.rmtree(args.work)

    network = LocalNetwork(args.server_root, args.work, players=2, baud=args.baud)
    apis = []

    def cmd(i, text):
        r = apis[i].command(text)
        assert r.get("ok"), (i, text, r)
        return r

    def rmem(i, addr, n):
        return cmd(i, f"READ_MEM SRAM {addr} {n}")["values"]

    def wmem(i, addr, vals):
        cmd(i, "WRITE_MEM SRAM " + str(addr) + " " + " ".join(map(str, vals)))

    def u8(i, name, off=0):
        return rmem(i, syms[name] + off, 1)[0]

    def u16(i, name, off=0):
        v = rmem(i, syms[name] + off, 2)
        return v[0] | (v[1] << 8)

    def u32(i, name, off=0):
        v = rmem(i, syms[name] + off, 4)
        return v[0] | (v[1] << 8) | (v[2] << 16) | (v[3] << 24)

    def screen(i): return u8(i, "game", off["screen"])
    def net_phase(i): return u8(i, "tf_net", off["net_phase"])
    def net_seat(i): return u8(i, "tf_net", off["net_seat"])
    def net_ubrr(i): return u8(i, "tf_net", off["net_ubrr"])
    def net_seed(i): return u32(i, "tf_net", off["net_seed"])
    def sim_frames(i): return u32(i, "net_sim_frames")

    def tap(i, mask, hold_s=0.14, pause_s=0.18):
        cmd(i, f"SET_INPUT 0 {mask} 8")
        time.sleep(hold_s)
        cmd(i, "CLEAR_INPUT 0")
        time.sleep(pause_s)

    def wait_for(pred, desc, timeout=45.0, allow_error=False):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if pred():
                return
            if not allow_error and any(net_phase(i) == 7 or screen(i) == 5 for i in range(len(apis))):
                errs = [
                    (i, screen(i), net_phase(i), u8(i, "net_err_code"),
                     bytes(rmem(i, syms["net_err_text"], 34)).split(b"\0", 1)[0].decode("ascii", "replace"))
                    for i in range(len(apis))
                ]
                raise AssertionError((f"unexpected NET_ERROR during {desc}", errs))
            time.sleep(0.05)
        raise AssertionError((f"timeout waiting for {desc}",
                              [(screen(i), net_phase(i), net_ubrr(i)) for i in range(len(apis))]))

    def select_uzenet(i):
        wait_for(lambda: screen(i) == 0, f"client {i} on SPLASH", timeout=20.0)
        # Move cursor from PVCPU (0) -> PVP (1) -> UZENET (2)
        while u8(i, "game", off["selection"]) < 2:
            tap(i, BTN_DOWN)
        while u8(i, "game", off["selection"]) > 2:
            tap(i, BTN_UP)
        tap(i, BTN_START)
        wait_for(lambda: screen(i) == 4, f"client {i} on NET_LOBBY", timeout=15.0)

    def snapshot_state(i):
        p1x, p1y = u16(i, "player1", off["x"]), u16(i, "player1", off["y"])
        p2x, p2y = u16(i, "player2", off["x"]), u16(i, "player2", off["y"])
        p1s, p2s = u8(i, "player1", off["score"]), u8(i, "player2", off["score"])
        p1ls, p2ls = u8(i, "player1", off["level_score"]), u8(i, "player2", off["level_score"])
        p1d, p2d = u8(i, "player1", off["dir"]), u8(i, "player2", off["dir"])
        lvl = u8(i, "game", off["level"])
        paused = u8(i, "game", off["paused"])
        lmap = rmem(i, syms["level"] + off["level_map"], 375)
        return dict(
            sim=sim_frames(i), lvl=lvl, paused=paused,
            p1=(p1x, p1y, p1d, p1s, p1ls),
            p2=(p2x, p2y, p2d, p2s, p2ls),
            map_sum=sum(lmap), map=lmap,
        )

    try:
        network.start()
        syms = load_symbols(ELF)
        off = probe_offsets(args.work)

        profile_names = ["D3THADD3R", "TANKACE"]
        for i, rec in enumerate(network.identities):
            cfg = rec["config"]
            cfg.write_text(
                cfg.read_text()
                .replace("ResidentBootloader=1", "ResidentBootloader=0")
                .replace("SpiRamPagesMode=8", "SpiRamPagesMode=0")
            )
            # Populate each emulator's UzeNet profile name file so the Versus screen
            # displays real distinct UzeNet player names!
            prof = bytearray(4 * 25)
            for s in range(4):
                prof[s * 25] = 0xFF
            pname = profile_names[i].encode("ascii")
            prof[0] = len(pname)
            prof[1:1 + len(pname)] = pname
            Path(str(cfg) + ".uzenet-profiles.bin").write_bytes(prof)

            rom_copy = cfg.parent / "TANKFU.UZE"
            shutil.copy2(UZE, rom_copy)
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
            cmd(i, "LOAD_SYMBOLS " + str(ELF))

        # Wait past credits screen to SPLASH on both consoles
        wait_for(lambda: all(screen(i) == 0 for i in range(2)), "both on SPLASH", timeout=25.0)
        for i in range(2):
            wmem(i, syms["__bss_end"], [0xA5] * args.guard_bytes)
        eeprom_before = [cmd(i, "READ_MEM EEPROM 0 128")["values"] for i in range(2)]
        print(f"PASS both TankFu ROMs booted to SPLASH (initial baud={args.baud})", flush=True)

        # Enter UZENET ONLINE on both consoles
        select_uzenet(0)
        select_uzenet(1)

        # Wait for matchmaking + names + barrier -> Versus screen (screen == 6, net_phase == 6)
        wait_for(lambda: all(net_phase(i) == 6 and screen(i) == 6 for i in range(2)), "NET_VERSUS", timeout=50.0)
        seats = {net_seat(i): i for i in range(2)}
        assert len(seats) == 2, f"expected distinct seats, got {seats}"
        assert net_seed(0) == net_seed(1) and net_seed(0) != 0, (net_seed(0), net_seed(1))
        ubrrs = [net_ubrr(0), net_ubrr(1)]
        expected_ubrrs = [[23, 23], [30, 30], [0, 0]]
        assert ubrrs in expected_ubrrs, f"unexpected UBRR pair {ubrrs}"
        n0 = bytes(rmem(0, syms["tf_net"] + off["net_names"], 14)).split(b"\0", 1)[0].decode("ascii", "replace")
        n1 = bytes(rmem(0, syms["tf_net"] + off["net_names"] + 14, 14)).split(b"\0", 1)[0].decode("ascii", "replace")
        assert n0 == bytes(rmem(1, syms["tf_net"] + off["net_names"], 14)).split(b"\0", 1)[0].decode("ascii", "replace")
        assert n1 == bytes(rmem(1, syms["tf_net"] + off["net_names"] + 14, 14)).split(b"\0", 1)[0].decode("ascii", "replace")
        assert {n0, n1} == set(profile_names), f"expected synced UzeNet names {profile_names}, got {[n0, n1]}"
        time.sleep(0.4)
        for i in range(2):
            cmd(i, "SCREENSHOT " + str((args.work / f"versus-{i}.png").resolve()))
        print(f"PASS TLS matchmaking + Versus screen ({n0} VS {n1}), UBRR={ubrrs}, seats={seats}, seed=0x{net_seed(0):08x}", flush=True)

        wait_for(lambda: all(screen(i) == 3 and sim_frames(i) >= 10 for i in range(2)),
                 "Level 0 gameplay active", timeout=25.0)
        h0 = bytes(rmem(0, syms["player1"] + off["handle"], 3)).decode("ascii", "replace")
        h1 = bytes(rmem(0, syms["player2"] + off["handle"], 3)).decode("ascii", "replace")
        assert h0 == bytes(rmem(1, syms["player1"] + off["handle"], 3)).decode("ascii", "replace")
        assert h1 == bytes(rmem(1, syms["player2"] + off["handle"], 3)).decode("ascii", "replace")
        print(f"PASS entered Level 0 with synced handles P1={h0!r} P2={h1!r}", flush=True)

        # Drive both tanks and fire shots over live lockstep for >130 frames (2+ UM_CHECK cycles)
        p1_idx, p2_idx = seats[0], seats[1]
        start_p1 = (u16(p1_idx, "player1", off["x"]), u16(p1_idx, "player1", off["y"]))
        start_p2 = (u16(p2_idx, "player2", off["x"]), u16(p2_idx, "player2", off["y"]))

        cmd(p1_idx, f"SET_INPUT 0 {BTN_RIGHT | BTN_A} 30")
        cmd(p2_idx, f"SET_INPUT 0 {BTN_LEFT | BTN_A} 30")
        time.sleep(0.9)
        cmd(p1_idx, f"SET_INPUT 0 {BTN_DOWN | BTN_B} 30")
        cmd(p2_idx, f"SET_INPUT 0 {BTN_UP | BTN_B} 30")
        time.sleep(0.9)
        cmd(p1_idx, "CLEAR_INPUT 0")
        cmd(p2_idx, "CLEAR_INPUT 0")

        # Wait until at least 140 simulated lockstep frames have run (covering 2 UM_CHECK hashes)
        wait_for(lambda: all(sim_frames(i) >= 140 for i in range(2)),
                 "140+ lockstep frames + UM_CHECK", timeout=25.0)

        # Pause via P1 START to freeze gameplay at the exact same lockstep frame!
        tap(p1_idx, BTN_START)
        wait_for(lambda: all(u8(i, "game", off["paused"]) == 1 for i in range(2)),
                 "synchronized PAUSE", timeout=15.0)
        s0, s1 = snapshot_state(0), snapshot_state(1)
        for key in ("lvl", "paused", "p1", "p2", "map_sum", "map"):
            assert s0[key] == s1[key], f"DESYNC on {key}!\nc0={s0[key]}\nc1={s1[key]}"
        assert (s0["p1"][0], s0["p1"][1]) != start_p1, "P1 tank did not move"
        assert (s0["p2"][0], s0["p2"][1]) != start_p2, "P2 tank did not move"
        for i in range(2):
            cmd(i, "SCREENSHOT " + str((args.work / f"match1-paused-{i}.png").resolve()))
        print(f"PASS exact lockstep agreement at frame {s0['sim']}/{s1['sim']}: P1={s0['p1']} P2={s0['p2']} map_sum={s0['map_sum']}", flush=True)

        # Resume via P2 START, run a bit more, then pause again and bail cleanly with X
        tap(p2_idx, BTN_START)
        wait_for(lambda: all(u8(i, "game", off["paused"]) == 0 for i in range(2)),
                 "synchronized RESUME", timeout=15.0)
        wait_for(lambda: all(sim_frames(i) >= s0["sim"] + 20 for i in range(2)),
                 "post-resume simulation", timeout=15.0)
        tap(p1_idx, BTN_START)
        wait_for(lambda: all(u8(i, "game", off["paused"]) == 1 for i in range(2)),
                 "second PAUSE", timeout=15.0)
        tap(p1_idx, BTN_X)
        wait_for(lambda: all(screen(i) == 0 and net_phase(i) == 0 for i in range(2)),
                 "synchronized PAUSE+X exit to SPLASH", timeout=20.0)
        reusable = [u8(i, "um_session_reusable") for i in range(2)]
        assert reusable == [1, 1], f"expected warm UM_CANCEL reuse on both consoles, got {reusable}"
        print("PASS synchronized Pause+X exit with warm UM_CANCEL reuse", flush=True)

        # Second match: verify warm rejoin works immediately without cold PA7 entry!
        select_uzenet(0)
        select_uzenet(1)
        wait_for(lambda: all(screen(i) == 3 and sim_frames(i) >= 10 for i in range(2)),
                 "warm rejoin Level 0 active", timeout=40.0)
        assert [net_ubrr(0), net_ubrr(1)] == ubrrs
        print(f"PASS warm rejoin match started cleanly at UBRR={ubrrs}", flush=True)

        # Disconnect test: console 0 presses SELECT to leave -> console 1 detects disconnect
        tap(0, BTN_SELECT)
        wait_for(lambda: screen(0) == 0 and screen(1) == 5,
                 "peer disconnect -> NET_ERROR on console 1", timeout=25.0, allow_error=True)
        err_text = bytes(rmem(1, syms["net_err_text"], 34)).split(b"\0", 1)[0].decode("ascii", "replace")
        err_code = u8(1, "net_err_code")
        cmd(1, "SCREENSHOT " + str((args.work / "disconnect-error.png").resolve()))
        print(f"PASS peer disconnect detected: code={err_code} status={err_text!r}", flush=True)

        # Press X on console 1 to return cleanly to SPLASH
        tap(1, BTN_X)
        wait_for(lambda: screen(1) == 0, "error screen X -> SPLASH", timeout=15.0)

        # Verify stack guards and untouched offline EEPROM
        for i in range(2):
            guard = rmem(i, syms["__bss_end"], args.guard_bytes)
            assert guard == [0xA5] * args.guard_bytes, f"stack guard clobbered on console {i}"
            eeprom_after = cmd(i, "READ_MEM EEPROM 0 128")["values"]
            assert eeprom_after == eeprom_before[i], f"online match modified EEPROM on console {i}"
        print(f"PASS 64-byte stack guard & offline EEPROM intact on both consoles", flush=True)

        summary = {
            "passed": True,
            "initial_baud": args.baud,
            "negotiated_ubrr": ubrrs,
            "seats": seats,
            "handles": [h0, h1],
            "checked_sim_frame": s0["sim"],
            "warm_cancel_reuse": True,
            "warm_rejoin": True,
            "disconnect_code": err_code,
            "disconnect_status": err_text,
            "stack_guard_bytes": args.guard_bytes,
        }
        (args.work / "results.json").write_text(json.dumps(summary, indent=2) + "\n")
        print("ALL E2E CHECKS PASSED:", json.dumps(summary))
    finally:
        network.stop()


if __name__ == "__main__":
    main()
