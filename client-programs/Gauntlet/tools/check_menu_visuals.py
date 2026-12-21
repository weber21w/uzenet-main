"""Check title phases and every mouth pose through real BL5/menu execution.

Uses CUEX cycle-capture metadata; checks screenshots against exported NES
pixels and mouth cache bytes against the unmodified frontend archive.
"""
import argparse
import hashlib
import json
import shutil
import socket
import time
from pathlib import Path
import numpy as np
from PIL import Image
import check_emulator as em
import emulator_host

ROOT = em.ROOT


def rgb(values):
    values = np.asarray(values, dtype=np.int32)
    return np.stack(((values & 7)*255//7, ((values >> 3) & 7)*255//7,
                     (values >> 6)*85), axis=-1).astype(np.uint8)


def check(bits, out):
    source = ROOT/'default' if bits == 128 else ROOT/'build/full-color-256k/game'
    rom = f'GAUNT{bits}.UZE'
    out.mkdir(parents=True, exist_ok=True)
    for name in (rom, 'Gauntlet.sym'):
        shutil.copy2(source/name, out/name)
    symbols = {v[2]: int(v[0], 16) for line in (out/'Gauntlet.sym').read_text().splitlines()
               if len(v := line.split()) == 3}
    em.OUT = out
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0)); port = sock.getsockname()[1]
    (out/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nFrameMerge=0\nRenderPath=3\nSpiRamPagesMode={3 if bits == 128 else 4}\nAudioMasterVolume=0\n')
    report = dict(passed=False, bits=bits, cartridge_sha256=hashlib.sha256((out/rom).read_bytes()).hexdigest())
    log = (out/'emulator.log').open('w')
    proc = emulator_host.launch(out/rom, out, log)
    api = None
    try:
        end = time.monotonic()+25
        while api is None:
            try:
                api = em.Api(port, skip_frontend=False, resident_bootloader=True, rom_name=rom)
            except OSError:
                if proc.poll() is not None or time.monotonic() > end:
                    raise
                time.sleep(.1)
        api.command('SCREENSHOT_SETTINGS PRESET WIDTH240')
        def read(name, size=1):
            return int.from_bytes(api.memory('SRAM', symbols[name], size), 'little')
        def ready():
            api.command(f'RUN_TO {symbols["gauntlet_frontend_ready"]//2}'); api.wait()
        def step():
            api.command('STEP_INTO'); ready()
        def picture(name):
            path = out/(name+'.png'); api.screenshot(path)
            im = Image.open(path)
            metadata = json.loads(im.info['CUEX.Capture'])
            assert metadata['path'] == 'cycle' and metadata['source_valid'] and not metadata['jamma_flags'], metadata
            assert im.width == 240 and metadata['requested_y_scale'] == 1, metadata
            top = read('first_render_line')-metadata['source_row_first']
            assert top >= 0 and im.height >= top+224, (top, metadata)
            cropped = im.crop((0, top, 240, top+224))
            cropped.save(out/(name+'-native.png'))
            return np.asarray(cropped.convert('RGB'))
        ready(); assert read('gauntlet_frontend') == 1
        # All animation phases must preserve every static illustration pixel.
        inks = np.frombuffer((ROOT/'build/frontend/inks-0.dac').read_bytes(), dtype=np.uint8).reshape(224, 240)
        sequences = json.loads((ROOT/'build/frontend/title-animation.json').read_text())
        candidates = []
        for phase in range(32):
            table = np.arange(256, dtype=np.uint8)
            for index, sequence in enumerate(sequences, 1): table[index] = sequence[phase]
            candidates.append(rgb(table[inks]))
        phases = []
        for index in range(32):
            api.frames(4)
            actual = picture(f'title-{index:02}')
            errors = [int(np.count_nonzero(np.any(actual != candidate, axis=-1))) for candidate in candidates]
            assert min(errors) == 0, ('Title pixels', bits, index, min(errors))
            phases.append(errors.index(0))
        report['title_samples'] = len(phases)
        report['title_phases'] = sorted(set(phases))
        assert len(set(phases)) > 1, 'Title inks did not animate'
        api.command('SET_INPUT 0 8 7'); api.frames(6); api.command('SET_INPUT 0 0 1')
        ready(); assert read('gauntlet_frontend') == 2
        # The first mouth bytes previously overlapped GuiLoad's gameplay cues.
        archive = (ROOT/'default/FRNTALL.DAT').read_bytes()
        import re
        mouth_base = int(re.search(r'^#define FRONT_MOUTHS (\d+)$', (ROOT/'frontend_data.h').read_text(), re.M)[1])-32768
        expected_cache = [archive[mouth_base+pose*256:mouth_base+(pose+1)*256] for pose in range(3)]
        expected_pixels = []
        for frame in (196, 132, 156):
            image = Image.open(ROOT/f'build/transitions/count-{frame:03}.png').convert('RGB').crop((112, 104, 144, 120))
            data = np.asarray(image, dtype=np.int32)
            dac = np.rint(data[:,:,0]*7/255).astype(int) | (np.rint(data[:,:,1]*7/255).astype(int)<<3) | (np.rint(data[:,:,2]*3/255).astype(int)<<6)
            expected_pixels.append(rgb(dac))
        poses = set(); checked = 0
        for _ in range(70):
            step(); frame = read('game_music_frames', 2)
            if not 4 <= frame <= 64 or frame & 3: continue
            pose = 0 if frame >= 64 else (frame//4)%3
            actual = b''.join(api.memory('SRAM', symbols['s240_cache']+row*256+64, 32) for row in range(8))
            assert actual == expected_cache[pose], ('Mouth cache', bits, frame, pose)
            # Let this pose reach a complete physical field before capturing.
            step(); step()
            pixels = picture(f'mouth-{frame:02}')
            bad = int(np.count_nonzero(np.any(pixels[104:120,104:136] != expected_pixels[pose], axis=-1)))
            assert bad == 0, ('Mouth pixels', bits, frame, pose, bad)
            poses.add(pose); checked += 1
            if frame == 64: break
        assert poses == {0, 1, 2} and checked == 16, (poses, checked)
        # Check the complete count screen after the typewriter finishes, so
        # corruption outside the animated mouth cannot escape this regression.
        expected = rgb(np.frombuffer((ROOT/'build/frontend/screen-1.dac').read_bytes(),
                                     dtype=np.uint8).reshape(224, 240))
        expected[104:120, 104:136] = expected_pixels[0]
        cursor = np.asarray(Image.open(ROOT/'build/frontend/players1.png').convert('RGB')
                            .crop((88, 160, 96, 168)), dtype=np.int32)
        cursor_dac = (np.rint(cursor[:,:,0]*7/255).astype(int)
                      | (np.rint(cursor[:,:,1]*7/255).astype(int) << 3)
                      | (np.rint(cursor[:,:,2]*3/255).astype(int) << 6))
        expected[160:168, 80:88] = rgb(cursor_dac)
        bad = int(np.count_nonzero(np.any(pixels != expected, axis=-1)))
        assert bad == 0, ('Player-count screen pixels', bits, bad)
        report['count_screen_pixels_checked'] = 240*224
        report.update(passed=True, mouth_pose_updates=checked, mouth_poses=sorted(poses))
    finally:
        if api: api.close()
        proc.terminate(); proc.wait(timeout=10); log.close()
        (out/'result.json').write_text(json.dumps(report, indent=2)+'\n')
    return report


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--build', choices=('128', '256', 'both'), default='both')
    parser.add_argument('--out', type=Path, default=ROOT/'build/menu-visual-check')
    options = parser.parse_args()
    for bits in ((128, 256) if options.build == 'both' else (int(options.build),)):
        print(json.dumps(check(bits, (options.out/str(bits)).resolve()), indent=2), flush=True)


if __name__ == '__main__': main()
