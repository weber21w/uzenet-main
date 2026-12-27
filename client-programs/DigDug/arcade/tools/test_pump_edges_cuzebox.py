#!/usr/bin/env python3
"""Check physical pump debounce and READY input timing on the actual AVR."""
import hashlib
import json
from pathlib import Path
from cuzebox_session import launch

ROOT = Path(__file__).resolve().parents[2]
ELF = ROOT / 'arcade/game-128k/DIGDUG-arcade-128k.elf'
EMULATOR = Path('/home/datastream/dev/cuzebox-ex/cuzebox')
result = dict(elf_sha256=hashlib.sha256(ELF.read_bytes()).hexdigest())
with launch(EMULATOR, ELF.with_suffix('.uze'), ELF) as s:
    s.mark_stack()
    s.boot_to_title()

    def prepare(remainder=0):
        s.command('SET_INPUT 0 0 300')
        s.write('arcade_requested_round', [1])
        s.frames(16)
        s.run_to('ArcadeFrame')
        s.write('arcade_intro', [0])
        s.write('arcade_life', [0, 0, 2, 128])
        s.write('arcade_progress', [128, 0, 104, 16])
        s.write('arcade_sound_ram', [0, 0])
        s.write('arcade_old_pad', [0, 0])
        g = s.memory('arcade_game_state', 54)
        g[5] &= ~32
        g[13:17] = remainder.to_bytes(4, 'little')
        s.write('arcade_game_state', g)

    def field(mask):
        s.write('joypad1_status_lo', [mask & 255, mask >> 8])
        s.step_out()
        return s.memory('arcade_game_state', 54)

    prepare()
    g = field(1)
    assert not g[5] & 8, 'Physical press fired before its delayed native edge'
    s.run_to('ArcadeFrame')
    g = field(0)
    assert not g[5] & 8, 'A one-tick tap bypassed the two-sample press filter'
    result['one_tick_tap_is_ignored'] = True

    prepare()
    assert not field(1)[5] & 8
    s.run_to('ArcadeFrame')
    g = field(1)
    assert g[5] & 8 and g[20] == 50
    # Clear the flight to observe whether a bounced release creates a new
    # shot. The decoder's physical history is preserved by this fixture.
    s.run_to('ArcadeFrame')
    g[5] &= ~8;g[20] = 0;g[53] &= ~8
    s.write('arcade_game_state',g)
    assert not field(0)[5] & 8
    for _ in range(2):
        s.run_to('ArcadeFrame');assert not field(1)[5] & 8
    for _ in range(2):
        s.run_to('ArcadeFrame');assert not field(0)[5] & 8
    s.run_to('ArcadeFrame');assert not field(1)[5] & 8
    s.run_to('ArcadeFrame');g=field(1)
    assert g[5] & 8 and g[20] == 50
    result['one_tick_release_does_not_rearm'] = True
    result['two_tick_release_rearms'] = True

    # Exactly two logic ticks in this field. Firing on tick one would leave
    # timer 48; firing on the delayed tick two must leave timer 50.
    prepare(23624997 - (23842000 - 23624997))
    g = field(1)
    assert g[5] & 8 and g[20] == 50, 'Double-tick field delayed by a video field instead of one logic tick'
    result['double_tick_fires_on_second_tick'] = True

    prepare()
    g = field(1)
    assert not g[5] & 8
    s.run_to('ArcadeFrame')
    g = field(9)
    assert g[19] == 1 and not g[5] & 8
    s.frames(8)
    assert not s.memory('arcade_game_state', 54)[5] & 8
    s.run_to('ArcadeFrame')
    assert s.memory('arcade_old_pad', 2) == [0, 64]
    g = field(9)
    assert not g[19] and g[5] & 8 and g[20] == 50
    result['pause_freezes_debounce_history'] = True

    for remainder in (0, 23624997 - (23842000 - 23624997)):
        prepare(remainder)
        s.write('arcade_life', [5, 0, 2, 0])
        g = field(128)
        if remainder:
            assert g[0] == 115 and g[4] == 176 and g[6] == 1 and g[27] == 2
        else:
            assert g[0] == 113 and g[4] == g[6] == 0 and g[27] == 1
            s.run_to('ArcadeFrame');g=field(128)
            assert g[0] == 115 and g[4] == 176 and g[6] == 1
    result['ready_expiry_resets_player_before_movement'] = True
    result['ready_double_tick_moves_on_second_tick'] = True
    assert s.memory('arcade_overruns') == [0] and s.memory('namco_underruns') == [0]
    result.update(s.stack_usage(), producer_overruns=0, sound_underruns=0)
(ELF.parent / 'cuex-pump-edges.json').write_text(json.dumps(result, indent=2) + '\n')
print('PASS: ' + json.dumps(result), flush=True)
