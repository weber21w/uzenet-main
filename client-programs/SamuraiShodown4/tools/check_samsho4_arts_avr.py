"""Perform every special move on the packed ROM in CUzeBox through the pads.

Writes one contact sheet per fighter. SAMSHO4_ART_FIGHTERS=a,b limits the run.
"""
import json, os
from pathlib import Path
from PIL import Image, ImageDraw
import check_samsho4 as checks
from build_samsho4 import ROSTER
from samsho4_specials import CHAINS, MOVES

PAD = {'1': 96, '2': 32, '3': 160, '4': 64, '5': 0, '6': 128, '8': 16}
KEY = {'A': 2, 'B': 512, 'C': 256, 'D': 1}
SHOTS = (6, 14, 22, 30, 40, 50, 62, 76, 92, 110, 140, 180)


def exercise(api, symbols):
    names = [n for n, _ in ROSTER]; wanted = os.environ.get('SAMSHO4_ART_FIGHTERS', ','.join(names)).split(',')
    rival = os.environ.get('SAMSHO4_ART_RIVAL'); cases = []; legacy = os.environ.get('SAMSHO4_LEGACY_EMULATOR') == '1'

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
        # Only the older debug emulator measures the stack, but it draws nothing.
        if legacy:api.command('STACK_PROBE CLEAR')
        for move in MOVES[name]:
            for n, button in enumerate(move.buttons):
                pad(0, 0); pad(1, 0); tap(0, 8); write('game_prefight', [0, 0]); api.frames(8)
                gap = move.gap(n)//2; x = 144-gap//2
                write('game', [x & 255, x >> 8]); write('game', [(x+gap) & 255, (x+gap) >> 8], 10); api.frames(2)
                press = sum(KEY[b] for b in button)
                if move.setup in ('rage', 'enraged'):write('ss4_rage_left', [88, 2]); write('ss4_rage', [0, 16])
                if move.setup == 'issen':pad(0, KEY['A'] | KEY['B'] | KEY['C'], 3); pad(0, 0, 150)  # Explode first.
                if move.setup == 'air':pad(0, 16, 3); pad(0, 0, 14)
                if move.setup == 'escape30':pad(1, 16, 3); pad(1, 0, 8)
                if move.setup == 'run':pad(0, 128, 2); pad(0, 0, 2); pad(0, 128, 8)
                if move.setup == 'hurt':
                    pad(1, 512, 3)
                    for _ in range(40):
                        api.frames(1)
                        if read('game', 1, 2) == b'\5':break
                    api.frames(2)
                state = lambda:read('game', 20)
                if move.setup == 'flame':
                    for _ in range('ABCD'.index(button)):
                        for c in '214':pad(0, PAD[c], 3)
                        pad(0, PAD['4'] | KEY['A'], 3); pad(0, 0, 1); api.frames(70)
                if move.setup == 'rapid':
                    for _ in range(17):
                        pad(0, press, 3); pad(0, 0, 3)
                        if state()[2] == 34:break
                elif move.setup == 'chain':
                    for number, (_, slash) in enumerate(CHAINS[name, move.name][button]):
                        if number:
                            hp = state()[15]
                            for _ in range(80):
                                api.frames(1)
                                if state()[15] < hp:break
                            pad(0, 0, 12)
                        for c in move.motion:pad(0, PAD[c], 3)
                        pad(0, PAD[move.motion[-1]] | KEY[slash], 3)
                elif move.setup == 'charge':pad(0, press, 130); pad(0, 0, 1)
                else:
                    for c in move.motion:pad(0, PAD[c], 3)
                    pad(0, PAD[move.motion[-1]] | press, 3)
                cast = False; field = 0; hp = 252; frames = []; missed = read('walk_missed')
                for target in SHOTS:
                    while field < target:
                        api.frames(2); field += 2; g = state(); cast |= g[2] == 34; hp = min(hp, g[15])
                    if legacy:continue
                    path = checks.OUT/f'art-shot-{name}.png'; api.screenshot(path); frames.append(Image.open(path).convert('RGB').copy())
                api.frames(60); g = state(); hp = min(hp, g[15])
                case = dict(fighter=name, move=f'{move.name}_{button}', cast=cast, damage=252-hp, error=read('walk_error')[0],
                            missed=read('walk_missed')[0], underruns=[*read('audio_music_underruns'), *read('audio_sfx_underruns', 2)])
                cases.append(case); sheet.append((case, frames)); print(case, flush=True)
        if legacy:
            stack = api.command('STACK_PROBE'); cases.append(dict(fighter=name, stack_gap=stack['minimum_sp']+1-(symbols['__bss_end'] & 65535), stack_pc=stack['word_pc']*2))
            print(cases[-1], flush=True); continue
        w, h = sheet[0][1][0].size; w, h = round(w*210/w), round(h*210/w)
        page = Image.new('RGB', (w*len(SHOTS), (h+12)*len(sheet))); draw = ImageDraw.Draw(page)
        for r, (case, frames) in enumerate(sheet):
            draw.text((2, r*(h+12)), f"{case['move']} cast={case['cast']} damage={case['damage']}", fill='white')
            for c, image in enumerate(frames):page.paste(image.resize((w, h)), (c*w, r*(h+12)+12))
        page.save(checks.OUT/f'art-sheet-{name}.png'); (checks.OUT/f'art-shot-{name}.png').unlink()
    return dict(passed=all(c.get('cast', True) and not c.get('error') for c in cases), cases=cases)


if __name__ == '__main__':
    checks.exercise = exercise; checks.main('special-move-avr-checks.json')
