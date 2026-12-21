"""Run the compact frontend raster with real kernel IRQs, SPI and mixer.

Host stages existing menu assets; game/menu logic is not run. Reuses the one
default/cuzebox.exe and leaves the normal cartridge unchanged.
"""
import hashlib
import json
import struct
import subprocess
import zlib
from pathlib import Path

from emulator_calls import Calls

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/full-color-256k/front-probe'


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    original = (ROOT / 'default/GAUNT128.UZE').read_bytes()
    original_symbols = (ROOT / 'default/Gauntlet.sym').read_text()
    sym = {v[2]: int(v[0], 16) for line in original_symbols.splitlines() if len(v := line.split()) == 3}
    source = f'''#include <avr/io.h>
.section .text
    jmp _start
.org 0x100
.global _start,LoadWorld,__bss_end,front_idle,front_start,probe_prefix_end
.set __bss_end,0x800e00
.set fc_front_hsync_spi,{sym['s240_hsync_spi']}
.set fc_hsync_pulse,{sym['hsync_pulse']}
.set fc_sync_flags,{sym['sync_flags']}
.set fc_front_address,{sym['s240_address']}
.set fc_front_map_rows,{sym['s240_map_rows']}
_start:
    cli
    clr r1
    ldi r16,hi8(RAMEND-4)
    out _SFR_IO_ADDR(SPH),r16
    ldi r16,lo8(RAMEND-4)
    out _SFR_IO_ADDR(SPL),r16
LoadWorld:
    ret
front_start:
    ldi r16,9
    sts _SFR_MEM_ADDR(TCCR1B),r16
    ldi r16,2
    sts _SFR_MEM_ADDR(TIMSK1),r16
    sei
front_idle:
    rjmp front_idle
probe_prefix_end:
.org {sym['sub_video_mode14']}
    jmp FullColorFrontFrame
.org 0x1000
#include "front-pixels.S"
#define FC_FRONT_PADDING 24
#include "front-line.S"
#define FC_FRONT_ENTRY_WAIT 1090
#include "front-frame.S"
#include "frame-finish.S"
.global front_probe_end
front_probe_end:
'''
    (OUT / 'probe.S').write_text(source)

    def avr(*args):
        return subprocess.check_output(['wsl', '--exec', *args], cwd=ROOT, text=True)

    stem = 'build/full-color-256k/front-probe/'
    avr('avr-gcc', '-mmcu=atmega644', '-nostdlib', '-nostartfiles', '-Wl,-Ttext=0',
        '-Wl,-e,_start', '-Iexperiments/full-color', stem + 'probe.S', '-o', stem + 'probe.elf')
    avr('avr-objcopy', '-O', 'binary', stem + 'probe.elf', stem + 'probe.bin')
    linked_symbols = avr('avr-nm', stem + 'probe.elf')
    ps = {v[2]: int(v[0], 16) for line in linked_symbols.splitlines() if len(v := line.split()) == 3}
    binary = (OUT / 'probe.bin').read_bytes()
    rom = bytearray(original)
    assert ps['front_probe_end'] < sym['hsync_pulse']
    for lo, hi in ((0, 4), (0x100, ps['probe_prefix_end']),
                   (sym['sub_video_mode14'], sym['sub_video_mode14'] + 4), (0x1000, ps['front_probe_end'])):
        rom[512 + lo:512 + hi] = binary[lo:hi]
    size = struct.unpack_from('<I', rom, 8)[0]
    struct.pack_into('<I', rom, 334, zlib.crc32(rom[512:512 + size]))
    (OUT / 'GAUNT128.UZE').write_bytes(rom)
    omitted = ('BootFsAvailable', 'gauntlet_frontend_skip', 'gauntlet_boot_ready')
    (OUT / 'Gauntlet.sym').write_text('\n'.join(line for line in original_symbols.splitlines()
        if not any(name in line for name in omitted)) + '\n' + linked_symbols)
    maps = [int.from_bytes(original[512 + sym['s240_map_rows'] + i * 2:514 + sym['s240_map_rows'] + i * 2], 'little') for i in range(29)]
    with Calls(OUT, OUT / 'emulator', resident_bootloader=False, spiram_pages_mode=4) as c:
        def run(name):
            c.api.command(f'RUN_TO {c.sym[name] // 2}'); c.api.wait()
            return c.api.command('READ_REGS')

        def timer():
            return int.from_bytes(c.api.memory('IO', 0x84, 2), 'little')

        def stage(screen):
            data = (ROOT / f'default/FRNT{screen:03}.DAT').read_bytes()
            palette=data[16:1297]
            if screen==0:
                inks=json.loads((ROOT/'build/frontend/title-animation.json').read_text())
                palette=bytes(inks[v-1][0] if 1<=v<=8 else v for v in palette)
            c.write('SRAM', 0x100, palette)
            for row in range(8):
                pixels = b''.join(data[2165 + slot * 32 + row * 4:2169 + slot * 32 + row * 4] for slot in range(32))
                c.write('SRAM', 0x660 + row * 256, pixels)
            for row in range(28):
                c.write('SRAM', maps[row], data[1297 + row * 31:1328 + row * 31])
            c.write('SPIRAM', 0x1ff00, data[3189:17077])
            c.write('SRAM', sym['s240_address'], bytes((1, 255, 0)))
            return data

        c.api.commands(['WRITE_MEM IO 76 80', 'WRITE_MEM IO 77 1', 'WRITE_MEM IO 33 16',
                        'WRITE_MEM IO 34 16', 'WRITE_MEM IO 39 255', 'WRITE_MEM IO 36 1'])
        for name in ('SpeechEnabled', 'link_rx_large', 'link_rx_head', 'link_tx_left'):
            c.put(name, 0)
        data = stage(1)
        c.write('SRAM', 0xce1, data[1297:1328])
        c.api.command(f'WRITE_MEM IO 93 {c.sp & 255} {c.sp >> 8}')
        c.write('SRAM', c.sp + 1, (c.sym['FullColorFrontLine'] // 2).to_bytes(2, 'big') + (c.gate // 2).to_bytes(2, 'big'))
        values = {2: 0, 4: maps[1], 6: 0, 7: 255, 8: sym['s240_map_rows'] + 4,
                  11: 3, 12: 1, 14: 12, 20: 0xde1, 25: 0}
        commands = []
        for reg, value in values.items():
            commands.append(f'WRITE_REG R{reg} {value & 255}')
            if reg in (4, 8, 20): commands.append(f'WRITE_REG R{reg + 1} {value >> 8}')
        for at in range(0, len(commands), 8): c.api.commands(commands[at:at + 8])
        before = c.api.command('READ_REGS'); c.api.command('STEP_INTO')
        c.api.command(f'RUN_TO {c.gate // 2}'); c.api.wait(); after = c.api.command('READ_REGS')
        line_cycles = after['cycle'] - before['cycle']
        assert line_cycles == 1817, ('frame line plus gate RET', line_cycles)
        assert c.api.memory('SRAM', 0xde1, 4) == data[1328:1332]
        for name, value in {'sync_phase': 0, 'sync_pulse': 18, 'sync_flags': 0,
                            'first_render_line': 20, 'render_lines_count': 224}.items(): c.put(name, value)
        for name in ('pre_vsync_user_callback', 'post_vsync_user_callback', 'vsync_counter'): c.put(name, 0, 2)
        c.api.commands(['WRITE_MEM IO 128 0', 'WRITE_MEM IO 129 0', 'WRITE_MEM IO 136 27 7',
                        'WRITE_MEM IO 132 0 0', 'WRITE_MEM IO 54 7'])
        c.api.command(f'WRITE_MEM IO 93 {c.sp & 255} {c.sp >> 8}')
        c.write('SRAM', c.sp + 1, (c.sym['front_start'] // 2).to_bytes(2, 'big'))
        c.api.command('STEP_INTO'); idle = run('front_idle')
        entry = run('FullColorFrontFrame')
        records = []
        for screen in (0, 1, 2, 5, 6, 22):
            stage(screen)
            first = run('s240_hsync_spi'); first_timer = timer()
            assert first_timer==44, first_timer
            c.api.command('STEP_INTO'); second = run('s240_hsync_spi')
            assert second['cycle'] - first['cycle'] == 1820, (second['cycle'] - first['cycle'])
            pixel=run('FullColorFrontPixels');pixel_timer=timer()
            end = run('FullColorFrontFrameExit'); returned = run('front_idle')
            assert all(returned['regs'][i] == idle['regs'][i] for i in (*range(2, 18), 28, 29))
            assert returned['sp'] == idle['sp'] and returned['regs'][1] == 0
            next_entry = run('FullColorFrontFrame')
            period = next_entry['cycle'] - entry['cycle']
            assert period == 262 * 1820, period
            records.append(dict(screen=screen, first_spi_hsync_timer=first_timer, period_cycles=period,
                                pixel_entry_timer=pixel_timer,entry_to_exit_cycles=end['cycle'] - entry['cycle']))
            entry = next_entry
            if screen in (0,1,5):
                c.api.frames(2)
                c.api.screenshot(OUT/f'menu-{screen}.png')
                entry=run('FullColorFrontFrame')
    assert (ROOT / 'default/GAUNT128.UZE').read_bytes() == original
    result = dict(passed=True, scope='Actual kernel Timer1 ISR/SPI/mixer/VSYNC with host-staged menu screens; no frontend/game logic',
                  line_cycles_with_loop=1820, static_sram_added=0, cases=records,
                  normal_uze_sha256=hashlib.sha256(original).hexdigest())
    (OUT / 'frame-result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
