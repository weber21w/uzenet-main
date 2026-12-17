#!/usr/bin/env python3
from pathlib import Path
import argparse

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('src'); ap.add_argument('dst'); ap.add_argument('--symbol',default='asset_data')
    a=ap.parse_args(); b=Path(a.src).read_bytes()
    out=['/* AUTO-GENERATED. */','#include <avr/pgmspace.h>',f'const unsigned char {a.symbol}[{len(b)}] PROGMEM={{']
    for i in range(0,len(b),16):
        out.append('    '+','.join(f'0x{x:02X}' for x in b[i:i+16])+',')
    out.append('};')
    Path(a.dst).parent.mkdir(parents=True,exist_ok=True)
    Path(a.dst).write_text('\n'.join(out)+'\n')
    print(f'{a.dst}: {len(b)} bytes')
if __name__=='__main__': main()
