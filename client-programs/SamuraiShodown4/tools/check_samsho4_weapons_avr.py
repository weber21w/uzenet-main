"""Deflect, discard, fight bare-handed and pick the weapon up again on the
packed ROM in CUzeBox through the pads, for every fighter.

Writes one contact sheet per fighter (weapon-sheet-<name>.png). With
SAMSHO4_LEGACY_EMULATOR=1 it measures the stack instead (that emulator draws
nothing). SAMSHO4_ART_FIGHTERS=a,b limits the run.
"""
import json, os, subprocess
from pathlib import Path
from PIL import Image, ImageDraw
import check_samsho4 as checks
from build_samsho4 import ROSTER

PAD = {'1': 96, '2': 32, '3': 160, '4': 64, '5': 0, '6': 128, '8': 16}
# Physical SNES bits; GameController maps them to the engine's A-D.
KEY = {'A': 2, 'B': 512, 'C': 256, 'D': 1, 'L': 1024}
WEAPON_STATE, UNARMED, DROPPED = 32, 1, 2
# Offsets in the game structure (checked against the native layout below).
DIZZY, DIZZY_TIMER, DIZZY_THRESHOLD, KIND = 137, 139, 141, 61


def pickup_offsets(out):
    """Where to stand, relative to the dropped weapon's origin, to reach it:
    the native engine runs the same program on the same data."""
    exe = out/'test-weapons'
    layout = json.loads(subprocess.run([str(exe), 'layout'], capture_output=True, text=True, check=True).stdout)
    assert layout['game'] == 145, layout
    offsets = {}
    for identity, (name, _) in enumerate(ROSTER):
        p = subprocess.run([str(exe), 'pickup', str(identity), '0', '0', '0'], capture_output=True, text=True)
        t = json.loads(p.stdout or '[]'); origin = int(p.stderr.split('origin')[1].split()[0])
        if t:offsets[name] = t[0][7] - origin
    return offsets


def exercise(api, symbols):
    names = [n for n, _ in ROSTER]; wanted = os.environ.get('SAMSHO4_ART_FIGHTERS', ','.join(names)).split(',')
    legacy = os.environ.get('SAMSHO4_LEGACY_EMULATOR') == '1'; cases = []
    offsets = pickup_offsets(checks.OUT)

    def read(n, size=1, off=0):return api.memory('SRAM', symbols[n]+off, size)
    def write(n, data, off=0):api.command(f'WRITE_MEM SRAM {(symbols[n]&4095)+off} '+' '.join(map(str, data)))
    def pad(port, key, n=4):api.command(f'SET_INPUT {port} {key} {n}'); api.frames(n)
    def tap(port, key):pad(port, 0, 5); pad(port, key, 4); api.frames(4)
    def game(off, size=1):return read('game', size, off)
    def began(kind, limit=24):
        for _ in range(limit):
            if game(2)[0] == WEAPON_STATE and game(KIND)[0] == kind:return True
            api.frames(1)
        return False
    def put(x0, x1):write('game', [x0 & 255, x0 >> 8]); write('game', [x1 & 255, x1 >> 8], 10)

    def scene(menu):
        for _ in range(1500):
            api.frames(10)
            if read('game_menu') == bytes([menu]) and read('walk_ready') == b'\1' and read('walk_error') == b'\0':return
        raise AssertionError(('Scene timeout', menu, read('game_menu'), read('walk_error')))

    scene(2); tap(0, 128); tap(0, 8); scene(1); first = True
    for name in wanted:
        identity = names.index(name)
        if not first:tap(0, 4); scene(1)
        first = False
        write('game_player', [identity]); write('game_opponent', [identity]); api.frames(8)
        tap(0, 256); tap(1, 256); scene(0); shots = []
        if legacy:api.command('STACK_PROBE CLEAR')
        pad(0, 0); pad(1, 0); tap(0, 8); write('game_prefight', [0, 0]); api.frames(8)
        result = dict(fighter=name)

        def shot(label):
            if legacy:return
            path = checks.OUT/f'weapon-shot-{name}.png'; api.screenshot(path); shots.append((label, Image.open(path).convert('RGB').copy()))

        # Deflect: 2 1 4 6+D (the weapon-catching parry while armed).
        put(120, 160); api.frames(2)
        for c in '214':pad(0, PAD[c], 4)
        pad(0, PAD['6'] | KEY['D'], 4); pad(0, 0, 1)
        result['deflect'] = began(0); api.frames(4); shot('deflect')
        api.frames(80)
        # Discard: L three times, far from the opponent.
        put(110, 260); api.frames(2)
        for _ in range(3):pad(0, KEY['L'], 2); pad(0, 0, 2)
        result['discard'] = began(6); api.frames(4); shot('discard')
        api.frames(30); shot('thrown'); api.frames(170)
        flags = game(DIZZY_THRESHOLD)[0]; result['bare'] = flags & (UNARMED | DROPPED) == UNARMED | DROPPED; shot('bare')
        # Bare-handed attacks, standing and crouching.
        put(110, 260); api.frames(2); pad(0, KEY['C'], 3); pad(0, 0, 8); shot('bare C'); api.frames(40)
        pad(0, PAD['2'], 4); pad(0, PAD['2'] | KEY['D'], 3); pad(0, 0, 8); shot('bare 2D'); api.frames(40)
        # Stand by the weapon and pick it up with down+A.
        origin = int.from_bytes(game(DIZZY, 1)+game(DIZZY_TIMER, 1), 'little') & 511
        x = origin + offsets[name]; put(x, x+90); api.frames(2)
        if os.environ.get('DEBUG'):
            seq = []
            for k in [PAD['2']]*4+[PAD['2'] | KEY['A']]*4+[0]*8:pad(0, k, 1); seq.append((game(2)[0], game(KIND)[0], game(0)[0], game(4)[0], game(DIZZY_THRESHOLD)[0]))
            print('seq', seq, flush=True)
        else:pad(0, PAD['2'], 4); pad(0, PAD['2'] | KEY['A'], 4); pad(0, 0, 1)
        if os.environ.get('DEBUG'):print('pickup', origin, offsets[name], list(game(0, 20)), list(game(DIZZY, 6)), flush=True)
        result['pickup'] = began(7); api.frames(4); shot('pickup')
        api.frames(90); result['armed'] = game(DIZZY_THRESHOLD)[0] & (UNARMED | DROPPED) == 0; shot('armed again')
        result.update(error=read('walk_error')[0], missed=read('walk_missed')[0],
                      underruns=[*read('audio_music_underruns'), *read('audio_sfx_underruns', 2)])
        if legacy:
            stack = api.command('STACK_PROBE'); result['stack_gap'] = stack['minimum_sp']+1-(symbols['__bss_end'] & 65535)
        cases.append(result); print(result, flush=True)
        if legacy:continue
        w, h = shots[0][1].size; w, h = 210, round(h*210/w)
        page = Image.new('RGB', (w*len(shots), h+12)); draw = ImageDraw.Draw(page)
        for c, (label, image) in enumerate(shots):draw.text((c*w+2, 0), label, fill='white'); page.paste(image.resize((w, h)), (c*w, 12))
        page.save(checks.OUT/f'weapon-sheet-{name}.png'); (checks.OUT/f'weapon-shot-{name}.png').unlink()
    ok = lambda c:all(c[k] for k in ('deflect', 'discard', 'bare', 'pickup', 'armed')) and not c['error']
    return dict(passed=all(map(ok, cases)), cases=cases)


if __name__ == '__main__':
    checks.exercise = exercise; checks.main('weapon-avr-checks.json')
