"""Check actual-ROM title cells and high-score dismissal through CUzeBox's API.

The UI fixture deliberately skips resident BL5/sample loading; the independent
web/audio fixtures cover that path. No game RAM is patched to select menus.
"""
import argparse
import json
import os
import shutil
import socket
import subprocess
import time
from pathlib import Path
from emulator_api import Api

ROOT = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('emulator', type=Path)
p.add_argument('--build-dir', type=Path, default=ROOT / 'default')
p.add_argument('--out', type=Path, required=True)
args = p.parse_args()
b, out = args.build_dir.resolve(), args.out.resolve()
out.mkdir(parents=True, exist_ok=True)
symbols = {parts[2]: int(parts[0], 16) for line in
           subprocess.check_output(['avr-nm', str(b / 'JOUST78.elf')], text=True).splitlines()
           if len(parts := line.split()) == 3}
cart = out / 'JOUST78.UZE'
shutil.copyfile(b / cart.name, cart)
config = out / 'config.cfg'
config.write_text('ResidentBootloader=0\nSpiRamPagesMode=3\nSdTimingPreset=3\n'
                  'RenderPath=3\nAudioMasterVolume=0\n')
with socket.socket() as sock:
    sock.bind(('127.0.0.1', 0))
    port = sock.getsockname()[1]
log = (out / 'emulator.log').open('w')
process = subprocess.Popen([str(args.emulator.resolve()), '--headless', '--paused',
    '--config', str(config), '--api-port', str(port), str(cart)], cwd=out,
    stdout=log, stderr=log,
    env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy'))
api = None
try:
    for _ in range(100):
        try:
            api = Api(port, False)
            break
        except OSError:
            time.sleep(.1)
    assert api is not None
    def mode():
        return api.memory('SRAM', symbols['joust_frontend_mode'], 1)[0]
    def press(seat, mask):
        api.command(f'SET_INPUT {seat} {mask} 8'); api.frames(8)
        api.command(f'SET_INPUT {seat} 0 8'); api.frames(8)
    api.command(f'RUN_TO {symbols["main"] // 2}'); api.wait()
    for _ in range(300):
        api.frames(1)
        if mode() == 0 and api.memory('SRAM', symbols['joust_native_prepare_stage'], 1)[0] in (4, 5):
            break
    else:
        raise AssertionError('No title')
    api.frames(4)
    rom = cart.read_bytes()[512:]
    from mode13_palette import PALETTE_ENCODING_TABLE
    def check_palette(title):
        name='TitlePalette' if title else 'JoustUzeboxMode13Palette'
        if name not in symbols:return
        colors=rom[symbols[name]:symbols[name]+15]
        actual=api.memory('SRAM',symbols['palette'],226)
        assert all(actual[i]==colors[c] for i,c in enumerate(PALETTE_ENCODING_TABLE)
                   if not (title and c==6)), ('palette',title)
    check_palette(True)
    remap = symbols['JoustUzeboxTileBankBgRemap']
    blank = 128 + rom[remap]
    for name, left in (('< INTERMEDIATE >', 2), ('< ADVANCED >', 4),
                       ('< EXPERT >', 5), ('< BEGINNER >', 4)):
        expected = bytes(128 + rom[remap + (0x52 if c == '<' else 0x53 if c == '>'
                         else 0x37 + ord(c) - 65 if c != ' ' else 0)] for c in name)
        assert api.memory('SRAM', symbols['vram'] + 18 * 20 + left, len(name)) == expected
        assert api.memory('SRAM', symbols['vram'] + 20 * 20 + 1, 18) == bytes([blank]) * 18
        if left == 2:
            api.screenshot(out / 'title.png')
        press(0, 128)
    checks = 0
    for seat in range(2):
        for mask in (16, 32, 64, 128, 256, 1, 8, 4):
            press(0, 4); assert mode() == 6
            check_palette(False)
            for row in (17, 19):
                assert api.memory('SRAM', symbols['vram'] + row * 20, 20) == bytes([blank]) * 20
            if not checks:
                api.screenshot(out / 'high-score.png')
            press(seat, mask); assert mode() == 0, (seat, mask, mode())
            check_palette(True)
            checks += 1
    result = dict(status='passed',title_labels=4,title_footer_removed=True,
                  high_score_dismissals=checks,controllers=2,palette_transitions=checks*2)
    (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result), flush=True)
finally:
    if api:
        api.close()
    process.terminate()
    try:
        process.wait(timeout=3)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()
    log.close()
