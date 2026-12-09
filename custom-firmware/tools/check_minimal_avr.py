"""Test AVR instructions, measure equivalent probes, optionally check SFA2 fit.

Run in WSL: python3 tools/check_minimal_avr.py --sfa2 /mnt/c/uzebox-master/demos/SFA2
Requires avr-gcc/binutils and avr-gdb with its built-in AVR simulator. No ROM
is published and no game/ESP source, assets or objects are modified.
"""
from pathlib import Path
import argparse
import hashlib
import json
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build'
OUT.mkdir(exist_ok=True)
COMMON = ['-mmcu=atmega644', '-std=gnu99', '-Os', '-gdwarf-2', '-Wall', '-Wextra', '-Werror',
          '-Iinclude', '-Iclient']
SFA2_LINK = ['-mmcu=atmega644', '-Os', '-flto', '-finline-limit=2',
             '-mcall-prologues', '-Wl,--gc-sections,--relax']


def run(*args, timeout=120):
    p = subprocess.run(list(map(str, args)), cwd=ROOT, text=True,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       timeout=timeout)
    if p.returncode:
        print(p.stdout)
    p.check_returncode()
    return p.stdout


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def size(path):
    text, data, bss = map(int, run('avr-size', path).splitlines()[-1].split()[:3])
    return dict(flash_bytes=text + data, static_sram_bytes=data + bss)


def simulate(name, sources, lto=False):
    elf = OUT / f'{name}.elf'
    run('avr-gcc', *COMMON, '-DUN_MINIMAL_STREAM_EXTENSIONS=1', '-g', *(['-flto'] if lto else []),
        '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections,--relax',
        'client/un_minimal_avr.S', *sources, '-o', elf)
    output = run('avr-gdb', '-q', '-batch', elf, '-ex', 'target sim', '-ex', 'load',
                 '-ex', 'break test_done', '-ex', 'run',
                 '-ex', 'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)comparisons')
    (OUT / f'{name}.log').write_text(output)
    result = re.search(r'RESULT (\d+) (\d+) (\d+)', output)
    assert result, output
    passed, failure, comparisons = map(int, result.groups())
    assert passed == 1 and failure == 0, output
    print(f'PASS: {name}: {comparisons:,} comparisons on AVR instructions')
    return dict(passed=True, comparisons=comparisons, elf_sha256=sha(elf))


def probe(backend, sfa2_flags):
    name = f'avr-minimal-{backend}-' + ('sfa2' if sfa2_flags else 'standard')
    elf = OUT / f'{name}.elf'
    flags = ['-flto', '-ffunction-sections', '-fdata-sections']
    flags += (['-finline-limit=2', '-mcall-prologues', '-Wl,--gc-sections,--relax']
              if sfa2_flags else ['-Wl,--gc-sections'])
    sources = (['client/un_minimal_avr.S'] if backend == 'asm'
               else ['client/un_minimal.c', 'src/un_wire.c'])
    run('avr-gcc', *COMMON, *flags, *sources, 'tests/avr_minimal_probe.c', '-o', elf)
    report = size(elf)
    report.update(elf_sha256=sha(elf), includes_crt_and_synthetic_caller=True)
    symbols = run('avr-nm', '-S', '--size-sort', elf)
    # Transport is contiguous in this assembly object, including private CRC
    # helpers that nm does not list. Linker map/section size avoids omitting them.
    if backend == 'asm':
        obj = OUT / 'minimal-transport-size.o'
        run('avr-gcc', '-mmcu=atmega644', '-c', 'client/un_minimal_avr.S', '-o', obj)
        report['transport_object_text_bytes'] = size(obj)['flash_bytes']
    (OUT / f'{name}.sym').write_text(symbols)
    print(f'{name}: {report["flash_bytes"]} flash / {report["static_sram_bytes"]} static SRAM')
    return report


def game_fit(game):
    game = game.resolve()
    current = game / 'build/audio-fifo/SFA2-walk.elf'
    rom = game / 'default/SFA2.uze'
    original_rom = sha(rom)
    names = ['uzeboxVideoEngineCore', 'uzeboxCore', 'uzeboxVideoEngine', 'audio',
             'bus', 'compositor', 'combat', 'spiram', 'pff', 'diskio', 'main', 'game',
             'fighter_tables', 'three']
    objects = [current.parent / (n + '.o') for n in names]
    objects_before = {str(p): sha(p) for p in objects}
    baseline = OUT / 'sfa2-fit-baseline.elf'
    trial = OUT / 'sfa2-fit-minimal.elf'
    run('avr-gcc', *SFA2_LINK, *objects, '-o', baseline)
    bins = []
    for name, elf in [('current', current), ('baseline', baseline)]:
        output = OUT / f'sfa2-fit-{name}.bin'
        run('avr-objcopy', '-O', 'binary', '-R', '.eeprom', elf, output)
        bins.append(sha(output))
    assert bins[0] == bins[1], 'Baseline must reproduce the actual game before comparing size'
    compile_flags = COMMON + ['-flto', '-finline-limit=2', '-mcall-prologues',
                              '-ffunction-sections', '-fdata-sections']
    caller = OUT / 'um_fit_probe.o'
    transport = OUT / 'um_fit_transport.o'
    run('avr-gcc', *compile_flags, '-Dmain=um_fit_probe', '-c',
        'tests/avr_minimal_probe.c', '-o', caller)
    run('avr-gcc', *compile_flags, '-c', 'client/un_minimal_avr.S', '-o', transport)
    # --undefined retains the ENTIRE original synthetic caller and therefore
    # every client path/ring. This function is never called by the real game.
    run('avr-gcc', *SFA2_LINK, '-Wl,--undefined=um_fit_probe', *objects,
        caller, transport, '-o', trial)
    a, b = size(baseline), size(trial)
    delta = b['flash_bytes'] - a['flash_bytes']
    assert delta < 1024, f'Client/probe increment is {delta}, not under 1 KiB'
    assert b['flash_bytes'] <= 61440 and b['static_sram_bytes'] <= 4096
    assert sha(rom) == original_rom and objects_before == {str(p): sha(p) for p in objects}
    print(f'SFA2 retention-only link: +{delta} flash; {61440-b["flash_bytes"]} bytes left')
    return dict(baseline=a, with_retained_client_and_probe=b,
                incremental_flash_bytes=delta,
                incremental_static_sram_bytes=b['static_sram_bytes']-a['static_sram_bytes'],
                application_flash_remaining=61440-b['flash_bytes'],
                static_stack_headroom=4096-b['static_sram_bytes'],
                baseline_reproduces_current_game=True, game_binary_sha256=bins[0],
                unchanged_published_rom_sha256=original_rom,
                gameplay_integrated=False, uart_kernel_enabled=False,
                scope='Retains full all-opcode size probe including rings, request buffer, PA7, retries and synthetic caller. Uses existing game CRT; UART ISR/setup, actual game glue and rollback are not added.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sfa2', type=Path)
    args = parser.parse_args()
    result = dict(hardware_tested=False, peak_stack_measured=False)
    result['differential'] = simulate('test_minimal_avr',
        ['tests/avr_minimal_reference.c', 'tests/avr_minimal_differential.c', 'src/un_wire.c'])
    result['uart_adapter'] = simulate('test_minimal_avr_ring', ['tests/avr_minimal_ring.c'], lto=True)
    result['probes'] = {f'{backend}_{profile}': probe(backend, profile == 'sfa2')
        for backend in ('c', 'asm') for profile in ('standard', 'sfa2')}
    if args.sfa2:
        result['sfa2_fit'] = game_fit(args.sfa2)
    paths = [ROOT / p for p in ('client/un_minimal.c', 'client/un_minimal_avr.S',
        'client/un_minimal.h', 'client/un_pa7.h', 'tests/avr_minimal_probe.c',
        'tests/avr_minimal_reference.c', 'tests/avr_minimal_differential.c',
        'tests/avr_minimal_ring.c', 'tools/check_minimal_avr.py', 'src/un_wire.c', 'include/un_wire.h')]
    result['source_sha256'] = {str(p.relative_to(ROOT)): sha(p) for p in paths}
    (OUT / 'minimal-avr-validation.json').write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    main()
