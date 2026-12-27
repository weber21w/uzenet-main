#!/usr/bin/env python3
"""Check the empty-tunnel copy against linked ROM bytes and the generic copy."""
from pathlib import Path
import hashlib,json
from cuzebox_session import launch
ROOT=Path(__file__).resolve().parents[2];BUILD=ROOT/'arcade/game-128k';ELF=BUILD/'DIGDUG-arcade-128k.elf'
rows=[]
with launch(ROOT/'../../../cuzebox-ex/cuzebox',ELF.with_suffix('.uze'),ELF) as s:
 signature=hashlib.sha256(ELF.read_bytes()).hexdigest()
 s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20)
 for function in ('CopyTileToRam','CopyEmptyTunnelToRam'):
  for bank in ('arcade_game_tiles','arcade_title_tiles','arcade_tutorial_tiles'):
   for dest in (0,1,31,61,62):
    before=s.run_to(function);s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}')
    guard_at=[(s.symbols['ram_tiles']-0x800000-1)&4095,(s.symbols['ram_tiles']-0x800000+63*32)&4095]
    guards=[s.read_sram(a,1) for a in guard_at]
    for a in guard_at:s.write_sram(a,[165])
    original=s.read_many([('ram_tiles',63*32),('tile_table_hi',1)])
    s.write('tile_table_hi',[(s.symbols[bank]>>8)&255])
    s.write('ram_tiles',[165]*(63*32))
    for reg,value in {24:12,22:dest}.items():s.command(f'WRITE_REG R{reg} {value}')
    start=s.command('READ_REGS');after=s.step_out()
    assert after['regs'][1]==0 and all(after['regs'][r]==start['regs'][r] for r in [*range(2,18),28,29]),('Copy ABI',function,bank,dest)
    expected=[165]*(63*32)
    source=s.read('FLASH',s.symbols[bank]+12*32,32)
    expected[dest*32:(dest+1)*32]=source
    assert s.memory('ram_tiles',63*32)==expected,('Copy pixels/bounds',function,bank,dest)
    rows.append(dict(function=function,bank=bank,dest=dest,cycles=(after['cycle']-start['cycle'])&0xffffffff))
    assert all(s.read_sram(a,1)==[165] for a in guard_at),('Copy pool guard',function,bank,dest)
    for a,data in zip(guard_at,guards):s.write_sram(a,data)
    for name,data in original.items():s.write(name,data)
    s.write('arcade_draw_closed',[1]);s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
 assert hashlib.sha256(ELF.read_bytes()).hexdigest()==signature
old=[r['cycles'] for r in rows if r['function']=='CopyTileToRam' and r['bank']=='arcade_game_tiles']
new=[r['cycles'] for r in rows if r['function']=='CopyEmptyTunnelToRam' and r['bank']=='arcade_game_tiles']
assert len(set(old))==len(set(new))==1 and old[0]>new[0]
result=dict(passed=True,elf_sha256=signature,cases=len(rows),ABI=True,generic_cycles=old[0],tunnel_cycles=new[0],cycles_saved=old[0]-new[0],rows=rows,
            scope='IRQs disabled only for isolated copy. Exact32-byte flash/pool comparison, all three background banks and first/last RAM tiles; original ROM fallback checked for other banks.')
(BUILD/'cuex-tunnel-copy.json').write_text(json.dumps(result,indent=2)+'\n')
print('Tunnel copy: PASS',len(rows),'linked pixel/bounds/ABI cases;',old[0],'=>',new[0],'cycles')
