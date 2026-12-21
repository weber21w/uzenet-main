"""Check on the packed ROM in CUzeBox that hit effects draw the hit-effect art.

The effect slot holds 36 tornado drawings of 768 bytes, then the 24 hit-effect
drawings (slash, hit and guard sparks, four frames and their mirrors) of 1024
bytes. Each fighter lands a close heavy slash, a light slash and a guarded
slash; for every field a spark is shown, the address the renderer reads must
be that drawing's, never one inside the tornado drawings.

Usage: check_samsho4_hit_effects_avr.py (SAMSHO4_TEST_OUT=<build dir>)
"""
import os, re
import check_samsho4 as checks
from build_samsho4 import ROSTER

KEY = {'A': 2, 'B': 512, 'C': 256, 'D': 1}
SELECTED = 200          # COMBAT_SELECTED_OFFSET in walk_cache
SELECTED_BYTES = 18     # SelectedFighter, projectile at +12
VISUAL = 71             # offsetof(Game, visual_effect); five bytes each
HEAL_TAG = 250


def exercise(api, symbols):
    names = [n for n, _ in ROSTER]
    slot = int(re.search(r'SS4_EFFECT_SLOT (\d+)', (checks.OUT/'samsho4_frontend.h').read_text())[1])
    sparks = slot+36*768

    def read(n, size=1, off=0):return api.memory('SRAM', symbols[n]+off, size)
    def write(n, data, off=0):api.command(f'WRITE_MEM SRAM {(symbols[n]&4095)+off} '+' '.join(map(str, data)))
    def pad(port, key, n=4):api.command(f'SET_INPUT {port} {key} {n}'); api.frames(n)
    def tap(port, key):pad(port, 0, 5); pad(port, key, 4); api.frames(4)

    def scene(menu):
        for _ in range(1500):
            api.frames(10)
            if read('game_menu') == bytes([menu]) and read('walk_ready') == b'\1' and read('walk_error') == b'\0':return
        raise AssertionError(('Scene timeout', menu))

    scene(2); tap(0, 128); tap(0, 8); scene(1); first = True; cases = []; failures = []
    for name in os.environ.get('SAMSHO4_EFFECT_FIGHTERS', ','.join(names)).split(','):
        identity = names.index(name)
        if not first:tap(0, 4); scene(1)
        first = False
        write('game_player', [identity]); write('game_opponent', [(identity+1) % len(names)]); api.frames(8)
        tap(0, 256); tap(1, 256); scene(0)
        for button, guard in (('C', 0), ('A', 0), ('C', 64)):
            pad(0, 0); pad(1, 0); write('game_prefight', [0, 0]); api.frames(8)
            write('game', [120, 0]); write('game', [150, 0], 10); api.frames(2)
            if guard:api.command(f'SET_INPUT 1 {guard} 60')
            pad(0, KEY[button], 3); pad(0, 0, 1)
            shown = 0; seen = [None, None]
            for _ in range(60):
                api.frames(1)
                game = read('game', 145); cache = read('walk_cache', SELECTED+2*SELECTED_BYTES); previous = list(seen)
                for lane in range(2):
                    x, top, frame, life = game[VISUAL+5*lane:VISUAL+5*lane+2], game[VISUAL+5*lane+2], game[VISUAL+5*lane+3], game[VISUAL+5*lane+4]
                    state, seen[lane] = (frame, life), (frame, life)
                    # The renderer picks a new spark up on the field after the game sets it.
                    if not life or frame == HEAL_TAG or frame < 36 or state != previous[lane]:continue
                    address = int.from_bytes(cache[SELECTED+SELECTED_BYTES*lane+12:SELECTED+SELECTED_BYTES*lane+16], 'little')
                    if address & 0x80000000 or not slot <= address < sparks+24*1024:continue  # A captured effect drawing.
                    shown += 1
                    if address < sparks or (address-sparks) % 1024:
                        failures.append(dict(fighter=name, button=button, guard=bool(guard), frame=frame, life=life, address=address-slot))
            cases.append(dict(fighter=name, button=button, guard=bool(guard), spark_fields=shown))
            api.command('SET_INPUT 1 0 1')
        print('Hit effects', name, [c['spark_fields'] for c in cases[-3:]], flush=True)
    assert read('walk_error') == b'\0' and read('walk_missed') == b'\0'
    assert any(c['spark_fields'] for c in cases), 'No hit effect was shown'
    assert not failures, failures[:10]
    return dict(passed=True, cases=cases, effect_slot=slot)


if __name__ == '__main__':
    checks.exercise = exercise
    checks.main('hit-effect-checks.json')
