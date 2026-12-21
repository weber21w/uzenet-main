#!/usr/bin/env python3
"""Run real AVR SPI handoff/receive probes in an already running CUzeboxEX.

Example: python tools/verify_spi_timing.py --cc /path/to/avr-gcc --port 24719
Uses disposable test copies of bootstream.s; does not change production code.
"""
import argparse
import json
from pathlib import Path
import socket
import subprocess
import time

root = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--cc', default='avr-gcc')
p.add_argument('--host', default='127.0.0.1')
p.add_argument('--port', type=int, default=24680)
args = p.parse_args()
cc = Path(args.cc)
suffix = '.exe' if cc.suffix == '.exe' else ''
nm = cc.with_name('avr-nm' + suffix)
objcopy = cc.with_name('avr-objcopy' + suffix)
out = root / 'default/spi-validation'
out.mkdir(parents=True, exist_ok=True)
source = (root / 'bootstream.s').read_text()
handoff = '    in    r0,_SFR_IO_ADDR(SPSR)\n    in    r0,_SFR_IO_ADDR(SPDR)\n'
receive = '    in    r0,_SFR_IO_ADDR(SPSR)\n    out   _SFR_IO_ADDR(SPDR),r26'
assert source.count(handoff) == 1 and source.count(receive) == 1
cases = [
    ('stale_handoff', source.replace(handoff, ''), 1),
    ('stale_receive', source.replace(receive, '    out   _SFR_IO_ADDR(SPDR),r26'), 2),
    ('fixed', source, 0xa5),
]
sock = socket.create_connection((args.host, args.port), timeout=5)
stream = sock.makefile('rb')
json.loads(stream.readline())

def command(text):
    sock.sendall((text + '\n').encode())
    result = json.loads(stream.readline())
    assert result.get('ok'), (text, result)
    return result

results = []
try:
    command('PAUSE')
    for name, asm, expected in cases:
        target = out / ('probe-' + name)
        target.with_suffix('.s').write_text(asm + '\n.global mlboot_spi_sd,mlboot_rx\n')
        subprocess.run([str(cc), '-mmcu=atmega644', '-Os', '-ffunction-sections',
                        '-fdata-sections', '-Wl,--gc-sections',
                        str(root/'tools/spi_timing_probe.c'), '-x', 'assembler-with-cpp',
                        str(target.with_suffix('.s')), '-o', str(target.with_suffix('.elf'))], check=True)
        subprocess.run([str(objcopy), '-O', 'ihex', str(target.with_suffix('.elf')),
                        str(target.with_suffix('.hex'))], check=True)
        symbols = {line.split()[-1]: int(line.split()[0], 16)
                   for line in subprocess.check_output([str(nm), '-n', str(target.with_suffix('.elf'))], text=True).splitlines()
                   if len(line.split()) == 3}
        command('LOAD_ROM WAIT ' + str(target.with_suffix('.hex')))
        command('RUN_TO ' + str(symbols['spi_probe_done']//2))
        deadline = time.monotonic() + 10
        while not command('GET_STATE')['paused']:
            assert time.monotonic() < deadline, 'probe timed out'
            time.sleep(.01)
        value = command(f"READ_MEM SRAM {symbols['spi_probe_result'] & 4095} 1")['values'][0]
        timing = command(f"READ_MEM SRAM {symbols['spi_probe_elapsed'] & 4095} 2")['values']
        results.append(dict(case=name, result=value, elapsed_cycles=timing[0]+256*timing[1]))
        assert value == expected, (name, value, expected)
        print(results[-1])
    (out/'spi-probe-results.json').write_text(json.dumps(results, indent=2)+'\n')
    print('PASS: stale completion regressions reproduced; fixed SD receive waits for its own byte')
finally:
    stream.close()
    sock.close()
