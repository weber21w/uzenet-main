#!/usr/bin/env python3
"""Verify Build48 broadcast & playoff features on host C and AVR/CUzeBoxEX:
Goal/Hat-Trick/PPG/SHG box, flashing red goal-light HUD, Injury box, live
on-ice Line Change HUD, Playoff 7-Game sudden-death OT & series tracking,
and 3 Stars / Final Team Stats pages on FINAL."""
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

static void boot(uint8_t home, uint8_t away, uint8_t feat, uint8_t line_opt) {
    memset(host_input, 0, 28);
    host_input[8] = 1;
    host_input[9] = 1;
    host_input[10] = 42;
    host_input[16] = 4;
    host_input[18] = home;
    host_input[19] = away;
    host_input[21] = 1;
    host_input[22] = line_opt;
    host_input[25] = feat;
    nhl_native_main();
    REQ(!model_fault);
    host_input[8] = 0;
}

int main(int argc, char **argv) {
    FILE *f = fopen(argv[1], "rb"); REQ(f);
    fseek(f, 0, SEEK_END); ro_len = (unsigned)ftell(f); rewind(f);
    ro = malloc(ro_len); REQ(fread(ro, 1, ro_len, f) == ro_len); fclose(f);

    /* 1. Goal Box (PPG, SHG, Hat Trick) + zero struct G mutation on publish */
    boot(11, 10, NHL_FEATURE_ICON_PASS, 1);
    uint8_t scorer_idx = (uint8_t)GetGoalieCount(0) + 1;
    uint8_t a1_idx = scorer_idx + 1, a2_idx = scorer_idx + 2;
    uint8_t exp_sc = native_jersey_num(0, scorer_idx);
    uint8_t exp_a1 = native_jersey_num(0, a1_idx);
    uint8_t exp_a2 = native_jersey_num(0, a2_idx);
    REQ(exp_sc < 100 && exp_a1 < 100 && exp_a2 < 100);

    g.gmclock = 100; g.sflags = 0; native_stoppage = 14; native_pen_count = 0;
    g.ScoreSumbytes[0] = 6;
    uint32_t a4 = (ScoreSum & 0xff0000) | (uint16_t)ScoreSum;
    /* PPG: v = 3 (home, +1 man advantage), 2 assists */
    put16(a4, 200); put16(a4 + 2, 3); put8(a4 + 3, scorer_idx); put8(a4 + 4, a1_idx); put8(a4 + 5, a2_idx);
    g.tmgoals[scorer_idx] = 1;
    ShowGoalBox();
    native_publish();
    REQ((snapshot[VIEW_FLAGS] & VIEW_STOP_DETAIL) && !(snapshot[VIEW_FLAGS] & VIEW_PENALTIES));
    REQ(snapshot[26] == (0 | (1 << 2)) && snapshot[30] == exp_sc && snapshot[34] == exp_a1 && snapshot[38] == exp_a2);

    /* Hat trick SHG (away): v = 0x80 | 1, tmgoals == 3 */
    uint8_t aw_sc = (uint8_t)GetGoalieCount(2) + 1;
    put16(a4 + 2, 0x81); put8(a4 + 3, aw_sc); put8(a4 + 4, 0xff); put8(a4 + 5, 0xff);
    g.tmgoals[0x1a + aw_sc] = 3;
    ShowGoalBox();
    native_publish();
    REQ(snapshot[26] == (1 | 2 | (2 << 2)) && snapshot[30] == native_jersey_num(1, aw_sc) && snapshot[34] == 255 && snapshot[38] == 255);

    /* 2. Injury Box (OUT PERIOD & OUT GAME) */
    native_stoppage = 10; native_goal_scorer = 255;
    g.TempPlOffset = (uint16_t)(0x8000 | 0x4000 | aw_sc);
    ShowInjuryBox();
    REQ(!(g.TempPlOffset & 0x4000));
    native_publish();
    REQ((snapshot[VIEW_FLAGS] & VIEW_STOP_DETAIL) && (snapshot[26] == (0x80 | 1 | 2)) && snapshot[30] == native_jersey_num(1, aw_sc));

    /* 3. Live on-ice Line Change HUD + purity check */
    g.gmclock = 0; g.sflags = 0; g.tmflags[0] |= 8; g.tmline[0] = 0; g.tmap[0] = 6; g.tmap[1] = 6;
    struct G frozen = g;
    for (int i = 0; i < 20; i++) { native_publish(); REQ(!memcmp(&g, &frozen, sizeof(g))); }
    REQ((snapshot[VIEW_FLAGS] & VIEW_LINE_CHANGE) && snapshot[30] == 0);
    REQ(snapshot[34] == (uint8_t)getlchoice(0, 0) && snapshot[38] == (uint8_t)getlchoice(0, 1) && snapshot[42] == (uint8_t)getlchoice(0, 2));

    /* 4. Playoff 7-Game mode: endless sudden-death OT + 4-win series + clincher + reset */
    boot(1, 9, NHL_FEATURE_ICON_PASS | NHL_FEATURE_PLAYOFF, 2);
    REQ(g.OptPlayMode == 1 && (snapshot[2] & 32) && native_series_w[0] == 0 && native_series_w[1] == 0);
    /* Tied after P3 -> OT1 -> OT2: Playoff mode must NOT finish tied! */
    g.gsp = 2; g.tmscore[0] = 1; g.tmscore[1] = 1;
    native_next_period(); REQ(!native_finished && g.gsp == 3);
    native_next_period(); REQ(!native_finished && g.gsp == 3);
    /* Score in OT2 -> game finishes, Home leads series 1-0, 3 Stars populated */
    g.tmscore[0] = 2;
    g.tmgoals[scorer_idx] = 2; g.tmassists[a1_idx] = 2; g.tmpshots[0] = 28; g.tmgoals[0] = 1;
    native_next_period();
    REQ(native_finished && native_series_w[0] == 1 && native_series_w[1] == 0);
    native_publish();
    REQ((snapshot[2] & (4 | 32)) == (4 | 32) && snapshot[14] == 1 && snapshot[18] == 0);
    /* Check 3 stars all valid */
    REQ((snapshot[22] & 128) && (snapshot[34] & 128) && (snapshot[46] & 128));

    /* Advance 3 more games via Start rematch to clinch 4-0 + verify clincher gspotwins==3 */
    for (int game = 2; game <= 4; game++) {
        host_input[0] = 0; host_input[1] = 0; nhl_native_main();
        host_input[0] = 0; host_input[1] = 0x10; nhl_native_main();
        host_input[0] = 0; host_input[1] = 0; nhl_native_main();
        REQ(!native_finished && g.OptPlayMode == 1 && g.playoffRoundIdx == 3 && g.gspotwins[0] == (uint16_t)(game - 1));
        g.gsp = 2; g.tmscore[0] = 3; g.tmscore[1] = 1;
        native_next_period();
        REQ(native_finished && native_series_w[0] == (uint8_t)game);
    }
    /* Start rematch after 4 wins resets series back to 0-0! */
    host_input[0] = 0; host_input[1] = 0; nhl_native_main();
    host_input[0] = 0; host_input[1] = 0x10; nhl_native_main();
    host_input[0] = 0; host_input[1] = 0; nhl_native_main();
    REQ(!native_finished && native_series_w[0] == 0 && native_series_w[1] == 0);

    printf("{\"host_passed\":true,\"goal_ppg_shg_hattrick\":true,\"injury_box\":true,\"line_change_hud\":true,\"playoff_endless_ot_and_7game_series\":true,\"three_stars\":true}\n");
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

    # 1. Host C verification
    src = out / 'host_broadcast_playoff.c'
    exe = out / 'host_broadcast_playoff'
    src.write_text(HOST_C)
    subprocess.run(
        ['cc', '-std=c11', '-O2', '-fwrapv', '-I' + str(ROOT / 'src/native'), str(src), '-lm', '-o', str(exe)],
        check=True,
    )
    host_res = json.loads(subprocess.check_output([str(exe), str(ROOT / 'assets/model-ro.bin')], text=True))

    # 2. AVR + CUzeBoxEX end-to-end check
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
        # Row 2 (PERIOD/MODE): Right x3 -> PLAYOFF 7-GAME
        tap(32); tap(32)
        for _ in range(3):
            tap(128)
        setup_lines = get_lines()
        assert 'PLAYOFF 7-GAME' in setup_lines[2], setup_lines
        cmd(f'SCREENSHOT {out / "setup-playoff.png"}')
        # Page 2 Row 4 (LINES): AUTO -> ON (Left x1)
        tap(32); tap(32); tap(64)
        assert 'LINES ON' in get_lines()[0], get_lines()

        # Start Playoff match!
        tap(8)
        for _ in range(10):
            if val('nhl_ready') or val('nhl_error'):
                break
            frames(240)
        assert val('nhl_ready') == 1 and val('nhl_error') == 0

        inp = list(read('input'))
        assert inp[22] == 1 and (inp[25] & 4) == 4, ('unexpected playoff/lines input', inp[18:26])

        # Wait until faceoff finishes and live play starts
        for _ in range(180):
            snap = read('copy')
            if (snap[2] & 32) and not (snap[14] & 3):
                break
            frames(4)
        snap = read('copy')
        assert (snap[2] & 32) and not (snap[14] & 3), ('playoff did not reach live play', snap[2], snap[14])
        hud_text = read('hud').split(b'\0', 1)[0].decode('ascii', 'ignore')
        assert hud_text.startswith('LA 0 MTL 0 P1 '), ('expected team-code HUD', hud_text)

        # Tap Select (4) during live play -> verify on-ice Line Change HUD opens!
        tap(4)
        lc_seen = False
        lc_line = ''
        for _ in range(24):
            snap = read('copy')
            if snap[14] & 64:
                lc_seen = True
                lc_line = get_lines()[0]
                dump_fb(out / 'line-change.png')
                break
            frames(2)
        assert lc_seen and 'MTL Y:' in lc_line, ('line change HUD did not appear', lc_seen, lc_line)
        # Tap Y (2) to pick line 0 -> closes line-change box!
        tap(2)
        frames(16)
        assert not (read('copy')[14] & 64), 'line change box did not close after Y press'

        # Freeze live stepping to test Goal Hat-Trick + Red Goal-Light HUD + FINAL 3-page screens
        write('nhl_running', b'\0'); frames(16); write('inflight', b'\0'); frames(16)
        base_snap = bytearray(read('copy'))

        # A. Goal Box + Hat Trick + Red Goal-Light HUD flash (0x44)
        g_snap = bytearray(base_snap)
        g_snap[2] &= ~5
        g_snap[14] = 1 | 32  # VIEW_STOPPED | VIEW_STOP_DETAIL
        g_snap[18] = 14      # GOAL whistle
        g_snap[26] = 2 | 4   # Home Hat Trick PPG
        g_snap[30] = 11; g_snap[34] = 25; g_snap[38] = 18
        write('nhl_snapshot', bytes(g_snap) * 2); write('nhl_latest', b'\0')
        red_hud_seen = False
        for _ in range(60):
            frames(2)
            px = dump_fb(out / 'goal-hattrick.png')
            if int(np.count_nonzero(px[:8] == 4)) > 400:
                red_hud_seen = True
                break
        assert red_hud_seen, 'red goal-light HUD flash not seen'
        goal_line = get_lines()[0]
        assert goal_line == 'MTL N11 A 25 18', ('unexpected goal line', goal_line)

        # B. FINAL Playoff Cup Champ + Select -> 3 Stars -> Final Team Stats
        f_snap = bytearray(base_snap)
        f_snap[2] = 4 | 32  # FINAL | PLAYOFF
        f_snap[6] = 4; f_snap[7] = 2  # MTL 4 - LA 2
        f_snap[14] = 4; f_snap[18] = 2  # Series 4-2 MTL
        # Period goals: P1 1-1, P2 2-0, P3 1-1
        f_snap[272:280] = bytes([1, 1, 2, 0, 1, 1, 0, 0])
        # 3 Stars: 1st MTL N11 2G 1A, 2nd LA N99 1G 1A, 3rd MTL G33 27SV
        f_snap[22] = 128 | 0; f_snap[26] = 11; f_snap[30] = (2 << 4) | 1
        f_snap[34] = 128 | 1; f_snap[38] = 99; f_snap[42] = (1 << 4) | 1
        f_snap[46] = 128 | 2 | 0; f_snap[50] = 33; f_snap[54] = 27
        # Team stats (home at +0, away at +2): SOG 31-24, HIT 22-18, FO 19-14, PIM 4-6, PPG 2-1, PPC 4-3
        for off, hval, aval in [(100, 31, 24), (104, 22, 18), (116, 19, 14), (124, 4, 6), (128, 2, 1), (132, 4, 3)]:
            f_snap[off:off + 2] = int(hval).to_bytes(2, 'little')
            f_snap[off + 2:off + 4] = int(aval).to_bytes(2, 'little')
        write('nhl_snapshot', bytes(f_snap) * 2); write('nhl_latest', b'\0')
        frames(16)
        p0 = get_lines(); dump_fb(out / 'final-playoff.png')
        assert p0[0] == 'FINAL LA 2 - MTL 4' and p0[2] == 'CUP CHAMP MTL 4-2', p0
        tap(4); frames(10)
        p1 = get_lines(); dump_fb(out / 'final-3stars.png')
        assert p1[0] == '1ST MTL N11 2G 1A' and p1[1] == '2ND LA N99 1G 1A' and p1[2] == '3RD MTL G33 27SV', p1
        tap(4); frames(10)
        p2 = get_lines(); dump_fb(out / 'final-teamstats.png')
        assert p2[0] == 'SOG LA 24 - MTL 31' and p2[1] == 'HIT 18-22 FO 14-19', p2

        for n in ('nhl_error', 'nhl_uart_faults', 'video_misses'):
            assert val(n) == 0, (n, val(n))
        st = cmd('STACK_PROBE STATUS')
        assert st['floor_hits'] == 0, st

        result = dict(
            passed=True,
            host=host_res,
            avr=dict(
                hud_team_codes=hud_text,
                line_change_hud=lc_line,
                goal_hattrick_line=goal_line,
                red_goal_light_flash=red_hud_seen,
                final_page0=p0,
                final_page1_stars=p1,
                final_page2_stats=p2,
            ),
            stack=st,
            hardware_tested=False,
        )
        (out / 'broadcast-playoff-check.json').write_text(json.dumps(result, indent=2) + '\n')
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
