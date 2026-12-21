"""Reproduce shield and hit-reaction observations in the supplied SMS ROM.

Inject only actor fixtures; the original game runs collision and damage logic.
This offline probe is never part of the AVR game.
"""
import json
from build import BUILD
from extract_game import bootstrap
from rom_machine import SmsProbe


def check():
    bootstrap()
    results = []
    for direction in range(4):
        for mode in ('block', 'back', 'attack', 'strong','snake'):
            p = SmsProbe.load('field')
            assert p.mem[0xc0f2] == 1  # Starting shield, capacity eight.
            p.write(0xc30a, direction ^ (0 if mode == 'back' else 1))
            for slot in range(16, 32):
                for offset in range(48):
                    p.write(0xc300 + slot * 48 + offset, 0)
            x = 136 + (0, 0, 24, -24)[direction]
            y = 112 + (24, -24, 0, 0)[direction]
            for offset, value in [(0, 23 if mode=='snake' else 17 if mode == 'strong' else 16),
                                  (17, y + (8 if mode in ('strong','snake') else 0)),
                                  (19, x), (10, direction)]:
                p.write(0xc780 + offset, value)
            for frame in range(28):
                p.frame(32 if mode == 'attack' and frame == 0 else 0)
                if p.mem[0xc318] != 24 or p.mem[0xc784] == 9:
                    break
            else:
                raise AssertionError(('No collision', direction, mode))
            health = p.mem[0xc318]
            position = [p.mem[0xc313], p.mem[0xc311]]
            if mode == 'block':
                assert health == 24 and position == [136, 112]
                assert p.mem[0xc780] == 16 and p.mem[0xc784] == 9
                # Source reverses velocity and clears the harmful actor flag.
                assert not p.mem[0xc783] & 2
            else:
                assert health == (12 if mode=='snake' else 14 if mode == 'strong' else 20)
                assert position == [136 + (0, 0, -8, 8)[direction],
                                    112 + (-8, 8, 0, 0)[direction]]
                assert p.mem[0xc780] == 0
            results.append(dict(direction=direction, mode=mode, frame=frame,
                                health=health, position=position))
    (BUILD / 'combat-source.json').write_text(json.dumps(results, indent=2) + '\n')
    print('PASS SMS source: 20 directional shield, attack, strong-shot/snake-shot and knockback fixtures')


if __name__ == '__main__':
    check()
