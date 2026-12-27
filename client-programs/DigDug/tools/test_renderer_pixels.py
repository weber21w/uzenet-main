#!/usr/bin/env python3
"""Execute the real scanline loop across every ROM/RAM transition and row."""
from pathlib import Path
import random
import re
import tempfile
from avr_cycle_sim import Cpu, Program
from mode13_sprite_atlas import EXTENDED_TO_STANDARD

class VideoCpu(Cpu):
    def step(self):
        ins = self.program.instructions[self.pc]
        if ins.op == 'bst':
            self.transfer = bool(self.r[self.register(ins.args[0])] & (1 << int(ins.args[1])))
            self.cycles += 1
            self.pc += 1
            return True
        if ins.op == 'brts':
            self._branch(self.transfer, ins.args[0])
            return True
        if ins.op == 'out':
            self.output.append((self.cycles, self.r[self.register(ins.args[1])]))
            self.cycles += 1
            self.pc += 1
            return True
        return super().step()

root = Path(__file__).resolve().parents[1]
body = (root/'kernel_local/renderer.s').read_text().split('lds r18,tile_table_hi',1)[1]
body = 'Start:\nlds r18,tile_table_hi'+body
body = body.replace('(TILE_HEIGHT*TILE_WIDTH)/2','32')
for alias, number in (('XL',26),('XH',27),('YL',28),('YH',29),('ZL',30),('ZH',31)):
    body = re.sub(r'\b'+alias+r'\b', f'r{number}', body)
rng = random.Random(47)
with tempfile.TemporaryDirectory() as folder:
    path = Path(folder)/'render.s'
    path.write_text(body)
    for ram_address,palette_address,vram_address in ((0x100,0x800,0x900),(0x600,0x100,0x200)):
        program = Program(path, {'tile_table_hi':0x40, 'palette':palette_address,'ram_tiles':ram_address})
        for page in (0x13,0x25,0x47):
            for row in range(8):
                for mask in (0,1,2,3):
                    cpu = VideoCpu(program)
                    cpu.output = []
                    cpu.transfer = False
                    cpu.sram[0x40] = page
                    cpu.r[22] = row
                    cpu.set_word(28,vram_address)
                    palette = [EXTENDED_TO_STANDARD[i] & 15 for i in range(225)] + [0]
                    cpu.sram[palette_address:palette_address+226] = bytes(palette)
                    expected = []
                    for tile in range(30):
                        rom = bool(mask & (1 << (tile%2)))
                        cpu.sram[vram_address+tile] = tile + (128 if rom else 0)
                        address = (page*256 if rom else ram_address)+tile*32+row*4
                        data = bytes(rng.randrange(225) for _ in range(4))
                        (cpu.flash if rom else cpu.sram)[address:address+4] = data
                        for byte in data:
                            pair = EXTENDED_TO_STANDARD[byte]
                            expected.extend((pair & 15,pair >> 4))
                    cpu.pc = program.labels['Start']
                    while len(cpu.output) < 240:
                        cpu.step()
                    actual = [value for _,value in cpu.output]
                    assert actual == expected, (page,row,mask, next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a != b))
                    assert all(b[0]-a[0] == 6 for a,b in zip(cpu.output,cpu.output[1:])), (page,row,mask)
print('Scanline actual AVR pixels/cycles: PASS (192 rows, both SRAM layouts, all ROM/RAM transitions)')
