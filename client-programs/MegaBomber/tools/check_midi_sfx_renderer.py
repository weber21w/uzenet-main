#!/usr/bin/env python3
"""Compare review renderer samples with the project's actual AVR mixer code."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import re
import socket
import struct
import subprocess
import sys
import time
import zlib

import numpy as np

from review_midi_sfx_fit import ROOT, mixer_samples

sys.path.insert(0, str(ROOT / 'resident'))
from check import Emu


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,default=ROOT/'build/midi-sfx-review/avr-renderer-check')
    args=parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    fit = json.loads((ROOT / 'tools/audio_review/fit.json').read_text())
    source = subprocess.check_output([
        'avr-gcc', '-E', '-P', '-x', 'assembler-with-cpp', '-mmcu=atmega644',
        '-I' + str(ROOT / 'kernel'), '-DVIDEO_MODE=3', '-DMEGABOMBER_BASE_PARENT=1',
        '-DSOUND_CHANNEL_5_ENABLE=1', '-DMB_NET_TEST=0',
        ROOT / 'kernel/uzeboxSoundEngineCore.s'], text=True)
    body = source.split('update_sound:', 1)[1].split('update_sound_buffer_2:', 1)[0]
    names = sorted(set(re.findall(r'\btr\d_\w+', body)))
    addresses = {n: 0x100 + i for i, n in enumerate(names)}
    asm = '''#include <avr/io.h>
.text
.global _start
_start:
    cli
    ldi r16,hi8(RAMEND)
    out _SFR_IO_ADDR(SPH),r16
    ldi r16,lo8(RAMEND)
    out _SFR_IO_ADDR(SPL),r16
ready:
    nop
    ldi r26,lo8(0x200)
    ldi r27,hi8(0x200)
    ldi r24,lo8(2048)
    ldi r25,hi8(2048)
sample:
    clr r30
    call update_sound
    lds r16,_SFR_MEM_ADDR(OCR2A)
    st X+,r16
    sbiw r24,1
    brne sample
done:
    rjmp ready
'''
    asm += '\n'.join(f'.equ {n},{at}' for n, at in addresses.items())
    asm += '\nupdate_sound:' + body
    asm += '\n.balign 256\nwave_page:\n.byte ' + ','.join(str(v & 255) for v in fit['waves'][4]) + '\n'
    (out / 'probe.S').write_text(asm)
    subprocess.run(['avr-gcc', '-mmcu=atmega644', '-nostdlib', '-Wl,-e,_start', out / 'probe.S', '-o', out / 'probe.elf'], check=True)
    subprocess.run(['avr-objcopy', '-O', 'binary', out / 'probe.elf', out / 'probe.bin'], check=True)
    listing = subprocess.check_output(['avr-nm', '-n', out / 'probe.elf'], text=True)
    sy = {n: int(v, 16) for v, _, n in re.findall(r'^([0-9a-f]+)\s+(\w)\s+(\S+)$', listing, re.M)}
    binary = (out / 'probe.bin').read_bytes()
    header = bytearray(512)
    header[:7] = b'UZEBOX\x01'
    struct.pack_into('<I', header, 8, len(binary))
    struct.pack_into('<I', header, 334, zlib.crc32(binary))
    rom = out / 'probe.uze'
    rom.write_bytes(header + binary)
    # A negative control reconstructs the former three delay instructions.
    # This must reproduce the defect, rather than merely accepting a model
    # that happens to agree with the fixed implementation.
    assert body.count('lpm r31, Z') == 3
    legacy_asm = asm.replace('lpm r31, Z', 'lpm r30, Z')
    (out / 'legacy-probe.S').write_text(legacy_asm)
    subprocess.run(['avr-gcc', '-mmcu=atmega644', '-nostdlib', '-Wl,-e,_start', out / 'legacy-probe.S', '-o', out / 'legacy-probe.elf'], check=True)
    subprocess.run(['avr-objcopy', '-O', 'binary', out / 'legacy-probe.elf', out / 'legacy-probe.bin'], check=True)
    # Load erased filler explicitly: a short emulator image does not promise
    # the value of flash beyond its payload, which the defective code reads.
    legacy_binary = (out / 'legacy-probe.bin').read_bytes().ljust(61440, b'\xff')
    legacy_header = bytearray(header)
    struct.pack_into('<I', legacy_header, 8, len(legacy_binary))
    struct.pack_into('<I', legacy_header, 334, zlib.crc32(legacy_binary))
    legacy_rom = out / 'legacy-probe.uze'
    legacy_rom.write_bytes(legacy_header + legacy_binary)
    config = out / 'guest.cfg'
    config.write_text('ResidentBootloader=0\nSerialRoute="0"\nEspEmulationModel="0"\n')
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        port = sock.getsockname()[1]
    rows = []
    process = emu = None
    with (out / 'emulator.log').open('w') as log:
        try:
            process = subprocess.Popen([
                ROOT / 'build/network-emulator/cuzebox', '--headless', '--paused', '--unthrottled',
                '--api-port', str(port), '--config', config, rom], cwd=out,
                stdout=log, stderr=subprocess.STDOUT,
                env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy'))
            deadline = time.monotonic() + 20
            while emu is None:
                try:
                    emu = Emu(port)
                except ConnectionRefusedError:
                    assert time.monotonic() < deadline
                    time.sleep(.05)
            emu.stop(sy, 'ready')
            # Include nonzero retained divider/phase, both LFSR modes, extreme
            # divider values and silent/odd mixer volumes.
            cases = [(param, volume, divider, 0) for param in (0, 1, 2, 3, 31, 99, 127, 253, 254, 255)
                     for volume, divider in ((0, 0), (1, 0), (55, 0), (110, 17), (111, 254), (128,0),(255,57))]
            cases += [(None, volume, 0, phase) for volume in (0, 1, 55, 111, 128, 255) for phase in (0, 53117)]
            for index, (param, volume, divider, phase) in enumerate(cases):
                if index:
                    emu.stop(sy, 'ready')
                for at in addresses.values():
                    emu.cmd(f'WRITE_MEM SRAM {at} 0')
                for ch in (1, 2, 3, 5):
                    emu.cmd(f'WRITE_MEM SRAM {addresses[f"tr{ch}_pos_hi"]} {sy["wave_page"] >> 8}')
                if param is None:
                    step = fit['steps'][89]
                    for name, value in [('tr5_pos_lo', phase >> 8), ('tr5_pos_frac', phase & 255),
                                        ('tr5_step_lo', step & 255), ('tr5_step_hi', step >> 8), ('tr5_vol', volume)]:
                        emu.cmd(f'WRITE_MEM SRAM {addresses[name]} {value}')
                else:
                    step = 0
                    for name, value in [('tr4_barrel_lo', 1), ('tr4_barrel_hi', 1),
                                        ('tr4_divider', divider), ('tr4_params', param), ('tr4_vol', volume)]:
                        emu.cmd(f'WRITE_MEM SRAM {addresses[name]} {value}')
                emu.stop(sy, 'done')
                actual = emu.block('SRAM', 0x200, 2048)
                expected, final_phase, barrel, final_divider = mixer_samples(
                    fit['waves'][4], step, volume, 2048, phase, 0x101, divider, param)
                assert actual == expected.tobytes(), ('DAC mismatch', param, volume, divider, phase,
                    next((i, a, b) for i, (a, b) in enumerate(zip(actual, expected)) if a != b))
                if param is not None:
                    state = (emu.block('SRAM', addresses['tr4_barrel_lo'], 1)[0]
                             | emu.block('SRAM', addresses['tr4_barrel_hi'], 1)[0] << 8)
                    assert state == barrel
                    assert emu.block('SRAM', addresses['tr4_divider'], 1)[0] == final_divider
                else:
                    state = (emu.block('SRAM', addresses['tr5_pos_frac'], 1)[0]
                             | emu.block('SRAM', addresses['tr5_pos_lo'], 1)[0] << 8)
                    assert state == final_phase
                rows.append({'noise_param': param, 'volume': volume, 'initial_divider': divider,
                             'initial_phase': phase, 'samples_exact': len(actual)})
                print('PASS actual AVR mixer case', index + 1, flush=True)
            for param in (1,15,65):
                emu.stop(sy,'ready')
                for at in addresses.values():emu.cmd(f'WRITE_MEM SRAM {at} 0')
                mix=np.zeros(2048,dtype=np.int32)
                for channel,key,volume,phase in ((1,60,128,0),(2,64,128,53117),(3,67,128,12345),(5,72,128,8765)):
                    step=fit['steps'][key]
                    for suffix,value in [('pos_hi',sy['wave_page']>>8),('pos_lo',phase>>8),('pos_frac',phase&255),('step_lo',step&255),('step_hi',step>>8),('vol',volume)]:
                        emu.cmd(f'WRITE_MEM SRAM {addresses[f"tr{channel}_{suffix}"]} {value}')
                    mix+=mixer_samples(fit['waves'][4],step,volume,2048,phase)[0].astype(np.int32)-128
                for name,value in [('tr4_barrel_lo',1),('tr4_barrel_hi',1),('tr4_params',param),('tr4_vol',128),('tr4_divider',17)]:
                    emu.cmd(f'WRITE_MEM SRAM {addresses[name]} {value}')
                mix+=mixer_samples(None,0,128,2048,divider=17,noise_param=param)[0].astype(np.int32)-128
                expected=np.clip(mix+128,0,255).astype(np.uint8)
                emu.stop(sy,'done')
                assert emu.block('SRAM',0x200,2048)==expected.tobytes(),('five-channel sum mismatch',param)
                rows.append({'five_channel_mix':True,'noise_param':param,'volume':128,'samples_exact':2048})
                print('PASS actual AVR five-channel mix',param,flush=True)
            emu.cmd('LOAD_ROM WAIT ' + str(legacy_rom))
            emu.stop(sy, 'ready')
            for at in addresses.values():
                emu.cmd(f'WRITE_MEM SRAM {at} 0')
            for ch in (1, 2, 3, 5):
                emu.cmd(f'WRITE_MEM SRAM {addresses[f"tr{ch}_pos_hi"]} {sy["wave_page"] >> 8}')
            for name, value in [('tr4_barrel_lo', 1), ('tr4_barrel_hi', 1), ('tr4_divider', 17), ('tr4_params', 0), ('tr4_vol', 110)]:
                emu.cmd(f'WRITE_MEM SRAM {addresses[name]} {value}')
            emu.stop(sy, 'done')
            actual = emu.block('SRAM', 0x200, 2048)
            old_flash = legacy_binary.ljust(65536, b'\xff')
            legacy_expected = mixer_samples(None, 0, 110, 2048, divider=17, noise_param=0, legacy_noise_flash=old_flash)[0]
            fixed_expected = mixer_samples(None, 0, 110, 2048, divider=17, noise_param=0)[0]
            assert actual == legacy_expected.tobytes(), 'legacy flash-dependent model mismatch'
            assert actual != fixed_expected.tobytes(), 'negative control did not expose the old bug'
            print('PASS: original countdown corruption reproduced by actual AVR negative control', flush=True)
        finally:
            if emu:
                try:
                    emu.cmd('QUIT')
                finally:
                    emu.s.close()
            if process:
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
    result = {'passed': True, 'actual_AVR_mixer_cases': len(rows),
              'samples_exact': sum(row['samples_exact'] for row in rows), 'cases': rows,
              'legacy_timer_corruption_reproduced': True,
              'legacy_flash_dependent_preview_matches_AVR': True,
              'kernel_sha256': hashlib.sha256((ROOT / 'kernel/uzeboxSoundEngineCore.s').read_bytes()).hexdigest(),
              'limitation': 'isolated channel sample generation; not patch scheduler, scanline cadence or analog audio'}
    (out / 'verification.json').write_text(json.dumps(result, indent=2) + '\n')
    print('PASS', result['actual_AVR_mixer_cases'], 'cases,', result['samples_exact'], 'byte-exact DAC samples')


if __name__ == '__main__':
    main()
