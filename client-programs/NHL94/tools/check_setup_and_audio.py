#!/usr/bin/env python3
"""Verify pregame Match Setup (28 teams + rules) and constant-cycle AVR audio."""
import argparse, json, os, shutil, socket, subprocess, sys
from pathlib import Path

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

        def read(name):
            at, n = syms[name]
            return b''.join(
                bytes(cmd(f'READ_MEM SRAM {at + i} {min(128, n - i)}')['values'])
                for i in range(0, n, 128)
            )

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
        assert val('nhl_presented') > 0 and val('nhl_scene') == 0
        cmd('STACK_PROBE ON')
        cmd(f'STACK_PROBE FLOOR {bss_end} BREAK')

        # Navigate Title -> Match Setup (Down, Down, Start) and sample menu SFX.
        tap(32)
        cmd('SET_INPUT 0 32 6')
        menu_sfx_seen = False
        for _ in range(8):
            frames(1)
            if val('sfx_t1_vol') > 0:
                menu_sfx_seen = True
        cmd('CLEAR_INPUT 0')
        frames(6)
        tap(8)
        assert val('nhl_scene') == 4, ('did not enter Match Setup', val('nhl_scene'))
        cmd(f'SCREENSHOT {out / "setup-page1.png"}')

        # Row 0 (HOME): 11 (MTL) -> 6 (DET) via 5x Left (64)
        for _ in range(5):
            tap(64)
        # Row 1 (AWAY): 10 (LA) -> 4 (CHI) via 6x Left (64)
        tap(32)
        for _ in range(6):
            tap(64)
        # Row 2 (PERIOD): 0 (5 MIN) -> 1 (10 MIN = 600s) via 1x Right (128)
        tap(32)
        tap(128)
        # Row 3 (PEN): 1 (ON) -> 2 (NO OFFSIDE) via 1x Right (128)
        tap(32)
        tap(128)
        # Row 4 (LINES): 2 (AUTO) -> 0 (OFF) via 1x Right (128)
        tap(32)
        cmd(f'SCREENSHOT {out / "setup-page2.png"}')
        tap(128)
        # Row 5 (GOALIE): 0 (AUTO) -> 1 (MANUAL) via 1x Right (128)
        tap(32)
        tap(128)
        # Row 6 (ICON PASS): 1 (ON) -> 0 (OFF) via 1x Right (128)
        tap(32)
        tap(128)
        # Row 7 (AUDIO SFX): toggle OFF then back ON
        tap(32)
        tap(128)
        assert val('nhl_audio_on') == 0 and val('sfx_t1_vol') == 0 and val('sfx_t2_vol') == 0 and val('sfx_n_vol') == 0
        tap(128)
        assert val('nhl_audio_on') == 1

        # Press Start directly from Match Setup to launch Local with custom settings.
        tap(8)
        for _ in range(10):
            if val('nhl_ready') or val('nhl_error'):
                break
            frames(240)
        assert val('nhl_ready') == 1 and val('nhl_error') == 0, (val('nhl_ready'), val('nhl_error'))

        inp = list(read('input'))
        assert inp[18:24] == [6, 4, 1, 2, 0, 1] and (inp[25] & 1) == 0 and (inp[25] & 16) == 16, ('unexpected input config', inp[18:26])
        raw = read('nhl_snapshot')
        idx = val('nhl_latest')
        snap0 = raw[idx * 280:(idx + 1) * 280]
        clock0 = int.from_bytes(snap0[9:11], 'little')
        assert snap0[270] == 6 and snap0[271] == 4, ('team mismatch', snap0[270], snap0[271])
        assert 595 <= clock0 <= 600, ('period clock not 10 min', clock0)

        # Sample gameplay SFX cues and AVR synth voice activity across 400 fields.
        cues_seen = set()
        synth_active_frames = 0
        peak_vol = 0
        for step in range(200):
            if step == 40:
                cmd('SET_INPUT 0 128 80')
            elif step == 80:
                cmd('SET_INPUT 0 256 20')
            elif step == 120:
                cmd('SET_INPUT 0 1 20')
            elif step == 150:
                cmd('SET_INPUT 0 272 30')
            elif step == 180:
                cmd('CLEAR_INPUT 0')
            frames(2)
            raw = read('nhl_snapshot')
            idx = val('nhl_latest')
            cue = raw[idx * 280 + 58] & 15
            if cue:
                cues_seen.add(cue)
            v1, v2, vn = val('sfx_t1_vol'), val('sfx_t2_vol'), val('sfx_n_vol')
            tot = v1 + v2 + vn
            assert tot <= 126, ('mixer headroom exceeded', v1, v2, vn)
            if tot > 0:
                synth_active_frames += 1
                peak_vol = max(peak_vol, tot)
        cmd('CLEAR_INPUT 0')

        # Pause and confirm synth returns cleanly to silence.
        tap(8)
        frames(120)
        assert val('sfx_t1_vol') == 0 and val('sfx_t2_vol') == 0 and val('sfx_n_vol') == 0
        stack = cmd('STACK_PROBE STATUS')
        assert stack.get('floor_hits', 0) == 0, stack
        assert val('nhl_error') == 0 and val('nhl_uart_faults') == 0 and val('video_misses') == 0
        assert menu_sfx_seen and len(cues_seen) >= 2 and synth_active_frames >= 10, (
            menu_sfx_seen, sorted(cues_seen), synth_active_frames, peak_vol
        )

        result = dict(
            passed=True,
            home_team=snap0[270],
            away_team=snap0[271],
            starting_clock_sec=clock0,
            input_config=dict(home=inp[18], away=inp[19], perlen=inp[20], pen=inp[21], line=inp[22], goalie=inp[23], icon_pass=inp[25] & 1),
            menu_sfx_seen=menu_sfx_seen,
            audio_mute_verified=True,
            gameplay_cues_seen=sorted(cues_seen),
            synth_active_samples=synth_active_frames,
            peak_combined_volume=peak_vol,
            stack=stack,
            hardware_tested=False,
        )
        (out / 'setup-audio-check.json').write_text(json.dumps(result, indent=2) + '\n')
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
