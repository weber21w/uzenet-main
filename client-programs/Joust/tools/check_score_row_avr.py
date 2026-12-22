"""Run score ROW parity and transport branch fixtures with the production-sized stack guard."""
import argparse
import json
import os
from pathlib import Path
import socket
import subprocess
import time

from check_sfx_schedule_avr import symbols
from emulator_api import Api
from stack_probe import StackProbe

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('emulator', type=Path)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--stack-guard', type=int, required=True)
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    elf = out / 'score_row.elf'
    ihex = elf.with_suffix('.hex')
    subprocess.run(['avr-gcc', '-mmcu=atmega644', '-Os', '-DWITH_UZENET=1', '-Wl,--relax',
                    '-I'+str(ROOT/'tools'), str(ROOT/'tests/native_score_row_avr.c'),
                    str(ROOT/'tests/native_net_pump_avr.c'), str(ROOT/'tools/native_net_pump_avr.S'),
                    str(ROOT/'tools/native_net_score_row_avr.S'), '-o', str(elf)], check=True)
    subprocess.run(['avr-objcopy', '-O', 'ihex', str(elf), str(ihex)], check=True)
    syms = symbols(elf)
    config = out / 'config.cfg'
    config.write_text('ResidentBootloader=0\nAudioMasterVolume=0\n')
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        port = sock.getsockname()[1]
    api = None
    with (out/'emulator.log').open('w') as log:
        proc = subprocess.Popen([str(args.emulator.resolve()), '--headless', '--paused',
                                 '--config', str(config), '--api-port', str(port), str(ihex)],
                                cwd=out, stdout=log, stderr=log,
                                env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy'))
        try:
            for _ in range(150):
                try:
                    api = Api(port, False)
                    break
                except OSError:
                    time.sleep(.1)
            assert api is not None
            assert syms['_end'] <= 0x80104f
            syms['_end'] = 0x80104f
            probe = StackProbe(api, syms, args.stack_guard)
            result_address = syms['score_row_result'] & 4095
            api.command(f'WATCH SET 2 SRAM W {result_address}')
            api.command('RESUME')
            api.wait()
            hit = api.command('WATCH HIT CLEAR')
            assert hit['hit'] and hit['slot'] == 2 and hit['addr'] == result_address, hit
            count = int.from_bytes(api.memory('SRAM', syms['score_row_cases'], 2), 'little')
            assert api.memory('SRAM', result_address, 1) == b'\xa5', (count, api.memory('SRAM', syms['network_pump_error'], 1)[0])
            assert count == 768
            result = {'cases': count, 'mismatches': 0, 'pump_cases': 7, 'stack_probe': probe.result()}
            (out/'result.json').write_text(json.dumps(result, indent=2) + '\n')
            print(result)
        finally:
            if api is not None:
                api.close()
            proc.terminate()
            proc.wait(timeout=10)


if __name__ == '__main__':
    main()
