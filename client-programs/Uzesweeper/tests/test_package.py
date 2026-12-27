#!/usr/bin/env python3
"""Verify the deployable UZE's CRC, padding and concatenated binary assets."""
from pathlib import Path
import struct
import zlib

ROOT=Path(__file__).resolve().parents[1]
rom=(ROOT/'default/uzesweeper.uze').read_bytes()
assert rom[:6]==b'UZEBOX'
program_size=struct.unpack_from('<I',rom,8)[0]
assert 0<program_size<=61440
assert zlib.crc32(rom[512:512+program_size])==struct.unpack_from('<I',rom,334)[0]
assert rom[512+program_size:61952]==b'\xff'*(61440-program_size)
length=struct.unpack_from('<I',rom,0x195)[0]
payload=rom[61952:]
assert length==len(payload)>0
assert payload==(ROOT/'default/uzesweeper.assets').read_bytes()
assert payload[:4]==b'PCE5' and payload[40:48]==b'UZSWAS02'
w=struct.unpack_from('<16H',payload,4)
blob=(ROOT/'pce_audio/pce_music_blob.bin').read_bytes()
assert payload[w[2]:w[2]+w[3]]==blob
assert payload[w[6]:w[6]+w[7]]==(ROOT/'pce_audio/pce_coproc_vm.code.bin').read_bytes()
vm=(ROOT/'pce_audio/pce_coproc_vm.data.bin').read_bytes()
assert len(vm)==w[8] and payload[w[10]:w[10]+w[11]]==vm[w[9]:w[9]+w[11]]
assert max(w[2]+w[3],w[6]+w[7],w[10]+w[11])==len(payload)
print(f'PASS: one padded UZE, {program_size} program bytes, {length} appended audio/VM bytes; exact user-provided PCE bank and VM verified')
