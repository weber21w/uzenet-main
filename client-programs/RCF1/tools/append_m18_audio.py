#!/usr/bin/env python3
import argparse
from pathlib import Path
RECORD_BYTES=512+60*1024

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--uze',type=Path,required=True)
    ap.add_argument('--audio',type=Path,required=True)
    ap.add_argument('--map',type=Path,nargs='+',help='Pass224/225: track map images appended after the audio, in order')
    ap.add_argument('--output',type=Path,required=True)
    a=ap.parse_args()
    u=a.uze.read_bytes(); ad=a.audio.read_bytes()
    if len(u)>RECORD_BYTES:
        raise SystemExit(f'UZE base is {len(u)} bytes; exceeds fixed {RECORD_BYTES}-byte boot record')
    if len(ad)%512:
        raise SystemExit('audio image must be sector aligned')
    mp=b''.join(m.read_bytes() for m in a.map) if a.map else b''
    if len(mp)%512:
        raise SystemExit('map image must be sector aligned')
    if len(u)<512 or u[:6]!=b'UZEBOX':
        raise SystemExit('invalid UZE base header')
    header=bytearray(u[:512])
    # Standard packrom dependency declaration for the updater/web library.
    header[0x195:0x199]=(len(ad)+len(mp)).to_bytes(4,'little')
    out=bytes(header)+u[512:]+b'\xff'*(RECORD_BYTES-len(u))+ad+mp
    a.output.write_bytes(out)
    print(f'{a.output}: base {len(u)} -> padded {RECORD_BYTES}, audio {len(ad)}, map {len(mp)}, total {len(out)} bytes')
if __name__=='__main__': main()
