#!/usr/bin/env python3
from pathlib import Path
import sys
p=Path(sys.argv[1] if len(sys.argv)>1 else 'eeprom.bin')
b=p.read_bytes()
BASE=0x700
if len(b)<0x780:
    raise SystemExit(f'{p}: only {len(b)} bytes; need a full 2 KiB EEPROM image')
labels={0:'EngineInit entered',1:'before PreviewStreamInit',2:'after PreviewStreamInit',3:'after MbAdpcmInit',
4:'MapSelectLoad entered',5:'selected preview index',6:'before audio quiesce',7:'after audio quiesce',
8:'PreviewLoad entered',9:'PreviewLoad index',10:'after MbAdpcmSuspendForSpi',11:'preview base low',12:'preview base high',
13:'header read returned',14:'header validated',15:'tile payload read returned',24:'last preview row read',25:'before audio resume',
26:'after audio resume',27:'PreviewLoad return count',28:'before setup StartSong',29:'after setup StartSong',30:'quiesce entered',31:'quiesce returned'}
print(f'MegaBomber trace @ EEPROM 0x{BASE:03X}:')
print(f'  pass tag @ 0x77F: {b[BASE+0x7F]:02X}  (DB=pass141)')
for i in range(32):
    v=b[BASE+i]
    ch=f" {chr(v)!r}" if 32<=v<127 else ''
    print(f'  {BASE+i:03X}: {v:02X}{ch:>5}  {labels.get(i,"")}')
print('  header:', ' '.join(f'{x:02X}' for x in b[0x710:0x718]), '/', ''.join(chr(x) if 32<=x<127 else '.' for x in b[0x710:0x718]))

def show(addr,n,label,expect=None):
    got=b[addr:addr+n]
    suffix=''
    if expect is not None:
        suffix='  ' + ('MATCH' if got==bytes(expect) else 'MISMATCH')
    print(f'{label:<34} @ {addr:03X}: ' + ' '.join(f'{x:02X}' for x in got) + suffix)
print('\nStartup SPI snapshots:')
print(f'  PreviewStreamInit result          @ 720: {b[0x720]:02X}  (C1=success, C0=failure)')
print(f'  BootFsDiag after assets           @ 721: {b[0x721]:02X}')
show(0x722,8,'preview14 after asset load',b'MBPV\x01\x0e\x0e\x05')
show(0x72A,8,'preview0 after asset load',b'MBPV\x01\x0e\x0e')
show(0x732,8,'asset signature after load',b'MBASSET5')
show(0x73A,8,'title prefix after asset load')
print(f'  detected 64K SPI banks           @ 76B: {b[0x76B]:02X}  (2=128 KiB, 64=4 MiB)')
print(f'  BootFsDiag after ADPCM            @ 742: {b[0x742]:02X}')
show(0x743,8,'preview14 after ADPCM',b'MBPV\x01\x0e\x0e\x05')
show(0x74B,8,'preview0 after ADPCM',b'MBPV\x01\x0e\x0e')
show(0x753,8,'asset signature after ADPCM',b'MBASSET5')
show(0x75B,8,'title ADPCM first bytes',bytes.fromhex('90 A5 95 9B AE F9 9A 6F'))
show(0x763,8,'MENU/Bell first bytes',bytes.fromhex('FF 05 F1 55 B9 AD 50 7D'))
print(f'  MbAdpcmReady                     @ 76C: {b[0x76C]:02X}  (D1=ready, D0=off)')

print('\nLive scanline audio refill snapshot:')
if b[0x780]==0xD2:
    pos=b[0x788]|(b[0x789]<<8)|(b[0x78A]<<16)
    print(f'  capture tag                       @ 780: D2')
    print(f'  scheduler epoch                  @ 781: {b[0x781]:02X}')
    print(f'  current packed music latch       @ 782: {b[0x782]:02X}')
    print(f'  music FIFO pair                  @ 783: {b[0x783]:02X} {b[0x784]:02X}  valid={b[0x785]:02X}')
    print(f'  decoder state/accumulator        @ 786: {b[0x786]:02X} / {b[0x787]:02X}')
    print(f'  next refill position            @ 788: 0x{pos:06X}')
    print(f'  remaining refill pairs          @ 78B: {b[0x78B]|(b[0x78C]<<8)}')
    print(f'  saved SPI enable                @ 78D: {b[0x78D]:02X}')
    show(0x790,8,'SPI bytes at refill_pos-2')
    print(f'  FIFO0/1 match those SPI bytes   @ 798: {b[0x798]:02X}  (C1=match, C0=mismatch)')
    print(f'  SPCR/SPSR/PORTA/DDRA/DDRB       @ 799: ' + ' '.join(f'{x:02X}' for x in b[0x799:0x79E]))
else:
    print(f'  no capture (tag={b[0x780]:02X})')

print('\nGAME audio load:')
print(f'  prepare-match tag/result          @ 7A0: {b[0x7A0]:02X} {b[0x7A1]:02X}')
print(f'  loaded_set / gAudioReady          @ 7A2: {b[0x7A2]:02X} / {b[0x7A3]:02X}')
