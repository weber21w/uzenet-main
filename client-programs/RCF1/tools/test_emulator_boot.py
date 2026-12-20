#!/usr/bin/env python3
"""Reload the actual UZE in a running cuzeBox and verify its SD loader completes."""
import argparse
import json
from pathlib import Path
import re
import socket
import time

ROOT = Path(__file__).resolve().parents[1]

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--no-load',action='store_true',help='inspect a freshly launched ROM without reloading it')
    parser.add_argument('--host', default='127.0.0.1')
    parser.add_argument('--port', type=int, default=24680)
    parser.add_argument('--timeout', type=float, default=20)
    parser.add_argument('--rom', type=Path, default=ROOT/'default/RcProAm.uze')
    parser.add_argument('--map', type=Path, default=ROOT/'default/RcProAm.map')
    args = parser.parse_args()
    symbols = args.map.read_text()
    def address(name):
        match = re.search(r'^\s*0x([0-9a-fA-F]+)\s+'+name+r'\s*$', symbols, re.M)
        if not match:
            raise SystemExit('Missing linked symbol: '+name)
        return int(match[1], 16)-0x800000
    ready, diagnostic = address('rcproam_vm_ready'), address('rcproam_vm_diag_color')
    with socket.create_connection((args.host, args.port), timeout=5) as connection:
        stream = connection.makefile('rwb')
        json.loads(stream.readline())  # API greeting
        def command(text):
            stream.write((text+'\n').encode()); stream.flush()
            result = json.loads(stream.readline())
            if not result.get('ok'):
                raise RuntimeError(result)
            return result
        if not args.no_load: command('LOAD_ROM RUN '+args.rom.resolve().as_posix())
        deadline = time.monotonic()+args.timeout
        while time.monotonic() < deadline:
            if command(f'READ_MEM SRAM {ready} 1')['values'][0]:
                print('PASS actual UZE boot: SD mount, audio/catalog load and video ready')
                return
            time.sleep(0.25)
        colour = command(f'READ_MEM SRAM {diagnostic} 1')['values'][0]
        raise SystemExit(f'FAIL video never became ready; loader diagnostic 0x{colour:02x}')

if __name__ == '__main__':
    main()
