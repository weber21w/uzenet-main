"""Reject Mode 13 address/packing mistakes before producing a release ROM."""
from pathlib import Path
import json
import re
import sys
root=Path(__file__).resolve().parents[1]
output=root/(sys.argv[1] if len(sys.argv)>1 else 'default')
text=(output/'KittyBros.map').read_text()
def symbol(name):
    matches=re.findall(r'^\s*0x([0-9a-fA-F]+)\s+'+re.escape(name)+r'(?:\s*=\s*\.)?\s*$',text,re.M)
    assert len(matches)==1,(name,matches)
    return int(matches[0],16)
def size(name):
    m=re.search(r'^'+re.escape(name)+r'\s+0x[0-9a-fA-F]+\s+0x([0-9a-fA-F]+)',text,re.M)
    return int(m[1],16) if m else 0
assert symbol('tiles')==0x100,'non-scrolling Mode 13 flash table must begin at 0x0100'
assert symbol('ram_tiles')==0x800100,'Mode 13 RAM tiles must begin at SRAM 0x0100'
assert symbol('palette')==0x800800 and symbol('vram')==0x800900
assert symbol('overlay_vram')-symbol('vram')==30*26,'VRAM must contain only the 30x26 crop'
for name in ['PaletteStandardToExtendedTable','PaletteExtendedToStandardTable']:
    assert symbol(name)%256==0,(name,'fast span LUT must be page aligned')
static=size('.data')+size('.bss')+size('.noinit')
headroom=0x801100-symbol('_end')
assert headroom>=512,('insufficient runtime headroom',headroom)
program=size('.text')+size('.data')
assert program<=61440,('Uzebox cartridge program area exceeded',program)
report=dict(mode=13,width=240,height=208,world_width=256,crop_left=8,crop_right=8,
            ram_tiles=56,bytes_per_tile=32,static_sram=static,stack_headroom=headroom,
            program_bytes=program,background_tile_limit=128)
(output/'mode13-memory.json').write_text(json.dumps(report,indent=2)+'\n')
print(f'PASS: Mode 13 link addresses, 240x208 crop, 56 RAM tiles, {headroom} bytes runtime headroom')
