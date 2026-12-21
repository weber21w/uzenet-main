"""Play the C+D combination routes on the packed ROM in CUzeBox through the pads.

SAMSHO4_ART_FIGHTERS=a,b limits the run. SAMSHO4_LEGACY_EMULATOR=1 measures the
stack instead of drawing the contact sheets.
"""
import json, os, subprocess
from pathlib import Path
from PIL import Image, ImageDraw
import check_samsho4 as checks
from build_samsho4 import ROSTER

# Routes that every fighter's graph accepts, so that no press is left over.
ROUTES = ('AAA', 'ABC', 'BBC', 'FABBCCABCCCCC')
KEYS = {'A': 2, 'B': 512, 'C': 256, 'D': 1, 'F': 130}
COMBO, SHOTS = 31, range(6, 246, 20)


def layout():
    """Byte offsets of the fields used here, asked from the AVR compiler."""
    root = Path(__file__).resolve().parents[1]; names = ('combo_hits', 'pending_normal', 'juggle_hits')
    code = '#include <stddef.h>\n#include <stdint.h>\n#include "game.h"\nvoid f(void){'+''.join(
        f'__asm__("OFF_{n}=%0"::"i"(offsetof(Game,{n})));' for n in names)+'__asm__("OFF_combo=%0"::"i"(SS4_G_COMBO));}'
    text = subprocess.run(['avr-gcc', '-mmcu=atmega644', '-std=gnu99', '-fpack-struct=1', '-DSAMSHO4_BUILD=1', f'-I{checks.OUT}', f'-I{root}/fifo_display', f'-I{root.parents[1]}/kernel',
                           '-S', '-x', 'c', '-o', '-', '-'], input=code, capture_output=True, text=True, check=True).stdout
    return {l.split('=')[0].strip()[4:]: int(l.split('=')[1]) for l in text.splitlines() if 'OFF_' in l}


def exercise(api, symbols):
    names = [n for n, _ in ROSTER]; wanted = os.environ.get('SAMSHO4_ART_FIGHTERS', ','.join(names)).split(',')
    rival = os.environ.get('SAMSHO4_ART_RIVAL'); cases = []; legacy = os.environ.get('SAMSHO4_LEGACY_EMULATOR') == '1'; at = layout()

    def read(n, size=1, off=0):return api.memory('SRAM', symbols[n]+off, size)
    def write(n, data, off=0):api.command(f'WRITE_MEM SRAM {(symbols[n]&4095)+off} '+' '.join(map(str, data)))
    def pad(port, key, n=4):api.command(f'SET_INPUT {port} {key} {n}'); api.frames(n)
    def tap(port, key):pad(port, 0, 5); pad(port, key, 4); api.frames(4)

    def scene(menu):
        for _ in range(1500):
            api.frames(10)
            if read('game_menu') == bytes([menu]) and read('walk_ready') == b'\1' and read('walk_error') == b'\0':return
        raise AssertionError(('Scene timeout', menu, read('game_menu'), read('walk_error')))

    scene(2); tap(0, 128); tap(0, 8); scene(1); first = True
    for name in wanted:
        identity = names.index(name); other = names.index(rival) if rival else identity
        if not first:tap(0, 4); scene(1)
        first = False
        write('game_player', [identity]); write('game_opponent', [other]); api.frames(8)
        tap(0, 256); tap(1, 256); scene(0); sheet = []
        if legacy:api.command('STACK_PROBE CLEAR')
        for route in ROUTES:
            pad(0, 0); pad(1, 0); tap(0, 8); write('game_prefight', [0, 0]); api.frames(8)
            write('game', [128, 0]); write('game', [165, 0], 10); api.frames(2)
            missed = read('walk_missed')[0]; hp = 252; hits = 0; frames = []; started = False; shots = list(SHOTS); least = 60
            pad(0, 257, 3); pad(0, 0, 1)
            for field in range(4, 400, 4):
                g = read('game', 20); state, now = g[2], g[15]
                if now < hp:hits += 1; hp = now
                started |= state == at['combo']
                if started and state != at['combo']:break
                column = read('game', 1, at['combo_hits'])[0] & 15
                if started and column < len(route) and not read('game', 1, at['pending_normal'])[0] and read('game', 1, at['juggle_hits'])[0] & 128:
                    pad(0, KEYS[route[column]], 2); pad(0, 0, 2)
                else:pad(0, 0, 4)
                if not legacy and shots and field >= shots[0]:
                    shots.pop(0); path = checks.OUT/f'combo-shot-{name}.png'; api.screenshot(path); frames.append(Image.open(path).convert('RGB').copy())
            api.frames(60); hp = min(hp, read('game', 20)[15])
            case = dict(fighter=name, route=route, cast=started, hits=hits, damage=252-hp, error=read('walk_error')[0], missed=read('walk_missed')[0],
                        before=missed, underruns=[*read('audio_music_underruns'), *read('audio_sfx_underruns', 2)])
            cases.append(case); sheet.append((case, frames)); print(case, flush=True)
        if legacy:
            stack = api.command('STACK_PROBE'); cases.append(dict(fighter=name, stack_gap=stack['minimum_sp']+1-(symbols['__bss_end'] & 65535)))
            print(cases[-1], flush=True); continue
        w, h = sheet[0][1][0].size; w, h = round(w*210/w), round(h*210/w)
        page = Image.new('RGB', (w*len(SHOTS), (h+12)*len(sheet))); draw = ImageDraw.Draw(page)
        for r, (case, frames) in enumerate(sheet):
            draw.text((2, r*(h+12)), f"{case['route']} hits={case['hits']} damage={case['damage']}", fill='white')
            for c, image in enumerate(frames):page.paste(image.resize((w, h)), (c*w, r*(h+12)+12))
        page.save(checks.OUT/f'combo-sheet-{name}.png'); (checks.OUT/f'combo-shot-{name}.png').unlink()
    return dict(passed=all(c.get('cast', True) and c.get('hits', 1) and not c.get('error') for c in cases), cases=cases)


if __name__ == '__main__':
    checks.exercise = exercise; checks.main('combo-avr-checks.json')
