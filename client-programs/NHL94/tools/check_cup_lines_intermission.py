#!/usr/bin/env python3
"""Verify Build49 features on host C and AVR/CUzeBoxEX:
Pause Line Editor (swap players across SC1..PK2 with duplicate swap & setpersonel),
4-Round 16-Team Stanley Cup Playoff Bracket (QF->SF->CF->SCF + dynamic jerseys),
and Broadcast Intermission Summary (Start skip + 180-packet auto-advance)."""
import argparse
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import sys
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]

HOST_C = r'''
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define main nhl_native_main
#include "game.c"
#undef main

static uint8_t *ro;
static unsigned ro_len;
int __flash_read(unsigned off, void *out, unsigned n) {
    if (off < 0x40000 || off - 0x40000 > ro_len || n > ro_len - (off - 0x40000)) return -1;
    memcpy(out, ro + off - 0x40000, n);
    return 0;
}
#define REQ(cond) do { if (!(cond)) { fprintf(stderr, "FAIL line %u: %s\n", __LINE__, #cond); exit(1); } } while (0)

static void boot(uint8_t home, uint8_t away, uint8_t feat, uint32_t seed) {
    memset(host_input, 0, 28);
    host_input[8] = 1;
    host_input[9] = 1;
    memcpy(host_input + 10, &seed, 4);
    host_input[16] = 4;
    host_input[18] = home;
    host_input[19] = away;
    host_input[21] = 1;
    host_input[22] = 2;
    host_input[25] = feat;
    nhl_native_main();
    REQ(!model_fault);
    host_input[8] = 0;
}

static void step_key(uint16_t key) {
    host_input[0] = (uint8_t)key;
    host_input[1] = (uint8_t)(key >> 8);
    nhl_native_main();
    REQ(!model_fault);
}

int main(int argc, char **argv) {
    FILE *f = fopen(argv[1], "rb"); REQ(f);
    fseek(f, 0, SEEK_END); ro_len = (unsigned)ftell(f); rewind(f);
    ro = malloc(ro_len); REQ(fread(ro, 1, ro_len, f) == ro_len); fclose(f);

    /* 1. Pause Line Editor: MTL SC1 -> swap LW, check no duplicates, cycle lines */
    boot(11, 10, NHL_FEATURE_ICON_PASS, 77);
    step_key(0);
    g.sflags |= sfpz; g.sfpj = 0; g.pausepadidle = 60;
    /* Open X menu -> Down x4 -> EDIT LINES (state 5) -> A enters Line Editor (state 6) */
    step_key(0x0040); step_key(0); REQ(native_pause_state == 1);
    for (int i = 0; i < 4; i++) { step_key(0x0400); step_key(0); }
    REQ(native_pause_state == 5);
    step_key(0x0080); step_key(0);
    REQ(native_pause_state == 6 && snapshot[14] == 5 && (snapshot[18] & 7) == 0 && snapshot[22] == 0);
    /* Verify MTL SC1 authentic jerseys: LW=25, C=11, RW=23, LD=24, RD=27 */
    REQ(snapshot[26] == 25 && snapshot[30] == 11 && snapshot[34] == 23 && snapshot[38] == 24 && snapshot[42] == 27);
    uint8_t old_lw = snapshot[26];
    /* Swap LW forward with Right (0x0100) */
    step_key(0x0100); step_key(0);
    REQ(snapshot[26] != old_lw && snapshot[26] < 100);
    /* Ensure zero duplicate skaters on SC1 */
    uint16_t base = (uint16_t)GetTeamLines(0);
    for (int i = 0; i < 5; i++) for (int j = i + 1; j < 5; j++) {
        uint8_t a = m8(base + native_slot_off[i]), b = m8(base + native_slot_off[j]);
        if (a && b) REQ(a != b);
    }
    /* Cycle line with Y (0x4000) across all 7 lines and back to 0 */
    for (int l = 1; l <= 7; l++) {
        step_key(0x4000); step_key(0);
        REQ((snapshot[18] & 7) == (l % 7));
    }
    /* X returns to coaching menu state 5 */
    step_key(0x0040); step_key(0); REQ(native_pause_state == 5);

    /* 2. Broadcast Intermission: Start skip AND 180-packet auto-advance */
    boot(11, 10, NHL_FEATURE_ICON_PASS | NHL_FEATURE_INTERMISSION, 123);
    step_key(0);
    g.gsp = 0; g.tmscore[0] = 2; g.tmscore[1] = 1;
    native_next_period();
    REQ(native_intermission == 1 && g.InIntermission == 1 && g.gsp == 1);
    native_publish(); REQ(snapshot[2] & 64);
    for (int i = 0; i < 16; i++) step_key(0);
    REQ(native_intermission == 1);
    step_key(0x1000); step_key(0);
    REQ(native_intermission == 0 && g.InIntermission == 0 && g.gsp == 1);
    /* End P2 -> auto-advance after 180 packets with neutral input */
    g.gsp = 1; native_next_period();
    REQ(native_intermission == 1 && g.gsp == 2);
    for (int i = 0; i < 200 && native_intermission; i++) step_key(0);
    REQ(native_intermission == 0 && g.InIntermission == 0 && g.gsp == 2);

    /* 3. 4-Round 16-Team Stanley Cup Bracket: 16 distinct teams, QF->SF->CF->SCF->Reset */
    boot(1, 10, NHL_FEATURE_ICON_PASS | NHL_FEATURE_CUP, 999);
    REQ(native_cup_mode == 1 && native_cup_round == 0 && g.HomeTeam == 1);
    REQ(g.OptPlayMode == 1 && g.playoffRoundIdx == 0 && g.bosgames == 0);
    uint8_t seen[28] = {0};
    for (int i = 0; i < 16; i++) { REQ(native_cup_teams[i] < 26 && !seen[native_cup_teams[i]]); seen[native_cup_teams[i]] = 1; }
    uint8_t opps[4];
    for (int rd = 0; rd < 4; rd++) {
        opps[rd] = (uint8_t)g.VisTeam[0];
        REQ(g.HomeTeam == 1 && opps[rd] != 1 && g.playoffRoundIdx == (uint16_t)rd);
        REQ(g.bosgames == (rd == 3 ? 7 : 0));
        g.gsp = 2; g.tmscore[0] = 3; g.tmscore[1] = 1;
        native_next_period();
        REQ(native_finished == 1);
        native_publish();
        REQ((snapshot[2] & (4 | 128)) == (4 | 128) && snapshot[14] == (uint8_t)rd);
        step_key(0); step_key(0x1000); step_key(0);
        REQ(!native_finished);
        REQ(native_cup_round == (rd < 3 ? (uint8_t)(rd + 1) : 0));
    }
    /* Elimination resets bracket to Round 0 */
    g.gsp = 2; g.tmscore[0] = 1; g.tmscore[1] = 4;
    native_next_period();
    step_key(0); step_key(0x1000); step_key(0);
    REQ(!native_finished && native_cup_round == 0 && native_cup_mode == 1);

    printf("{\"host_passed\":true,\"line_editor_verified\":true,\"intermission_skip_and_auto_verified\":true,\"cup_4_rounds_opponents\":[%u,%u,%u,%u]}\n",
           opps[0], opps[1], opps[2], opps[3]);
    return 0;
}
'''


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--build', type=Path, required=True)
    ap.add_argument('--emulator', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    a = ap.parse_args()
    build = a.build.resolve()
    emu = a.emulator.resolve()
    out = a.out.resolve()
    out.mkdir(parents=True, exist_ok=True)

    # 1. Host C tests
    src = out / 'host_cup_lines.c'
    exe = out / 'host_cup_lines'
    src.write_text(HOST_C)
    subprocess.run(
        ['cc', '-std=c11', '-O2', '-fwrapv', '-I' + str(ROOT / 'src/native'), str(src), '-lm', '-o', str(exe)],
        check=True,
    )
    host_res = json.loads(subprocess.check_output([str(exe), str(ROOT / 'assets/model-ro.bin')], text=True))

    # 2. AVR + CUzeBoxEX end-to-end tests
    shutil.copyfile(build / 'NHL94.UZE', out / 'NHL94.UZE')
    (out / 'config.cfg').write_text(
        'RenderPath=3\nInputKbUzEm=0\nResidentBootloader=0\nSpiRamPagesMode=0\nUartProfile="1"\n'
    )
    cache = build / 'emulator/config.cfg.esp-flash.bin'
    if cache.exists() and not (out / 'config.cfg.esp-flash.bin').exists():
        shutil.copyfile(cache, out / 'config.cfg.esp-flash.bin')

    syms = {}
    for row in subprocess.check_output(['avr-nm', '-S', str(build / 'NHL94.elf')], text=True).splitlines():
        f = row.split()
        if len(f) == 4 and f[2].lower() in ('b', 'd'):
            syms[f[3]] = (int(f[0], 16) - 0x800000, int(f[1], 16))
        elif len(f) == 3 and f[1].lower() in ('b', 'd'):
            syms[f[2]] = (int(f[0], 16) - 0x800000, 1)
    bss_end = next(
        int(r.split()[0], 16) - 0x800000
        for r in subprocess.check_output(['avr-nm', str(build / 'NHL94.elf')], text=True).splitlines()
        if r.split()[-1] == '__bss_end'
    )

    sys.path.insert(0, str(emu / 'tools'))
    from cuzebox_api import CUzeBoxApi

    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        port = s.getsockname()[1]

    log = (out / 'run.log').open('w')
    proc = subprocess.Popen(
        [
            str(emu / 'cuzebox'), '--headless', '--paused', '--unthrottled',
            '--no-update-check', '--api-port', str(port),
            '--config', str(out / 'config.cfg'), '--data-dir', str(out / 'user-data'),
            str(out / 'NHL94.UZE'),
        ],
        cwd=out,
        env={**os.environ, 'SDL_AUDIODRIVER': 'dummy', 'SDL_VIDEODRIVER': 'dummy'},
        stdout=log,
        stderr=subprocess.STDOUT,
    )
    api = CUzeBoxApi(port=port)
    try:
        api.wait_ready(20)

        def cmd(text):
            r = api.command(text)
            if not r.get('ok'):
                raise RuntimeError((text, r))
            return r

        def mem(kind, at, n):
            return b''.join(
                bytes(cmd(f'READ_MEM {kind} {at + i} {min(128, n - i)}')['values'])
                for i in range(0, n, 128)
            )

        def read(name):
            return mem('SRAM', *syms[name])

        def write(name, data):
            at, size = syms[name]
            assert len(data) <= size
            for i in range(0, len(data), 64):
                cmd(f'WRITE_MEM SRAM {at + i} ' + ' '.join(map(str, data[i:i + 64])))

        def val(name):
            return int.from_bytes(read(name), 'little')

        def frames(n):
            for i in range(0, n, 240):
                cmd(f'RUN_FRAMES {min(240, n - i)}')
                api.wait_run_complete(60)

        def tap(mask):
            cmd(f'SET_INPUT 0 {mask} 6')
            frames(8)
            cmd('CLEAR_INPUT 0')
            frames(6)

        def get_lines():
            raw = read('lines')
            return [raw[i * 28:(i + 1) * 28].split(b'\0', 1)[0].decode('ascii', 'ignore') for i in range(4)]

        def dump_fb(path):
            bank = val('video_high') // 32
            raw = mem('SPIRAM', bank * 8192, 6144)
            b = np.frombuffer(raw, np.uint8).reshape(96, 64)
            px = np.empty((96, 128), np.uint8)
            px[:, ::2] = b >> 4
            px[:, 1::2] = b & 15
            pal = mem('SRAM', syms['nhl_palette'][0], 16)
            rgb = np.array([(int(v & 7) * 255 // 7, int((v >> 3) & 7) * 255 // 7, int(v >> 6) * 255 // 3) for v in pal], np.uint8)
            Image.fromarray(rgb[px]).resize((512, 384), Image.Resampling.NEAREST).save(path)
            return px

        frames(240)
        assert val('nhl_presented') > 0
        cmd('STACK_PROBE ON')
        cmd(f'STACK_PROBE FLOOR {bss_end} BREAK')

        # Open Match Setup (Select)
        tap(4)
        assert val('nhl_scene') == 4
        # Select BOS (1) on Home: 11 -> 1 via Left x10
        for _ in range(10):
            tap(64)
        # Row 2 -> STANLEY CUP 16T (Down x2, Right x4)
        tap(32); tap(32)
        for _ in range(4):
            tap(128)
        cup_setup = get_lines()
        assert 'AWAY 16-TEAM CUP' in cup_setup[1] and 'STANLEY CUP 16T' in cup_setup[2], cup_setup
        cmd(f'SCREENSHOT {out / "setup-cup.png"}')

        # Start Stanley Cup!
        tap(8)
        for _ in range(10):
            if val('nhl_ready') or val('nhl_error'):
                break
            frames(240)
        assert val('nhl_ready') == 1 and val('nhl_error') == 0

        inp = list(read('input'))
        assert inp[18] == 1 and (inp[25] & 24) == 24, ('unexpected cup input', inp[18:26])
        frames(60)
        snap = read('copy')
        assert (snap[2] & 128) == 128 and snap[270] == 1 and snap[271] != 1 and snap[271] < 26, (snap[2], snap[270], snap[271])
        opp_rd1 = snap[271]
        assert val('cur_home') == 1 and val('cur_away') == opp_rd1 and val('custom_pal') == 1

        # Pause -> X Coaching Menu -> Down x4 -> EDIT LINES -> A opens Line Editor!
        tap(8); frames(16)
        assert read('copy')[2] & 1
        tap(512); frames(14)
        assert read('copy')[2] & 8
        for _ in range(4):
            tap(32); frames(10)
        coach_lines = get_lines()
        assert coach_lines[3] == '-EDIT LINES', coach_lines
        tap(256); frames(14)
        assert read('copy')[14] == 5
        le_before = get_lines()
        le_hud = read('hud').split(b'\0', 1)[0].decode('ascii', 'ignore')
        assert le_before[0] == 'EDIT BOS SC1' and le_before[1].startswith('-LW N') and le_hud.startswith('Y:LN LR:SWP '), (le_before, le_hud)
        dump_fb(out / 'line-editor.png')

        # Swap LW with Right (128), verify LW jersey changes!
        tap(128); frames(14)
        le_swapped = get_lines()
        assert le_swapped[1] != le_before[1], (le_before, le_swapped)
        # Switch line with Y (2) -> SC2
        tap(2); frames(14)
        le_sc2 = get_lines()
        assert le_sc2[0] == 'EDIT BOS SC2', le_sc2
        # Exit Line Editor with X (512)
        tap(512); frames(14)
        assert read('copy')[14] == 4

        # Freeze stepping to verify Broadcast Intermission & Stanley Cup Champion screens
        write('nhl_running', b'\0'); frames(16); write('inflight', b'\0'); frames(16)
        base_snap = bytearray(read('copy'))

        # A. Broadcast Intermission summary
        i_snap = bytearray(base_snap)
        i_snap[2] = 64 | 128  # INTERMISSION | CUP
        i_snap[6] = 2; i_snap[7] = 1; i_snap[8] = 2  # Going into P2 -> END P1
        for off, hval, aval in [(100, 12, 9), (104, 8, 6), (116, 7, 5)]:
            i_snap[off:off + 2] = int(hval).to_bytes(2, 'little')
            i_snap[off + 2:off + 4] = int(aval).to_bytes(2, 'little')
        write('nhl_snapshot', bytes(i_snap) * 2); write('nhl_latest', b'\0')
        frames(16)
        interm_lines = get_lines()
        dump_fb(out / 'intermission.png')
        assert interm_lines[0].startswith('END P1 ') and interm_lines[3] == 'START FOR P2', interm_lines

        # B. Stanley Cup Champion FINAL screen
        c_snap = bytearray(base_snap)
        c_snap[2] = 4 | 32 | 128  # FINAL | PLAYOFF | CUP
        c_snap[6] = 3; c_snap[7] = 2; c_snap[14] = 3  # Round 4 Finals win!
        c_snap[272:280] = bytes([1, 1, 1, 1, 1, 0, 0, 0])
        write('nhl_snapshot', bytes(c_snap) * 2); write('nhl_latest', b'\0')
        frames(16)
        cup_champ_lines = get_lines()
        dump_fb(out / 'final-cup-champ.png')
        assert cup_champ_lines[2] == 'STANLEY CUP CHAMP BOS', cup_champ_lines

        for n in ('nhl_error', 'nhl_uart_faults', 'video_misses'):
            assert val(n) == 0, (n, val(n))
        st = cmd('STACK_PROBE STATUS')
        assert st['floor_hits'] == 0, st

        result = dict(
            passed=True,
            host=host_res,
            avr=dict(
                cup_setup=cup_setup,
                cup_rd1_opponent=opp_rd1,
                line_editor_before=le_before,
                line_editor_swapped=le_swapped,
                line_editor_sc2=le_sc2,
                line_editor_hud=le_hud,
                intermission_lines=interm_lines,
                cup_champ_lines=cup_champ_lines,
            ),
            stack=st,
            hardware_tested=False,
        )
        (out / 'cup-lines-intermission-check.json').write_text(json.dumps(result, indent=2) + '\n')
        print(json.dumps(result, indent=2))
    finally:
        api.close()
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()
        log.close()


if __name__ == '__main__':
    main()
