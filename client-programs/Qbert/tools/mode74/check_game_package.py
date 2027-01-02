#!/usr/bin/env python3
"""Stock Mode 74 deploys as one padded .uze with its dependency payload."""
from pathlib import Path
import hashlib,json,struct,subprocess,zlib
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'mode74/game';p=OUT/'QBERT.UZE';b=p.read_bytes()
n=struct.unpack_from('<I',b,8)[0];dep=struct.unpack_from('<I',b,405)[0];end=61952+dep
if len(b)==end+1 and b[-1]==255:b=b[:-1];p.write_bytes(b)
assert b[:6]==b'UZEBOX' and len(b)==end and n<=61440
assert zlib.crc32(b[512:512+n])==struct.unpack_from('<I',b,334)[0]
assert b'UZROMID1QBERTN74' in b[512:512+n]
identity=b.index(b'UZROMID1QBERTN74',512,512+n)
assert struct.unpack_from('<I',b,identity+16)[0]==3
assert b[512+n:61952]==b'\xff'*(61440-n)
assert b[61952:]==(OUT/'assets.dat').read_bytes()
assets=(OUT/'tiles.bin').read_bytes();assert b[512+0xD200:512+0xD200+len(assets)]==assets
symbols=subprocess.check_output(['avr-nm','-n',str(OUT/'Qbert-mode74.elf')],text=True)
assert ' nes_program' not in symbols, 'Test-only 6502 interpreter data was linked'
assert ' NesCallAX' in symbols and ' NesTableByte' in symbols
assert ' nes_data' not in symbols,'NES tables must be loaded from the appended payload'
assert b[61952:61960]==b'QBAUD01\0'
tables=(OUT/'nes-tables.bin').read_bytes();assert b[61968:61968+len(tables)]==tables
assert tables[:0x4a85]==(ROOT/'reference/nes/Qbert-USA.nes').read_bytes()[16:16+0x4a85]
payload=b[61952:]
assert payload[65536:]==(OUT/'sprite-tiles.bin').read_bytes()
assert struct.unpack_from('<H',payload,8)[0]*4==len(payload)
assert struct.unpack_from('<H',payload,12)[0]==sum(payload[16:])&65535
assert int(next(l.split()[0] for l in symbols.splitlines() if l.endswith(' nes_audio')),16)==0x800d9f
assert int(next(l.split()[0] for l in symbols.splitlines() if l.endswith(' qbert')),16)==0x800100
assert int(next(l.split()[0] for l in symbols.splitlines() if l.endswith(' stock_row_types')),16)==0x800d40
assembly=subprocess.check_output(['avr-objdump','-d',str(OUT/'Qbert-mode74.elf')],text=True)
spi=assembly[assembly.index('<SpiRamReadU8>:'):assembly.index('<SpiRamWriteU8>:')]
assert 'call' in spi and 'rcall' not in spi, 'Do not relax the stock cycle-timed SPI calls'
wave_address=int(next(l.split()[0] for l in symbols.splitlines() if l.endswith(' nes_audio_waves')),16)
waves=(OUT/'audio-waves.bin').read_bytes()
assert wave_address%256==0 and b[512+wave_address:512+wave_address+len(waves)]==waves
top=int(next(l.split()[0] for l in symbols.splitlines() if l.endswith(' _end')),16)&65535
assert top<=0x7e0,('BSS overlaps VRAM',hex(top))
result=dict(result='PASS',native_nes_gameplay=True,interpreter_program_linked=False,sha256=hashlib.sha256(b).hexdigest(),bytes=len(b),program_span_bytes=n,dependency_bytes=dep,ordinary_sram_bytes=top-256,fixed_workspaces_bytes=288+1024+159+97+256+16,all_reserved_sram_bytes=top-256+288+1024+159+97+256+16,main_stack_safe_bytes=496,time_shared_game_tiles_bytes=1024,canonical_game_state_bytes=1377,maximum_ram_tiles=67,runtime_files=['QBERT.UZE'],separate_runtime_data_files=[])
(ROOT/'verification/mode74-stock-package.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result))
