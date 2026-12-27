#!/usr/bin/env python3
"""Linked footer/spill lifecycle, ABI, offscreen isolation and native-state guards."""
import hashlib,json
from pathlib import Path
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2];elf=root/'arcade/game-128k/DIGDUG-arcade-128k.elf';rows=[]
with launch(root/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
 s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20)
 def records(map,spill,n):return (map[952+2*n:954+2*n] if n<28 else spill[2*(n-28):2*(n-28)+2])
 def put_record(map,spill,n,data):
  if n<28:map[952+2*n:954+2*n]=data
  else:spill[2*(n-28):2*(n-28)+2]=data
 def begin(name,args):
  s.run_to(name);before=s.command('READ_REGS');s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}')
  original=s.memory('vram',1008);spill=s.memory('arcade_scene_spill',8);count=s.memory('arcade_scene_count')[0]
  guards=s.read_many([('arcade_game_state',54),('arcade_enemies',88),('arcade_life',4),('arcade_progress',4),('arcade_fruit',5),('frequency_cache',9),('arcade_hud_pointers',64)])
  tail=s.memory('vram',1024)[1008:]
  for reg,value in args.items():s.command(f'WRITE_REG R{reg} {value}')
  return before,original,spill,count,guards,tail
 def finish(context):
  before,original,spill,count,guards,tail=context;after=s.step_out()
  assert after['regs'][1]==0 and not after['sreg']&128
  assert all(after['regs'][r]==before['regs'][r] for r in [*range(2,18),28,29])
  for name,data in guards.items():assert s.memory(name,len(data))==data,('Guard modified',name)
  assert s.memory('vram',1024)[1008:]==tail,'Map guard/native tail overwritten'
  return (after['cycle']-before['cycle'])&0xffffffff
 for bg in (140,142,162,182,202):
  for index in (0,27,28,31):
   context=begin('SceneOverlay',{24:16,22:128,23:0,20:110});before,original,spill,count,guards,tail=context
   map=original.copy();map[952:]=[140]*56;cell=16*28+2;map[cell]=bg;temp=[90]*8
   s.write('vram',map);s.write('arcade_scene_spill',temp);s.write('arcade_scene_count',[index]);cycles=finish(context)
   expected=map.copy();expected[cell]=238;put_record(expected,temp,index,list((cell|((bg-140)<<10)).to_bytes(2,'little')))
   assert s.memory('vram',1008)==expected and s.memory('arcade_scene_spill',8)==temp
   assert s.memory('arcade_scene_count')==[index+1]
   # Resume with precisely the natural call's result, rather than the probe.
   x=before['regs'][24];y=before['regs'][22]+256*before['regs'][23];native=y//8*28+x//8
   if native<952:
    put_record(original,spill,count,list((native|((original[native]-140)<<10)).to_bytes(2,'little')));original[native]=before['regs'][20]|128;count+=1
   s.write('vram',original);s.write('arcade_scene_spill',spill);s.write('arcade_scene_count',[count]);s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
   rows.append(dict(kind='overlay',background=bg,index=index,cycles=cycles))
 for y in (272,280):
  context=begin('SceneOverlay',{24:0,22:y&255,23:y>>8,20:110});before,original,spill,count,guards,tail=context
  cycles=finish(context)
  assert s.memory('vram',1008)==original and s.memory('arcade_scene_spill',8)==spill and s.memory('arcade_scene_count')==[count]
  x=before['regs'][24];natural_y=before['regs'][22]+256*before['regs'][23];native=natural_y//8*28+x//8
  if native<952:
   put_record(original,spill,count,list((native|((original[native]-140)<<10)).to_bytes(2,'little')));original[native]=before['regs'][20]|128;count+=1
  s.write('vram',original);s.write('arcade_scene_spill',spill);s.write('arcade_scene_count',[count]);s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
  rows.append(dict(kind='hidden_row_rejected',y=y,cycles=cycles))
 for count in (0,1,4,27,28,29,31,32):
  context=begin('RestoreSceneTiles',{});before,original,spill,natural_count,guards,tail=context
  map=original.copy();map[952:]=[140]*56;temp=[90]*8;expected=map.copy()
  for n in range(count):
   cell=56+n*27;bg=(140,142,162,182,202)[n%5];put_record(map,temp,n,list((cell|((bg-140)<<10)).to_bytes(2,'little')));map[cell]=238;expected[cell]=bg
  s.write('vram',map);s.write('arcade_scene_spill',temp);s.write('arcade_scene_count',[count]);cycles=finish(context)
  assert s.memory('vram',1008)==expected and s.memory('arcade_scene_count')==[0],count
  # Reconstruct the natural frame's clean terrain before resuming logic.
  clean=original.copy()
  for n in reversed(range(natural_count)):
   data=records(original,spill,n);saved=data[0]+256*data[1];clean[saved&1023]=140+(saved>>10)
   if n<28:clean[952+2*n:954+2*n]=[140,140]
  s.write('vram',clean);s.write('arcade_scene_spill',spill);s.write('arcade_scene_count',[0]);s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
  rows.append(dict(kind='restore',count=count,cycles=cycles,footer_blank_before_logic=True))
 result=dict(passed=True,elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),cases=len(rows),footer_storage_bytes=56,spill_bytes=8,ABI_and_native_tail_guards=True,rows=rows,scope='IRQs disabled only during isolated helper probes; natural caller state/results reconstructed before resuming. Full frontend/game runtime checked separately.',**s.stack_usage())
 (elf.parent/'cuex-scene-footer.json').write_text(json.dumps(result,indent=2)+'\n')
print('Footer scene scratch: PASS (30 split/cleanup/hidden-row cases, slots27/28/31 and0..32 restore lengths, ABI and native-state guards)')
