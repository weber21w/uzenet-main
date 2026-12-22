"""Check all sprite IDs and measure the shipped lookup in the CUEX AVR core."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import socket
import subprocess
import time
import zlib

from check_sfx_schedule_avr import symbols
from emulator_api import Api
from stack_probe import StackProbe

ROOT = Path(__file__).resolve().parents[1]
# The test stub fits in the unused program area before the appended dependency.
TEST_CODE = 0xef00
PROGRAM_LIMIT = 0xf000
CODE = """#include <avr/io.h>
.section .entry,"ax",@progbits
    jmp run_descriptors
.text
run_descriptors:
    cli
    sts _SFR_MEM_ADDR(TCCR1A),r1
    ldi r18,1
    sts _SFR_MEM_ADDR(TCCR1B),r18
    ldi r28,lo8(ram_tiles)
    ldi r29,hi8(ram_tiles)
    clr r16
1:  mov r24,r16
    lds r14,_SFR_MEM_ADDR(TCNT1L)
    lds r15,_SFR_MEM_ADDR(TCNT1H)
    call JoustUzebox_SpriteDescriptor
    lds r18,_SFR_MEM_ADDR(TCNT1L)
    lds r19,_SFR_MEM_ADDR(TCNT1H)
    sub r18,r14
    sbc r19,r15
    st Y+,r22
    st Y+,r23
    st Y+,r24
    st Y+,r25
    st Y+,r18
    st Y+,r19
    inc r16
    brne 1b
.global descriptor_loop_done
descriptor_loop_done:
    rjmp descriptor_loop_done
"""


def make_fixture(build, folder, sym):
    source = folder / 'fixture.S'
    source.write_text(CODE)
    elf = folder / 'fixture.elf'
    subprocess.run(['avr-gcc', '-mmcu=atmega644', '-nostdlib',
                    f'-Wl,-Ttext={TEST_CODE:#x},--section-start=.entry={sym["Frame"]:#x}',
                    *(f'-Wl,--defsym,{name}={sym[name] & 0xffff:#x}'
                      for name in ('JoustUzebox_SpriteDescriptor', 'ram_tiles')),
                    str(source), '-o', str(elf)], check=True)
    image = bytearray((build / 'JOUST78.UZE').read_bytes())
    assert int.from_bytes(image[8:12], 'little') <= TEST_CODE
    for section, address in (('.entry', sym['Frame']), ('.text', TEST_CODE)):
        binary = folder / f'{section[1:]}.bin'
        subprocess.run(['avr-objcopy', '-O', 'binary', '-j', section, str(elf), str(binary)],
                       check=True)
        code = binary.read_bytes()
        end = address + len(code)
        assert end <= PROGRAM_LIMIT
        image[512 + address:512 + end] = code
    image[8:12] = end.to_bytes(4, 'little')
    image[0x14e:0x152] = zlib.crc32(image[512:512 + end]).to_bytes(4, 'little')
    cart = folder / 'JOUST78.UZE'
    cart.write_bytes(image)
    return cart, symbols(elf)['descriptor_loop_done']


def run(emulator, build, folder, guard):
    folder.mkdir()
    sym = symbols(build / 'JOUST78.elf')
    cart, done = make_fixture(build, folder, sym)
    config = folder / 'config.cfg'
    config.write_text('ResidentBootloader=0\nSpiRamPagesMode=1\nAudioMasterVolume=0\n')
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        port = sock.getsockname()[1]
    with (folder / 'emulator.log').open('w') as log:
        proc = subprocess.Popen([str(emulator), '--headless', '--paused', '--config', str(config),
                                 '--api-port', str(port), str(cart)], cwd=folder,
                                env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy'),
                                stdout=log, stderr=log)
        api = None
        try:
            for _ in range(150):
                try:
                    api = Api(port, False)
                    break
                except OSError:
                    time.sleep(.1)
            assert api is not None
            probe = StackProbe(api, sym, guard)
            api.command(f'RUN_TO {done // 2}')
            api.wait()
            assert (api.command('READ_REGS')['pc'] & 0x7fff) == done // 2
            data = api.memory('SRAM', sym['ram_tiles'], 256 * 6)
            descriptors = [data[i:i + 4] for i in range(0, len(data), 6)]
            cycles = [int.from_bytes(data[i + 4:i + 6], 'little') for i in range(0, len(data), 6)]
            assert all(0 < count < 128 for count in cycles)
            return descriptors, cycles, probe.result()
        finally:
            if api is not None:
                api.close()
            proc.terminate()
            proc.wait(timeout=10)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('emulator', type=Path)
    parser.add_argument('--baseline', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--stack-guard', type=int, required=True)
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True)
    current = ROOT / 'default'
    old, old_cycles, old_probe = run(args.emulator.resolve(), args.baseline.resolve(),
                                     out / 'baseline', args.stack_guard)
    new, new_cycles, new_probe = run(args.emulator.resolve(), current,
                                     out / 'candidate', args.stack_guard)
    for index, (before, after) in enumerate(zip(old, new, strict=True)):
        assert before == after, (index, before, after)
    valid = [index for index, descriptor in enumerate(new) if any(descriptor)]
    assert len(valid) == 20
    report = {'rom_sha256': hashlib.sha256((current / 'JOUST78.UZE').read_bytes()).hexdigest(),
              'ids_checked': len(new), 'valid': len(valid), 'mismatches': 0,
              'baseline_worst_cycles': max(old_cycles), 'candidate_worst_cycles': max(new_cycles),
              'baseline_valid_cycles': [old_cycles[index] for index in valid],
              'candidate_valid_cycles': [new_cycles[index] for index in valid],
              'stack_probes': [old_probe, new_probe]}
    (out / 'result.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
