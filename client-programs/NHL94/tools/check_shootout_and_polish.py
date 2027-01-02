#!/usr/bin/env python3
"""Verify standalone Shootout mode (host full-match + AVR/CUzeBoxEX), 28-team
custom jersey palettes, and synthetic stadium organ cues."""
import argparse, json, os, shutil, socket, subprocess, sys
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]

HOST_SHOOTOUT_C = r'''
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
static void run_match(uint8_t home, uint8_t away, uint32_t seed, int *rounds_out, int *h_out, int *a_out, int *organ_out, int *turns_out) {
    memset(host_input, 0, 28);
    host_input[8] = 1;
    host_input[9] = 1;
    memcpy(host_input + 10, &seed, 4);
    host_input[16] = 4;
    host_input[18] = home;
    host_input[19] = away;
    host_input[21] = 1;
    host_input[25] = NHL_FEATURE_ICON_PASS | NHL_FEATURE_SHOOTOUT;
    nhl_native_main();
    if (model_fault || !(snapshot[2] & 16) || !g.shootoutmode || g.gameclock[0] != 25) {
        fprintf(stderr, "bad shootout init fault=%x flags=%x clock=%u\n", model_fault, snapshot[2], g.gameclock[0]);
        exit(1);
    }
    host_input[8] = 0;
    int turns = 1, last_turn = native_so_turn, organ = 0, max_round = 1;
    for (unsigned step = 0; step < 30000; step++) {
        uint16_t p0 = 0;
        if (!native_finished) {
            /* Skate toward goal and shoot when on Home's turn. */
            if (!native_so_turn) {
                p0 = ((step / 15) & 1) ? 0x0900 : 0x0A00; /* Up-Right / Up-Left */
                if ((step % 29) < 3) p0 |= 0x0080;       /* A shoot */
            }
        }
        host_input[0] = (uint8_t)p0;
        host_input[1] = (uint8_t)(p0 >> 8);
        nhl_native_main();
        if (model_fault) {
            fprintf(stderr, "shootout fault %x at step %u\n", model_fault, step);
            exit(1);
        }
        if (snapshot[VIEW_SFX] & VIEW_SFX_ORGAN) organ++;
        if (native_so_turn != last_turn) { turns++; last_turn = native_so_turn; }
        if (native_so_round > max_round) max_round = native_so_round;
        if (native_finished) break;
    }
    if (!native_finished || max_round < 5 || g.tmscore[0] == g.tmscore[1] || turns < 10) {
        fprintf(stderr, "shootout did not finish cleanly fin=%u rnd=%d score=%u-%u turns=%d\n",
                native_finished, max_round, g.tmscore[0], g.tmscore[1], turns);
        exit(1);
    }
    /* Test Start rematch resets cleanly back into Round 1 shootout. */
    host_input[0] = 0; host_input[1] = 0x10;
    nhl_native_main();
    host_input[0] = 0; host_input[1] = 0;
    nhl_native_main();
    if (model_fault || native_finished || !g.shootoutmode || native_so_round != 1 || g.tmscore[0] || g.tmscore[1]) {
        fprintf(stderr, "shootout rematch reset failed fin=%u rnd=%u score=%u-%u\n",
                native_finished, native_so_round, g.tmscore[0], g.tmscore[1]);
        exit(1);
    }
    *rounds_out = max_round;
    *h_out = snapshot[6];
    *a_out = snapshot[7];
    *organ_out = organ;
    *turns_out = turns;
}
int main(int argc, char **argv) {
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    fseek(f, 0, SEEK_END); ro_len = (unsigned)ftell(f); rewind(f);
    ro = malloc(ro_len);
    if (fread(ro, 1, ro_len, f) != ro_len) return 2;
    fclose(f);
    const uint8_t pairs[3][2] = {{1, 9}, {16, 19}, {6, 4}};
    printf("{\"host_matches\":[");
    for (int i = 0; i < 3; i++) {
        int rnd = 0, h = 0, a = 0, org = 0, turns = 0;
        run_match(pairs[i][0], pairs[i][1], 101u + i * 77u, &rnd, &h, &a, &org, &turns);
        printf("%s{\"home\":%u,\"away\":%u,\"rounds\":%d,\"turns\":%d,\"organ_cues\":%d}",
               i ? "," : "", pairs[i][0], pairs[i][1], rnd, turns, org);
    }
    printf("]}\n");
    return 0;
}
'''

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--build', type=Path, required=True)
    p.add_argument('--emulator', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    a = p.parse_args()
    build = a.build.resolve()
    emu = a.emulator.resolve()
    out = a.out.resolve()
    out.mkdir(parents=True, exist_ok=True)

    # 1. Host full-shootout verification across 3 distinct team pairs + rematch.
    src = out / 'host_shootout.c'
    exe = out / 'host_shootout'
    src.write_text(HOST_SHOOTOUT_C)
    subprocess.run(
        ['cc', '-std=c11', '-O2', '-fwrapv', '-I' + str(ROOT / 'src/native'), str(src), '-lm', '-o', str(exe)],
        check=True,
    )
    host_res = json.loads(subprocess.check_output([str(exe), str(ROOT / 'assets/model-ro.bin')], text=True))

    # 2. AVR + CUzeBoxEX check: Match Setup -> BOS (1) vs HFD (9), MODE SHOOTOUT.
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

        frames(240)
        assert val('nhl_presented') > 0
        cmd('STACK_PROBE ON')
        cmd(f'STACK_PROBE FLOOR {bss_end} BREAK')

        # Select opens Match Setup directly from Title!
        tap(4)
        assert val('nhl_scene') == 4

        # Row 0 (HOME): 11 (MTL) -> 1 (BOS) via 10x Left (64)
        for _ in range(10):
            tap(64)
        # Row 1 (AWAY): 10 (LA) -> 9 (HFD) via 1x Left (64)
        tap(32)
        tap(64)
        # Row 2 (PERIOD/MODE): 0 (5 MIN) -> 3 (SHOOTOUT) via 1x Left (64)
        tap(32)
        tap(64)
        cmd(f'SCREENSHOT {out / "setup-shootout.png"}')

        # Start Shootout match!
        tap(8)
        for _ in range(10):
            if val('nhl_ready') or val('nhl_error'):
                break
            frames(240)
        assert val('nhl_ready') == 1 and val('nhl_error') == 0

        inp = list(read('input'))
        assert inp[18] == 1 and inp[19] == 9 and inp[25] == 3, ('unexpected shootout input', inp[18:26])
        pal = list(mem('SRAM', syms['nhl_palette'][0], 16))
        assert val('custom_pal') == 1 and list(read('team_pal')) == [3, 4, 2]
        assert pal[10] == 0x2f and pal[12] == 0x30, ('expected BOS gold 0x2f / HFD green 0x30', hex(pal[10]), hex(pal[12]))

        # Let the first Shootout turn drop and skate down toward the goalie!
        home_gold_px = 0
        away_green_px = 0
        best_pixels = None
        organ_or_sfx = 0
        frames(180)
        for _ in range(240):
            frames(2)
            if val('sfx_t1_vol') + val('sfx_t2_vol') + val('sfx_n_vol') > 0:
                organ_or_sfx += 1
            if best_pixels is None:
                bank = val('video_high') // 32
                fb = mem('SPIRAM', bank * 8192, 6144)
                packed = np.frombuffer(fb, np.uint8).reshape(96, 64)
                pixels = np.empty((96, 128), np.uint8)
                pixels[:, ::2] = packed >> 4
                pixels[:, 1::2] = packed & 15
                hg = int(np.count_nonzero(pixels[8:] == 10))
                ag = int(np.count_nonzero(pixels[8:] == 12))
                if hg > 0 and ag > 0:
                    home_gold_px, away_green_px, best_pixels = hg, ag, pixels
        raw = read('nhl_snapshot')
        idx = val('nhl_latest')
        snap = raw[idx * 280:(idx + 1) * 280]
        assert (snap[2] & 16) == 16 and snap[8] >= 1 and snap[270] == 1 and snap[271] == 9, (
            snap[2], snap[8], snap[270], snap[271]
        )
        assert int.from_bytes(snap[9:11], 'little') <= 25
        assert best_pixels is not None and home_gold_px > 0 and away_green_px > 0, (home_gold_px, away_green_px)

        rgb = np.array([(int(v & 7) * 255 // 7, int((v >> 3) & 7) * 255 // 7, int(v >> 6) * 255 // 3) for v in pal], np.uint8)
        Image.fromarray(rgb[best_pixels]).resize((512, 384), Image.Resampling.NEAREST).save(out / 'shootout-bos-hfd.png')

        stack = cmd('STACK_PROBE STATUS')
        assert stack.get('floor_hits', 0) == 0, stack
        assert val('nhl_error') == 0 and val('nhl_uart_faults') == 0 and val('video_misses') == 0

        result = dict(
            passed=True,
            host_shootouts=host_res['host_matches'],
            avr_shootout=dict(
                home_team=snap[270],
                away_team=snap[271],
                shootout_flag=bool(snap[2] & 16),
                round=snap[8],
                clock_sec=int.from_bytes(snap[9:11], 'little'),
                home_dac=hex(pal[10]),
                away_dac=hex(pal[12]),
                home_custom_pixels=home_gold_px,
                away_custom_pixels=away_green_px,
                synth_active_samples=organ_or_sfx,
            ),
            stack=stack,
            hardware_tested=False,
        )
        (out / 'shootout-polish-check.json').write_text(json.dumps(result, indent=2) + '\n')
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
