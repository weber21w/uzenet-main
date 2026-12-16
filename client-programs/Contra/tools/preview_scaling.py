#!/usr/bin/env python3
"""Capture the user's NES ROM and compare exact half-resolution conversions.

Requires Linux FCEUX, cc, Python 3 and Pillow. No ROM or movie is modified.
The Japan movie does NOT match the supplied US ROM. Its input rows are fed
explicitly to joypad.set, rather than represented as a verified movie replay.
Other stages use an explicitly recorded level-selection memory override.
"""
import argparse
import base64
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import time
import zipfile

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build' / 'scale-preview'
ROM = ROOT / 'assets' / 'Contra (USA).nes'
MOVIE = ROOT / 'assets' / 'mars608,aiqiyou-contraj-1p.fm2'
STAGES = ['Jungle', 'Base 1', 'Waterfall', 'Base 2', 'Snow Field',
          'Energy Zone', 'Hangar', 'Alien Lair']

LUA = r'''
local root=OUT
emu.speedmode('nothrottle')
local inputs=assert(io.open(INPUTS,'r'))
local names={'right','left','down','up','start','select','B','A'}
local selected=STAGE
if selected>=0 then
 -- US disassembly: bank7.asm, level_routine_00, fixed CPU address $CE4B.
 -- Select the level before its header, graphics and enemies are initialized.
 memory.registerexecute(0xce4b,function() memory.writebyte(0x30,selected) end)
end
local trace=assert(io.open(root..'/trace.csv','w'))
trace:write('frame,routine,level,level_routine,player_x,player_y,lives\n')
local shots={SHOTS}
for frame=0,COUNT-1 do
 local row=assert(inputs:read('*l')); local pad={}
 for i=1,8 do pad[names[i]]=row:sub(i,i)~='.' end
 if selected>=0 and frame>=600 then
  pad={B=true}
  if selected==1 or selected==3 then pad.up=true
  else pad.right=true;pad.A=(frame%90)<30 end
 end
 joypad.set(1,pad);joypad.set(2,{})
 emu.frameadvance()
 local r=memory.readbyte
 trace:write(string.format('%d,%d,%d,%d,%d,%d,%d\n',frame,r(0x18),r(0x30),r(0x2c),r(0x334),r(0x31a),r(0x32)))
 if shots[frame] then
  local prefix=root..string.format('/frame-%04d',frame)
  gui.savescreenshotas(prefix..'.png')
  local f=assert(io.open(prefix..'.ram','wb'))
  for a=0,2047 do f:write(string.char(r(a))) end;f:close()
 end
end
trace:close();inputs:close()
local f=assert(io.open(root..'/done','w'));f:write('complete');f:close()
emu.pause()
'''


def capture_one(stage, emulator, shim):
    name = 'tas-us-attempt' if stage < 0 else f'stage-{stage + 1}'
    dest = OUT / 'captures' / name
    dest.mkdir(parents=True, exist_ok=True)
    home = dest / 'fceux-home'
    home.mkdir(exist_ok=True)
    count = 2700 if stage < 0 else 1150
    frames = ([299, 599, 899, 1199, 1499, 1799, 2099, 2399, 2699]
              if stage < 0 else [599, 649, 749, 849, 999, 1149])
    script = LUA
    for key, value in [('OUT', json.dumps(str(dest))),
                       ('INPUTS', json.dumps(str(OUT / 'tas-inputs.txt'))),
                       ('STAGE', str(stage)), ('COUNT', str(count)),
                       ('SHOTS', ','.join(f'[{f}]=true' for f in frames))]:
        script = script.replace(key, value)
    (dest / 'capture.lua').write_text(script)
    done = dest / 'done'
    done.unlink(missing_ok=True)
    env = dict(os.environ, QT_QPA_PLATFORM='offscreen', SDL_VIDEODRIVER='dummy',
               SDL_RENDER_DRIVER='software', SDL_AUDIODRIVER='dummy',
               FCEUX_HOME=str(home), LD_PRELOAD=str(shim))
    command = [emulator, '--videoDriver', '1', '--opengl', '0', '--newppu', '0',
               '--no-config', '1', '--sound', '0', '--loadlua',
               str(dest / 'capture.lua'), str(ROM)]
    with (dest / 'emulator.log').open('w') as log:
        proc = subprocess.Popen(command, cwd=ROOT, env=env, stdout=log, stderr=log)
        try:
            deadline = time.monotonic() + 120
            while not done.exists() and proc.poll() is None and time.monotonic() < deadline:
                time.sleep(0.1)
            if not done.exists():
                raise RuntimeError((dest / 'emulator.log').read_text()[-2000:])
        finally:
            if proc.poll() is None:
                proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
    for frame in frames:
        with Image.open(dest / f'frame-{frame:04d}.png') as im:
            if im.size != (256, 224):
                raise RuntimeError(f'Expected NES overscan crop 256x224, got {im.size}')
        if stage >= 0:
            ram = (dest / f'frame-{frame:04d}.ram').read_bytes()
            if ram[0x30] != stage:
                raise RuntimeError(f'Level override failed for {name} at {frame}')
    print(f'Captured {name}: {len(frames)} screenshots', flush=True)


def capture():
    OUT.mkdir(parents=True, exist_ok=True)
    emulator = shutil.which('fceux') or '/usr/games/fceux'
    shim = OUT / 'fceux-path-compat.so'
    subprocess.run(['cc', '-shared', '-fPIC', '-O2', str(ROOT / 'tools/fceux_path_compat.c'),
                    '-o', str(shim)], check=True)
    lines = MOVIE.read_text().splitlines()
    rows = [s.split('|')[2] for s in lines if s.startswith('|')]
    (OUT / 'tas-inputs.txt').write_text('\n'.join(rows) + '\n')
    header = dict(s.split(' ', 1) for s in lines if not s.startswith('|') and ' ' in s)
    rom = ROM.read_bytes()
    actual = base64.b64encode(hashlib.md5(rom[16:]).digest()).decode()
    manifest = {
        'rom': ROM.name, 'rom_sha256': hashlib.sha256(rom).hexdigest(),
        'movie': MOVIE.name, 'movie_sha256': hashlib.sha256(MOVIE.read_bytes()).hexdigest(),
        'movie_rom_name': header['romFilename'],
        'movie_rom_checksum': header['romChecksum'],
        'loaded_rom_payload_checksum': 'base64:' + actual,
        'rom_matches_movie': header['romChecksum'] == 'base64:' + actual,
        'capture_size': [256, 224], 'nes_crop': [0, 8, 256, 232],
        'tas_us_attempt': 'Original input rows, no game memory changes. NOT a synchronized TAS reference.',
        'stage_previews': 'Override CURRENT_LEVEL ($30) on entry to $CE4B. Original input rows 0..599, then scripted shooting/movement. No invincibility or art edits.',
        'frame_convention': 'State after zero-based input row/frame N.',
        'emulator': 'Installed Linux FCEUX; old PPU; software video; audio disabled.',
        'scope': 'Offline visual previews only; no Uzebox renderer, cycle budget or hardware validation.',
    }
    (OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    with ThreadPoolExecutor(max_workers=3) as pool:
        list(pool.map(lambda stage: capture_one(stage, emulator, shim), [-1, *range(1, 8)]))


def font(size):
    path = Path('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf')
    return ImageFont.truetype(str(path), size) if path.exists() else ImageFont.load_default()


def conversions(im):
    # Explicit top-left phase, rather than a library-dependent nearest phase.
    point = Image.new('RGB', (128, 112))
    point.putdata([im.getpixel((2*x, 2*y)) for y in range(112) for x in range(128)])
    average = im.resize((128, 112), Image.Resampling.BOX)
    # Snap each average to one of its own four source pixels. Restricting the
    # candidates locally avoids borrowing unrelated palette colors (e.g. a gold
    # rock color for a gray mountain). Ties use source raster order. This keeps
    # every source color exact, but cannot guarantee that a thin object survives.
    restored = Image.new('RGB', (128, 112))
    pixels = []
    for y in range(112):
        for x in range(128):
            block = [im.getpixel((2*x+dx, 2*y+dy)) for dy in (0, 1) for dx in (0, 1)]
            total = tuple(sum(c[i] for c in block) for i in range(3))
            pixels.append(min(block, key=lambda c: sum((4*c[i]-total[i])**2 for i in range(3))))
    restored.putdata(pixels)
    return point, average, restored


def render():
    preview = OUT / 'previews'
    preview.mkdir(parents=True, exist_ok=True)
    for old in preview.glob('*.png'):
        old.unlink()
    # Chosen from captured frames for scene variety, not to imply TAS progression.
    scenes = [
        ('Jungle', 'tas-us-attempt', 1499),
        ('Bridge explosion', 'tas-us-attempt', 1799),
        *[(STAGES[s], f'stage-{s+1}', frame) for s, frame in
          [(1, 749), (2, 1149), (3, 849), (4, 849), (5, 1149), (6, 999), (7, 849)]],
    ]
    metrics = []
    headings = ['NES crop / 256 x 224', 'Point sample / 128 x 112',
                '2 x 2 average / 128 x 112', 'Local color sample / 128 x 112']
    for first in range(0, len(scenes), 3):
        group = scenes[first:first+3]
        board = Image.new('RGB', (2160, 116 + len(group)*502), '#151a22')
        draw = ImageDraw.Draw(board)
        draw.text((24, 13), 'CONTRA  /  HALF-RESOLUTION STUDY', font=font(28), fill='#f1f5f9')
        draw.text((24, 53), 'Exact integer enlargement. NES colors retained except in the average column. Offline previews; no Uzebox timing or DAC simulation.',
                  font=font(17), fill='#b3bdcc')
        for col, label in enumerate(headings):
            draw.text((24+col*536, 88), label, font=font(19), fill='#d5deea')
        for row, (label, folder, frame) in enumerate(group):
            source = OUT / 'captures' / folder / f'frame-{frame:04d}.png'
            original = Image.open(source).convert('RGB')
            point, average, restored = conversions(original)
            prefix = f'{folder}-{frame:04d}'
            original.save(preview / f'{prefix}-256x224.png')
            for method, im in [('point', point), ('average', average), ('local-color', restored)]:
                im.save(preview / f'{prefix}-{method}-128x112.png')
            for col, im in enumerate([original, point, average, restored]):
                board.paste(im.resize((512, 448), Image.Resampling.NEAREST), (24+col*536, 151+row*502))
            y = 122+row*502
            suffix = 'supplied TAS inputs on US ROM' if folder.startswith('tas') else 'level selected; scripted inputs'
            draw.text((24, y), f'{label}  |  frame {frame}  |  {suffix}', font=font(19), fill='#f5c879')
            colors = set(original.getdata())
            max_line = max(len({original.getpixel((x, y)) for x in range(256)}) for y in range(224))
            metrics.append(dict(scene=label, source=str(source.relative_to(ROOT)),
                                frame_colors=len(colors), max_scanline_colors=max_line))
        dest = OUT / f'comparison-{1+first//3}.png'
        board.save(dest)
        print(dest)
    (OUT / 'color-counts.json').write_text(json.dumps(metrics, indent=2) + '\n')
    summary = Image.new('RGB', (1084, 1040), '#151a22')
    draw = ImageDraw.Draw(summary)
    draw.text((20, 12), 'CONTRA  /  128 x 112', font=font(27), fill='#f1f5f9')
    draw.text((20, 49), 'Point sampling, enlarged 4x. Original NES colors; offline preview.', font=font(18), fill='#b3bdcc')
    for i, (label, folder, frame) in enumerate([scenes[0], scenes[2], scenes[3], scenes[-1]]):
        x = 20+(i % 2)*532
        y = 84+(i // 2)*478
        draw.text((x, y), label, font=font(20), fill='#f5c879')
        im = Image.open(preview / f'{folder}-{frame:04d}-point-128x112.png')
        summary.paste(im.resize((512, 448), Image.Resampling.NEAREST), (x, y+26))
    summary.save(OUT / '128x112-overview.png')
    (OUT / 'preview-notes.txt').write_text(
        'Contra 128x112 visual study\n\n'
        'Run: python3 tools/preview_scaling.py\n'
        'Reuse captures: python3 tools/preview_scaling.py --render-only\n'
        'Dependencies: Linux FCEUX, a C compiler, Python 3 and Pillow.\n\n'
        'The 256x224 NES crop removes rows 0..7 and 232..239. Half scale is\n'
        '128x112. Every comparison is enlarged with integer nearest scaling.\n'
        'Original = 2x enlargement; half resolution = 4x enlargement.\n'
        'These are square-pixel comparisons, without analog TV aspect correction.\n\n'
        'Point: sample source (2*x, 2*y), explicitly top-left phase.\n'
        'Average: average each 2x2 block; this introduces new RGB colors.\n'
        'Local color: choose the source pixel in each 2x2 block nearest its\n'
        'average RGB value. This retains source colors without dithering.\n'
        'Neither point nor local color guarantees retention of thin details.\n'
        'All images retain NES emulator RGB colors, without Uzebox DAC mapping.\n\n'
        'The supplied movie targets Contra (J); the ROM is Contra (USA).\n'
        'Jungle captures use original movie input rows on the US ROM, which\n'
        'does not remain synchronized and is not a validated TAS reference.\n'
        'Other stages override CURRENT_LEVEL at level initialization, then\n'
        'use scripted movement/shooting. See manifest.json for exact details.\n'
        'These previews evaluate visual readability; an AVR renderer and\n'
        'performance/hardware validation are future work.\n'
    )
    # Validate native dimensions and palette retention against each source.
    for _, folder, frame in scenes:
        prefix = f'{folder}-{frame:04d}'
        original = Image.open(preview / f'{prefix}-256x224.png').convert('RGB')
        source_colors = set(original.getdata())
        for method in ('point', 'average', 'local-color'):
            im = Image.open(preview / f'{prefix}-{method}-128x112.png').convert('RGB')
            assert im.size == (128, 112)
            if method != 'average':
                assert set(im.getdata()) <= source_colors
    with zipfile.ZipFile(OUT / 'contra-128x112-previews.zip', 'w', zipfile.ZIP_DEFLATED) as archive:
        paths = [*sorted(preview.glob('*.png')), *sorted(OUT.glob('comparison-*.png')),
                 OUT / '128x112-overview.png', OUT / 'manifest.json',
                 OUT / 'color-counts.json', OUT / 'preview-notes.txt']
        for path in paths:
            archive.write(path, path.relative_to(OUT))
    print(json.dumps(metrics, indent=2))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--render-only', action='store_true', help='Reuse retained NES captures')
    args = parser.parse_args()
    if not args.render_only:
        capture()
    render()
