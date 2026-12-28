#!/usr/bin/env python3
"""Exhaustive execution of terrain assembly against the native TILEADDR map."""
import json,re,sys
from pathlib import Path
from avr_cycle_sim import Cpu,Program
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'arcade/tools'))
from validate_graphics_contract import array_values
text=(root/'arcade/reference/digdug-decomp/src/video.rs').read_text().split('pub const TILEADDR',1)[1].split('= [',1)[1].split('];',1)[0]
addresses=[0x8000+int(v) for v in re.findall(r'\d+',text)];assert len(set(addresses))==1008
mapping={address:cell for cell,address in enumerate(addresses)}
symbols={'vram':0x200,'arcade_tile_codes':0x7800};program=Program(root/'kernel_local/terrain_lookup.s',symbols);cpu=Cpu(program)
codes=array_values(root/'arcade/generated/game_assets.inc','arcade_tile_codes');assert len(codes)==128
cpu.flash[0x7800:0x7880]=bytes(codes);cpu.sram[0x200:0x5f0]=bytes((n*37+19)&255 for n in range(1008))
saved_regs=[*range(2,18),28,29]
for r in saved_regs:cpu.r[r]=(r*31+7)&255
protected=[cpu.r[r] for r in saved_regs];original=bytes(cpu.sram)
for address in range(65536):
 cpu.r[24]=address&255;cpu.r[25]=address>>8;cpu.run('ArcadeScreenCell')
 assert cpu.r[24]+256*cpu.r[25]==mapping.get(address,65535),hex(address)
 assert cpu.r[1]==0
for address in range(65536):
 cpu.r[24]=address&255;cpu.r[25]=address>>8;cpu.run('ArcadeReadTile');cell=mapping.get(address,-1)
 expected=12 if cell<56 else codes[cpu.sram[0x200+cell]&127]
 assert cpu.r[24]==expected,(hex(address),cell,cpu.r[24],expected)
 assert cpu.r[1]==0
assert bytes(cpu.sram)==original
for cell in (0,55,56,255,256,511,512,767,768,951,952,1007):
 for tile in range(256):
  cpu.sram[0x200+cell]=tile;address=addresses[cell];cpu.r[24]=address&255;cpu.r[25]=address>>8;cpu.run('ArcadeReadTile')
  assert cpu.r[24]==(12 if cell<56 else codes[tile&127])
assert [cpu.r[r] for r in saved_regs]==protected and cpu.r[1]==0
print('Terrain assembly: PASS (all65,536 mapping inputs, all65,536 tile-read inputs,3,072 glyph/border cases, read-only SRAM and ABI registers)')
