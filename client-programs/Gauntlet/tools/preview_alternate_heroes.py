"""Render alternate hero art with the unmodified AVR compositor in CUzeBox.

This is a debugger-injected visual experiment, not a distributable cartridge.
No firmware/assets in default/ are modified and no emulator executable is
copied. The same fixed frame banks and palette buffers are used by both runs.
"""
import argparse, json, shutil, socket, subprocess, time
from pathlib import Path
from PIL import Image, ImageDraw
import check_emulator as em
from alternate_heroes import ROOT, NAMES, fit, nearest

OUT = ROOT / 'build/alternate-heroes'

def capture(hero, level=1, enemies=False):
    folder = OUT / NAMES[hero]
    folder.mkdir(parents=True, exist_ok=True)
    for name in ('GAUNT128.UZE', 'Gauntlet.sym'):
        shutil.copy2(ROOT / 'default' / name, folder / name)
    sym = {v[2]: int(v[0], 16) for line in (folder / 'Gauntlet.sym').read_text().splitlines() if len(v := line.split()) == 3}
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0)); port = sock.getsockname()[1]
    (folder / 'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nDisplayGameOnly=1\nFrameRateLimiter=0\nRenderPath=3\nFrameMerge=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = 0
    log = (folder / 'emulator.log').open('w')
    proc = subprocess.Popen([str(ROOT / 'default/cuzebox.exe'), str(folder / 'GAUNT128.UZE')], cwd=folder, startupinfo=startup, stdout=log, stderr=log)
    api = None
    try:
        em.OUT = folder
        for _ in range(200):
            try:
                api = em.Api(port); break
            except OSError:
                time.sleep(.1)
        assert api
        def run(name):
            api.command(f'RUN_TO {sym[name] // 2}'); api.wait()
        def write(region, address, data):
            for i in range(0, len(data), 128):
                api.command(f'WRITE_MEM {region} {address + i} ' + ' '.join(map(str, data[i:i + 128])))
        def put(name, value, size=1):
            write('SRAM', sym[name] & 4095, value.to_bytes(size, 'little'))
        run('LoadWorld')
        put('gauntlet_level', level - 1)
        put('player_class', hero)
        put('player_count', 1)
        run('gauntlet_frame_ready')
        assert api.memory('SRAM', sym['s240_error'], 1) == b'\0'
        assert api.memory('SRAM', sym['gauntlet_level'], 1) == bytes([level - 1])
        if enemies:
            # Level-ten lower courtyard, alongside its existing demons and
            # generators. Move the camera/player only; do not spawn enemies.
            assert level == 10
            put('player_px', 144, 2)
            put('player_py', 360, 2)
            put('s240_x', 32, 2)
            put('s240_y', 272, 2)
            put('cached_x', 255)
            put('cached_y', 255)
            for _ in range(45):
                api.command('STEP_INTO'); run('gauntlet_frame_ready')
        background = api.memory('SPIRAM', 16, 16)
        old_pool = api.memory('SRAM', sym['hero_colors'], 17)
        old_arrows = api.memory('SPIRAM', 126400, 512)
        old_special = api.memory('SPIRAM', 119883, 12)
        pool, tables, lut, banks, report = fit(background, (hero, hero))
        # Exact original background colors must survive palette rebuilding.
        def remap(index):
            return nearest(old_pool[index], pool, range(1, 16)) if index else 0
        flash = remap(old_pool[16] & 15) | (remap(old_pool[16] >> 4) << 4)
        arrows = bytes((remap(v >> 4) << 4) | remap(v & 15) for v in old_arrows)
        for variant in ('nes', 'alternate'):
            for pose in (0, 8, 16):
                api.command('STEP_INTO'); run('PlayerSpritesDraw')
                if variant == 'alternate' and pose == 0:
                    write('SPIRAM', 120256, banks[0] + banks[1])
                    write('SPIRAM', 126912, tables + bytes(pool))
                    write('SPIRAM', 127000, lut)
                    write('SPIRAM', 126400, arrows)
                    write('SPIRAM', 119883, bytes(remap(i) for i in old_special))
                    write('SRAM', sym['hero_background'] & 4095, tables[:32])
                    write('SRAM', sym['hero_colors'] & 4095, bytes(pool) + bytes([flash]))
                put('player_pose', pose)
                run('gauntlet_frame_ready')
                api.command('STEP_INTO'); run('gauntlet_update_begin')
                path = folder / f'{variant}-{pose}.bmp'
                api.screenshot(path)
                Image.open(path).save(path.with_suffix('.png'))
                assert api.memory('SRAM', sym['s240_error'], 1) == b'\0'
        report['screenshots'] = 6
        report['level'] = level
        report['enemy_courtyard'] = enemies
        report['injected_preview_only'] = True
        report['player_pixels'] = list(api.memory('SRAM', sym['player_px'], 4))
        (folder / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps(report), flush=True)
        return report
    finally:
        if api:
            api.close()
        proc.terminate(); proc.wait(); log.close()

def main():
    global OUT
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--level', type=int, default=1, choices=range(1, 101))
    parser.add_argument('--enemies', action='store_true', help='Preview the level-ten enemy courtyard')
    args = parser.parse_args()
    if args.level != 1:
        OUT = OUT / f'level-{args.level:02}'
    if args.enemies:
        if args.level != 10:
            parser.error('--enemies currently selects the level-ten courtyard; use --level 10')
        OUT = OUT / 'enemies'
    reports = [capture(hero, args.level, args.enemies) for hero in range(4)]
    comparison = Image.new('RGB', (580, 730), (26, 26, 30))
    draw = ImageDraw.Draw(comparison)
    draw.text((130, 12), 'NES - actual game', fill='white')
    draw.text((355, 12), 'Alternate - actual game', fill='white')
    for row, name in enumerate(NAMES):
        y = 50 + row * 170
        draw.text((8, y + 60), name.upper(), fill='white')
        for col, variant in enumerate(('nes', 'alternate')):
            source = Image.open(OUT / name / f'{variant}-0.png').convert('RGB')
            # Same level-one spawn/camera and fixed RenderPath=3 for all runs.
            crop = source.crop((280, 184, 344, 240)).resize((192, 168), Image.Resampling.NEAREST)
            comparison.paste(crop, (125 + col * 225, y))
    if args.level == 1:
        comparison.save(OUT / 'comparison.png')
    (OUT / 'report.json').write_text(json.dumps(dict(passed=True, heroes=reports,
        frame_storage_growth=0, sram_growth=0, firmware_modified=False,
        scope='Debug-injected single-player visual preview; no load/transition/network support yet'), indent=2) + '\n')

if __name__ == '__main__':
    main()
