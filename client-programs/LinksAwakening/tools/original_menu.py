"""Execute the supplied US DX ROM's pure name-input routines as a test oracle.

This is a bounded routine comparison, not a Game Boy timing/PPU emulator.
Addresses are anchored in disassembly/src/code/file_menus.asm.
"""
from pathlib import Path
from gb_offline import GB
ROM=Path(__file__).resolve().parents[1]/'assets/linksawakening.gbc'

def name_input(cursor,position,name,keys,held=2,frames=90):
    gb=GB(ROM.read_bytes())
    assert gb.rom[0x4bf5:0x4bf7]==bytes([0xf0,0xcc]),'Unsupported ROM revision'
    gb.mem[0xdba9]=cursor;gb.mem[0xdbaa]=position
    def encode(c):return 0 if c==52 else c+66 if c<26 else c-26+98
    gb.mem[0xdb80:0xdb85]=bytes(map(encode,name))
    mapped=sum(gbkey for native,gbkey in ((128,1),(64,2),(16,4),(32,8),(256,16),(1,32)) if keys&native)
    for frame in range(frames):
        gb.mem[0xffcc]=mapped if frame==0 else 0
        gb.mem[0xffcb]=mapped if frame<held else 0
        gb.mem[0xffe7]=frame&255
        for address in (0x4bf5,0x4c8a):
            gb.push(0xffff);gb.run(address,limit=5000)
    def decode(c):return 52 if not c else c-66 if c<=91 else c-98+26
    return gb.mem[0xdba9],gb.mem[0xdbaa],bytes(map(decode,gb.mem[0xdb80:0xdb85]))
