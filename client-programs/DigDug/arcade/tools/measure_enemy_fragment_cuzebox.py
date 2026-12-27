#!/usr/bin/env python3
"""Measure actual normal-enemy source costs for a bounded deadline guard."""
from pathlib import Path
import argparse,hashlib,json
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2];elf=root/'arcade/game-128k/DIGDUG-arcade-128k.elf'
parser=argparse.ArgumentParser()
parser.add_argument('--camera',type=int,default=80)
parser.add_argument('--diagonal',action='store_true',help='check the three-line guard for offsets on both axes')
args=parser.parse_args()
elf_hash=hashlib.sha256(elf.read_bytes()).hexdigest()
offsets=([(x,y) for x in (2,4,6) for y in (2,4,6)] if args.diagonal else
         [(0,0),(2,0),(4,0),(6,0),(0,2),(0,4),(0,6)])
rows=[]
with launch(root/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
 capacity=(s.symbols['sprites_tile_banks']-s.symbols['ram_tiles_restore'])//3
 s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(16);s.run_to('ArcadeFrame')
 g=s.memory('arcade_game_state',54);g[5]=128;g[6]=0x32;g[19]=1;s.write('arcade_game_state',g)
 e=[0]*88
 for n in range(8):e[n*11+2]=128;e[n*11+8]=0x32
 s.write('arcade_enemies',e);s.write('arcade_rocks',[96,255,0]*6);s.write('arcade_intro',[0]);s.write('arcade_life',[0,0,2,0]);s.step_out()
 direct='ArcadeBlitTile' in s.symbols
 if direct:
  e[-11:]=[0,0,0,65,104,0,0,0,0,0,0];s.write('arcade_enemies',e)
 atlas=s.read('FLASH',s.symbols['sprite_tiles']+80*32,34*32)
 for tile in range(80,114):
  for flip in range(2):
   for dx,dy in offsets:
    s.run_to('ArcadeBlitTile' if direct else 'ProcessSprites');before=s.command('READ_REGS');phase=s.memory('sync_phase')[0];pulse=s.memory('sync_pulse')[0]
    s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}')
    s.write('sync_phase',[1]);s.write('sync_pulse',[253]);s.write('arcade_camera_y',[args.camera]);s.write('vram',[142]*1008)
    if direct:
     s.write('free_tile_index',[0]);s.write('arcade_draw_closed',[0])
     for register,values in ((24,[48+dx]),(22,[104+dy,0]),(20,[tile]),(18,[flip])):
      s.command(f'WRITE_MEM IO {register} '+' '.join(map(str,values)))
    else:
     s.write('sprites',[48+dx,104+dy,tile,flip]);s.write_sram((s.symbols['ram_tiles']&4095)+1791,[1])
    start=s.command('READ_REGS');end=s.step_out();cost=(end['cycle']-start['cycle'])&0xffffffff
    cells=(1+bool(dx))*(1+bool(dy))
    if 'arcade_enemy_pair_bounds' in s.symbols:
     # Compute the bounding rectangle independently from the packed source.
     tile_bytes=atlas[(tile-80)*32:(tile-79)*32]
     pairs=[(i%4,i//4) for i,v in enumerate(tile_bytes) if v!=255]
     xs,ys=zip(*pairs)
     x0,x1=(3-max(xs),3-min(xs)) if flip else (min(xs),max(xs))
     cells=((x1*2+dx)//8-(x0*2+dx)//8+1)*((max(ys)+dy)//8-(min(ys)+dy)//8+1)
    assert s.memory('free_tile_index')==[cells],(tile,flip,dx,dy,cells)
    tail=100
    if direct:
     s.write('arcade_draw_closed',[1]);done=s.run_to('process_music')
     tail=(done['cycle']-end['cycle'])&0xffffffff
     # Include safety reserve for process_music and VSync ISR epilogue.
     tail+=100
     s.write('free_tile_index',[0]);s.write('vram',[142]*1008)
    rows.append(dict(tile=tile,flip=flip,dx=dx,dy=dy,cycles=cost,tail_cycles=tail,allocated_cells=cells))
    s.write('sync_phase',[phase]);s.write('sync_pulse',[pulse]);s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
 assert hashlib.sha256(elf.read_bytes()).hexdigest()==elf_hash
 if args.diagonal:
  budget=3*(1820-400)
  bound=max(r['cycles']+r['tail_cycles'] for r in rows)
  result=dict(camera=args.camera,elf_sha256=elf_hash,cases=len(rows),
              maximum_cycles=max(r['cycles'] for r in rows),with_tail_bound=bound,
              three_scanline_cpu_budget=budget,minimum_margin=budget-bound,rows=rows)
  assert bound<budget,('Unsafe three-line guard',bound,budget)
  (elf.parent/f'cuex-enemy-fragment-diagonal-camera{args.camera}.json').write_text(json.dumps(result,indent=2)+'\n')
  print({k:v for k,v in result.items() if k!='rows'})
  raise SystemExit(0)
 maximum=max(r['cycles'] for r in rows)
 bound=max(r['cycles']+r['tail_cycles'] for r in rows);budget=2*(1820-400)
 violations=[r for r in rows if (r['dx'] or r['dy']) and r['cycles']+r['tail_cycles']>budget]
 if violations:(elf.parent/'cuex-enemy-fragment-unsafe.json').write_text(json.dumps(dict(elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),rows=rows,violations=violations),indent=2)+'\n')
 assert not violations,('Unsafe two-line guard',violations[:1])
 result=dict(camera=args.camera,elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),cases=len(rows),maximum_cycles=maximum,with_tail_bound=bound,two_scanline_cpu_budget=budget,safe_two_line_guard=bound<budget,minimum_margin=budget-bound,scope='IRQs disabled only for isolated source timing; exact even offsets, bank0, no Y flip, source80..113, two fresh soil cells; direct builds measure native enemy-chain unwind to process_music plus 100-cycle caller reserve (RestoreBackground runs at frame_end)',rows=rows)
 (elf.parent/('cuex-enemy-fragment-timing.json' if args.camera==80 else f'cuex-enemy-fragment-timing-camera{args.camera}.json')).write_text(json.dumps(result,indent=2)+'\n');print({k:v for k,v in result.items() if k!='rows'})
