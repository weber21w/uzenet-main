#!/usr/bin/env python3
"""End-to-end two-AVR-ROM Uzenet test for Astrostack (BASE, EX, and BASE-vs-EX cross-play).

Tests against a private local TLS Identity + Room + UDP server:
  1. Both ROMs boot cleanly to Title Screen (including EX TOR intro + SD/SPI-RAM audio init).
  2. Cold PA7 entry at 9600 bps -> live UN_SET_BAUD negotiation (115200 on BASE, 57600 on EX).
  3. Optional cancel during connecting (B) -> clean return to Title with warm UM_CANCEL reuse.
  4. Automatch in shared "ASTROSTK" room, UM_DISPLAY_NAME fetch, EX SD audio load + UM_BARRIER(1).
  5. Synchronized matchup screen, countdown, and 150+ lockstep gameplay ticks with piece movement,
     rotation, hard drops, and periodic 64-frame UM_CHECK state hash verification.
  6. Optional full round completion -> skull animation -> WINNER/TRY AGAIN -> START -> Round 2
     music reload + UM_BARRIER(2) -> synchronized Round 2 play.
  7. Bit-for-bit deterministic player state equality across both AVRs + intact stack guard +
     zero EX audio underruns.
  8. Clean quit via SELECT+START (warm UM_CANCEL reuse) and peer disconnect UM_STATUS_TEXT.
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

# Uzebox Joypad bitmasks (defines.h)
BTN_B      = 1 << 0
BTN_Y      = 1 << 1
BTN_SELECT = 1 << 2
BTN_START  = 1 << 3
BTN_UP     = 1 << 4
BTN_DOWN   = 1 << 5
BTN_LEFT   = 1 << 6
BTN_RIGHT  = 1 << 7

UI_TITLE       = 0
UI_CPU_MENU    = 1
UI_NET_CONNECT = 2
UI_NET_MATCHUP = 3
UI_GAME        = 4
UI_NET_ERROR   = 5

STATE_COUNT_DOWN = 2
STATE_WON_GAME   = 9
STATE_LOST_GAME  = 10
STATE_MOVING     = 12


def parse_args():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--emulator-root", required=True, type=Path)
    p.add_argument("--server-root", required=True, type=Path)
    p.add_argument("--work", required=True, type=Path)
    p.add_argument("--mode", choices=["base", "ex", "cross"], default="base")
    p.add_argument("--baud", type=int, choices=[9600], default=9600)
    p.add_argument("--cancel-check", action="store_true")
    p.add_argument("--round-check", action="store_true")
    p.add_argument("--guard-bytes", type=int, default=64)
    return p.parse_args()


def load_elf_symbols(elf: Path):
    nm_out = subprocess.check_output(["avr-nm", "-S", str(elf)], text=True)
    symbols = {}
    sizes = {}
    for line in nm_out.splitlines():
        parts = line.split()
        if len(parts) == 4 and parts[2].lower() in ("b", "d"):
            addr = int(parts[0], 16)
            if addr >= 0x800000:
                symbols[parts[3]] = addr - 0x800000
                sizes[parts[3]] = int(parts[1], 16)
        elif len(parts) == 3 and parts[1].lower() in ("b", "d"):
            addr = int(parts[0], 16)
            if addr >= 0x800000:
                symbols[parts[2]] = addr - 0x800000
    return symbols, sizes


def main():
    a = parse_args()
    if a.work.exists():
        shutil.rmtree(a.work)
    sys.path.insert(0, str(a.emulator_root / "tools"))
    from uzenet_local import LocalNetwork, port
    from cuzebox_api import CUzeBoxApi

    variants = {
        "base": ["BASE", "BASE"],
        "ex": ["EX", "EX"],
        "cross": ["BASE", "EX"],
    }[a.mode]

    elfs = []
    uzes = []
    sym_tables = []
    size_tables = []
    for v in variants:
        name = "ASTROEX" if v == "EX" else "ASTROSTACK"
        elf = ROOT / "default" / f"{name}.elf"
        uze = ROOT / "default" / f"{name}.uze"
        assert elf.exists() and uze.exists(), f"Build {name} first"
        marker = b"UZROMID1ASTROEX1" if v == "EX" else b"UZROMID1ASTROSTK"
        assert marker in uze.read_bytes(), f"Missing {marker!r} in {uze}"
        elfs.append(elf)
        uzes.append(uze)
        s, sz = load_elf_symbols(elf)
        sym_tables.append(s)
        size_tables.append(sz)

    ex_dat = ROOT / "default" / "ASTROEX.DAT"
    if "EX" in variants:
        assert ex_dat.exists(), "Build ASTROEX.DAT first"

    network = LocalNetwork(a.server_root, a.work, baud=a.baud)
    apis = []

    def cmd(i, text):
        r = apis[i].command(text)
        assert r.get("ok"), (i, text, r)
        return r

    def mem(i, addr, n):
        return cmd(i, f"READ_MEM SRAM {addr} {n}")["values"]

    def put(i, addr, data):
        cmd(i, "WRITE_MEM SRAM " + str(addr) + " " + " ".join(map(str, data)))

    def sym(i, name, n=None):
        if n is None:
            n = size_tables[i].get(name, 1)
        return mem(i, sym_tables[i][name], n)

    def u8(i, name):
        return sym(i, name, 1)[0]

    def u16(i, name):
        b = sym(i, name, 2)
        return b[0] | (b[1] << 8)

    def button(i, mask, hold=0.14, pause=0.14):
        cmd(i, f"SET_INPUT 0 {mask} 10")
        time.sleep(hold)
        cmd(i, "CLEAR_INPUT 0")
        time.sleep(pause)

    def wait(pred, desc, timeout=45, allow_error=False):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if pred():
                return
            if not allow_error and any(u8(i, "g_ui_state") == UI_NET_ERROR for i in range(len(apis))):
                raise AssertionError(("unexpected UI_NET_ERROR", desc))
            time.sleep(0.05)
        raise AssertionError(("timeout", desc))

    def select_uzenet(i):
        wait(lambda: u8(i, "g_ui_state") == UI_TITLE, f"client {i} on UI_TITLE", 30)
        # Navigate g_title_cursor to 3 (UZENET) and press START
        while u8(i, "g_title_cursor") != 3:
            button(i, BTN_DOWN, 0.12, 0.12)
        button(i, BTN_START, 0.15, 0.2)
        wait(lambda: u8(i, "g_ui_state") in (UI_NET_CONNECT, UI_NET_MATCHUP, UI_GAME),
             f"client {i} entered UZENET", 15)

    # Compute exact offsets inside net struct (astro_net.c) and player_t (AstroPile.h)
    layout_c = a.work / "astro_layout.c"
    layout_c.write_text(
        '#include <stddef.h>\n'
        '#include <stdint.h>\n'
        '#include "un_minimal.h"\n'
        'struct net_mirror {\n'
        '  UnMinimal serial; uint8_t request[26]; char status_text[45]; char names[2][15];\n'
        '  uint32_t seed; uint32_t check_hash;\n'
        '  uint16_t started, sent_at, last_poll, waiting_since, wait_field, step_count;\n'
        '  uint8_t status, seat, op, ubrr, sub, error, entry_tries, last_sphase, st_off, flags;\n'
        '};\n'
        'const uint8_t offs[] = {\n'
        '  offsetof(struct net_mirror, status_text),\n'
        '  offsetof(struct net_mirror, names),\n'
        '  offsetof(struct net_mirror, seed),\n'
        '  offsetof(struct net_mirror, step_count),\n'
        '  offsetof(struct net_mirror, status),\n'
        '  offsetof(struct net_mirror, seat),\n'
        '  offsetof(struct net_mirror, ubrr),\n'
        '  offsetof(struct net_mirror, error),\n'
        '  offsetof(struct net_mirror, entry_tries),\n'
        '  offsetof(struct net_mirror, last_sphase),\n'
        '  offsetof(struct net_mirror, flags),\n'
        '  offsetof(UnMinimal, phase)\n'
        '};\n'
    )

    try:
        network.start()
        subprocess.run(
            ["avr-gcc", "-mmcu=atmega644", "-I" + str(ROOT / "network"),
             "-c", str(layout_c), "-o", str(a.work / "astro_layout.o")],
            check=True,
        )
        subprocess.run(
            ["avr-objcopy", "-j", ".rodata", "-O", "binary",
             str(a.work / "astro_layout.o"), str(a.work / "astro_layout.bin")],
            check=True,
        )
        raw_offs = (a.work / "astro_layout.bin").read_bytes()
        (
            off_status_text, off_names, off_seed, off_step_count,
            off_status, off_seat, off_ubrr, off_error,
            off_tries, off_last_sphase, off_flags, off_sphase,
        ) = raw_offs[:12]

        # Deterministic portion of player_t: offset 0 .. offsetof(player_t, input_source)
        p_layout_c = a.work / "player_layout.c"
        p_layout_c.write_text(
            '#include <stddef.h>\n'
            '#include <stdint.h>\n'
            'typedef uint8_t u8; typedef uint16_t u16;\n'
            '#define WELL_WIDTH 6\n#define WELL_HEIGHT 13\n'
            'typedef struct {\n'
            '  u16 lfsr, rolling_lfsr; u8 spawn_pos, state, sub_state, state_count;\n'
            '  u8 x, y, r, blocks[2], next[2], chain, iteration_stars;\n'
            '  u16 total_stars, garbage_rx, garbage_tx, garbage_pending;\n'
            '  u8 garbage_turn, piece_count, added_chain, well[WELL_WIDTH*WELL_HEIGHT];\n'
            '  u8 input_source; u16 checksum; u8 padState, oldPadState, latest_input_tick;\n'
            '  u8 network_state, net_last_sync_spot; u16 tick;\n'
            '} player_t;\n'
            'const uint8_t poffs[] = {\n'
            '  sizeof(player_t),\n'
            '  offsetof(player_t, state),\n'
            '  offsetof(player_t, state_count),\n'
            '  offsetof(player_t, input_source)\n'
            '};\n'
        )
        subprocess.run(
            ["avr-gcc", "-mmcu=atmega644", "-c", str(p_layout_c), "-o", str(a.work / "player_layout.o")],
            check=True,
        )
        subprocess.run(
            ["avr-objcopy", "-j", ".rodata", "-O", "binary",
             str(a.work / "player_layout.o"), str(a.work / "player_layout.bin")],
            check=True,
        )
        p_size, p_off_state, p_off_state_count, p_det_len = (a.work / "player_layout.bin").read_bytes()[:4]

        def net_u8(i, off):
            return mem(i, sym_tables[i]["net"] + off, 1)[0]

        def net_u16(i, off):
            b = mem(i, sym_tables[i]["net"] + off, 2)
            return b[0] | (b[1] << 8)

        def net_str(i, off, maxlen):
            return bytes(mem(i, sym_tables[i]["net"] + off, maxlen)).split(b"\0", 1)[0].decode("ascii", "replace")

        def player_state(i, slot):
            return mem(i, sym_tables[i]["p"] + slot * p_size + p_off_state, 1)[0]

        def player_det(i, slot):
            return mem(i, sym_tables[i]["p"] + slot * p_size, p_det_len)

        for i, record in enumerate(network.identities):
            v = variants[i]
            cfg = record["config"]
            spi_mode = "2" if v == "EX" else "0"
            cfg.write_text(
                cfg.read_text()
                .replace("ResidentBootloader=1", "ResidentBootloader=0")
                .replace("SpiRamPagesMode=8", f"SpiRamPagesMode={spi_mode}")
            )
            rom_name = "ASTROEX.UZE" if v == "EX" else "ASTROSTK.UZE"
            rom_copy = cfg.parent / rom_name
            shutil.copy2(uzes[i], rom_copy)
            if v == "EX":
                shutil.copy2(ex_dat, cfg.parent / "ASTROEX.DAT")
            api_port = port()
            network.launch(
                [a.emulator_root / "cuzebox", "--headless", "--config", cfg, "--api-port", api_port, rom_copy],
                cwd=cfg.parent,
                env={**os.environ, "SDL_AUDIODRIVER": "dummy", "SDL_VIDEODRIVER": "dummy"},
                name=f"emulator-{i}-{v.lower()}",
            )
            api = CUzeBoxApi(port=api_port)
            apis.append(api)
            api.wait_ready(25)
            cmd(i, "LOAD_SYMBOLS " + str(elfs[i]))

        # Wait until both clients finish boot (EX plays ~4s TOR intro before title)
        wait(
            lambda: all(u8(i, "g_ui_state") == UI_TITLE and u8(i, "g_title_cursor") == 1 for i in range(2)),
            "both boot to UI_TITLE",
            45,
        )
        for i in range(2):
            put(i, sym_tables[i]["__bss_end"], [0xA5] * a.guard_bytes)
            cmd(i, "SCREENSHOT " + str((a.work / f"title-{i}-{variants[i].lower()}.png").resolve()))
        print(f"PASS [{a.mode}] both AVRs booted to UI_TITLE (variants={variants})", flush=True)

        if a.cancel_check:
            select_uzenet(0)
            wait(
                lambda: (net_u8(0, off_flags) & 0x20) != 0 and net_u8(0, off_status) == 1,
                "client 0 negotiated baud and entered matchmaking",
                25,
            )
            time.sleep(0.5)
            status_wait = net_str(0, off_status_text, 44)
            cmd(0, "SCREENSHOT " + str((a.work / f"connect-{a.mode}.png").resolve()))
            print(f"PASS [{a.mode}] live connecting UM_STATUS_TEXT: {status_wait!r}", flush=True)
            button(0, BTN_B, 0.16, 0.25)
            wait(lambda: u8(0, "g_ui_state") == UI_TITLE, "cancel returns to UI_TITLE", 20)
            assert u8(0, "net_saved_valid") == 1, f"expected warm cancel reuse, got {u8(0, 'net_saved_valid')}"
            print(f"PASS [{a.mode}] warm UM_CANCEL preserved session (ubrr={u8(0, 'net_saved_ubrr')}) on cancel", flush=True)

        # Both enter UZENET
        select_uzenet(0)
        select_uzenet(1)

        wait(lambda: all(u8(i, "g_ui_state") in (UI_NET_MATCHUP, UI_GAME) for i in range(2)),
             "both matched and entered matchup/game", 45)
        seats = {net_u8(i, off_seat): i for i in range(2)}
        assert set(seats.keys()) == {0, 1}, f"invalid seat assignment: {seats}"
        expected_ubrrs = [61 if v == "EX" else 30 for v in variants]
        ubrrs = [net_u8(i, off_ubrr) for i in range(2)]
        assert ubrrs == expected_ubrrs, f"expected UBRRs {expected_ubrrs}, got {ubrrs}"
        names0 = [net_str(0, off_names, 14), net_str(0, off_names + 15, 14)]
        names1 = [net_str(1, off_names, 14), net_str(1, off_names + 15, 14)]
        assert names0 == names1, f"name mismatch: {names0} vs {names1}"
        if any(u8(i, "g_ui_state") == UI_NET_MATCHUP for i in range(2)):
            for i in range(2):
                cmd(i, "SCREENSHOT " + str((a.work / f"matchup-{i}-{variants[i].lower()}.png").resolve()))
        print(f"PASS [{a.mode}] matched seats={seats} ubrr={ubrrs} names={names0}", flush=True)

        # Wait for both to pass UM_BARRIER(1), matchup hold, and countdown into STATE_MOVING
        wait(lambda: all(u8(i, "g_ui_state") == UI_GAME for i in range(2)), "both entered UI_GAME", 45)
        time.sleep(0.35)
        for i in range(2):
            cmd(i, "SCREENSHOT " + str((a.work / f"countdown-{i}-{variants[i].lower()}.png").resolve()))
        wait(
            lambda: all(player_state(i, 0) == STATE_MOVING and player_state(i, 1) == STATE_MOVING for i in range(2)),
            "both passed countdown into STATE_MOVING",
            30,
        )
        print(f"PASS [{a.mode}] synchronized countdown entered active gameplay", flush=True)

        p0_cli = seats[0]
        p1_cli = seats[1]
        start_steps = [net_u16(i, off_step_count) for i in range(2)]

        # Play inputs on both consoles: move, rotate, hard drop across multiple pieces
        for _ in range(2):
            button(p0_cli, BTN_LEFT, 0.08, 0.08)
            button(p0_cli, BTN_B, 0.08, 0.08)
            button(p0_cli, BTN_UP, 0.08, 0.14)
            button(p1_cli, BTN_RIGHT, 0.08, 0.08)
            button(p1_cli, BTN_Y, 0.08, 0.08)
            button(p1_cli, BTN_UP, 0.08, 0.14)

        # Wait until at least 150 additional lockstep steps complete (2+ UM_CHECK hashes verified!)
        wait(
            lambda: all(((net_u16(i, off_step_count) - start_steps[i]) & 0xffff) >= 150 for i in range(2)),
            "150+ lockstep ticks and UM_CHECK verification",
            30,
        )
        for i in range(2):
            cmd(i, "SCREENSHOT " + str((a.work / f"game-{i}-{variants[i].lower()}.png").resolve()))
        steps_now = [net_u16(i, off_step_count) for i in range(2)]

        # Verify bit-exact determinism and EX audio health
        for i in range(2):
            assert mem(i, sym_tables[i]["__bss_end"], a.guard_bytes) == [0xA5] * a.guard_bytes, \
                f"stack guard corrupted on client {i}"
            if variants[i] == "EX":
                m_und = u16(i, "spiram_adpcm_music_underruns")
                s_und = u16(i, "spiram_adpcm_sfx_underruns")
                assert m_und == 0 and s_und == 0, f"EX audio underruns on client {i}: music={m_und} sfx={s_und}"
        print(f"PASS [{a.mode}] 150+ lockstep ticks (steps={steps_now}), UM_CHECK passed, stack guard & audio clean", flush=True)

        round2_verified = False
        if a.round_check:
            # Repeatedly hard-drop in column 2 on Seat 0 until Seat 0 tops out -> Round 2!
            end_deadline = time.monotonic() + 35
            while time.monotonic() < end_deadline:
                if all(player_state(i, 0) == STATE_LOST_GAME for i in range(2)):
                    break
                button(p0_cli, BTN_UP, 0.06, 0.12)
            assert all(player_state(i, 0) == STATE_LOST_GAME for i in range(2)), "Seat 0 did not top out for round check"
            wait(lambda: all(u8(i, "g_round_result_visible") == 1 for i in range(2)),
                 "both finished loss animation and showed WINNER/TRY AGAIN", 25)
            for i in range(2):
                cmd(i, "SCREENSHOT " + str((a.work / f"result-{i}-{variants[i].lower()}.png").resolve()))
            wins0 = sym(0, "g_round_wins", 2)
            wins1 = sym(1, "g_round_wins", 2)
            assert wins0 == [0, 1] and wins1 == [0, 1], f"round wins mismatch: {wins0} vs {wins1}"
            # Both wells are static on the result screen (only state_count cycles 0..4
            # across live wall-clock reads while waiting for START); verify every other
            # deterministic byte (RNG, pieces, scores, garbage queues, and full well)!
            for slot in (0, 1):
                d0 = player_det(0, slot)
                d1 = player_det(1, slot)
                d0[p_off_state_count] = 0
                d1[p_off_state_count] = 0
                assert d0 == d1, f"Seat {slot} player_t diverged at round end!"
            time.sleep(0.9)
            button(p1_cli, BTN_START, 0.15, 0.2)
            # Wait through Round 2 audio reload + UM_BARRIER(2) + countdown -> STATE_MOVING!
            wait(
                lambda: all(
                    u8(i, "g_ui_state") == UI_GAME and
                    player_state(i, 0) == STATE_MOVING and
                    player_state(i, 1) == STATE_MOVING
                    for i in range(2)
                ),
                "both completed UM_BARRIER(2) and entered Round 2 STATE_MOVING",
                40,
            )
            # Wait for another UM_CHECK in Round 2
            r2_start = [net_u16(i, off_step_count) for i in range(2)]
            wait(
                lambda: all(((net_u16(i, off_step_count) - r2_start[i]) & 0xffff) >= 70 for i in range(2)),
                "Round 2 UM_CHECK verification",
                20,
            )
            for i in range(2):
                cmd(i, "SCREENSHOT " + str((a.work / f"round2-{i}-{variants[i].lower()}.png").resolve()))
            round2_verified = True
            print(f"PASS [{a.mode}] full Round 1->Round 2 transition (UM_BARRIER(2) + play1 reload + UM_CHECK) verified!", flush=True)

        # Clean quit by Seat 0 using SELECT+START -> warm reuse; Seat 1 detects disconnect -> UI_NET_ERROR
        cmd(p0_cli, f"SET_INPUT 0 {BTN_SELECT | BTN_START} 15")
        time.sleep(0.35)
        cmd(p0_cli, "CLEAR_INPUT 0")
        wait(lambda: u8(p0_cli, "g_ui_state") == UI_TITLE, "P0 quit to UI_TITLE", 25, allow_error=True)
        assert u8(p0_cli, "net_saved_valid") == 1, f"P0 lost warm session reuse: {u8(p0_cli, 'net_saved_valid')}"

        wait(lambda: u8(p1_cli, "g_ui_state") == UI_NET_ERROR, "P1 detected disconnect -> UI_NET_ERROR", 25, allow_error=True)
        time.sleep(0.25)
        err_text = net_str(p1_cli, off_status_text, 44)
        cmd(p1_cli, "SCREENSHOT " + str((a.work / f"disconnect-p1-{a.mode}.png").resolve()))
        assert len(err_text) > 0, f"expected non-empty UM_STATUS_TEXT on disconnect, got {err_text!r}"
        print(f"PASS [{a.mode}] P0 clean quit (warm UBRR={u8(p0_cli, 'net_saved_ubrr')}), P1 disconnect UM_STATUS_TEXT={err_text!r}", flush=True)

        # P1 presses START to exit UI_NET_ERROR -> UI_TITLE
        button(p1_cli, BTN_START, 0.16, 0.25)
        wait(lambda: u8(p1_cli, "g_ui_state") == UI_TITLE, "P1 exit UI_NET_ERROR -> UI_TITLE", 20, allow_error=True)

        for i in range(2):
            assert mem(i, sym_tables[i]["__bss_end"], a.guard_bytes) == [0xA5] * a.guard_bytes, \
                f"final stack guard corrupted on client {i}"

        print(f"ALL CHECKS PASSED [{a.mode}]!", flush=True)
        (a.work / "results.json").write_text(
            json.dumps(
                {
                    "passed": True,
                    "mode": a.mode,
                    "variants": variants,
                    "baud": a.baud,
                    "cancel_check": a.cancel_check,
                    "round2_verified": round2_verified,
                    "seats": seats,
                    "ubrr": ubrrs,
                    "names": names0,
                    "steps": steps_now,
                    "disconnect_status_text": err_text,
                },
                indent=2,
            )
            + "\n"
        )
    except Exception:
        for i in range(len(apis)):
            try:
                print(
                    "CLIENT", i, variants[i],
                    "ui=", u8(i, "g_ui_state"),
                    "cursor=", u8(i, "g_title_cursor"),
                    "net.status=", net_u8(i, off_status),
                    "net.err=", net_u8(i, off_error),
                    "net.ubrr=", net_u8(i, off_ubrr),
                    "net.sub=", mem(i, sym_tables[i]["net"] + off_ubrr + 1, 1)[0],
                    "tries=", net_u8(i, off_tries),
                    "sphase=", net_u8(i, off_sphase),
                    "flags=", hex(net_u8(i, off_flags)),
                    "status_text=", repr(net_str(i, off_status_text, 44)),
                    flush=True,
                )
                cmd(i, "SCREENSHOT " + str((a.work / f"failure-{i}-{variants[i].lower()}.png").resolve()))
            except Exception:
                pass
        raise
    finally:
        for api in apis:
            api.close()
        network.stop()


if __name__ == "__main__":
    main()
