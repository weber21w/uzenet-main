#!/usr/bin/env python3
"""Render room fixtures and test controller navigation in the built AVR ROM.

Usage: python3 tests/test_rooms_ui.py EMULATOR EMULATOR_SOURCE
This uses injected SPI fixtures, not a live authenticated server.
"""
import hashlib
import json
import shutil
import struct
import zlib
from pathlib import Path
import socket
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
exe, source = (Path(p).resolve() for p in sys.argv[1:3])
sys.path.insert(0, str(source / 'tools'))
from cuzebox_api import CUzeBoxApi

symbols = {}
for line in subprocess.check_output(['avr-nm', str(root / 'default/UzeSpy.elf')], text=True).splitlines():
    fields = line.split()
    if len(fields) == 3:
        symbols[fields[2]] = int(fields[0], 16) & 4095
out = root.parents[1] / 'build/uzespy-rooms-ui'
out.mkdir(parents=True, exist_ok=True)
with socket.socket() as sock:
    sock.bind(('127.0.0.1', 0))
    port = sock.getsockname()[1]
with tempfile.TemporaryDirectory(prefix='uzespy-rooms-') as work, (out / 'emulator.log').open('w') as log:
    # Use an isolated emulated SD directory. The test target is a valid copy of
    # this ROM with only its release marker changed, so flash writes are observable.
    rom = Path(work) / 'UzeSpy.uze'
    shutil.copy2(root / 'default/UzeSpy.uze', rom)
    target = bytearray(rom.read_bytes())
    program_size = int.from_bytes(target[8:12], 'little')
    marker = target.index(b'UZROMID1UZESPY00') + 16
    target[marker:marker+4] = struct.pack('<I', 0x12345678)
    target[334:338] = struct.pack('<I', zlib.crc32(target[512:512+program_size]))
    target.extend(b'\xff' * (61952-len(target)))
    (Path(work) / 'UZTEST.UZE').write_bytes(target)
    process = subprocess.Popen([str(exe), '--headless', '--paused', '--api-port', str(port),
                                str(rom)], cwd=work, stdout=log, stderr=log)
    api = CUzeBoxApi(port=port, timeout=20)
    try:
        api.wait_ready(20)
        def command(text):
            reply = api.command(text)
            assert reply.get('ok'), (text, reply)
            return reply
        def run(frames):
            command(f'RUN_FRAMES {frames}')
            api.wait_run_complete(30)
        def read(region, addr, count=1):
            values = []
            while len(values) < count:
                part = command(f'READ_MEM {region} {addr + len(values)} {min(512, count-len(values))}')['values']
                assert part
                values.extend(part)
            return values
        def write(region, addr, values):
            command(f'WRITE_MEM {region} {addr} ' + ' '.join(map(str, values)))
        def capture(name):
            if not name.startswith('bootlib'):
                # Drawing spans video frames; capture after the completed redraw.
                for _ in range(90):
                    run(1)
                    if (not any(read('SRAM', symbols[key])[0] for key in
                                ('dirty_tabs', 'dirty_content', 'dirty_input', 'dirty_status'))
                            and read('SRAM', symbols['last_tab']) == read('SRAM', symbols['g_tab'])):
                        run(2)
                        break
                else:
                    raise AssertionError(('UI did not finish drawing', name))
            meta = command('SCREENSHOT_CAPTURE')
            data = bytearray()
            while len(data) < meta['size']:
                data.extend(command(f'SCREENSHOT_READ {len(data)} 4096')['values'])
            (out / name).write_bytes(data)
            command('SCREENSHOT_CLEAR')
        for _ in range(15):
            run(60)
            if read('SRAM', symbols['last_tab'])[0] == 1:
                break
        else:
            raise AssertionError('UzeSpy never reached its main UI')
        capture('offline.png')
        records = (b'MATCH001JOUST780' + bytes([1, 1, 2, 0]) +
                   b'MATCH002SFA2NET1' + bytes([0, 1, 2, 0]) +
                   b'MATCH003DOOM4NET' + bytes([1, 1, 4, 3]))
        write('SPIRAM', 0x5900, records)
        write('SPIRAM', 0x5B80, [3, 0, 0, 0, 0, 0, 0, 0, 2, 1, 0])
        write('SRAM', symbols['dirty_content'], [1])
        run(15)
        capture('rooms-fixture.png')
        vram = bytes(read('SRAM', symbols['vram'], 86 * 26))
        assert b'JOUST780' in vram and b'SFA2NET1' in vram and b'JOINABLE' in vram
        def press(mask):
            command(f'SET_INPUT 0 {mask} 3'); run(5)
        press(32)  # Down
        assert read('SPIRAM', 0x5B81)[0] == 1
        press(4)  # Select must not open a keyboard on Rooms
        assert read('SRAM', symbols['kbd_open'])[0] == 0
        press(8)  # Offline Start gives actionable feedback, no fake success
        assert read('SPIRAM', 0x5B82)[0] == 0
        vram = bytes(read('SRAM', symbols['vram'], 86 * 26))
        assert b'Waiting for UzeNet' in vram
        capture('controller-offline.png')
        # Inject completed official catalog records as a transport fixture.
        for index, (rom_id, label, filename) in enumerate([
                (b'JOUST780', b'Joust', b'JOUST.UZE'),
                (b'SFA2NET1', b'Street Fighter Alpha 2', b'SFA2.UZE'),
                (b'DOOM4NET', b'MegaDoom', b'MEGADOOM.UZE'),
                (b'UZESPY00', b'UzeSpy Launch Test', b'UZTEST.UZE')]):
            record = bytearray(64)
            record[:8] = rom_id
            struct.pack_into('<III', record, 8, 4, zlib.crc32(target), len(target))
            record[22:22+len(filename)] = filename
            record[35:35+len(label)] = label
            write('SPIRAM', 0x6800 + index*64, record)
        write('SPIRAM', 0x5840, [1])
        write('SRAM', symbols['ru_count'], [4, 0])
        write('SRAM', symbols['dirty_content'], [1]); run(15)
        vram = bytes(read('SRAM', symbols['vram'], 86*26))
        assert b'Joust' in vram and b'Street Fighter Alpha 2' in vram and b'MegaDoom' in vram
        capture('official-names.png')
        # Preview the other selection screens using isolated display fixtures.
        write('SRAM', symbols['g_tab'], [2]); run(15)
        for addr, text in [(0x8800, b'KEXP'), (0x8840, b'SomaFM'),
                           (0x8CA0, b'KEXP'), (0x8C40, b'Artist - Track title')]:
            write('SPIRAM', 65536+addr, text+b'\0')
        write('SRAM', symbols['favorite_count'], [2])
        write('SRAM', symbols['dirty_content'], [1]); run(15)
        capture('radio-favorites.png')
        write('SRAM', symbols['g_tab'], [3]); run(15)
        capture('game-library.png')
        screen = bytes(read('SRAM', symbols['vram'], 86*26))
        assert b'(A) play' in screen and b'[Enter]' not in screen
        assert read('SRAM', symbols['keyboard_seen'])[0] == 0
        # Inject the decoded result of a physical keyboard poll, not a joypad
        # or virtual-keyboard action. End is harmless on the library screen.
        write('SRAM', symbols['bufferedKey'], [10])
        write('SRAM', symbols['bufferedKeyShifted'], [10])
        run(15)
        capture('game-library-keyboard.png')
        screen = bytes(read('SRAM', symbols['vram'], 86*26))
        assert read('SRAM', symbols['keyboard_seen'])[0] == 1
        assert b'[Enter] update' in screen and b'[P] play' in screen
        write('SRAM', symbols['g_tab'], [1]); run(15)
        # A chosen current match's second Start must reach the actual resident loader.
        write('SPIRAM', 0x5900+8, b'UZESPY00')
        write('SPIRAM', 0x5B81, [0, 1])  # selected=0, chosen=first match
        before = read('FLASH', marker-512, 4)
        assert before != list(target[marker:marker+4])
        press(8)
        for _ in range(25):
            run(60)
            if read('FLASH', marker-512, 4) == list(target[marker:marker+4]):
                break
        else:
            status = bytes(read('SPIRAM', 0x5800, 64)).split(b'\0')[0]
            raise AssertionError(('resident bootlib did not flash the target', status))
        capture('bootlib-progress.png')
        for _ in range(25):
            run(60)
            screen = bytes(read('SRAM', symbols['vram'], 86*26))
            if (b'ONLINE GAMES' in screen and
                    read('SRAM', symbols['ru_count'], 2) == [0, 0] and
                    read('SPIRAM', 0x5840)[0] == 0):
                break
        else:
            raise AssertionError('bootlib flashed data but did not start the selected ROM')
        flash = bytes(read('FLASH', 0, program_size))
        assert flash == target[512:512+program_size], 'resident flash differs from selected official fixture'
        capture('bootlib-launch.png')
        result = dict(passed=True, rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),
                      transport='injected SPI fixtures', checks=[
            'joypad hints by default; keyboard hints after polled key', 'room rendering', 'controller selection', 'no Rooms keyboard', 'offline selection feedback', 'official names', 'current-match bootlib flash matches SD program', 'flashed ROM starts its UI'])
        (out / 'result.json').write_text(json.dumps(result, indent=2))
        print(result)
        print('Evidence:', out)
    finally:
        api.close()
        process.terminate()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill(); process.wait()
