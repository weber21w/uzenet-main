"""Exercise the resident bootloader with only the combined UZE on the SD card."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import time

from check_link import free_port
from emulator_test import Api
from paths import ROOT, emulator_command


def linked_symbols(folder):
    return {name: int(address, 16) & 0xffff
            for line in (folder / 'combat.sym').read_text().splitlines()
            if len(fields := line.split()) == 3
            for address, _, name in (fields,)}



def check_tail_play(api, symbols):
    """Run the existing Tail Cave combat oracles in the flashed dungeon image."""
    from check_shutters import check as check_shutters
    from check_tail_slimes import check as check_slimes

    rooms = [room for room in json.loads((ROOT / 'default/combat/dungeons.json').read_text())['rooms']
             if room['map'] == 0]

    def read(name, size=1):
        return api.memory('SRAM', symbols[name], size)

    def write(name, values):
        api.command(f'WRITE_MEM SRAM {symbols[name]} ' + ' '.join(map(str, values)))

    def frames(count):
        api.frames(count)
        assert read('live_error') == read('live_missed') == b'\0', {
            name: list(read(name)) for name in ('live_error', 'live_missed', 'world_room', 'scroll_state', 'scroll_step', 'live_busy', 'opening_tick', 'live_count', 'live_peak')}
        assert read('music_underruns', 2) == bytes(2)

    def press(mask, count=2, wait=4):
        api.command(f'SET_INPUT 0 {mask} {count}')
        frames(count + wait)
        for _ in range(100):
            if read('live_enabled') == b'\x01' and read('live_busy') == read('scroll_state') == b'\0':
                frames(2)
                return
            if (read('live_enabled') == b'\x01' and read('scroll_state') == b'\0'
                    and read('world_room') == bytes([16])):
                run_to('opening_prepare_end')
                return
            frames(10)
        raise TimeoutError('Tail Cave room load')

    # Enter through the native staircase, then use the first west doorway.
    press(16, 120)
    assert read('world_room') == bytes([18])
    write('actors', [24,48,2,6,0,0])
    press(64, 26)
    assert read('world_room') == bytes([17])

    def travel(room):
        if read('exploration') == b'\0':
            press(10)
        # Change the selector at the same frame boundary as its input. Rendering
        # an intermediate room ID would pair it with the preceding room's assets.
        run_to('opening_prepare_end')
        api.command('SET_INPUT 0 136 3')
        run_to('opening_prepare_begin')
        write('world_room', [(room['index'] - 1) % len(rooms)])
        press(136, wait=100)
        assert read('interior') == b'\xf0' and read('world_room') == bytes([room['index']])

    def run_to(name):
        api.command(f'RUN_TO {symbols[name] // 2}')
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            state = api.command('RUN_STATUS')
            if state['paused'] and not state['run_target_active']:
                return api.command('READ_REGS')['cycle']
            time.sleep(.005)
        raise TimeoutError(name)

    supported = [room for room in rooms if room['entities']]
    for room in supported:
        travel(room)
        entities = room['entities'] + room['tail_puzzle_entities']
        assert read('entity_count') == bytes([len(entities)])
        expected = bytes(value for e in entities for value in (16*e['x'],16*e['y'],0,2 if e['id'] in (32,39) else 1,e['id'],0))
        assert api.memory('SRAM', symbols['actors'] + 6, len(expected)) == expected

    print(f'Checked authored enemy placements in {len(supported)} Tail Cave rooms', flush=True)
    def enter(raw_room):
        room = next(room for room in rooms if room['raw_room'] == raw_room and not room['side_view'])
        travel(room)
        press(10)
        return room['index']

    def check_patch(room, object_cell, index):
        raw = (ROOT / f'default/dungeons/D00-{room:02X}.bin').read_bytes()
        first = object_cell // 10 * 40 + object_cell % 10 * 2
        for q in range(4):
            cell = first + (q >> 1) * 20 + (q & 1)
            offset = 12408 + index * 132 + q * 33
            assert api.memory('SRAM', symbols['attributes'] + cell, 1) == raw[offset:offset+1]
            assert api.memory('SPIRAM', cell * 32, 32) == raw[offset+1:offset+33]
            for row in range(8):
                at = 0x12000 + (cell // 20 * 8 + row) * 80 + cell % 20 * 4
                assert api.memory('SPIRAM', at, 4) == raw[offset+1+row*4:offset+5+row*4]

    def progress():
        return api.memory('SPIRAM', 0x10f50, 3)

    def dismiss_dialogue():
        for _ in range(20):
            if read('dialogue') == b'\0':
                return
            press(256)
        raise AssertionError('Dialogue did not close')

    crystal = enter(0x0d)
    for index, x in enumerate((69,75)):
        cell = 64 + index
        assert api.memory('SRAM', symbols['physics'] + cell, 1) == b'\x30'
        write('actors', [x,108,1,6,0,0])
        press(256, wait=22)
        assert api.memory('SRAM', symbols['physics'] + cell, 1) == b'\0'
        write('actors', [72,112,1,6,0,0])
        frames(3)
        check_patch(crystal, cell, index)
    write('actors', [72,108,1,6,0,0])
    press(16, 34)
    assert 65 <= read('actors', 2)[1] <= 80
    press(128, 76)
    assert read('world_room') == bytes([13])
    enter(0x0d)
    assert api.memory('SRAM', symbols['physics'] + 64, 2) == b'\x30\x30'
    print('Native entrance, west doorway and breakable crystals passed', flush=True)

    east = enter(0x0f)
    write('actors', [131,52,3,6,0,0])
    press(128, 12)
    assert progress() == bytes(3)
    assert read('world_room') == bytes([east])
    assert api.memory('SRAM', symbols['physics'] + 39, 1) == b'\x93'

    west = enter(0x10)
    write('actors', [13,52,2,6,0,0])
    press(64, 12)
    assert progress() == bytes(3)
    assert read('world_room') == bytes([west])
    assert api.memory('SRAM', symbols['physics'] + 30, 1) == b'\x92'

    chest = enter(0x0e)
    write('actors', [64,48,1,6,0,0])
    press(256)
    assert progress() == bytes([1,0,0])
    assert read('dialogue') == bytes([32])
    dismiss_dialogue()
    check_patch(chest, 24, 0)
    press(256)
    assert read('dialogue') == b'\0' and progress() == bytes([1,0,0])

    # Walk through the native 0E east opening into 0F, then spend the key.
    write('actors', [144,59,3,6,0,0])
    press(128, 3, 100)
    assert read('world_room') == bytes([east])
    write('actors', [131,52,3,6,0,0])
    press(128)
    assert progress() == bytes([3,0,0])
    write('actors', [112,64,3,6,0,0])
    frames(3)  # Remove the player sprite from the door pixel oracle.
    for i, cell in enumerate((39,49)):
        assert api.memory('SRAM', symbols['physics'] + cell, 1) == b'\0'
        check_patch(east, cell, i)

    write('actors', [131,52,3,6,0,0])
    press(128, 18, 100)
    assert read('world_room') == bytes([west])
    write('actors', [32,52,3,6,0,0])
    frames(3)
    for i, cell in enumerate((30,40)):
        assert api.memory('SRAM', symbols['physics'] + cell, 1) == b'\0'
        check_patch(west, cell, i)
    write('actors', [0,52,2,6,0,0])
    press(64, 2, 100)
    assert read('world_room') == bytes([east]) and progress() == bytes([3,0,0])

    enter(0x0e)
    check_patch(chest, 24, 0)
    write('actors', [64,48,1,6,0,0])
    press(256)
    assert read('dialogue') == b'\0' and progress() == bytes([3,0,0])

    write('selection', [1])
    enter(0x0f)
    assert api.memory('SRAM', symbols['physics'] + 39, 1) == b'\x93'
    assert progress() == bytes([3,0,0])
    write('selection', [0])
    print('Small Key chest, bidirectional locked door and file isolation passed', flush=True)

    # Walk around the central wall in 10 and go north through its authored door.
    enter(0x10)
    write('actors', [16,52,1,6,0,0])
    press(16, 36)
    press(128, 56)
    press(16, 18)
    card_room = next(r for r in rooms if r['raw_room'] == 0x0a)
    assert read('world_room') == bytes([card_room['index']])
    assert read('entity_count') == b'\x03'
    assert read('tail_chest_cell') == b'\0'
    for i, enemy in enumerate(card_room['tail_puzzle_entities']):
        x, y, _, hp, kind, frame = api.memory('SRAM', symbols['actors'] + 6*(i+1), 6)
        assert (abs(x-enemy['x']*16) <= 4 and abs(y-enemy['y']*16) <= 4)
        assert (hp, kind, frame) == (2, 144, 0)

    def check_owl(raw_room, index, has_beak):
        room = next(r for r in rooms if r['raw_room'] == raw_room and not r['side_view'])
        raw = (ROOT / f"default/dungeons/D00-{index:02X}.bin").read_bytes()
        x = next(e['x']*16 for e in room['unsupported_entities'] if e['id'] == 66)
        write('actors', [72,96,1,6,0,0])
        frames(2)
        art = int.from_bytes(raw[15800+148:15800+150], 'little')
        for row in range(16):
            screen = api.memory('SPIRAM', 0x12000 + (row+1)*80 + x//2, 8)
            for expected, displayed in zip(raw[art+8*row:art+8*(row+1)], screen):
                if expected & 0xf0:
                    assert expected & 0xf0 == displayed & 0xf0
                if expected & 0x0f:
                    assert expected & 0x0f == displayed & 0x0f
        write('actors', [x,16,1,6,0,0])
        press(256)
        assert read('dialogue') == b'\xfe'
        start = 16000 + (2 if has_beak else 1)*160
        assert api.memory('SPIRAM', 0x19100, 160) == raw[start:start+160]
        dismiss_dialogue()

    check_owl(0x0a, card_room['index'], False)

    def strike_card(i, suit):
        frames(16)
        location = symbols['actors'] + 6*(i+1)
        x, y = api.memory('SRAM', location, 2)
        write('actors', [x,y+12,1,6,0,0])
        tick = 64 + ((suit-i)&3)*16 + 5
        write('opening_tick', tick.to_bytes(2, 'little'))
        press(256, wait=2)
        state = api.memory('SRAM', location, 6)
        assert state[2] == suit and state[5] > 120, (
            i, suit, list(state), list(read('actors', 6)), list(read('opening_tick', 2)),
            list(read('attack')), list(read('swords')), list(read('dialogue')), list(read('exploration')))

    def arrange_cards():
        write('actors', [72,96,1,6,0,0] + [
            value for x in (32,64,112) for value in (x,40,0,2,144,0)
        ])

    arrange_cards()
    for i, suit in enumerate((1,2,1)):
        strike_card(i, suit)
    frames(18)
    assert read('entity_count') == b'\x03' and read('tail_chest_cell') == b'\0'
    assert [read('actors', 24)[i] for i in (11,17,23)] == [0,0,0]
    assert progress() == bytes([3,0,0])
    arrange_cards()
    for i in range(3):
        strike_card(i, 2)
    frames(20)
    assert read('entity_count') == b'\0', (
        list(read('actors', 24)), list(read('tail_cards_check')), list(read('world_room')),
        list(read('tail_chest_cell')), list(progress()))
    assert read('tail_chest_cell') == bytes([28]) and progress() == bytes([7,0,0])
    write('actors', [96,64,1,6,0,0])
    frames(3)
    check_patch(card_room['index'], 28, 0)
    enter(0x0a)
    check_patch(card_room['index'], 28, 0)
    write('actors', [128,48,1,6,0,0])
    press(256)
    assert read('dialogue') == b'\xfe' and progress() == bytes([15,0,0])
    dismiss_dialogue()
    check_patch(card_room['index'], 28, 1)
    press(256)
    assert read('dialogue') == b'\0' and progress() == bytes([15,0,0])

    for raw_room in (0x0a, 0x03, 0x04):
        index = enter(raw_room)
        check_owl(raw_room, index, True)
    write('selection', [1])
    enter(0x0a)
    assert read('entity_count') == b'\x03' and read('tail_chest_cell') == b'\0'
    check_owl(0x0a, card_room['index'], False)
    write('selection', [0])
    print('Three of a Kind puzzle, Stone Beak and three owl hints passed', flush=True)

    lower = enter(0x07)
    write('actors', [72,8,1,6,0,0])
    press(16, 12)
    assert read('world_room') == bytes([lower]) and progress() == bytes([15,0,0])
    assert api.memory('SRAM', symbols['physics']+4, 2) == b'\x90\x90'
    upper = enter(0x04)
    write('actors', [72,96,0,6,0,0])
    press(32, 24)
    assert read('world_room') == bytes([upper]) and progress() == bytes([15,0,0])
    assert api.memory('SRAM', symbols['physics']+74, 2) == b'\x91\x91'

    hardhat_room = enter(0x13)
    base = symbols['actors'] + 18
    assert api.memory('SRAM', base+4, 1) == bytes([32])
    for address in (symbols['actors']+9, symbols['actors']+15):
        api.command(f'WRITE_MEM SRAM {address} 0')
    frames(3)
    assert read('tail_chest_cell') == b'\0'

    def strike_hardhat(x, y, wait):
        api.command(f'WRITE_MEM SRAM {base} {x} {y} 0 2 32 0')
        write('actors', [x+12,y,2,6,0,0])
        press(256, wait=wait)

    # A sword strike moves the armored beetle. Only the pit defeats it.
    strike_hardhat(72,16,16)
    assert api.memory('SRAM', base, 1)[0] < 72
    assert api.memory('SRAM', base+3, 2) == bytes([2,32])
    assert progress() == bytes([15,0,0])
    strike_hardhat(63,23,12)
    assert api.memory('SRAM', base+3, 1) == b'\0'
    assert read('tail_chest_cell') == bytes([28]) and progress() == bytes([47,0,0])
    write('actors', [96,64,1,6,0,0])
    frames(3)
    check_patch(hardhat_room, 28, 0)
    enter(0x13)
    assert read('entity_count') == b'\0'
    check_patch(hardhat_room, 28, 0)
    write('actors', [128,48,1,6,0,0])
    press(256)
    assert read('dialogue') == bytes([32]) and progress() == bytes([111,0,0])
    dismiss_dialogue()
    check_patch(hardhat_room, 28, 1)
    press(256)
    assert read('dialogue') == b'\0' and progress() == bytes([111,0,0])

    enter(0x0d)
    write('actors', [72,16,1,6,0,0])
    press(16, 18)
    assert read('world_room') == bytes([lower])
    write('actors', [72,8,1,6,0,0])
    press(16)
    assert progress() == bytes([239,0,0])
    write('actors', [72,32,1,6,0,0])
    frames(3)
    for i, cell in enumerate((4,5)):
        check_patch(lower, cell, i)
    write('actors', [72,8,1,6,0,0])
    press(16, 12)
    assert read('world_room') == bytes([upper])
    write('actors', [96,64,0,6,0,0])
    frames(3)
    for i, cell in enumerate((74,75)):
        check_patch(upper, cell, i)
    write('actors', [72,112,0,6,0,0])
    press(32, 2)
    assert read('world_room') == bytes([lower]) and progress() == bytes([239,0,0])
    print('Hardhat pit defeat, second Small Key and two-way north door passed', flush=True)

    for mask, x, y, target in ((128,19,40,33), (64,45,40,31),
                                (32,32,32,42), (16,32,56,22)):
        enter(0x04)
        assert api.memory('SRAM', symbols['physics']+32, 1) == b'\x60'
        assert api.memory('SRAM', symbols['physics']+20, 1) == b'\x01'
        assert api.memory('SRAM', symbols['physics']+30, 1) == b'\x01'
        write('actors', [x,y,0,6,0,0])
        press(mask, 8, 0)
        assert read('blocks_used') == b'\0'
        assert api.memory('SRAM', symbols['physics']+20, 1) == b'\x01'
        press(mask, 20, 6)
        assert read('blocks_used') == b'\x01'
        assert api.memory('SRAM', symbols['physics']+32, 1) == b'\0'
        assert api.memory('SRAM', symbols['physics']+target, 1) == b'\x60'
        write('actors', [112,64,1,6,0,0])
        frames(3)
        for cell, patch in ((32,2), (target,3), (20,6), (30,7)):
            check_patch(upper, cell, patch)
        assert api.memory('SRAM', symbols['physics']+20, 1) == b'\0'
        assert api.memory('SRAM', symbols['physics']+30, 1) == b'\0'
        assert progress() == bytes([239,0,0])

    write('actors', [0,40,2,6,0,0])
    press(64, 2)
    assert read('world_room') == bytes([2])
    write('actors', [144,40,3,6,0,0])
    press(128, 2)
    assert read('world_room') == bytes([upper])
    assert read('blocks_used') == b'\0'
    assert api.memory('SRAM', symbols['physics']+32, 1) == b'\x60'
    assert api.memory('SRAM', symbols['physics']+20, 1) == b'\x7e'
    press(128, 20)
    assert api.memory('SRAM', symbols['physics']+20, 1) == b'\x01'
    times = []
    for offset in range(64):
        write('actors', [80+(offset&7),80+(offset>>3),3,6,0,0])
        write('link_peer', [upper,240,120,80,70])
        write('link_ready', [1])
        write('link_peer_age', [0])
        write('attack', [12])
        for pending, moved, phases in ((6,0,2),(4,1,4)):
            write('blocks_used', [moved])
            write('tail_block_target', [33])
            write('tail_block_pending', [pending])
            for _ in range(phases):
                begin = run_to('opening_prepare_begin')
                end = run_to('opening_prepare_end')
                times.append(end-begin)
                assert read('live_error') == read('live_missed') == b'\0'
                assert read('music_underruns', 2) == bytes(2)
        assert read('tail_block_pending') == b'\0'
    assert max(times) < 212800, max(times)
    write('link_ready', [0])
    frames(2)
    print('Movable block, all four push directions, west shutter and room reset passed', flush=True)

    spiked = enter(0x03)
    assert read('entity_count') == bytes([2])
    assert api.memory('SPIRAM', 0x10f53, 3) == bytes(3)
    # The unrevealed stair marker must not accept the ordinary A warp.
    write('actors', [128,16,1,6,0,0])
    press(256)
    assert read('world_room') == bytes([spiked])
    write('actors', [112,64,1,6,0,0])
    frames(4)
    for cell, patch in ((29,1),(39,2)):
        assert api.memory('SRAM', symbols['physics']+cell, 1) == b'\x01'
        check_patch(spiked, cell, patch)
    spiked_times = []
    for offset in range(64):
        ox, oy = offset&7, offset>>3
        write('actors', [16+ox,80+oy,3,6,0,0,48+ox,48+oy,128,1,44,192,
                         80+ox,48+oy,128,1,44,192])
        write('link_peer', [spiked,240,120+ox,80+oy,70])
        write('link_ready', [1])
        write('link_peer_age', [0])
        write('attack', [12])
        write('blocks_used', [1])
        write('tail_spiked_pending', [5])
        for _ in range(2):
            begin=run_to('opening_prepare_begin')
            end=run_to('opening_prepare_end')
            spiked_times.append(end-begin)
            assert read('live_error') == read('live_missed') == b'\0'
        for address in (symbols['actors']+9,symbols['actors']+15):
            api.command(f'WRITE_MEM SRAM {address} 0')
        for _ in range(3):
            begin=run_to('opening_prepare_begin')
            end=run_to('opening_prepare_end')
            spiked_times.append(end-begin)
            assert read('live_error') == read('live_missed') == b'\0'
        api.command('WRITE_MEM SPIRAM 69459 0')
    assert max(spiked_times)<212800, max(spiked_times)
    write('link_ready', [0])
    enter(0x03)
    # Upright armor survives a sword. The shield exposes the underside.
    write('actors', [32,64,1,6,0,0,32,48,0,1,44,20,80,80,0,1,44,20])
    press(256, wait=16)
    assert api.memory('SRAM', symbols['actors']+9, 2) == bytes([1,44])
    write('actors', [32,64,1,6,0,0])
    api.command(f"WRITE_MEM SRAM {symbols['actors']+6} 32 51 0 1 44 20")
    press(1)
    assert api.memory('SRAM', symbols['actors']+8, 1)[0] & 128
    press(256, wait=18)
    assert api.memory('SRAM', symbols['actors']+9, 1) == b'\0'
    assert api.memory('SPIRAM', 0x10f53, 3) == bytes(3)
    write('actors', [80,96,1,6,0,0])
    api.command(f"WRITE_MEM SRAM {symbols['actors']+12} 80 83 0 1 44 20")
    press(1)
    assert api.memory('SRAM', symbols['actors']+14, 1)[0] & 128
    press(256, wait=18)
    assert api.memory('SPIRAM', 0x10f53, 3) == bytes([1,0,0])
    write('actors', [64,64,1,6,0,0])
    frames(3)
    for cell, patch in ((29,3),(39,4),(18,0)):
        check_patch(spiked, cell, patch)
    assert api.memory('SRAM', symbols['physics']+18, 1) == bytes([2])
    enter(0x03)
    assert read('entity_count') == b'\0'
    check_patch(spiked,18,0)
    press(10)  # Pause adventure events before changing the fixture's save slot.
    write('selection', [1])
    enter(0x03)
    assert read('entity_count') == bytes([2]), list(api.memory('SPIRAM', 0x10f53, 3))
    press(10)
    write('selection', [0])
    enter(0x03)
    write('actors', [128,16,1,6,0,0])
    press(256)
    assert read('world_room') == bytes([24])
    print('Spiked Beetle armor, shield flip, stair reveal and basement warp passed', flush=True)

    assert read('entity_count') == bytes([2])
    write('actors', [96,64,1,6,0,0,96,96,2,1,159,1])
    write('entity_count', [1])
    press(0, 16, 0)
    assert api.memory('SRAM', symbols['actors']+9, 2) == bytes([0,253]), list(read('actors', 12))
    assert read('tail_side_bounce')[0] > 0
    frames(32)
    write('actors', [80,96,2,6,0,0,64,96,3,1,159,1])
    write('entity_count', [1])
    press(256, wait=16)
    assert api.memory('SRAM', symbols['actors']+9, 1) == b'\0'
    enter(0x03)
    write('actors', [128,16,1,6,0,0])
    press(256)
    assert read('entity_count') == bytes([2])

    # Descend the right ladder, reach the left ladder and cross both basement screens.
    press(32, 100)
    for _ in range(6):
        press(64, 8)
        press(256, wait=16)
    press(64, 96)
    press(16, 80)
    press(64, 18)
    assert read('world_room') == bytes([23]), list(read('actors', 6))
    press(64, 16)
    press(32, 48)
    for _ in range(6):
        press(64, 8)
        press(256, wait=16)
    press(64, 96)
    press(16, 90)
    assert read('world_room') == bytes([0]), list(read('actors', 6))
    press(16, 82)
    assert read('world_room') == bytes([27]), list(read('actors', 6))
    press(16, 114)
    assert read('world_room') == bytes([28]), list(read('actors', 6))
    press(16, 64)
    press(256)
    assert read('dialogue') == bytes([254]), (list(read('actors',6)),list(read('world_room')),list(read('dialogue')),list(read('entity_count')))
    assert api.memory('SPIRAM', 0x10f53, 3) == bytes([3,0,0])
    dismiss_dialogue()
    check_patch(28,24,0)
    press(256)
    assert read('dialogue') == b'\0'
    enter(0x1d)
    check_patch(28,24,0)
    enter(0x10)
    write('actors', [99,52,3,6,0,0])
    press(128, 4)
    assert read('actors', 1)[0] == 99
    press(128|256|1, 32)
    assert read('actors', 1)[0] >= 128, list(read('actors', 6))
    assert read('actors', 6)[3] == 6
    frames(4)
    assert read('jump_time') == b'\0'
    write('actors', [99,52,3,6,0,0])
    press(128|256|1, 12)
    press(0, 24)
    assert read('actors', 4) == bytes([99,52,3,5]), list(read('actors', 6))
    print('Basement ladders, Feather chest, pit crossing and failed landing passed', flush=True)

    # Cross the eastern pit through normal movement to enter the miniboss room.
    press(128|256|1, 32)
    press(128, 20)
    rolling = next(r for r in rooms if r['raw_room']==0x11 and not r['side_view'])['index']
    assert read('world_room') == bytes([rolling])
    press(128, 20)
    assert read('entity_count') == bytes([2])
    assert read('music_track') == bytes([0x50])
    for cell in (4,5,30,40):
        assert api.memory('SRAM', symbols['physics']+cell, 1) == bytes([1])
    write('rolling_phase', [1]);write('rolling_timer', [255])
    write('actors', [96,80,1,6,0,0])
    write('invincible', [0])
    press(1)
    assert read('actors',4)[3] == 5
    write('actors', [83,80,3,6,0,0])
    write('invincible', [0])
    press(128|256|1, 32)
    assert read('actors',1)[0] >= 112 and read('actors',4)[3] == 6
    write('actors', [16,96,0,6,0,0,112,48,2,8,129,0,96,48,2,1,130,0])
    write('invincible', [255]);write('rolling_phase', [0]);write('rolling_timer', [0])
    frames(64)
    assert api.memory('SRAM', symbols['actors']+12, 1)[0] < 96
    assert api.memory('SRAM', symbols['actors']+6, 1)[0] != 112

    enter(0x11)
    write('previous_count', [0])
    api.command(f"WRITE_MEM SRAM {symbols['vram']} " + ' '.join(['255']*360))
    rolling_times=[]
    for offset in range(64):
        ox,oy=offset&7,offset>>3
        for phase in (1,3):
            write('actors',[16+ox,80+oy,3,6,0,0,64+ox,48+oy,2,8,129,0,
                            96+ox,48,2,1,130,0])
            write('rolling_phase',[phase]);write('rolling_timer',[255]);write('rolling_jump',[16])
            write('rolling_bar_state',[0]);write('blocks_used',[5]);write('invincible',[255])
            write('link_peer',[rolling,240,48+ox,96+oy,70])
            write('link_ready',[1]);write('link_peer_age',[0]);write('attack',[12])
            begin=run_to('opening_prepare_begin');end=run_to('opening_prepare_end')
            rolling_times.append(end-begin)
            assert read('live_error') == read('live_missed') == bytes(1), (offset,phase,end-begin)
            assert read('music_underruns',2) == bytes(2)
            # Compare the first bar segment against the precomposed source.
            bar_x=api.memory('SRAM',symbols['actors']+12,1)[0]
            col=bar_x>>3;pose=(col&1)*16+(bar_x&7)*2+((int.from_bytes(read('opening_tick',2),'little')>>2)&1)
            source=(ROOT/'default/combat/ROLLBAR.DAT').read_bytes()
            for q in range(6):
                if q%3 >= (3 if bar_x&7 else 2):continue
                cell=(2+q//3)*20+col+q%3
                expected=source[pose*192+q*32:pose*192+(q+1)*32]
                for line in range(8):
                    address=0x12000+(cell//20*8+line)*80+cell%20*4
                    assert api.memory('SPIRAM',address,4)==expected[line*4:line*4+4]
    assert max(rolling_times)<212800,max(rolling_times)
    print(f'Rolling Bones crowded rendering passed at {max(rolling_times)} cycles',flush=True)
    write('link_ready',[0])
    # Verify the composed miniboss against the original four-piece OAM table.
    from room_pack import read_pack
    from room_assets import rgb555
    from export_ladx import dac
    from ladx_rooms import assembly_bytes, section
    original=read_pack((ROOT/'default/rooms/packs/1_11_00_0.RPK').read_bytes())['parts']
    obj=[c for byte in original['sprites_4bpp'] for c in (byte>>4,byte&15)]
    colors=list(map(dac,rgb555(original['palettes_rgb555'][64:128])))
    oam=assembly_bytes(section('code/entities/06_rolling_bones.asm','Data_006_6E1E'))
    press(10)
    for facing in (2,3):
        for phase,variant in ((1,0),(0,1),(3,2)):
            write('actors',[16,80,3,6,0,0,64,48,facing,8,129,0,96,48,2,1,130,0])
            write('rolling_phase',[phase]);write('rolling_jump',[16]);write('rolling_hurt',[0])
            run_to('opening_prepare_begin');run_to('opening_prepare_end')
            assert read('live_error') == read('live_missed') == b'\0'
            tick=int.from_bytes(read('opening_tick',2),'little')
            lift=16 if phase==3 else ((tick&15)*(16-(tick&15))>>4) if phase==0 else 0
            frame=api.memory('SPIRAM',0x12000,10240)
            attributes=read('attributes',360);palette=read('live_palette',128)
            pose=variant+(3 if facing==3 else 0)
            for q in range(4):
                dy,dx,tile,flags=oam[pose*16+q*4:pose*16+q*4+4]
                dy=dy-256 if dy&128 else dy;dx=dx-256 if dx&128 else dx
                for py in range(16):
                    for px in range(8):
                        c=obj[tile*64+(15-py if flags&64 else py)*8+(7-px if flags&32 else px)]
                        if not c:continue
                        x,y=64+dx+px,48-lift+dy+py
                        packed=frame[y*80+x//2]
                        ink=(packed>>4) if not x&1 else packed&15
                        actual=palette[(attributes[y//8*20+x//8]&7)*16+ink]
                        assert actual==colors[(flags&7)*4+c],(facing,variant,q,px,py,actual)
    enter(0x11)
    write('actors',[96,48,3,6,0,0,112,48,2,8,129,0,96,48,2,1,130,0])
    write('rolling_phase',[1]);write('rolling_timer',[255]);write('invincible',[255])
    for hp in (6,4,2,0):
        press(256,wait=30)
        assert api.memory('SRAM',symbols['actors']+9,1)==bytes([hp])
    assert api.memory('SPIRAM',0x10f53,3)==bytes([7,0,0])
    assert read('music_track') == bytes([0x14])
    for i,cell in enumerate((4,5,30,40)):
        assert api.memory('SRAM',symbols['physics']+cell,1)==b'\0'
        check_patch(rolling,cell,4+i)
    floor=(ROOT/'default/combat/ROLLBAR.DAT').read_bytes()[6144:]
    for row in (2,3):
        for col in (12,13,14):
            clean=floor[((row&1)*2+(col&1))*32:((row&1)*2+(col&1)+1)*32]
            for line in range(8):
                address=0x12000+(row*8+line)*80+col*4
                assert api.memory('SPIRAM',address,4)==clean[line*4:line*4+4]
    press(0)
    write('actors',[64,48,1,6,0,0])
    press(256)
    assert read('world_room') == bytes([22])
    press(0)
    write('actors',[64,48,1,6,0,0])
    press(256)
    assert read('world_room') == bytes([rolling]) and read('entity_count') == b'\0'
    press(10)
    write('selection',[1])
    enter(0x11)
    assert read('entity_count') == bytes([2])
    press(10)
    write('selection',[0])
    print('Rolling Bones fight, bar jumping, four hits, shutters and paired warp passed',flush=True)

    from check_tail_keyroute import check as check_keyroute
    keyroute = check_keyroute(api, enter, run_to, frames, press, read, write, check_patch, dismiss_dialogue, symbols)

    from check_moldorm_chain import check as check_moldorm
    moldorm = check_moldorm(api, enter, symbols)

    slimes = check_slimes(api, travel, run_to, frames, press, symbols)
    print('Tail Cave slime combat and sprite rendering passed', flush=True)
    shutters = check_shutters(api, travel, run_to, frames, press, symbols)
    travel(next(room for room in rooms if room['index'] == 22))
    press(10)  # Return to adventure mode for the native warp out.
    return {'authored_enemy_rooms': len(supported), 'slimes': slimes, 'shutters': shutters,
            'small_key_chest_and_door': True, 'stone_beak_puzzle_and_owl_hints': True,
            'hardhat_chest_and_north_door': True, 'movable_block_and_west_shutter': True,
            'block_patch_worst_cycles': max(times), 'spiked_beetles_and_stairs': True,
            'spiked_patch_worst_cycles': max(spiked_times), 'basement_feather_and_jump': True,
            'rolling_bones_and_warp':True,'rolling_worst_cycles':max(rolling_times),'nightmare_key_route':keyroute,'moldorm':moldorm}

def check_roundtrip(api, images, corrupt_child):
    symbols = [linked_symbols(folder) for folder in images]
    programs = [(folder / 'combat.bin').read_bytes() for folder in images]
    probe = next(i for i, pair in enumerate(zip(*programs)) if pair[0] != pair[1])

    def read(image, name, size=1):
        return api.memory('SRAM', symbols[image][name], size)

    def set_state(image, name, data):
        api.command(f'WRITE_MEM SRAM {symbols[image][name]} ' + ' '.join(map(str, data)))

    def await_scene(image, interior, room):
        for frames in range(20, 2020, 20):
            api.frames(20)
            if api.command('READ_REGS')['pc'] >= 0x7800:
                continue  # The bootloader may still be programming flash.
            if api.memory('FLASH', probe, 1) != programs[image][probe:probe+1]:
                continue
            if read(image, 'screen') != b'\x04' or read(image, 'live_enabled') != b'\x01':
                continue
            if read(image, 'interior') != bytes([interior]) or read(image, 'world_room') != bytes([room]):
                continue
            if read(image, 'scroll_state') != b'\0':
                continue
            api.frames(2)
            assert read(image, 'live_error') == b'\0'
            assert read(image, 'chain_error') == b'\0'
            assert read(image, 'live_missed') == b'\0'
            assert read(image, 'music_underruns', 2) == bytes(2)
            assert api.memory('FLASH', 0, len(programs[image])) == programs[image]
            return frames
        state = {n: list(read(image,n)) for n in ('chain_error','live_error','screen','interior','world_room','chain_resumed','link_role','exploration')}
        raise AssertionError((image, interior, room, state, list(read(image,'actors',6)), api.command('READ_REGS')))

    assert api.memory('FLASH', 0xf002, 6)[:4] == b'\xb0\x07\x10\xad'
    await_scene(0, 0, 0xd3)
    assert read(0, 'chain_resumed') == b'\0'
    before_eeprom = api.memory('EEPROM', 32, 2016)
    set_state(0, 'actors', [96,96,1,4,0,0])
    set_state(0, 'wallets', [173,0,11,0,29,0])
    set_state(0, 'names', list(range(15)))
    set_state(0, 'seashells', [3,1,4])
    api.command('WRITE_MEM SPIRAM 102482 105 1 2 7 8 9')  # 0x19052
    api.command('SET_INPUT 0 16 2')   # Use the keyhole.
    api.frames(12)
    assert api.memory('SPIRAM', 0x19052, 1) == b'\xe9'
    assert api.memory('SRAM', symbols[0]['physics']+16, 1) == b'\x03'

    def walk(axis, target, button):
        distance = abs(read(0, 'actors', 2)[axis] - target)
        assert distance
        api.command(f'SET_INPUT 0 {button} {distance}')
        api.frames(distance+4)
        assert read(0, 'actors', 2)[axis] == target

    walk(0, 80, 64)
    walk(1, 32, 16)
    walk(0, 96, 128)
    if not corrupt_child:
        api.command('SET_INPUT 0 1028 3')  # Select+B, cable host.
        api.frames(8)
        assert read(0, 'link_role') == b'\x01'
        set_state(0, 'actors', [96,32,1,4,0,0])
        api.command('SET_INPUT 0 16 24')
        api.frames(40)
        assert read(0, 'interior') == b'\0'
        assert read(0, 'chain_error') == b'\0'
        assert api.memory('SPIRAM', 0x10f10, 1) == b'\0'
        api.command('SET_INPUT 0 3076 3')  # Select+B+Y, disconnect.
        api.frames(8)
        assert read(0, 'link_role') == b'\0'

    set_state(0, 'actors', [96,32,1,4,0,0])
    api.command('SET_INPUT 0 16 24')  # Walk north through the native entrance.
    if corrupt_child:
        for _ in range(30):
            api.frames(20)
            if read(0, 'chain_error') == b'\x03':
                break
        else:
            raise AssertionError('Corrupted child was not rejected')
        assert read(0, 'world_room') == b'\xd3' and read(0, 'interior') == b'\0'
        assert read(0, 'live_missed') == b'\0', list(read(0, 'live_missed'))
        assert read(0, 'music_underruns', 2) == bytes(2)
        assert api.memory('SPIRAM', 0x10f10, 1) == b'\0'
        assert api.memory('FLASH', 0, len(programs[0])) == programs[0]
        return {'corrupt_child_rejected_before_flash': True}

    into_cave = await_scene(1, 240, 22)
    assert read(1, 'chain_resumed') == b'\x01'
    assert read(1, 'actors', 4) == bytes([72,108,1,4])
    assert read(1, 'wallets', 6) == bytes([173,0,11,0,29,0])
    assert read(1, 'names', 15) == bytes(range(15))
    assert read(1, 'seashells', 3) == bytes([3,1,4])
    assert api.memory('SPIRAM', 0x19052, 6) == bytes([233,1,2,7,8,9])

    if getattr(api,'corrupt_boss',False):
        from check_moldorm_chain import rejection
        return rejection(api,symbols[1])

    if getattr(api,'forest_fixture',False) or getattr(api,'post_tail_owl_fixture',False) or getattr(api,'world_feather_fixture',False) or getattr(api,'world_ledge_fixture',False) or getattr(api,'hideout_fixture',False):
        set_state(1,'max_health',[8,6,6])
        api.command('WRITE_MEM SPIRAM 69456 239 0 0 255 0 0')
        set_state(1,'actors',[72,108,0,8,0,0])
        api.command('SET_INPUT 0 32 3')
        await_scene(0,0,0xd3)
        if getattr(api,'forest_fixture',False):
            from check_forest_cave import check
            return check(api,symbols[0])
        if getattr(api,'hideout_fixture',False):
            from check_hideout import check
            return check(api,symbols[0])
        if getattr(api,'world_ledge_fixture',False):
            from check_world_ledges import check
            return check(api,symbols[0])
        if getattr(api,'world_feather_fixture',False):
            from check_world_feather import check
            return check(api,symbols[0])
        from check_post_tail_owl import check
        return check(api,symbols[0],negative_cases=True)

    combat = check_tail_play(api, symbols[1])
    expected_facts=api.memory('SPIRAM',0x19052,6)
    assert expected_facts==bytes([233,1,2,5,8,9]),list(expected_facts)
    symbols[0]=linked_symbols(ROOT/'default/chain-field')
    programs[0]=(ROOT/'default/chain-field/combat.bin').read_bytes()
    probe=next(i for i,(a,b) in enumerate(zip(*programs)) if a!=b)

    # Change local state while in the child, then walk through the native exit.
    set_state(1, 'wallets', [174,0,11,0,29,0])
    set_state(1, 'actors', [72,108,0,3,0,0])
    api.command('SET_INPUT 0 32 3')
    back_out = await_scene(0, 0, 0xd3)
    assert read(0, 'chain_resumed') == b'\x01'
    assert read(0, 'actors', 4) == bytes([96,18,0,3])
    assert read(0, 'wallets', 6) == bytes([174,0,11,0,29,0])
    assert read(0, 'max_health', 3) == bytes([8,6,6])
    assert read(0, 'names', 15) == bytes(range(15))
    assert read(0, 'seashells', 3) == bytes([3,1,4])
    assert api.memory('SPIRAM', 0x19052, 6) == expected_facts
    assert api.memory('SPIRAM', 0x10f10, 1) == b'\0'
    assert api.memory('SPIRAM', 0x10f50, 3) == bytes([239,0,0])
    assert api.memory('SPIRAM', 0x10f53, 3) == bytes([255,0,0])
    assert api.memory('SPIRAM', 0x10f56, 3) == bytes([3,0,0])
    assert api.memory('EEPROM', 32, 2016) == before_eeprom
    api.command('SET_INPUT 0 16 4')
    await_scene(1, 240, 22)
    assert read(1, 'chain_resumed') == b'\x01', (list(read(1, 'actors', 6)), list(api.memory('SPIRAM', 0x10f50, 3)))
    assert api.memory('SPIRAM', 0x10f50, 3) == bytes([239,0,0])
    assert api.memory('SPIRAM', 0x10f53, 3) == bytes([255,0,0])
    assert api.memory('SPIRAM', 0x10f56, 3) == bytes([3,0,0])
    assert api.memory('EEPROM', 32, 2016) == before_eeprom
    return {
        'passed': True, 'enter_frames_upper_bound': into_cave,
        'return_frames_upper_bound': back_out,
        'verified_program_bytes': [len(p) for p in programs],
        'one_file_sd': True, 'game_save_eeprom_unchanged': True,
        'linked_transition_blocked': True,
        'tail_cave_combat': combat,
        'small_key_and_stone_beak_progress_survives_reentry': True,
    }


def run_fixture(images, corrupt_child, corrupt_boss=False, post_tail_owl_fixture=False, world_feather_fixture=False, world_ledge_fixture=False, hideout_fixture=False, hideout_edges_fixture=False, corrupt_hideout=False, bowwow_fixture=False, corrupt_field=False, forest_fixture=False, corrupt_bottle=False):
    port = free_port()
    log_name = 'corrupt-boss.log' if corrupt_boss else 'corrupt-image.log' if corrupt_child else 'emulator.log'
    with TemporaryDirectory(prefix='ladx-chain-') as tmp, (images[0] / log_name).open('w') as log:
        sd = Path(tmp)
        rom = Path(shutil.copy2(images[0] / 'LINKAWAK.UZE', sd))
        if corrupt_child or corrupt_boss or corrupt_hideout or corrupt_field or corrupt_bottle:
            with rom.open('r+b') as stream:
                image_offset=327680 if corrupt_bottle else 262144 if corrupt_field else 196608 if corrupt_hideout else 131072 if corrupt_boss else 65536
                stream.seek(image_offset)
                assert stream.read(6) == b'UZEBOX'
                stream.seek(image_offset + 512)
                original = stream.read(1)[0]
                stream.seek(-1, 1)
                stream.write(bytes([original ^ 1]))
        (sd / 'config.cfg').write_text(
            f'ApiServer=1\nApiServerPort={port}\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
        proc = subprocess.Popen(emulator_command(rom), cwd=sd, stdout=log, stderr=log)
        api = None
        try:
            deadline = time.monotonic() + 20
            while api is None:
                try:
                    api = Api(port, pad8=True)
                except OSError:
                    if proc.poll() is not None or time.monotonic() >= deadline:
                        raise
                    time.sleep(.1)
            api.command('LOAD_ROM WAIT ' + rom.as_posix())
            api.corrupt_boss=corrupt_boss
            api.post_tail_owl_fixture=post_tail_owl_fixture
            api.world_feather_fixture=world_feather_fixture
            api.world_ledge_fixture=world_ledge_fixture
            api.hideout_fixture=hideout_fixture or hideout_edges_fixture or corrupt_hideout or bowwow_fixture or corrupt_field
            api.forest_fixture=forest_fixture
            api.bowwow_fixture=bowwow_fixture or corrupt_field
            api.corrupt_field=corrupt_field
            api.hideout_edges_fixture=hideout_edges_fixture
            api.corrupt_hideout=corrupt_hideout
            api.corrupt_bottle=corrupt_bottle
            api.bottle_fixture=corrupt_bottle or getattr(api,'bottle_fixture',False)
            report = check_roundtrip(api, images, corrupt_child)
            api.command('QUIT')
            return report
        finally:
            if api:
                api.close()
            if proc.poll() is None:
                proc.terminate()
            proc.wait(timeout=10)


def save_reports(folder,report):
    (folder/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    cello=report['tail_cave_combat']['moldorm']['cello']
    for key,name in (('world_feather','world-feather'),('world_ledges','world-ledge'),
                     ('bowwow_hideout','hideout')):
        focused=dict(cello[key],rom_sha256=report['rom_sha256'],verification_source='full_tail_cave_route')
        (folder/(name+'-results.json')).write_text(json.dumps(focused,indent=2)+'\n')
    bow=dict(cello['bowwow_hideout']['overworld_follower'],rom_sha256=report['rom_sha256'],verification_source='full_tail_cave_route')
    (folder/'bowwow-results.json').write_text(json.dumps(bow,indent=2)+'\n')
    edges=dict(report['hideout_eligibility'],
               corrupt_hideout_rejected_before_flash=report['corrupt_hideout_rejected_before_flash'],
               rom_sha256=report['rom_sha256'],verification_source='full_tail_cave_route')
    (folder/'hideout-edge-results.json').write_text(json.dumps(edges,indent=2)+'\n')


def main():
    images = [ROOT / 'default' / folder for folder in ('chain-overworld', 'chain-tail')]
    rom=images[0]/'LINKAWAK.UZE'
    digest=hashlib.sha256(rom.read_bytes()).hexdigest()
    report = run_fixture(images, False)
    report.update(run_fixture(images, True))
    report.update(run_fixture(images, False, corrupt_boss=True))
    report['hideout_eligibility']=run_fixture(images,False,hideout_edges_fixture=True)
    report.update(run_fixture(images,False,corrupt_hideout=True))
    report.update(run_fixture(images,False,corrupt_field=True))
    report.update(run_fixture(images,False,bowwow_fixture=True,corrupt_bottle=True))
    assert hashlib.sha256(rom.read_bytes()).hexdigest()==digest
    report['rom_sha256']=digest
    save_reports(images[0],report)
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
