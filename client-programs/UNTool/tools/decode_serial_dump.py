#!/usr/bin/env python3
"""Decode UNSnnnn.BIN without printing captured secrets to the terminal by default."""
from __future__ import annotations
import argparse,json,struct,zlib
from pathlib import Path

NAMES={1:'RX',2:'TX',3:'BAUD',4:'UART_FAULT',5:'GAP',6:'HELPER',7:'START',8:'END',9:'SD_DELAY',10:'RESET'}
def decode(data:bytes):
    records=[];warnings=[];session=None;build=None;last_dropped=0;last_faults=0;expected=0;ended=False;frames=0
    for offset in range(0,len(data)-511,512):
        sector=data[offset:offset+512]
        magic,identifier,sequence,tool=struct.unpack_from('<8sIII',sector)
        if magic!=b'UZSDMP01' or sequence!=offset//512 or (session is not None and identifier!=session):
            if offset==0:raise ValueError('Not a UzeNet SD serial dump')
            break # Unwritten allocation, interrupted write, or stale previous file data.
        actual=zlib.crc32(sector[:28]+sector[32:])&0xffffffff
        if actual!=struct.unpack_from('<I',sector,28)[0]:
            warnings.append(f'CRC mismatch at sector {sequence}; trailing data ignored');break
        session=identifier;build=tool;count=sector[20]
        if count>15:raise ValueError(f'Invalid record count in sector {sequence}')
        frames+=1;dropped=struct.unpack_from('<I',sector,24)[0]
        if dropped!=last_dropped:
            warnings.append(f'Capture buffer overflow: {dropped} UART bytes lost (cumulative)');last_dropped=dropped
        if sector[23]!=last_faults:
            warnings.append(f'UART faults 0x{sector[23]:02x}; unknown number of wire bytes may be missing/corrupt');last_faults=sector[23]
        if sector[22]:warnings.append(f'Capture stopped with error flag {sector[22]} (2=file full)')
        for n in range(count):
            packet=sector[32+n*32:64+n*32]
            tick,kind,length,number=struct.unpack_from('<HBBI',packet)
            if length>24 or kind not in NAMES:raise ValueError(f'Invalid record at sector {sequence}, slot {n}')
            if number!=expected:warnings.append(f'Record sequence gap: expected {expected}, got {number}')
            expected=number+1;payload=packet[8:8+length]
            records.append(dict(sequence=number,tick=tick,kind=NAMES[kind],data=payload))
            if kind==8:ended=True
    if not ended:warnings.append('No END record: capture was interrupted, remains active, or ended with a storage/buffer fault')
    return dict(build=build,session=session,sectors=frames,records=records,warnings=warnings,clean_end=ended)

def format_record(record):
    payload=record['data'];kind=record['kind']
    if kind in ('TX','RX'):text=repr(payload)[2:-1]
    elif kind=='BAUD' and len(payload)==4:text=str(int.from_bytes(payload,'little'))
    elif kind=='UART_FAULT':text=f'0x{payload[0]:02x}: parity/framing/overrun; bit 7=RX ring full; lost byte count unknown'
    elif kind=='HELPER':text=f'action={payload[0]}; 0=entered helper; UART capture pauses during ROM loading'
    elif kind=='SD_DELAY' and len(payload)==2:text=f'{int.from_bytes(payload,"little")/60:.3f}s spent writing SD sector'
    elif kind=='RESET':text='ESP ROM loader' if payload[0] else 'ESP normal boot'
    elif kind=='GAP' and len(payload)==4:text=f'{int.from_bytes(payload,"little")} captured UART bytes dropped before this point'
    else:text=payload.hex()
    return f'{record["sequence"]:08d} tick={record["tick"]:05d} {kind:10s} {text}'

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('capture',type=Path)
    parser.add_argument('--output',type=Path);parser.add_argument('--tx',type=Path);parser.add_argument('--rx',type=Path)
    args=parser.parse_args();result=decode(args.capture.read_bytes());output=args.output or args.capture.with_suffix('.txt')
    paths=[output]+[p for p in (args.tx,args.rx) if p]
    if len({p.resolve() for p in paths+[args.capture]})!=len(paths)+1:parser.error('Input and output paths must be different')
    heading=['UzeNet raw serial dump - may contain passwords/private keys',
        f'Tool build {result["build"]}; session {result["session"]}; {result["sectors"]} valid sectors',
        'TX=bytes queued by AVR; RX=bytes consumed by UNTool. This is not a wire-timing capture.',
        'Ticks are local Vsync modulo 65536 at 60 Hz; each helper restarts its clock.',
        *('WARNING: '+w for w in result['warnings']),'']
    with output.open('x') as stream:stream.write('\n'.join(heading+[format_record(r) for r in result['records']])+'\n')
    for kind,path in (('TX',args.tx),('RX',args.rx)):
        if path:
            with path.open('xb') as stream:stream.write(b''.join(r['data'] for r in result['records'] if r['kind']==kind))
    print(json.dumps(dict(build=result['build'],records=len(result['records']),clean_end=result['clean_end'],warnings=result['warnings'],output=str(output))))
if __name__=='__main__':main()
