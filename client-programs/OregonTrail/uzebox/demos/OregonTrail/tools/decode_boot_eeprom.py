#!/usr/bin/env python3
from pathlib import Path
import sys
STAGES={
  0x01:'diagnostic initialized',0x02:'rendering disabled',0x10:'filesystem initialized',
  0x11:'SPI RAM initialized (before filesystem)',0x12:'framebuffer selected',0x13:'one blank field completed',
  0x20:'UZE found/header valid/dependency located',0x30:'resident preload in progress',
  0x31:'resident preload complete/checksum valid',0x41:'title copied to SPI RAM',
  0x50:'about to enable HGR rendering',0x51:'one rendered HGR field completed',
  0x52:'120 rendered fields completed',0xE1:'FAIL: filesystem init',
  0xE2:'FAIL: insufficient SPI RAM',0xE3:'FAIL: UZE/dependency locate',
  0xE4:'FAIL: resident preload',0xE5:'FAIL: title streaming'}
FS={0:'OK',1:'CMD0 failed / no card response',2:'CMD59 failed',3:'ACMD41 failed',
    4:'ACMD41 timeout',5:'CMD58 failed',6:'SD sector read fault',7:'no usable FAT filesystem',
    0x80:'Bootloader5 >= 5.0.06 required'}
CACHE={0:'OK',1:'filesystem',2:'file not found',3:'read',4:'header',5:'checksum',6:'next sector',7:'UZE header',8:'seek'}
BASE=0x7E0
if len(sys.argv)!=2: raise SystemExit(f'usage: {sys.argv[0]} eeprom.bin')
d=Path(sys.argv[1]).read_bytes()
if len(d)<BASE+31: raise SystemExit('EEPROM image too short')
r=d[BASE:BASE+31]
if r[:2] != b'OT': raise SystemExit(f'no Oregon trace at 0x{BASE:04X}: {r[:2].hex()}')
stage=r[4]
print(f'Oregon boot trace v{r[2]} run={r[3]}')
print(f'stage:   0x{stage:02X}  {STAGES.get(stage,"unknown")}')
print(f'error:   {r[5]}  {CACHE.get(r[5],"unknown")}')
print(f'FS_Init raw: {r[12]}  {FS.get(r[12],"unknown")}')
print(f'banks:   {r[6]}')
print(f'sectors: {r[7]}')
print(f'cache error: {r[8]}  {CACHE.get(r[8],"unknown")}')
print(f'framebuffer samples [0,4096,7679]: {r[9]:02X} {r[10]:02X} {r[11]:02X}')
print('expected exact title samples:       7F D5 55')
sig=bytes(r[13:17])
ver=(r[17],r[18])
recognized=(sig==bytes((0xB0,0x07,0x10,0xAD)) and (ver[0]>0x50 or (ver[0]==0x50 and ver[1]>=0x06)))
print(f'bootloader $F002 signature: {sig.hex(" ").upper()}')
print(f'bootloader version bytes:  {ver[0]:02X} {ver[1]:02X}')
print(f'Bootlite requirement:      {"Bootloader5 interface accepted" if recognized else "REJECTED (no local fallback)"}')
print(f'initial GPIO: PORTA={r[19]:02X} DDRA={r[20]:02X} PORTD={r[21]:02X} DDRD={r[22]:02X} PORTB={r[25]:02X} DDRB={r[26]:02X} SPCR={r[23]:02X} SPSR={r[24]:02X}')
print(f'post-SPI-RAM: PORTB={r[27]:02X} DDRB={r[28]:02X} SPCR={r[29]:02X} SPSR={r[30]:02X}')
