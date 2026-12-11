#!/usr/bin/env python3
"""Build isolated Radio bench/fault ROMs. Never opens an instrument/device."""
import argparse
import hashlib
import json
import re
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PROFILES = {'silence': 1, 'low': 2, 'high': 3}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--uzebox', type=Path, default=ROOT.parents[2]/'uzebox-master')
    parser.add_argument('--output', type=Path, default=ROOT/'build/hardware-test')
    parser.add_argument('--ssl-faults', action='store_true', help='Build real Radio with one-shot PD3 reset fault injection')
    parser.add_argument('--ram-test', action='store_true', help='Build offline destructive SPI RAM-only integrity test; ESP held in reset')
    parser.add_argument('--stream-diagnostics', action='store_true', help='Build normal Radio with read-only ESP status before baud changes and passive PA7 observation')
    parser.add_argument('--stream-grace-frames',type=int,default=0,help='Bench-only delay before resetting an unresponsive stream; requires --stream-diagnostics')
    parser.add_argument('--endpoint-query', action='store_true', help='Add read-only TLS endpoint/clock queries to SSL test ROMs')
    parser.add_argument('--endpoint-probe', action='store_true', help='Temporarily connect to uzenet.us with unchanged TLS authentication')
    args = parser.parse_args()
    if args.stream_grace_frames and (not args.stream_diagnostics or not 60<=args.stream_grace_frames<=1200):parser.error('Stream grace requires diagnostics and60..1200frames')
    if sum([args.ram_test,args.ssl_faults,args.stream_diagnostics])>1:parser.error('Choose only one RAM, SSL fault, or stream diagnostic profile')
    if args.endpoint_probe and not args.endpoint_query:
        parser.error('--endpoint-probe requires --endpoint-query')
    if args.endpoint_query and not args.ssl_faults:
        parser.error('--endpoint-query requires --ssl-faults')
    profiles = {'ssl-link': 3, 'ssl-identify': 5, 'ssl-hello': 6, 'ssl-baud': 8, 'ssl-delayed': 3} if args.ssl_faults else PROFILES
    if args.ram_test:profiles={'ram':4}
    if args.stream_diagnostics:profiles={'stream':0}
    uzebox = args.uzebox.resolve()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    manifest = {'hardware_tested': False, 'device_access': False, 'profiles': {},
                'clock_hz': 28636360, 'line_cycles': 1820, 'sample_cycles': [607,606,607],
                'pcm_slots_per_field': 786, 'visible_pixels': [256, 8*int(re.search(r'#define RADIO_UI_HEIGHT\s+(\d+)', (ROOT/'radio_layout.h').read_text())[1])],
                'production_rom': {'path': str(ROOT/'default/UN_RADIO.UZE'),
                                   'sha256': hashlib.sha256((ROOT/'default/UN_RADIO.UZE').read_bytes()).hexdigest() if (ROOT/'default/UN_RADIO.UZE').exists() else None},
                'probe_signals': {'sync': 'PB0', 'pwm': 'PD7/OC2A',
                                  'pixels': 'PORTC', 'uart_rx': 'PD0', 'uart_tx': 'PD1'}}
    # Copy only build inputs, with no live configs, certificates, or old artifacts.
    with tempfile.TemporaryDirectory(prefix='radio-hardware-build-') as temp:
        stage = Path(temp)/'client-programs/UzenetRadio'
        stage.mkdir(parents=True)
        common = Path(temp)/'uzenet-common'
        common.mkdir()
        shutil.copy2(ROOT.parents[1]/'uzenet-common/uzenet-radio-pcm.h', common/'uzenet-radio-pcm.h')
        for pattern in ('*.c', '*.h', '*.s'):
            for src in ROOT.glob(pattern):
                shutil.copy2(src, stage/src.name)
        for name in ('data', 'radioKernel', 'radioMixer'):
            shutil.copytree(ROOT/name, stage/name)
        (stage/'tools').mkdir()
        for name in ('uzenet_rom_metadata.py', 'verify_sram.py'):
            shutil.copy2(ROOT/'tools'/name, stage/'tools'/name)
        (stage/'default').mkdir()
        shutil.copy2(ROOT/'default/Makefile', stage/'default/Makefile')
        shutil.copy2(ROOT/'official-rom.json', stage/'official-rom.json')
        for name, profile in profiles.items():
            destination = output/name
            destination.mkdir(exist_ok=True)
            # This is an unmistakable bench artifact, not an official release.
            (stage/'gameinfo.properties').write_text(
                f'name=Radio bench {name}\nauthor=UzeNet\nyear=2026\n' +
                ('desc=Live Radio SSL reset test\n' if args.ssl_faults else 'desc=Read-only stream failure diagnostics\n' if args.stream_diagnostics else 'desc=Offline timing bench; reset to leave\n') +
                'dependency=../official-rom.json\n')
            hold = 2700 if name == 'ssl-delayed' else 30
            flags = f'-DRADIO_SSL_FAULT_PHASE={profile} -DRADIO_SSL_FAULT_HOLD_FRAMES={hold} -DRADIO_SSL_FAULT_DIAGNOSTICS=1' if args.ssl_faults else f'-DRADIO_HARDWARE_BENCH={profile}'
            if args.stream_diagnostics:flags+=' -DRADIO_STREAM_DIAGNOSTICS=1'
            if args.stream_grace_frames:flags+=f' -DRADIO_DIAG_LINK_GRACE_FRAMES={args.stream_grace_frames}'
            if args.endpoint_query:flags += ' -DRADIO_SSL_ENDPOINT_QUERY=1'
            if args.endpoint_probe:flags += ' -DRADIO_SSL_ENDPOINT_PROBE=1'
            command = ['make', '-C', str(stage/'default'),
                       f'UZEBOX_ROOT={uzebox}',
                       f'UZENET_SERVER_RADIO_DIR={ROOT.parents[1]/"uzenet-radio"}',
                       f'RADIO_EXTRA_CFLAGS={flags}', 'all']
            with (destination/'build.log').open('w') as log:
                subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True)
            for src, target in [('UN_RADIO.UZE', 'UN_RADIO.UZE'),
                                ('UzenetRadio.elf', 'radio-bench.elf'),
                                ('UzenetRadio.hex', 'radio-bench.hex'),
                                ('UzenetRadio.lss', 'radio-bench.lss')]:
                shutil.copy2(stage/'default'/src, destination/target)
            symbols = subprocess.check_output(['avr-nm', str(destination/'radio-bench.elf')], text=True)
            (destination/'symbols.txt').write_text(symbols)
            rom = (destination/'UN_RADIO.UZE').read_bytes()
            dependency = (ROOT/'official-rom.json').read_bytes()
            assert rom[:6] == b'UZEBOX' and rom[61952:] == dependency
            assert len(rom) == 61952 + len(dependency)
            assert struct.unpack_from('<I', rom, 405)[0] == len(dependency)
            manifest['profiles'][name] = {
                'profile': profile, 'uze': f'{name}/UN_RADIO.UZE',
                'sha256': hashlib.sha256(rom).hexdigest(),
                'program_bytes': struct.unpack_from('<I', rom, 8)[0],
                'pcm_pattern': None if args.ssl_faults or args.ram_test or args.stream_diagnostics else [128] if profile == 1 else [64, 64, 192, 192] if profile == 2 else [64, 192],
                'isp_hex': f'{name}/radio-bench.hex',
                'bench_only': True, 'ssl_fault': args.ssl_faults,
                'uses_saved_network': args.ssl_faults or args.stream_diagnostics,
                'stream_diagnostics': args.stream_diagnostics,
                'stream_grace_frames':args.stream_grace_frames,
                'writes_saved_connection_settings': False,
                'readonly_endpoint_queries': args.endpoint_query,
                'runtime_endpoint_probe': args.endpoint_probe,
                'reset_phase': profile if args.ssl_faults else None,
                'reset_hold_frames': hold if args.ssl_faults else None}
            print(f'Prepared {name}: {destination/"UN_RADIO.UZE"}', flush=True)
    (output/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
    print('No hardware was accessed. Only UN_RADIO.UZE is needed on SD.')


if __name__ == '__main__':
    main()
