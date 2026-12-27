#!/usr/bin/env python3
"""Compare clipped packed blits against frozen112, including pixels and ABI."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import hashlib,json,random
from cuzebox_session import launch
ROOT=Path(__file__).resolve().parents[2];BUILD=ROOT/'arcade/game-128k';ELF=BUILD/'DIGDUG-arcade-128k.elf'
rng=random.Random(113);cases=[]
for camera in (8,12,16,48,72,80):
 for y in (0,8,15,16,17,camera-1,camera,camera+1,camera+199,camera+200,255,256,271,279,280,287,288,65535):
  cases.append(dict(x=rng.choice([0,2,7,48,215,216,218,223,224,255]),y=y,camera=camera,source=rng.randrange(80,114),flags=rng.choice([0,1,2,3,64,65,66,67]),used=rng.choice([0,1,55])))
for _ in range(64):cases.append(dict(x=rng.randrange(256),y=rng.randrange(288),camera=rng.choice([8,12,16,48,72,80]),source=rng.randrange(80,114),flags=rng.choice([0,1,2,3,64,65,66,67]),used=rng.choice([0,1,55])))
for source in (80,81,82,88,96,102,105,112,113):
 for x,y in ((48,106),(50,104),(50,106),(54,110),(218,106),(222,110),(50,206),(54,204)):
  for flip in (0,1):
   cases.append(dict(x=x,y=y,camera=8,source=source,flags=flip,used=55))
def check(elf):
 rows=[]
 with launch(ROOT/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
  terrain=s.read('FLASH',s.symbols['arcade_game_tiles']+14*32,32)
  cap=(s.symbols['sprites_tile_banks']-s.symbols['ram_tiles_restore'])//3
  s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20);s.run_to('ArcadeFrame')
  g=s.memory('arcade_game_state',54);g[5]=128;g[6]=50;g[19]=1;s.write('arcade_game_state',g);s.write('arcade_intro',[0]);s.write('arcade_life',[0,0,2,0])
  e=[0]*88
  for n in range(8):e[n*11+2]=128;e[n*11+8]=50
  e[-11:]=[0,0,0,65,104,0,0,0,0,0,0]
  s.write('arcade_enemies',e);s.write('arcade_rocks',[96,255,0]*6);s.step_out()
  for case in cases:
   before=s.run_to('ArcadeBlitTile');s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}')
   original=s.read_many([('vram',1008),('sync_phase',1),('sync_pulse',1),('arcade_camera_y',1)])
   s.write('vram',[142]*1008);s.write('ram_tiles',[165]*(cap*32));s.write('ram_tiles_restore',[90]*(cap*3));s.write('free_tile_index',[case['used']]);s.write('arcade_draw_closed',[0]);s.write('sync_phase',[0]);s.write('arcade_camera_y',[case['camera']])
   for reg,value in {24:case['x'],22:case['y']&255,23:case['y']>>8,20:case['source'],18:case['flags']}.items():s.command(f'WRITE_REG R{reg} {value}')
   start=s.command('READ_REGS');after=s.step_out()
   assert after['regs'][1]==0 and all(after['regs'][n]==start['regs'][n] for n in [*range(2,18),28,29]),('ABI',case)
   actual=s.read_many([('vram',1008),('ram_tiles',cap*32),('ram_tiles_restore',cap*3),('free_tile_index',1),('arcade_draw_closed',1)])
   used=actual['free_tile_index'][0]
   assert case['used']<=used<=cap and actual['arcade_draw_closed']==[0]
   pixels={};mapped=[142]*1008
   for i in range(case['used'],used):
    lo,hi,bg=actual['ram_tiles_restore'][3*i:3*i+3]
    cell=lo+256*hi-(s.symbols['vram']&65535)
    assert 0<=cell<1008 and bg==142 and mapped[cell]==142,('Restore record',case,cell,bg)
    mapped[cell]=i
    data=actual['ram_tiles'][32*i:32*i+32]
    if data!=terrain:pixels[cell]=data
   assert mapped==actual['vram'],('Map',case)
   for name,length in [('ram_tiles',32),('ram_tiles_restore',3)]:
    assert actual[name][:length*case['used']]==[165 if length==32 else 90]*(length*case['used'])
    assert actual[name][length*used:]==[165 if length==32 else 90]*(length*(cap-used))
   rows.append(dict(case=case,pixel_sha256=hashlib.sha256(json.dumps(pixels,sort_keys=True).encode()).hexdigest(),
                    allocated_cells=used-case['used'],cycles=(after['cycle']-start['cycle'])&0xffffffff))
   for name,data in original.items():s.write(name,data)
   s.write('free_tile_index',[0]);s.write('arcade_draw_closed',[1]);s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
 return rows
with ThreadPoolExecutor(max_workers=2) as pool:
 old_job=pool.submit(check,BUILD/'DIGDUG-arcade-128k-iter112.elf');new_job=pool.submit(check,ELF)
 old=old_job.result();new=new_job.result()
for a,b in zip(old,new):
 assert a['case']==b['case'] and a['pixel_sha256']==b['pixel_sha256'],('Clipping/pixel/restore mismatch',a,b)
 b['baseline_cycles']=a['cycles']
 b['baseline_allocated_cells']=a['allocated_cells']
result=dict(passed=True,elf_sha256=hashlib.sha256(ELF.read_bytes()).hexdigest(),baseline_elf_sha256=hashlib.sha256((BUILD/'DIGDUG-arcade-128k-iter112.elf').read_bytes()).hexdigest(),cases=len(cases),ABI=True,rows=new,scope='Isolated calls with interrupts disabled; full map pixels versus frozen112 with independent allocation/restore validation. Both banks, flips, odd/even coordinates, viewport/map/uint16 edges, existing allocations. Full new63-cell capacity checked separately.')
(BUILD/'cuex-fragment-clipping.json').write_text(json.dumps(result,indent=2)+'\n')
print('Fragment clipping: PASS',len(cases),'linked baseline/current pixel/restore and ABI cases')
