#!/usr/bin/env python3
"""Linked native terrain reads: all glyph encodings, borders, ABI and C timing."""
import hashlib,json,re
from pathlib import Path
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2];build=root/'arcade/game-128k';elf=build/'DIGDUG-arcade-128k.elf'
text=(root/'arcade/reference/digdug-decomp/src/video.rs').read_text().split('pub const TILEADDR',1)[1].split('= [',1)[1].split('];',1)[0]
mapping={0x8000+int(value):cell for cell,value in enumerate(re.findall(r'\d+',text))}
# Body glyph test plus corners/top-pointer/bottom-HUD probes.
probes=[(0x81d0,tile) for tile in range(256)]
probes += [(0x8000+block*32+row,255) for block in (0,1,2,29,30,31) for row in (0,1,2,3,16,29,30,31)]
probes += [(address,0) for address in (0,0x7fff,0x8400,0xffff)]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def check(elf):
 rows=[]
 with launch(root/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
  s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20)
  codes=s.read('FLASH',s.symbols['arcade_tile_codes'],128)
  def native(address,map):
   cell=mapping.get(address,-1)
   return 12 if cell<56 else codes[map[cell]&127]
  for address,tile in probes:
   s.run_to('ArcadeReadTile');before=s.command('READ_REGS');original=s.memory('vram',1008);natural=before['regs'][24]+256*before['regs'][25];natural_value=native(natural,original)
   expected=original.copy();cell=mapping.get(address,-1)
   if cell>=0:expected[cell]=tile;s.write_sram((s.symbols['vram']&4095)+cell,[tile])
   s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}');s.command(f'WRITE_REG R24 {address&255}');s.command(f'WRITE_REG R25 {address>>8}')
   after=s.step_out();assert after['regs'][24]==native(address,expected),(hex(address),tile,after['regs'][24],native(address,expected))
   assert after['regs'][1]==0 and not after['sreg']&128
   assert all(after['regs'][r]==before['regs'][r] for r in [*range(2,18),28,29]),'ABI register modified'
   assert s.memory('vram',1008)==expected,'Read helper changed map/HUD memory'
   rows.append(dict(address=address,tile=tile,value=after['regs'][24],cycles=(after['cycle']-before['cycle'])&0xffffffff))
   if cell>=0:s.write_sram((s.symbols['vram']&4095)+cell,[original[cell]])
   s.command(f'WRITE_REG R24 {natural_value}');s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
  usage=s.stack_usage()
 return dict(elf_sha256=sha(elf),uze_sha256=sha(elf.with_suffix('.uze')),checks=rows,**usage)
result=check(elf);baseline=check(build/'DIGDUG-arcade-128k-iter104.elf')
for new,old in zip(result['checks'],baseline['checks']):
 assert all(new[k]==old[k] for k in ('address','tile','value'))
 new['baseline_cycles']=old['cycles'];new['cycles_saved']=old['cycles']-new['cycles']
result.update(passed=True,baseline_elf_sha256=baseline['elf_sha256'],cases=len(probes),body_read_cycles=result['checks'][0]['cycles'],baseline_body_read_cycles=baseline['checks'][0]['cycles'],scope='IRQs disabled only for isolated read/ABI timings; original caller result restored; full native-map contents checked unchanged. Runtime IRQ tests separate.')
assert all(r['cycles_saved']>0 for r in result['checks'])
(build/'cuex-terrain-read.json').write_text(json.dumps(result,indent=2)+'\n')
print('AVR terrain reads: PASS',len(probes),'glyph/border/invalid cases; body',result['baseline_body_read_cycles'],'->',result['body_read_cycles'],'cycles')
