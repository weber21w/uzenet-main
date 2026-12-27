#!/usr/bin/env python3
"""Execute generated non-scrolling GetTile for every ROM tile and map edge."""
from pathlib import Path
import tempfile
import subprocess
import sys
import re
from avr_cycle_sim import Cpu, Program

root = Path(__file__).resolve().parents[1]
subprocess.run([sys.executable, str(root/'tools/build_local_kernel.py')], check=True)
core = (root/'default/generated_kernel/dd_core.s').read_text()
block = core.split('GetTile:',1)[1].split('SetPaletteColorAsm:',1)[0]
body = block.split('#else',1)[1].split('#endif',1)[0]
body = body.replace('VRAM_TILES_H','30')
for alias, register in (('XL','r26'),('XH','r27')):
    body = re.sub(r'\b'+alias+r'\b', register, body)
with tempfile.TemporaryDirectory() as folder:
    source = Path(folder)/'gettile.s'
    source.write_text('GetTile:\n'+body)
    program = Program(source, {'vram':0x900})
    for x,y in ((0,0),(29,0),(0,25),(29,25),(12,13)):
        for tile in range(128):
            cpu = Cpu(program)
            cpu.sram[0x900+y*30+x] = 128+tile
            cpu.r[24],cpu.r[22] = x,y
            cpu.run('GetTile')
            assert cpu.r[24] == tile, (x,y,tile,cpu.r[24])
            assert cpu.r[25] == 0 and cpu.r[1] == 0
print('GetTile actual AVR API: PASS (all 128 ROM tiles at five interior/edge coordinates)')
