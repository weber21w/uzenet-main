"""Compare Joust's linked AVR sound entry points with the previous ROM in CUEX."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import socket
import subprocess
import time
import zlib

from emulator_api import Api
from stack_probe import StackProbe

ROOT = Path(__file__).resolve().parents[1]
ROUTINES = ('ScheduleSFX', 'SilenceSFXIfPlaying', 'MuteAudio')


def symbols(elf):
    result = {}
    for line in subprocess.check_output(['avr-nm', '-n', str(elf)], text=True).splitlines():
        fields = line.split()
        if len(fields) == 3:
            result[fields[2]] = int(fields[0], 16)
    return result


def fixture(folder, dest, sym):
    # Replace the 36-byte Frame entry in a private test cartridge. The unchanged
    # startup reaches it with a valid AVR stack and the routine receives real ABI args.
    stub = dest / 'dispatch.S'
    stub.write_text('''    .global dispatched
    cli
    cpi r25,1
    breq 1f
    cpi r25,2
    breq 2f
    call ScheduleSFX
    rjmp dispatched
1:  call SilenceSFXIfPlaying
    rjmp dispatched
2:  call MuteAudio
dispatched:
    rjmp .text
''')
    elf = dest / 'dispatch.elf'
    image = dest / 'dispatch.bin'
    subprocess.run(['avr-gcc', '-mmcu=atmega644', '-nostdlib', f'-Wl,-Ttext={sym["Frame"]:#x}',
                    *(f'-Wl,--defsym,{name}={sym[name]}' for name in ROUTINES),
                    str(stub), '-o', str(elf)], check=True)
    subprocess.run(['avr-objcopy', '-O', 'binary', '-j', '.text', str(elf), str(image)], check=True)
    payload = image.read_bytes()
    assert len(payload) <= 36
    cart = bytearray((folder / 'JOUST78.UZE').read_bytes())
    start = 512 + sym['Frame']
    cart[start:start + len(payload)] = payload
    size = int.from_bytes(cart[8:12], 'little')
    cart[0x14e:0x152] = zlib.crc32(cart[512:512 + size]).to_bytes(4, 'little')
    path = dest / 'JOUST78.UZE'
    path.write_bytes(cart)
    return path, symbols(elf)['dispatched']


def cases():
    for backend in (1, 2):
        for index in (*range(19), 19, 0x88, 0xff):
            for channels in ((255, 255), (255, 3), (0x83, 128), (0, 3), (129, 0xfe)):
                yield 0, backend, index, channels, 0, 0
        for active, demo in ((1, 0), (0, 1), (255, 255)):
            yield 0, backend, 0x88, (255, 255), active, demo
        for index in (3, 15, 127, 255):
            for channels in ((index | 128, index), (255, index), (index, 255), (0, 1)):
                yield 1, backend, index, channels, 0, 0
        yield 2, backend, 0, (0x8f, 6), 0, 0
    yield 0, 0, 0x88, (255, 255), 0, 0


def run(emulator, folder, dest, offsets, guard):
    dest.mkdir()
    sym = symbols(folder / 'JOUST78.elf')
    cart, dispatched = fixture(folder, dest, sym)
    config = dest / 'config.cfg'
    config.write_text('ResidentBootloader=0\nSpiRamPagesMode=1\nAudioMasterVolume=0\n')
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        port = sock.getsockname()[1]
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    api = None
    with (dest / 'emulator.log').open('w') as log:
        proc = subprocess.Popen([str(emulator), '--headless', '--paused', '--config', str(config),
                                 '--api-port', str(port), str(cart)], cwd=dest, env=env,
                                stdout=log, stderr=log)
        try:
            for _ in range(150):
                try:
                    api = Api(port, False)
                    break
                except OSError:
                    time.sleep(.1)
            assert api is not None
            probe = StackProbe(api, sym, guard)

            def run_to(address):
                api.command(f'RUN_TO {address // 2}')
                api.wait()
                regs = api.command('READ_REGS')
                assert (regs['pc'] & 0x7fff) == address // 2, (address, regs)
                return regs['cycle']

            def write(address, values):
                return f'WRITE_MEM SRAM {address & 4095} ' + ' '.join(map(str, values))

            def ram(name):
                return sym['ram'] + offsets[name]

            records = []
            timings = [[] for _ in ROUTINES]
            for entry, backend, index, channels, active, demo in cases():
                run_to(sym['Frame'])
                state = (ram('Temp6ASFXIndex'), 3), (ram('SFXVoiceTimerBase'), 4)
                state += (sym['joust_audio_pending'], 2), (sym['joust_audio_voices'], 16)
                for command in (
                    f'WRITE_REG R24 {index}', f'WRITE_REG R25 {entry}',
                    write(state[0][0], (0xfc, *channels)),
                    write(state[1][0], (4, 5, 6, 7)),
                    write(state[2][0], (23, 44)),
                    write(state[3][0], range(16)),
                    write(ram('GameActiveFlag'), (active,)),
                    write(ram('DemoMode'), (demo,)),
                    write(sym['joust_audio_enabled'], (backend,)),
                ):
                    api.command(command)
                # Step CLI before measuring. Both profiles then run without ISR noise.
                api.command('STEP_INTO')
                api.wait()
                start = run_to(sym[ROUTINES[entry]])
                finish = run_to(dispatched)
                timings[entry].append((finish - start) & 0xffffffff)
                records.append(tuple(api.memory('SRAM', address, length) for address, length in state))
            return records, timings, probe.result()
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
    offsets = {name: int(offset) for name, offset in re.findall(
        r'^#define JO_(\w+) (\d+)$',
        (current / 'native/kernel/joust_asm_offsets.h').read_text(), re.M)}
    baseline, old_cycles, old_probe = run(args.emulator.resolve(), args.baseline.resolve(),
                                          out / 'baseline', offsets, args.stack_guard)
    candidate, new_cycles, new_probe = run(args.emulator.resolve(), current,
                                           out / 'candidate', offsets, args.stack_guard)
    for case, old, new in zip(cases(), baseline, candidate, strict=True):
        assert old == new, (case, old, new)
    stats = {name: {'baseline_max': max(old), 'candidate_max': max(new)}
             for name, old, new in zip(ROUTINES, old_cycles, new_cycles, strict=True)}
    report = {'rom_sha256': hashlib.sha256((current / 'JOUST78.UZE').read_bytes()).hexdigest(),
              'cases': len(candidate), 'mismatches': 0, 'cycles': stats,
              'stack_probes': [old_probe, new_probe]}
    (out / 'result.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
