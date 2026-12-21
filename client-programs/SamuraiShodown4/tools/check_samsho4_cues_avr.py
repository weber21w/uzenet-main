"""Check on the console that each loaded matchup holds every original cue clip.

The engine plays a fighter's combination, weapon and bare-handed cues through
the descriptor at (lane*128+request)*8 after the system effects. For the
largest matchups and a spread of others, after the match loads: every cue of
both fighters must point to SPI bytes equal to the clip the cue exporter
encoded from the arcade samples (extended-sound.bin).

Usage: SAMSHO4_TEST_OUT=<build dir> SAMSHO4_ROM=<rom> check_samsho4_cues_avr.py
"""
import json, re, struct
import check_samsho4 as checks
from build_samsho4 import ROSTER

PAIRS = ((5, 9), (9, 5), (1, 9), (1, 5), (2, 5), (6, 10), (11, 12), (12, 0), (3, 7), (8, 4), (0, 0))


def exercise(api, symbols):
    names = [n for n, _ in ROSTER]
    define = lambda header, key: int(re.search(rf'#define {key} (\d+)', (checks.OUT/header).read_text())[1])
    base = define('audio_assets.h', 'AUDIO_DESCRIPTOR_OFFSET')+define('samsho4_sound.h', 'SS4_SYSTEM_SFX_OFFSET')
    cues = json.loads((checks.OUT/'combo-sound-reference.json').read_text())['fighters']
    payload = (checks.OUT/'extended-sound.bin').read_bytes()

    def read(name, n=1):return api.memory('SRAM', symbols[name], n)
    def write(name, data):api.command(f'WRITE_MEM SRAM {symbols[name]&4095} '+' '.join(map(str, data)))
    def tap(port, key):
        api.command(f'SET_INPUT {port} 0 5');api.frames(5);api.command(f'SET_INPUT {port} {key} 4');api.frames(8)
    def scene(menu):
        for _ in range(1500):
            api.frames(10)
            if read('game_menu') == bytes([menu]) and read('walk_ready') == b'\1' and read('walk_error') == b'\0':return
        raise AssertionError(('Scene timeout', menu))
    def spi(address, n):
        data = bytearray()
        for first in range(address, address+n, 256):
            data.extend(api.command(f'READ_MEM SPIRAM {first} {min(256, address+n-first)}')['values'])
        return bytes(data)

    scene(2);tap(0, 128);tap(0, 8);scene(1)
    failures, checked = [], 0
    for n, (a, b) in enumerate(PAIRS):
        if n:tap(0, 4);scene(1)
        write('game_player', [a]);write('game_opponent', [b]);api.frames(8)
        tap(0, 256);tap(1, 256);scene(0)
        for lane, fighter in enumerate((a, b)):
            for request, cue in cues[names[fighter]].items():
                address, pairs = struct.unpack('<IH', spi(base+(lane*128+int(request))*8, 6))
                expected = payload[cue['offset']:cue['offset']+cue['bytes']]
                if pairs*2 != len(expected) or spi(address, len(expected)) != expected:
                    failures.append(f'{names[a]} v {names[b]} lane {lane} request {request}: clip at {address:#x} differs')
                checked += 1
        print(names[a], 'v', names[b], 'checked', flush=True)
    return dict(passed=not failures and checked > 100, cues=checked, failures=failures[:40])


checks.exercise = exercise
checks.main('cue-avr-checks.json')
